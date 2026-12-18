#include "core/TimelinePolicy.h"
#include "application/NowPlayingModel.h"
#include "application/MediaSession.h"
#include "application/DanmakuSession.h"
#include "application/PlaybackCoordinator.h"
#include "application/SeekController.h"
#include <QFileInfo>
#include <QUrl>
#include <atomic>
#include <cmath>
#include <algorithm>
namespace { quint64 nextCommand() { static std::atomic<quint64> id{quint64(1) << 59}; return ++id; } }
NowPlayingModel::NowPlayingModel(MediaSession& media, DanmakuSession& standalone, PlaybackCoordinator& coordinator,
                                 MediaMonitor& monitor, SeekController& seek, VideoOpenService& open, QObject* parent)
    : QObject(parent), media_(media), danmaku_(standalone), coordinator_(coordinator), monitor_(monitor), videoOpen_(open) {
    connect(this, &NowPlayingModel::playbackRequested, &monitor_, &MediaMonitor::requestPlayback);
    connect(this, &NowPlayingModel::seekRequested, &seek, &SeekController::requestSeek);
    connect(&danmaku_, &DanmakuSession::changed, this, &NowPlayingModel::refresh);
    connect(&danmaku_, &DanmakuSession::sourceFailed, this, [this](const QString& error) { error_ = error; emit changed(); });
    deadline_.setSingleShot(true);
    connect(&deadline_, &QTimer::timeout, this, [this] { finish(false, QStringLiteral("未能确认播放器操作，请检查播放器后重试")); });
    connect(&coordinator_, &PlaybackCoordinator::changed, this, &NowPlayingModel::refresh);
    connect(&media_, &MediaSession::stateChanged, this, &NowPlayingModel::refresh);
    connect(&media_, &MediaSession::sourceCommitted, this, [this] { error_.clear(); emit changed(); });
    connect(&danmaku_, &DanmakuSession::sourceCommitted, this, [this] { error_.clear(); emit changed(); });
    connect(&videoOpen_, &VideoOpenService::failed, this, [this] { error_.clear(); emit changed(); });
    connect(&monitor_, &MediaMonitor::playbackControlFinished, this, [this](quint64 id, bool success, const QString& error) {
        if (!pending_ || id != request_ || desiredPosition_ >= 0) return;
        if (!success) finish(false, error); else { accepted_ = true; if (observed_) finish(true, {}); }
    });
    connect(&seek, &SeekController::finished, this, [this](quint64 id, bool success, const QString& error) {
        if (id != request_ || desiredPosition_ < 0 || ownerGeneration_ != contextId()) return;
        if (pending_ || success) finish(success, error);
    });
    connect(&seek, &SeekController::landed, this, [this](quint64 id, const MediaSample& actual, bool approximate) {
        if ((id != request_ || ownerGeneration_ != contextId()) &&
            !(media_.restoringRequest(id))) return;
        if (approximate) {
            const auto seconds = qint64(actual.position);
            seekNotice_ = QStringLiteral("播放器实际定位至 %1:%2").arg(seconds / 60).arg(seconds % 60, 2, 10, QChar('0'));
            noticeUntil_ = MediaMonitor::monotonicSeconds() + 5;
        }
    });

}
bool NowPlayingModel::video() const { return coordinator_.owner() == PlaybackCoordinator::Media; }
bool NowPlayingModel::completed() const { return video() && monitor_.embedded(media_.boundSession()) && active() && media_.confirmedMedia()
    && sample_.id == media_.boundSession() && sample_.generation == monitor_.generation()
    && media_.sameContent(sample_) && sample_.playback == MediaSample::Playback::Stopped; }
bool NowPlayingModel::standalone() const { return danmaku_.active(); }
bool NowPlayingModel::openingStandalone() const { return danmaku_.preparing(); }
bool NowPlayingModel::canSelectSource() const { return standalone() || media_.canSelectSource(); }
QObject* NowPlayingModel::sourceSession() const { return standalone() ? static_cast<QObject*>(&danmaku_) : static_cast<QObject*>(&media_); }
quint64 NowPlayingModel::contextId() const { return coordinator_.generation(); }
bool NowPlayingModel::ownsPlayer() const { return video() && monitor_.closesWithTask(media_.boundSession()); }
bool NowPlayingModel::external() const { return video(); }
bool NowPlayingModel::active() const { return standalone() || media_.active(); }
bool NowPlayingModel::playing() const { return standalone() ? danmaku_.playing() : fresh() && sample_.playing; }
bool NowPlayingModel::busy() const { return standalone() ? danmaku_.preparing() : pending_ || videoOpen_.pending() || media_.restoring() || media_.loading() ||
    (video() && media_.recovery()->resuming()) || (!video() && openingStandalone()); }
