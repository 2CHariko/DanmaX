#include "platform/windows/MediaMonitor.h"
#include "platform/windows/PotPlayerBackend.h"
#include "infrastructure/VlcHttpBackend.h"
#ifdef DANMAKU_ENABLE_LIBVLC
#include "infrastructure/LibVlcBackend.h"
#endif
#include <chrono>
#include <utility>

MediaMonitor::MediaMonitor(QObject* parent, const QString& playerDirectory) : QObject(parent) {
    qRegisterMetaType<MediaSample>();
    qRegisterMetaType<SeekDispatch>();
    vlc_ = new VlcHttpBackend(playerDirectory, this);
    pot_ = new PotPlayerBackend(this);
    connect(pot_, &PotPlayerBackend::ownedExited, this, &MediaMonitor::ownedPlayerExited);
    connect(pot_, &PotPlayerBackend::closeFailed, this, &MediaMonitor::ownedPlayerCloseFailed);
    connect(vlc_, &VlcHttpBackend::ownedExited, this, &MediaMonitor::ownedPlayerExited);
    connect(vlc_, &VlcHttpBackend::closeFailed, this, &MediaMonitor::ownedPlayerCloseFailed);
    backends_ = {vlc_, pot_};
#ifdef DANMAKU_ENABLE_LIBVLC
    embedded_ = new LibVlcBackend(this);
    backends_.append(embedded_);
    connect(embedded_, &LibVlcBackend::activityChanged, this, &MediaMonitor::embeddedActivityChanged);
    connect(embedded_, &LibVlcBackend::released, this, &MediaMonitor::ownedPlayerExited);
    connect(embedded_, &LibVlcBackend::closeDelayed, this, &MediaMonitor::ownedPlayerCloseFailed);
#endif
    for (auto* backend : backends_) {
        connect(backend, &MediaPlaybackBackend::sampleReceived, this, [this, backend](MediaSample sample) {
            if (backend == active_ && sample.id == selected_ && sample.generation == generation_) emit sampleReceived(sample);
        });
        connect(backend, &MediaPlaybackBackend::errorOccurred, this, [this, backend](const QString& error) {
            if (backend == active_) emit errorOccurred(error);
        });
        connect(backend, &MediaPlaybackBackend::playbackControlFinished, this, &MediaMonitor::playbackControlFinished);
        connect(backend, &MediaPlaybackBackend::seekFinished, this, &MediaMonitor::seekFinished);
        connect(backend, &MediaPlaybackBackend::seekDispatched, this, &MediaMonitor::seekDispatched);
    }
    connect(vlc_, &MediaPlaybackBackend::sessionsChanged, this, [this](QVariantList list) { vlcSessions_ = std::move(list); publishSessions(); });
}
MediaMonitor::~MediaMonitor() {
    // Stop the worker while the facade's captured state still exists.
    delete vlc_; vlc_ = nullptr;
    delete pot_; pot_ = nullptr;
#ifdef DANMAKU_ENABLE_LIBVLC
    delete embedded_; embedded_ = nullptr;
#endif
}
bool MediaMonitor::embedded(const QString& session) const {
    for (auto* backend : backends_) if (backend->accepts(session)) return backend->presentation() == MediaPlaybackBackend::Presentation::EmbeddedViewport;
    return false;
}
bool MediaMonitor::embeddedBusy() const {
#ifdef DANMAKU_ENABLE_LIBVLC
    return embedded_ && embedded_->busy();
#else
    return false;
#endif
}
void MediaMonitor::setVideoOutput(quintptr handle) {
#ifdef DANMAKU_ENABLE_LIBVLC
    embedded_->setVideoOutput(handle);
#else
    Q_UNUSED(handle);
#endif
}
QVariantMap MediaMonitor::embeddedMetrics() const {
#ifdef DANMAKU_ENABLE_LIBVLC
    return embedded_->metrics();
#else
    return {};
#endif
}
void MediaMonitor::publishSessions() { auto list = vlcSessions_; emit sessionsChanged(list); }
quint64 MediaMonitor::select(QString id, bool renew) {
    if (!renew && id == selected_) return generation_;
    ++generation_; selected_ = std::move(id);
    active_ = nullptr;
    for (auto* backend : backends_) if (backend->accepts(selected_)) { active_ = backend; break; }
    for (auto* backend : backends_) backend->select(backend == active_ ? selected_ : QString(), generation_);
    return generation_;
}
void MediaMonitor::requestPlayback(MediaSample expected, bool play, quint64 request) {
    if (!active_ || expected.generation != generation_ || expected.id != selected_) {
        emit playbackControlFinished(request, false, QStringLiteral("选择的播放器已改变")); return;
    }
    active_->requestPlayback(std::move(expected), play, request);
}
quint64 MediaMonitor::generation() { return generation_; }
void MediaMonitor::requestSeek(MediaSample expected, double seconds, quint64 request) {
    if (!active_ || expected.generation != generation_ || expected.id != selected_) {
        emit seekFinished(request, false, QStringLiteral("选择的播放器已改变")); return;
    }
    active_->requestSeek(std::move(expected), seconds, request);
}
ManagedPlaybackOpen MediaMonitor::openManaged(const QString& adapter, const QString& executable, const QString& video) {
    for (auto* backend : backends_) if (backend->adapterId() == adapter) return backend->open(executable, video);
    return {{}, QStringLiteral("播放器没有可用的媒体后端")};
}
void MediaMonitor::cancelManagedOpen() { for (auto* backend : backends_) backend->cancelOpen(); }
void MediaMonitor::closeOwnedPlayer(const QString& session) {
    for (auto* backend : backends_) if (backend->accepts(session) && backend->closesWithTask()) backend->closeOwned(session);
}
bool MediaMonitor::closesWithTask(const QString& session) const {
    for (auto* backend : backends_) if (backend->accepts(session)) return backend->closesWithTask();
    return false;
}
double MediaMonitor::monotonicSeconds() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
