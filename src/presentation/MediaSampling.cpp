#include "presentation/MediaSampling.h"
#include "presentation/PlaybackRuntime.h"
#include <algorithm>
#include <cmath>
#include <utility>

MediaSampling::MediaSampling(PlaybackRuntime& playback, PlaybackCoordinator& coordinator,
                             std::function<Context()> context)
    : playback_(playback), coordinator_(coordinator), context_(std::move(context)) {
    cleanup_.setSingleShot(true);
    connect(&cleanup_, &QTimer::timeout, this, [this] {
        if (!context_().tracking || connected()) return;
        cleared_ = true;
        identity_.clear();
        emit cleanupRequested();
    });
    connect(&expiration_, &QTimer::timeout, this, &MediaSampling::expireConnection);
    expiration_.start(1000);
}

void MediaSampling::select(const QString& session, bool force, bool reset) {
    connection_.select(playback_.monitor().select(session, force));
    if (reset) connection_.reset();
}

void MediaSampling::resetTimeline() {
    cleanup_.stop();
    cleared_ = false;
    timeline_ = {};
    identity_.clear();
}

bool MediaSampling::fresh() const {
    return connection_.fresh(MediaMonitor::monotonicSeconds());
}

void MediaSampling::scheduleCleanup() {
    if (context_().tracking && !cleared_ && !cleanup_.isActive()) cleanup_.start(1500);
}

void MediaSampling::expireConnection() {
    const double now = MediaMonitor::monotonicSeconds();
    if (!connection_.expire(now)) return;
    cleared_ = false;
    const auto expired = generation();
    if (coordinator_.owner() == PlaybackCoordinator::Media) {
        auto missing = playback_.media().latestSample();
        missing.found = false;
        missing.observedAt = now;
        missing.generation = expired;
        playback_.media().observe(missing);
    }
    if (expired != generation() || connected()) return;
    scheduleCleanup();
    emit healthChanged(false);
}

std::optional<double> MediaSampling::expireTimeline(double now) {
    if (!timeline_.expire(now)) return std::nullopt;
    return timeline_.position();
}

std::optional<MediaSampling::Projection> MediaSampling::observe(const MediaSample& s) {
    const auto ownsMedia = [this] { return coordinator_.owner() == PlaybackCoordinator::Media; };
    if (connection_.accepts(s, context_().session, MediaMonitor::monotonicSeconds())) {
        if (s.connection == MediaSample::Connection::Exited && ownsMedia()) {
            playback_.nowPlaying().endPlayback();
            playback_.media().playerExited(false);
            return std::nullopt;
        }
        if (connection_.observe(s)) {
            cleared_ = false;
            emit healthChanged(connected());
        }
        // A notification can synchronously replace the active session.
        const auto current = context_();
        if (generation() != s.generation || current.session != s.id) return std::nullopt;
        if (connected()) cleanup_.stop();
        else scheduleCleanup();
        if (ownsMedia() && !current.presenting) playback_.media().observe(s);
        if (generation() != s.generation || context_().session != s.id) return std::nullopt;
        playback_.nowPlaying().observe(s);
    }

    // Source replacement can replay an observation already seen by the connection.
    // Seek confirmation above always receives the unprojected backend position.
    const auto current = context_();
    if (!current.tracking || s.generation != generation() || s.id != current.session) return std::nullopt;
    const double now = MediaMonitor::monotonicSeconds();
    if (!timeline_.acceptObservation(s.observedAt, now)) return std::nullopt;
    const bool stopped = s.playback == MediaSample::Playback::Stopped;
    if (!s.usableTimeline() && !stopped) {
        const bool freeze = timeline_.connected();
        timeline_.disconnect(now);
        Projection result;
        result.state = Projection::Waiting;
        if (freeze) result.position = timeline_.position();
        return result;
    }
    if (!std::isfinite(s.position) || !std::isfinite(s.duration)) return Projection{};
    const bool playing = s.playback == MediaSample::Playback::Playing;
    const double rate = std::isfinite(s.rate) && s.rate > 0 ? s.rate : 1;
    double actual = std::max(0.0, s.position);
    if (s.duration > 0) actual = std::min(actual, s.duration);
    const auto identity = ownsMedia() ? current.session + ':' + QString::number(playback_.media().taskId()) : s.identity;
    const bool changed = !timeline_.connected() || identity_ != identity || (stopped && !current.stopped);
    const bool reset = timeline_.synchronize(actual, rate, playing, now, changed);
    identity_ = identity;
    return Projection{stopped ? Projection::Stopped : playing ? Projection::Playing : Projection::Paused,
                      timeline_.position(s.duration), reset};
}