bool NowPlayingModel::fresh() const {
    const double age = MediaMonitor::monotonicSeconds() - sample_.observedAt;
    return video() && active() && media_.confirmedMedia() && media_.sameContent(sample_)
        && sample_.usableTimeline() && sample_.generation == monitor_.generation() && sample_.id == media_.boundSession()
        && std::isfinite(age) && danmaku::TimelinePolicy::fresh(age) && media_.connected()
        && (sample_.playback == MediaSample::Playback::Playing || sample_.playback == MediaSample::Playback::Paused);
}
bool NowPlayingModel::canPlay() const { return standalone() ? !busy() && count() > 0 : !busy() && (completed() || (fresh() && (playing() ? sample_.canPause : sample_.canPlay))); }
bool NowPlayingModel::canSeek() const {
    if (standalone()) return !busy() && count() > 0 && duration() > 0;
    const bool available = seekPending() ? active() && expected_.canSeek : fresh() && sample_.canSeek;
    return (!busy() || seekPending()) && !media_.restoring() && !media_.loading() && available && duration() > 0;
}
QVariantMap NowPlayingModel::metadata() const { return standalone() ? danmaku_.metadata() : video() ? media_.contentMetadata() : QVariantMap{}; }
QString NowPlayingModel::title() const {
    if (standalone()) {
        const auto title = danmaku_.metadata().value("animeTitle").toString();
        return !title.isEmpty() ? title : QFileInfo(danmaku_.sourceTitle()).fileName().isEmpty()
            ? QStringLiteral("独立弹幕") : QFileInfo(danmaku_.sourceTitle()).fileName();
    }
    if (!video()) return QStringLiteral("准备播放");
    const auto value = metadata().value("animeTitle").toString();
    return value.isEmpty() ? media_.title() : value;
}
QString NowPlayingModel::subtitle() const {
    const auto episode = metadata().value("episodeTitle").toString();
    if (standalone()) return QStringLiteral("独立弹幕") + (episode.isEmpty() ? QString() : QStringLiteral(" · ") + episode);
    return video() ? QStringLiteral("视频") + (episode.isEmpty() ? QString() : QStringLiteral(" · ") + episode) : QString();
}
QString NowPlayingModel::coverUrl() const { return metadata().value("imageUrl").toString(); }
QString NowPlayingModel::source() const {
    if (standalone()) {
        const auto server = QUrl(metadata().value("server").toString()).host();
        return server.isEmpty() ? QFileInfo(danmaku_.sourceTitle()).fileName() : server;
    }
    if (!video()) return {};
    const auto server = QUrl(media_.source().value("metadata").toMap().value("server").toString()).host();
    const auto title = media_.sourceTitle();
    return !server.isEmpty() ? server : QFileInfo(title).isAbsolute() ? QFileInfo(title).fileName() : title;
}
QString NowPlayingModel::status() const {
    if (completed()) return QStringLiteral("播放完成，观看进度已保留");
    if (standalone()) return danmaku_.preparing() ? QStringLiteral("正在准备新的弹幕来源…")
        : danmaku_.completed() ? QStringLiteral("独立弹幕播放完成")
        : count() == 0 ? danmaku_.status() : playing() ? QStringLiteral("正在独立播放弹幕") : QStringLiteral("独立弹幕已暂停");
    if (!video() && openingStandalone()) return QStringLiteral("正在读取独立弹幕 XML…");
    if (pending_) return desiredPosition_ >= 0 ? QStringLiteral("正在确认定位…") : QStringLiteral("正在确认播放状态…");
    if (video() && media_.recovery()->resuming()) return media_.recovery()->pauseStatus();
    if (!seekNotice_.isEmpty() && MediaMonitor::monotonicSeconds() < noticeUntil_) return seekNotice_;
    if (!video()) return media_.error().isEmpty() ? QStringLiteral("打开视频，或从更多菜单独立播放弹幕") : media_.status();
    if (active() && media_.confirmedMedia() && !fresh() && !busy()) return QStringLiteral("等待播放器恢复同步，仍可选择弹幕来源");
    if (fresh() && !busy()) return (playing() ? QStringLiteral("正在播放 · ") : QStringLiteral("已暂停 · ")) + media_.status();
    return media_.status();
}
QString NowPlayingModel::error() const { return !error_.isEmpty() ? error_ : standalone() ? danmaku_.error() : media_.error(); }
QString NowPlayingModel::controlHint() const {
    if (standalone()) return QStringLiteral("播放/暂停控制独立弹幕时间轴");
    if (!active()) return QStringLiteral("请打开视频或独立播放弹幕");
    if (busy()) return QStringLiteral("正在处理播放任务");
    if (!fresh()) return QStringLiteral("等待播放器建立连接");
    return QStringLiteral("播放/暂停控制当前视频；弹幕开关仅控制显示或隐藏");
}
int NowPlayingModel::count() const { return standalone() ? danmaku_.total() : video() ? media_.total() : 0; }
double NowPlayingModel::position() const { return standalone() ? danmaku_.position() : video() ? media_.position() : 0; }
double NowPlayingModel::duration() const { return standalone() ? danmaku_.duration() : video() ? media_.duration() : 0; }
bool NowPlayingModel::same(const MediaSample& sample) const {
    return sample.sameConnection(expected_) && !sample.contentDiffers(expected_);
}

