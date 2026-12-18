#include "core/TimelinePolicy.h"
#include "application/MediaSession.h"
#include "application/SessionPorts.h"
#include "application/SeekController.h"
#include "infrastructure/ExternalPlayerStore.h"
#include "infrastructure/XmlLoader.h"
#include <QClipboard>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <atomic>
#include <cmath>
namespace {
quint64 nextRequest() { static std::atomic<quint64> next{quint64(1) << 62}; return ++next; }
QString associationDirectory(const QString& root) {
    const auto directory = QDir(root).filePath("media"); QDir().mkpath(directory); return directory;
}
}
MediaSession::MediaSession(const QString& data, const QString& cache, MediaPlaybackHost& runtime, PlaybackCoordinator& coordinator, QObject* parent, SeekController& seek, VideoOpenService* service,
                           ExternalPlayerStore* players, MediaMonitor* monitor)
    : QObject(parent), runtime_(runtime), coordinator_(coordinator), seek_(seek), service_(service), players_(players), monitor_(monitor), recent_(data, this),
      automatic_(associationDirectory(data), cache, this), library_(cache, this) {
    cacheRoot_ = cache;
    saveTimer_.setInterval(5000); connect(&saveTimer_, &QTimer::timeout, this, &MediaSession::flush);
    connect(service_, &VideoOpenService::validated, this, &MediaSession::beginTask);
    connect(this, &MediaSession::seekRequested, &seek_, &SeekController::requestSeek);
    connect(service_, &VideoOpenService::opening, this, [this](const QString& id) {
        starting_ = false;
        bound_ = id; runtime_.bindMedia(id); status_ = QStringLiteral("正在确认播放器中的目标视频…"); emit stateChanged();
    });
    connect(service_, &VideoOpenService::confirmed, this, &MediaSession::confirmed);
    connect(service_, &VideoOpenService::failed, this, [this](const QString& error) { error_ = error; status_ = QStringLiteral("打开失败，可重新打开视频"); emit stateChanged(); });
    connect(service_, &VideoOpenService::cancelled, this, [this] {
        if (active_ && !confirmed_ && !starting_) { deactivate(); status_ = QStringLiteral("已取消打开视频"); emit stateChanged(); }
    });
    connect(service_, &VideoOpenService::changed, this, &MediaSession::stateChanged);
    connect(&seek_, &SeekController::finished, this, [this](quint64 request, bool success, const QString& error) {
        if (!active_ || !restoring_ || request != seekRequest_ || seekTask_ != task_) return;
        if (!success) { restoreError(error); return; }
        prepared();
    });
    connect(automatic_.playbackRecovery(), &PlaybackRecovery::controlRequested, monitor_, &MediaMonitor::requestPlayback);
    connect(monitor_, &MediaMonitor::playbackControlFinished, automatic_.playbackRecovery(), &PlaybackRecovery::controlFinished);
    connect(automatic_.playbackRecovery(), &PlaybackRecovery::changed, this, &MediaSession::stateChanged);
    connect(automatic_.playbackRecovery(), &PlaybackRecovery::showRequested, this, [this] {
        if (monitor_->embedded(bound_)) emit showPanelRequested();
    });
    connect(&automatic_, &AutomaticDanmaku::changed, this, &MediaSession::stateChanged);
    connect(&automatic_, &AutomaticDanmaku::sourceReady, this, [this] {
        if (!active_ || !ready_ || (manualSource_ && !automatic_.playbackRecovery()->active())) return;
        const auto result = automatic_.takeReadyResult(); if (!result) return;
        if (contentMetadata_.isEmpty()) contentMetadata_ = result->metadata;
        accept(std::move(result->items), result->metadata.value("animeTitle").toString() + QStringLiteral(" · ")
            + result->metadata.value("episodeTitle").toString(), {{"kind", "online"}, {"metadata", result->metadata}});
    });
    connect(&library_, &DanmakuLibrary::sourceReady, this, [this] {
        const auto result = library_.takeReadyResult(); if (!result || !active_ || !ready_) return;
        restoringOnlineSource_ = false;
        const auto title = result->metadata.value("animeTitle").toString() + QStringLiteral(" · ")
            + result->metadata.value("episodeTitle").toString();
        const QVariantMap source{{"kind", "online"}, {"metadata", result->metadata}};
        if (contentMetadata_.isEmpty()) contentMetadata_ = result->metadata;
        automatic_.suspend(false); manualSource_ = true;
        accept(std::move(result->items), title, source);
    });
    connect(&library_, &DanmakuLibrary::operationStarted, this, [this] {
        if (active_) { cancelLoader(); automatic_.suspend(false); manualSource_ = true; automaticStartPending_ = false; }
    });
    connect(&library_, &DanmakuLibrary::operationFailed, this, [this](const QString& error) {
        if (active_ && ready_ && manualSource_) showSourceFailure(error);
    });
}
MediaSession::~MediaSession() { flush(); cancelLoader(); automatic_.reset(); library_.cancel(); }
QString MediaSession::title() const { return video_.isEmpty() ? confirmedSample_.title : QFileInfo(video_).fileName(); }
QString MediaSession::status() const {
    const auto warning = automatic_.playbackRecovery()->controlWarning();
    return warning.isEmpty() ? status_ : status_ + QStringLiteral(" · ") + warning;
}
bool MediaSession::connected() const { return active_ && runtime_.targetSessionConnected(); }
void MediaSession::configure(const QStringList& servers) {
    if (servers_ == servers) return;
    servers_ = servers;
    automatic_.configure(active_ && ready_ && !manualSource_, servers);
    library_.setServers(servers);
    if (restoringOnlineSource_ && !library_.busy()) {
        showSourceFailure(QStringLiteral("在线弹幕服务已更改，请重新选择来源"));
    }
}
void MediaSession::openVideo(const QString& file, int intent) {
    if (runtime_.closingApplication()) return;
    if (intent < Normal || intent > FromStart) return;
    intent_ = intent; opening_ = true;
    service_->configureProfile(players_->current()); service_->open({QUrl::fromLocalFile(RecentVideoStore::normalizedPath(file))});
    opening_ = false;
}
void MediaSession::beginTask(const QString& path) {
    runtime_.handoff(PlaybackCoordinator::Media);
    ++task_; active_ = starting_ = true; confirmed_ = ready_ = writing_ = manualSource_ = automaticStartPending_ = restoringOnlineSource_ = false;
    restoring_ = restoreFailed_ = false; latest_ = {}; confirmedSample_ = {}; lastObservedAt_ = 0; bound_.clear(); video_ = path;
    total_ = 0; sourceTitle_.clear(); error_.clear(); source_ = recent_.lookup(path).value("source").toMap();
    const auto record = recent_.lookup(path);
    contentMetadata_ = record.value("content").toMap();
    if (contentMetadata_.isEmpty() && source_.value("kind") == "online") contentMetadata_ = source_.value("metadata").toMap();
    restorePosition_ = record.value("position").toDouble();
    if (restorePosition_ < 5 || restorePosition_ >= record.value("duration").toDouble() - 10) restorePosition_ = 0;
    if (intent_ == FromStart) restorePosition_ = 0;
    status_ = QStringLiteral("正在打开视频…"); saveTimer_.start();
    emit stateChanged(); emit playerPageRequested();
}
void MediaSession::confirmed() {
    if (!active_) return;
    latest_ = confirmedSample_ = service_->latestSample(); confirmed_ = true;
    recent_.opened(video_);
    automatic_.setFileTitle(QFileInfo(video_).fileName());
    if (restorePosition_ > 0 || intent_ == FromStart) beginRestore(); else prepared();
}
bool MediaSession::sameContent(const MediaSample& sample) const {
    return sample.sameConnection(confirmedSample_) && !sample.contentDiffers(confirmedSample_);
}
void MediaSession::adoptContent(const MediaSample& sample) {
    flush(); ++task_; ++seekRequest_; seek_.cancelAll();
    cancelLoader(); automatic_.reset(); library_.cancel(); automaticStartPending_ = false;
    restoring_ = restoreFailed_ = false;
    source_.clear(); contentMetadata_.clear(); total_ = 0; sourceTitle_.clear(); error_.clear();
    runtime_.clearMediaItems();
    latest_ = confirmedSample_ = sample;
    const QUrl uri(sample.mediaUri);
    video_ = uri.isLocalFile() ? RecentVideoStore::normalizedPath(uri.toLocalFile()) : QString();
    ready_ = true; writing_ = !video_.isEmpty(); manualSource_ = video_.isEmpty();
    coordinator_.acquire(PlaybackCoordinator::Media);
    if (writing_) {
        recent_.opened(video_);
        automatic_.setFileTitle(QFileInfo(video_).fileName());
        status_ = QStringLiteral("已连接当前视频，正在准备弹幕");
        startAutomaticMatching();
    } else {
        automatic_.setFileTitle({});
        status_ = QStringLiteral("播放器已载入新内容，可选择弹幕来源");
    }
    emit stateChanged();
}
void MediaSession::beginRestore() {
    if (!active_ || !confirmed_ || !latest_.found) return;
    restoreFailed_ = false; restoring_ = true; ready_ = writing_ = false;
    error_.clear(); status_ = QStringLiteral("正在恢复观看位置…");
    seekRequest_ = nextRequest(); seekTask_ = task_;
    emit stateChanged(); emit seekRequested(latest_, restorePosition_, seekRequest_);
}
void MediaSession::restoreError(const QString& error) {
    restoring_ = false; restoreFailed_ = true; writing_ = false;
    error_ = error; status_ = QStringLiteral("恢复位置失败，原观看记录已保留"); emit stateChanged();
}
void MediaSession::retryRestore() { if (restoreFailed_ && active_) beginRestore(); }
void MediaSession::continueAtCurrentPosition() { if (restoreFailed_ && active_) prepared(); }
void MediaSession::prepared() {
    if (!active_ || !confirmed_ || !connected()) { restoreError(QStringLiteral("播放器连接已断开，请重新打开视频")); return; }
    restoring_ = restoreFailed_ = false; ready_ = writing_ = true; error_.clear();
    status_ = QStringLiteral("视频已就绪，正在准备弹幕"); emit stateChanged();
    const auto kind = source_.value("kind").toString();
    if (kind == "disabled") { manualSource_ = true; status_ = QStringLiteral("弹幕已卸载，可手动选源或重新匹配"); emit stateChanged(); return; }
    if (kind == "xml" || kind == "online") automatic_.playbackRecovery()->prepare(latest_);
    if (kind == "xml") { loadFile(source_.value("path").toString()); return; }
    if (kind == "online") {
        manualSource_ = true; const auto metadata = source_.value("metadata").toMap();
        const auto key = danmakuCacheKey(metadata.value("server").toString(), metadata.value("episodeId").toLongLong());
        if (QFileInfo(QDir(cacheRoot_).filePath("danmaku/" + key + ".json")).isFile()) library_.loadCached(key);
        else library_.loadKnownEpisode(metadata);
        restoringOnlineSource_ = library_.busy();
        return;
    }
    startAutomaticMatching();
}
void MediaSession::startAutomaticMatching() {
    automatic_.configure(true, servers_);
    const auto age = MediaMonitor::monotonicSeconds() - latest_.observedAt;
    automaticStartPending_ = automatic_.playbackRecovery()->resumeInFlight() ||
        !connected() || !latest_.usableTimeline() || !danmaku::TimelinePolicy::fresh(age);
    if (automaticStartPending_) return;
    automatic_.playbackRecovery()->prepare(latest_);
    automatic_.observe(latest_);
}
void MediaSession::showSourceFailure(const QString& error) {
    restoringOnlineSource_ = false;
    error_ = error;
    automatic_.showRecovery(latest_, error);
    emit stateChanged();
}
void MediaSession::observe(const MediaSample& sample) {
    if (!active_ || sample.id != bound_ || sample.generation != runtime_.mediaGeneration()) return;
    const auto age = MediaMonitor::monotonicSeconds() - sample.observedAt;
    if (!danmaku::TimelinePolicy::fresh(age) || sample.observedAt <= lastObservedAt_) return;
    lastObservedAt_ = sample.observedAt;
    if (!confirmed_) { service_->observe(sample); return; }
    if (!sample.sameConnection(confirmedSample_)) { emit endRequested(); return; }
    if (sample.playback == MediaSample::Playback::Stopped || sample.playback == MediaSample::Playback::Closed) {
        const bool showingMatch = automatic_.playbackRecovery()->active();
        automatic_.playbackRecovery()->invalidate();
        if (showingMatch || automaticStartPending_ || loading_ || library_.busy() || total_ == 0) cancelMatching();
        if (monitor_->embedded(bound_)) latest_ = sample;
        flush(); latest_.playing = false;
        status_ = QStringLiteral("播放器已停止，观看进度已保留"); emit stateChanged(); return;
    }
    if (!sample.usableTimeline()) { flush(); automatic_.observe(sample, false); emit stateChanged(); return; }
    if (!sameContent(sample)) {
        adoptContent(sample); return;
    }
    const bool paused = latest_.playing && !sample.playing;
    latest_ = sample;
    if (sample.evidence == MediaSample::Evidence::Verified) confirmedSample_ = sample;
    if (automaticStartPending_) {
        automatic_.observe(sample, false);
        startAutomaticMatching();
    }
    else if (ready_ && (!manualSource_ || automatic_.playbackRecovery()->active())) automatic_.observe(sample);
    else automatic_.observe(sample, false);
    if (preparedSource_ && connected()) {
        auto prepared = std::move(*preparedSource_); preparedSource_.reset();
        accept(std::move(prepared.items), prepared.title, prepared.source);
    }
    if (paused) flush();
    emit stateChanged();
}
void MediaSession::flush() {
    if (writing_ && confirmed_ && latest_.found) recent_.checkpoint(video_, latest_.position, latest_.duration, source_, contentMetadata_);
}
void MediaSession::deactivate() {
    flush(); ++task_; saveTimer_.stop(); ++seekRequest_; seek_.cancelAll();
    monitor_->closeOwnedPlayer(bound_);
    cancelLoader(); automatic_.reset(); library_.cancel(); automaticStartPending_ = false;
    active_ = confirmed_ = ready_ = writing_ = restoring_ = restoreFailed_ = false;
    total_ = 0; sourceTitle_.clear();
    status_ = video_.isEmpty() ? QString() : monitor_->closesWithTask(bound_)
        ? QStringLiteral("已结束本次播放，正在关闭播放器") : QStringLiteral("弹幕任务已交接，播放器保持原状态"); emit stateChanged();
}
void MediaSession::cancelLoader() {
    restoringOnlineSource_ = false;
    preparedSource_.reset();
    ++loadGeneration_; loader_.cancel(); loading_ = false;
}
void MediaSession::loadFile(const QString& input) {
    if (!requireSource()) return;
    const auto path = RecentVideoStore::normalizedPath(input); cancelLoader(); library_.cancel(); automatic_.suspend(false); manualSource_ = true; automaticStartPending_ = false;
    if (path.isEmpty() || !QFileInfo(path).isFile()) {
        showSourceFailure(QStringLiteral("指定的 XML 不存在，请重新选择")); return;
    }
    loading_ = true; error_.clear(); const auto task = task_, generation = loadGeneration_; emit stateChanged();
    loader_.prepareXml(path, [this, path, task, generation](XmlResult result) {
        if (!active_ || task != task_ || generation != loadGeneration_) return;
        loading_ = false;
        if (result.cancelled) return;
        if (!result.error.isEmpty() || result.items.empty()) {
            showSourceFailure(result.error.isEmpty() ? QStringLiteral("XML 没有可用弹幕") : result.error); return;
        }
        accept(std::move(result.items), path, {{"kind", "xml"}, {"path", path}});
    });
}
void MediaSession::accept(std::vector<danmaku::Item> items, const QString& title, const QVariantMap& source) {
    if (!active_ || !ready_) return;
    if (!connected() || MediaMonitor::monotonicSeconds() - latest_.observedAt > danmaku::TimelinePolicy::maxSampleAge) {
        preparedSource_ = PreparedSource{std::move(items), title, source};
        status_ = QStringLiteral("弹幕已准备，等待播放器恢复同步"); emit stateChanged(); return;
    }
    total_ = static_cast<int>(items.size()); sourceTitle_ = title; source_ = source;
    runtime_.presentMedia(std::move(items), title, latest_);
    latest_.generation = runtime_.mediaGeneration();
    status_ = QStringLiteral("弹幕已载入，正在跟随视频"); error_.clear(); flush();
    const auto task = task_, sourceGeneration = loadGeneration_;
    emit stateChanged(); emit sourceCommitted();
    if (task == task_ && sourceGeneration == loadGeneration_) automatic_.playbackRecovery()->finish(true);
}
void MediaSession::unload() {
    if (!active_) return;
    cancelLoader(); automatic_.suspend(false); library_.cancel(); manualSource_ = true; automaticStartPending_ = false;
    automatic_.playbackRecovery()->finish(true);
    total_ = 0; sourceTitle_.clear(); source_ = {{"kind", "disabled"}};
    runtime_.clearMediaItems(); status_ = QStringLiteral("弹幕已卸载，播放器连接保留"); flush(); emit stateChanged();
}
void MediaSession::retryMatching() {
    if (!active_ || !ready_) return;
    cancelLoader(); library_.cancel();
    automatic_.playbackRecovery()->dismissPrompt();
    source_.clear(); error_.clear(); manualSource_ = false;
    status_ = QStringLiteral("正在重新匹配弹幕");
    automatic_.resetForRetry(); startAutomaticMatching(); emit stateChanged();
}
void MediaSession::cancelMatching() {
    if (!active_ || !ready_) return;
    automaticStartPending_ = false; cancelLoader(); library_.cancel(); automatic_.cancelRecovery();
    error_.clear(); status_ = QStringLiteral("已跳过本次弹幕匹配"); emit stateChanged();
}
void MediaSession::cancelOnlineSearch() {
    if (active_ && manualSource_ && !loading_ && !automatic_.playbackRecovery()->active()) {
        cancelLoader(); automatic_.playbackRecovery()->finish(true);
    }
    library_.cancel();
}
void MediaSession::showAutomaticDanmakuChoice() { automatic_.openRecovery(); }
bool MediaSession::requireSource() {
    if (canSelectSource()) return true;
    error_ = active_ ? QStringLiteral("请等待当前视频就绪后选择弹幕") : QStringLiteral("请先打开视频，或从更多菜单独立播放弹幕，再选择来源");
    emit stateChanged(); emit playerPageRequested(); return false;
}
void MediaSession::loadCached(const QString& key) { if (!key.isEmpty() && requireSource()) library_.loadCached(key); }
void MediaSession::searchDanmaku() {
    if (!requireSource()) return;
    if (automatic_.playbackRecovery()->active()) cancelMatching();
    emit requestOnlineDanmakuSearch();
}
void MediaSession::searchForAnime(const QString& title, const QString& episodeTitle, double episodeNumber) {
    if (!requireSource()) return;
    if (automatic_.playbackRecovery()->active()) cancelMatching();
    emit showPanelRequested(); emit requestOnlineDanmakuSearch();
    if (title.trimmed().isEmpty()) return;
    if (episodeNumber > 0 || !episodeTitle.trimmed().isEmpty()) library_.searchAnimeForEpisode(title.trimmed(), episodeTitle, episodeNumber);
    else library_.searchAnime(title.trimmed());
}
void MediaSession::copyRecoveryTitle() { if (auto* clipboard = QGuiApplication::clipboard()) clipboard->setText(automatic_.playbackRecovery()->title()); }

void MediaSession::playerExited(bool opening) {
    status_ = QStringLiteral("播放器已退出，观看进度已保留");
    if (opening) error_ = QStringLiteral("播放器在视频就绪前退出，请重新打开视频");
    emit stateChanged();
}