void NowPlayingModel::refresh() {
    if (displayGeneration_ != coordinator_.generation()) {
        displayGeneration_ = coordinator_.generation(); error_.clear(); seekNotice_.clear();
    }
    if (pending_ && (ownerGeneration_ != coordinator_.generation() || expected_.generation != monitor_.generation())) finish(false, {});
    emit changed();
}
void NowPlayingModel::observe(const MediaSample& sample) {
    if (sample.generation != monitor_.generation() || sample.id != media_.boundSession()) return;
    sample_ = sample;
    if (pending_) {
        if (!same(sample)) finish(false, QStringLiteral("播放器内容或连接已改变，已取消操作"));
        else if (desiredPosition_ < 0 && sample.usableTimeline() && sample.observedAt > requestedAt_) {
            const double advance = sample.playing ? (sample.observedAt - requestedAt_) * sample.rate : 0;
            observed_ = desiredPosition_ >= 0 ? std::abs(sample.position - desiredPosition_ - advance) <= 1 : sample.playing == desiredPlay_;
            if (observed_ && accepted_) finish(true, {});
        } else observed_ = false;
    }
    emit changed();
}
void NowPlayingModel::request(bool play, double seconds) {
    if (!seekPending() || sample_.usableTimeline()) expected_ = sample_;
    desiredPlay_ = play; desiredPosition_ = seconds; requestedAt_ = MediaMonitor::monotonicSeconds();
    ownerGeneration_ = coordinator_.generation(); request_ = nextCommand(); pending_ = true; accepted_ = observed_ = false; error_.clear();
    seekNotice_.clear();
    if (seconds < 0) deadline_.start(3000); else deadline_.stop();
    emit changed();
    if (seconds >= 0) emit seekRequested(expected_, seconds, request_);
    else emit playbackRequested(expected_, play, request_);
}
void NowPlayingModel::finish(bool success, const QString& error) {
    deadline_.stop(); pending_ = false; error_ = success ? QString() : error; emit changed();
}

void NowPlayingModel::togglePlayback() {
    if (!canPlay()) return;
    if (completed()) { media_.openVideo(media_.videoPath(), MediaSession::FromStart); return; }
    if (standalone()) { if (!danmaku_.running()) danmaku_.start(true); else danmaku_.togglePause(); }
    else {
        media_.recovery()->manualPlaybackRequested();
        request(!playing());
    }
}
void NowPlayingModel::seek(double seconds) {
    if (!canSeek() || !std::isfinite(seconds) || seconds < 0 || seconds > duration()) return;
    if (standalone()) danmaku_.seek(seconds); else request(false, seconds);
}
void NowPlayingModel::seekRelative(double deltaSeconds) {
    if (!canSeek() || !std::isfinite(deltaSeconds)) return;
    seek(std::clamp(seekPreviewPosition() + deltaSeconds, 0.0, duration()));
}
void NowPlayingModel::endPlayback() {
    finish(true, {});
    emit endRequested();
    sample_ = {};
    emit changed();
}

void NowPlayingModel::openStandalone(const QString& path) {
    error_.clear();
    emit standaloneRequested(path);
}
void NowPlayingModel::cancelStandaloneOpen() { danmaku_.cancelPreparation(); emit changed(); }
void NowPlayingModel::replaceDanmaku(const QString& path) {
    error_.clear();
    if (standalone()) danmaku_.loadFile(path); else { danmaku_.cancelPreparation(); media_.loadFile(path); }
}
void NowPlayingModel::unloadDanmaku() {
    error_.clear();
    if (standalone()) danmaku_.unload(); else { danmaku_.cancelPreparation(); media_.unload(); }
}
void NowPlayingModel::searchDanmaku() {
    if (standalone()) danmaku_.searchDanmaku(); else { danmaku_.cancelPreparation(); media_.searchDanmaku(); }
}
