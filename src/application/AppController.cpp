#include "platform/windows/WindowQueries.h"
#include "core/TimelinePolicy.h"
#include "application/AppController.h"
#include "infrastructure/XmlLoader.h"
#include <QDir>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QClipboard>
#include <QQmlEngine>
#include <QJsonDocument>
#include <QJsonObject>
#include <QElapsedTimer>
#include <QSaveFile>
#include <QScreen>
#include <QScopedValueRollback>
#include <QUrl>
#include <algorithm>
#include <cmath>
namespace {
QString cachePath(const QString& data, const QString& cache) {
    return cache.isEmpty() ? QDir(data).filePath("cache") : cache;
}
}

AppController::AppController(QString dataDirectory, QObject* parent, ForegroundQuery foregroundQuery,
                             QString cacheDirectory, MainForegroundQuery mainForegroundQuery,
                             ToolbarPointerMonitor::CursorQuery cursorQuery, WindowLayerController::Positioner positioner,
                             VideoOpenService::Hooks videoHooks)
    : QObject(parent), settings_(dataDirectory),
      logs_(dataDirectory),
      coordinator_(this),
      danmaku_(dataDirectory, cachePath(dataDirectory, cacheDirectory), *this, coordinator_, this),
      metadata_(cachePath(dataDirectory, cacheDirectory), this),
      playback_(dataDirectory, cachePath(dataDirectory, cacheDirectory), *this, coordinator_, danmaku_, std::move(videoHooks), this),
      windows_(playback_.videoViewport(), std::move(foregroundQuery), std::move(mainForegroundQuery),
               std::move(cursorQuery), std::move(positioner), this),
      frames_(performance_, [this] {
          return OverlayFrameDriver::State{running_, playing_, windows_.visible(), snapshotDirty_};
      }, [this] { updatePresentationVisibility(); }, [this] { tick(); }) {
    connect(&logs_, &LogModel::writeFailed, this, [this](const QString& message) {
        error_ = message;
        emit stateChanged();
    });
    LogModel::install(&logs_);
    const auto navigate = [this] { emit requestNavigateToPage(1, -1); };
    connect(&danmaku_, &DanmakuSession::playerPageRequested, this, navigate);
    connect(&playback_.media(), &MediaSession::playerPageRequested, this, navigate);
    connect(&playback_.media(), &MediaSession::showPanelRequested, this, &AppController::showMainWindow);
    connect(this, &AppController::stateChanged, &playback_.nowPlaying(), &NowPlayingModel::refresh);
    connect(this, &AppController::metricsChanged, &playback_.nowPlaying(), &NowPlayingModel::refresh);
    connect(&playback_.nowPlaying(), &NowPlayingModel::standaloneRequested, this, [this](const QString& path) {
        if (!closingApplication_) danmaku_.openFile(path);
    });
    connect(&playback_.nowPlaying(), &NowPlayingModel::endRequested, this, [this] {
        handoff(PlaybackCoordinator::None);
        playback_.videoOpen().cancel();
        configure();
        connection_.select(playback_.monitor().select(boundSession(), true));
        connection_.reset();
        emit stateChanged();
    });
    connect(&windows_, &OverlayCoordinator::invalidated, this, [this] { updatePresentationVisibility(true); });
    connect(&windows_, &OverlayCoordinator::operationFailed, this,
            [this](const QString& message) { logs_.append("WARNING", message); });
    connect(&windows_, &OverlayCoordinator::resized, this, &AppController::configure);
    connect(&windows_, &OverlayCoordinator::exposureChanged, this, [this](bool shown) {
        snapshotDirty_ = true;
        if (shown && running_ && windows_.visible() && renderer_ && danmakuVisible_) renderer_->present(engine_);
    });
    file_ = settings_.values()["lastFile"].toString();
    danmaku_.rememberFile(file_);
    connect(&playback_, &PlaybackRuntime::failed, this, [this](const QString& error) { fail(error); });
    connect(&playback_, &PlaybackRuntime::warning, this, [this](const QString& error) { logs_.append("WARNING", error); });
    connect(&playback_, &PlaybackRuntime::activityChanged, this, [this] {
        updateWindow();
        updatePresentationVisibility(true);
        emit stateChanged();
        if (closingApplication_ && !playback_.monitor().embeddedBusy()) emit closeReady();
    });
    connect(&playback_.videoViewport(), &VideoViewportController::changed, this, [this] { updatePresentationVisibility(true); });
    connect(this, &AppController::stateChanged, &danmaku_, &DanmakuSession::changed);
    connect(this, &AppController::metricsChanged, &danmaku_, &DanmakuSession::changed);
    connect(&settings_, &SettingsStore::changed, this, &AppController::configure);
    connect(&settings_, &SettingsStore::errorChanged, this, [this] {
        if (!settings_.error().isEmpty())
            logs_.append("ERROR", settings_.error());
    });
    connect(&playback_.monitor(), &MediaMonitor::sessionsChanged, this, [this](QVariantList list) {
        sessions_ = std::move(list);
        emit sessionsChanged();
    });
    connect(&playback_.monitor(), &MediaMonitor::sampleReceived, this, &AppController::onSample);
    connect(&playback_.monitor(), &MediaMonitor::errorOccurred, this,
            [this](const QString& message) {
                // Poll failures are recoverable. onSample enters WaitingForPlayer;
                // do not leave a fatal error banner after the next healthy sample.
                if (!manual_) logs_.append("WARNING", QStringLiteral("媒体接口（自动重试）：") + message);
            });
    connect(qGuiApp, &QGuiApplication::screenAdded, this, [this] {
        emit screensChanged();
        updateWindow();
    });
    connect(qGuiApp, &QGuiApplication::screenRemoved, this, [this] {
        emit screensChanged();
        updateWindow();
    });
    connect(qGuiApp, &QGuiApplication::fontDatabaseChanged, this, [this] {
        if (fontsLoaded_) refreshFontFamilies();
    });
    disconnectCleanup_.setSingleShot(true);
    disconnectCleanup_.setInterval(1500);
    connect(&disconnectCleanup_, &QTimer::timeout, this, &AppController::clearDisconnectedContent);
    connectionTimer_.setInterval(1000);
    connect(&connectionTimer_, &QTimer::timeout, this, [this] {
        if (connection_.expire(MediaMonitor::monotonicSeconds())) {
            disconnectedContentCleared_ = false;
            auto missing = playback_.media().latestSample();
            missing.found = false; missing.observedAt = MediaMonitor::monotonicSeconds(); missing.generation = connection_.generation();
            if (coordinator_.owner() == PlaybackCoordinator::Media) playback_.media().observe(missing);
            updatePresentationVisibility(true, false);
            if (running_ && !manual_ && !disconnectCleanup_.isActive()) disconnectCleanup_.start();
            emit stateChanged();
        }
    });
    connectionTimer_.start();
    metricsTimer_.setInterval(1000);
    connect(&metricsTimer_, &QTimer::timeout, this, &AppController::updateMetrics);
    metricsTimer_.start();
    configure();
    logs_.append("INFO", QStringLiteral("DanmaX 已启动"));
}
AppController::~AppController() {
    playback_.seek().cancelAll();
    danmaku_.deactivate();
    playback_.media().deactivate();
    frames_.stop();
    frames_.attach(nullptr);
    windows_.detach();
    settings_.flushPending();
    discardLoad();
    LogModel::uninstall();
}
bool AppController::requestClose() {
    if (!closingApplication_) {
        closingApplication_ = true;
        playback_.presentation().setWatching(false);
        playback_.nowPlaying().endPlayback(); stop(); playback_.monitor().cancelManagedOpen();
    }
    return !playback_.monitor().embeddedBusy();
}
QString AppController::localPath(const QString& path) {
    const QUrl url(path);
    return url.isLocalFile() ? url.toLocalFile() : path;
}
QStringList AppController::screens() const {
    QStringList names;
    for (auto* screen : qGuiApp->screens())
        names << QStringLiteral("%1 · %2 × %3")
                     .arg(screen->name())
                     .arg(screen->size().width())
                     .arg(screen->size().height());
    return names;
}
QObject* AppController::screenForName(const QString& name) const {
    auto* selected = qGuiApp->primaryScreen();
    for (auto* screen : qGuiApp->screens())
        if (screen->name() == name) { selected = screen; break; }
    // Screens belong to Qt; an invokable must not transfer them to QML's GC.
    if (selected) QQmlEngine::setObjectOwnership(selected, QQmlEngine::CppOwnership);
    return selected;
}
bool AppController::hasFluentIcons() const {
    return QFontDatabase::families().contains("Segoe Fluent Icons");
}
QStringList AppController::fontFamilies() {
    // Do not emit a change signal while QML is evaluating the initial binding.
    if (!fontsLoaded_) refreshFontFamilies(false);
    return fontFamilies_;
}
void AppController::refreshFontFamilies(bool notify) {
    auto families = QFontDatabase::families();
    families.removeIf([](const QString& family) { return QFontDatabase::isPrivateFamily(family); });
    families.sort(Qt::CaseInsensitive);
    fontsLoaded_ = true;
    if (fontFamilies_ == families) return;
    fontFamilies_ = std::move(families);
    if (notify) emit fontFamiliesChanged();
}
void AppController::attach(QObject* renderer, QObject* overlay, QObject* toolbar, QObject* mainWindow) {
    renderSettings_ = {};
    renderer_ = qobject_cast<DanmakuItem*>(renderer);
    windows_.attach(qobject_cast<QWindow*>(overlay), qobject_cast<QWindow*>(toolbar), qobject_cast<QWindow*>(mainWindow));
    frames_.attach(renderer_ ? windows_.overlay() : nullptr);
    if (!renderer_ || !windows_.overlay()) {
        fail(QStringLiteral("弹幕窗口初始化失败"));
        return;
    }
    configure();
}
void AppController::fail(const QString& message, bool danmaku) {
    if (danmaku) { danmaku_.setLoadStatus(message, message); }
    error_ = message;
    logs_.append("ERROR", message);
    emit stateChanged();
}
void AppController::clearError() {
    error_.clear();
    danmaku_.clearError();
    emit stateChanged();
}
void AppController::configure() {
    const auto s = settings_.values();
    const auto changedKey = [&](const QString& key) { return s.value(key) != lastSettings_.value(key); };
    if (changedKey("danmakuServers")) {
        playback_.media().configure(s["danmakuServers"].toStringList());
        danmaku_.configure(s["danmakuServers"].toStringList());
    }
    if (changedKey("homeShowChineseAnime")) metadata_.setShowChineseAnime(s["homeShowChineseAnime"].toBool());
    if (changedKey("logToFile") || changedKey("logLevel"))
        logs_.configure(s["logToFile"].toBool(), s["logLevel"].toString());
    if (running_ && !manual_ && lastSettings_.value("timeOffset") != s["timeOffset"]) {
        if (timeline_.connected()) {
            position_ = timeline_.advance(MediaMonitor::monotonicSeconds());
        }
        resetDanmakuTimeline();
        emit metricsChanged();
    }
    if (lastSettings_.value("chineseConversion") != s["chineseConversion"]) {
        applyChineseConversion();
    }
    if (renderer_ && !rendererSettingsPending_ && renderSettings_.needsUpdate(s, windows_.overlay())) {
        rendererSettingsPending_ = true;
        QTimer::singleShot(0, this, [this] {
            if (rendererSettingsPending_) applyRendererSettings();
        });
    }
    lastSettings_ = s;
    updateWindow();
    updatePresentationVisibility(true, false);
    emit stateChanged();
}
bool AppController::updatePresentationVisibility(bool forceForeground, bool notify) {
    if (presentationUpdating_) return false;
    QScopedValueRollback guard(presentationUpdating_, true);
    const auto settings = settings_.values();
    const bool changed = windows_.synchronize({
        embeddedVideo(), running_, manual_, connection_.fresh(MediaMonitor::monotonicSeconds()),
        settings.value("foregroundOnly").toBool(), settings.value("onTop").toBool(), boundSession()
    }, forceForeground);
    if (changed) snapshotDirty_ = true;
    if (changed && notify) emit stateChanged();
    return changed;
}
void AppController::applyRendererSettings(bool remeasure) {
    rendererSettingsPending_ = false;
    if (!renderer_) return;
    renderSettings_.apply(settings_.values(), windows_.overlay(), *renderer_, engine_, remeasure);
    metrics_["active"] = static_cast<int>(engine_.activeCount());
    metrics_["retiredBySettings"] = static_cast<qulonglong>(engine_.retiredBySettings());
    emit metricsChanged();
}
void AppController::updateWindow() {
    const auto settings = settings_.values();
    windows_.setGeometry(embeddedVideo(), settings.value("screenIndex").toInt(), settings.value("onTop").toBool());
}
void AppController::loadFile(const QString& input) {
    const auto path = localPath(input);
    if (path.isEmpty())
        return;
    unloadDanmaku();
    loading_ = true;
    progress_ = 0;
    error_.clear();
    status_ = QStringLiteral("读取并索引 XML…");
    danmaku_.setLoadStatus(status_);
    emit stateChanged();
    loader_.prepareXml(path, [this, path](XmlResult result) {
        loading_ = false;
        if (result.cancelled) {
            status_ = QStringLiteral("已取消载入");
            emit stateChanged();
            emit loadCompleted(false);
            return;
        }
        if (!result.error.isEmpty() || result.items.empty()) {
            status_ = QStringLiteral("载入失败");
            fail(result.error.isEmpty() ? QStringLiteral("没有可播放的弹幕") : result.error, true);
            emit loadCompleted(false);
            return;
        }
        commitDanmakuItems(std::move(result.items), path);
        file_ = path;
        danmaku_.rememberFile(path);
        settings_.setValue("lastFile", path);
        status_ = QStringLiteral("已载入 %1 条弹幕").arg(danmaku_.total());
        if (result.skipped > 0)
            status_ += QStringLiteral("，过滤 %1 条（无效 %2，不支持的模式 %3）")
                           .arg(result.skipped).arg(result.invalidRecords).arg(result.unsupportedModes);
        if (result.sanitizedCharacters > 0)
            status_ += QStringLiteral("，修复 %1 个非法控制字符").arg(result.sanitizedCharacters);
        if (result.defaultedColors > 0)
            status_ += QStringLiteral("，%1 条缺失颜色使用白色").arg(result.defaultedColors);
        logs_.append("INFO", status_);
        danmaku_.setLoadStatus(status_);
        emit stateChanged();
        emit loadCompleted(true);
    }, [this](int progress) {
        progress_ = progress;
        emit stateChanged();
    });
}
void AppController::cancelLoad() {
    automaticSource_ = false;
    discardLoad();
    status_ = QStringLiteral("已取消载入");
    emit stateChanged();
}
void AppController::discardLoad() {
    loader_.cancel();
    loading_ = false;
    progress_ = 0;
}
void AppController::start(bool manual) {
    if (!presentingMedia_) danmaku_.setManual(manual);
    if (!presentingMedia_) {
        if ((!manual && renderTestSession_.isEmpty()) || loading_ || danmaku_.dataset().empty()) { fail(QStringLiteral("请通过打开视频开始播放")); return; }
        if (coordinator_.owner() == PlaybackCoordinator::Media) handoff(PlaybackCoordinator::Danmaku);
        else coordinator_.acquire(PlaybackCoordinator::Danmaku);
        manual_ = manual;
        if (engine_.items().empty()) commitItems(danmaku_.dataset(), danmaku_.sourceTitle());
    }
    if (running_) return;
    if (rendererSettingsPending_) applyRendererSettings();
    if (loading_ || engine_.items().empty() || !renderer_) {
        fail(QStringLiteral("请先载入有效弹幕文件"), true);
        return;
    }
    if (!automaticCommit_) automaticSource_ = false;
    manual_ = manual;
    position_ = 0;
    duration_ = manual ? loadedDuration_ : 0;
    timeline_ = {};
    connection_.select(playback_.monitor().select(boundSession(), !automaticCommit_));
    frames_.prepare(manual);
    running_ = true;
    playing_ = manual;
    snapshotDirty_ = true;
    rate_ = 1;
    mediaIdentity_.clear();
    engine_.seek(danmakuPosition());
    renderer_->present(engine_);
    updatePresentationVisibility(true, false);
    setPlaybackState(manual ? Playing : WaitingForPlayer);
    frames_.start();
    emit stateChanged();
    emit metricsChanged();
}
void AppController::stop() {
    if (coordinator_.owner() == PlaybackCoordinator::Media || danmaku_.active()) {
        playback_.nowPlaying().endPlayback();
        return;
    }
    danmaku_.cancelPreparation();
    playback_.videoOpen().cancel();
    automaticSource_ = false;
    discardLoad();
    resetPlayback(false);
}
void AppController::unload() {
    if (coordinator_.owner() == PlaybackCoordinator::Media) { playback_.media().unload(); return; }
    if (danmaku_.active()) { danmaku_.unload(); return; }
    unloadDanmaku();
}
void AppController::unloadDanmaku() {
    automaticSource_ = false;
    discardLoad();
    danmaku_.stage({}, {});
    danmaku_.setLoadStatus(QStringLiteral("请选择弹幕来源"));
    if (coordinator_.owner() != PlaybackCoordinator::Media) resetPlayback(true);
    emit danmaku_.changed();
}
void AppController::setManualMode(bool manual) {
    if (coordinator_.owner() == PlaybackCoordinator::Media) { danmaku_.setManual(manual); emit danmaku_.changed(); return; }
    if (running_ || manual_ == manual) return;
    danmaku_.setManual(manual);
    if (manual) { playback_.videoOpen().cancel(); automaticSource_ = false; }
    manual_ = manual;
    emit stateChanged();
}
void AppController::commitItems(danmaku::Dataset items, const QString& title) {
    resetPlayback(true);
    rawItems_ = std::move(items);
    engine_.loadDataset(rawItems_);
    applyChineseConversion();
    sourceTitle_ = title;
    loadedDuration_ = duration_ = engine_.items().empty() ? 0 : engine_.items().back().time + 15;
    playbackState_ = Ready;
    status_ = QStringLiteral("已载入 %1 条，选择播放方式后开始播放").arg(total());
    error_.clear();
    logs_.append("INFO", status_);
    emit stateChanged();
}
void AppController::commitDanmakuItems(std::vector<danmaku::Item> items, const QString& title, const QVariantMap& metadata) {
    danmaku_.stage(danmaku::Dataset::prepare(std::move(items)), title, metadata);
    danmaku_.setLoadStatus(QStringLiteral("已载入 %1 条弹幕，可开始播放").arg(danmaku_.total()));
    if (coordinator_.owner() != PlaybackCoordinator::Media) commitItems(danmaku_.dataset(), title);
    emit danmaku_.changed();
}
QString AppController::boundSession() const {
    return coordinator_.owner() == PlaybackCoordinator::Media ? playback_.media().boundSession() : renderTestSession_;
}
void AppController::handoff(PlaybackCoordinator::Owner owner) {
    playback_.seek().cancelAll();
    danmaku_.deactivate();
    if (coordinator_.owner() == PlaybackCoordinator::Media) playback_.media().deactivate();
    discardLoad();
    automaticSource_ = false; resetPlayback(true); coordinator_.acquire(owner);
    if (owner == PlaybackCoordinator::Danmaku) playback_.videoOpen().cancel();
}
void AppController::bindMedia(const QString& id) {
    setDanmakuVisible(true);
    manual_ = false; connection_.select(playback_.monitor().select(id, true));
    connection_.reset(); error_.clear(); emit stateChanged();
}
void AppController::presentMedia(std::vector<danmaku::Item> items, const QString& title, MediaSample sample) {
    if (coordinator_.owner() != PlaybackCoordinator::Media) return;
    QScopedValueRollback presenting(presentingMedia_, true);
    QScopedValueRollback commit(automaticCommit_, true);
    QScopedValueRollback source(automaticSource_, true);
    commitItems(danmaku::Dataset::prepare(std::move(items)), title); start(false); sample.generation = connection_.generation(); onSample(sample);
}
void AppController::clearMediaItems() {
    if (coordinator_.owner() != PlaybackCoordinator::Media) return;
    QScopedValueRollback source(automaticSource_, true); resetPlayback(true);
}
void AppController::applyChineseConversion() {
    conversion_.cancel();
    if (rawItems_.empty()) return;
    const auto mode = danmax::parseChineseConversion(settings_.values()["chineseConversion"].toString());
    auto present = [this](danmaku::Dataset data) {
        if (data.empty() || &engine_.items() == &data.items()) return;
        auto previous = engine_.useTranslation(std::move(data));
        // Destroy large translated strings off the GUI thread. No session objects cross this boundary.
        if (previous.size() > 4096)
            QThreadPool::globalInstance()->start([retired = std::move(previous)]() mutable { retired.clear(); });
        if (renderer_) {
            renderer_->invalidateLayoutCache();
            applyRendererSettings(true);
        }
    };
    if (mode == danmax::ChineseConversion::Off) {
        present(rawItems_);
        return;
    }
    conversion_.start([source = rawItems_, mode](std::stop_token stop, const auto&) {
        return source.translated([mode](const auto& text) { return danmax::convertChinese(text, mode); },
                                 [stop] { return stop.stop_requested(); });
    }, std::move(present));
}
void AppController::resetPlayback(bool unloadSource) {
    disconnectCleanup_.stop();
    disconnectedContentCleared_ = false;
    frames_.stop();
    running_ = playing_ = demo_ = false;
    windows_.reset(settings_.values()["onTop"].toBool());
    snapshotDirty_ = true;
    if (unloadSource) {
        engine_.unload();
        conversion_.cancel();
        rawItems_.clear();
        sourceTitle_.clear();
        loadedDuration_ = 0;
    } else engine_.seek(0);
    if (renderer_) renderer_->clearContent();
    frames_.release();
    timeline_ = {};
    connection_.select(playback_.monitor().select(boundSession(), !automaticSource_));
    mediaIdentity_.clear();
    mediaTitle_.clear();
    position_ = 0;
    duration_ = loadedDuration_;
    rate_ = 1;
    performance_.resetWindow();
    setPlaybackState(engine_.items().empty() ? Empty : Ready);
    updateMetrics();
    emit stateChanged();
}
void AppController::togglePause() {
    if (!running_ || !manual_)
        return;
    if (playbackState_ == Completed) {
        position_ = 0;
        duration_ = loadedDuration_;
        resetDanmakuTimeline();
    }
    playing_ = !playing_;
    if (playing_ && renderer_) renderer_->update();
    frames_.restart();
    setPlaybackState(playing_ ? Playing : Paused);
    emit stateChanged();
    emit metricsChanged();
}
void AppController::seek(double position) {
    if (!manual_ || !running_ || !std::isfinite(position))
        return;
    position_ = std::clamp(position, 0.0, std::max(0.0, duration_));
    resetDanmakuTimeline();
    frames_.restart();
    if (playbackState_ == Completed) {
        setPlaybackState(Paused);
        emit stateChanged();
    }
    emit metricsChanged();
}
void AppController::setRenderTestSession(const QString& id) {
    if (coordinator_.owner() == PlaybackCoordinator::Media) return;
    renderTestSession_ = id; connection_.select(playback_.monitor().select(id, true));
    connection_.reset();
    if (!manual_) {
        timeline_ = {};
        position_ = 0; duration_ = 0; mediaIdentity_.clear();
        if (running_) {
            playing_ = false; resetDanmakuTimeline(); setPlaybackState(WaitingForPlayer);
            updatePresentationVisibility(true, false); emit stateChanged(); emit metricsChanged();
        }
    }
}
void AppController::setPlaybackState(PlaybackState state) {
    playbackState_ = state;
    switch (state) {
    case Empty: status_ = QStringLiteral("请选择弹幕文件"); break;
    case Ready: status_ = QStringLiteral("弹幕已就绪，可再次开始"); break;
    case Playing: status_ = manual_ ? QStringLiteral("独立播放") : QStringLiteral("跟随播放器"); break;
    case Paused: status_ = manual_ ? QStringLiteral("已暂停") : QStringLiteral("播放器已暂停"); break;
    case Completed: status_ = QStringLiteral("播放完成"); break;
    case WaitingForPlayer: status_ = QStringLiteral("等待所选播放器"); break;
    case PlayerStopped: status_ = QStringLiteral("播放器已停止，等待恢复"); break;
    case SyncTimeout: status_ = QStringLiteral("媒体同步超时"); break;
    }
}
double AppController::danmakuPosition() const {
    return std::max(0.0, sourceTime());
}
double AppController::sourceTime() const {
    return danmaku::TimelinePolicy::sourceTime(position_, settings_.values().value("timeOffset").toDouble(), manual_);
}
void AppController::resetDanmakuTimeline() {
    engine_.seek(danmakuPosition());
    timeline_.takeMotion();
    snapshotDirty_ = true;
    if (renderer_) {
        if (danmakuVisible_) renderer_->present(engine_);
        else renderer_->clearContent();
        renderer_->update();
    }
}
void AppController::exportLogs(const QString& path) {
    if (!logs_.exportTo(localPath(path)))
        fail(QStringLiteral("日志导出失败"));
}
void AppController::onSample(const MediaSample& s) {
    // Connection health also matters before the user starts the overlay.
    // An application ID in settings (or in the session list) is not a healthy sample.
    if (connection_.accepts(s, boundSession(), MediaMonitor::monotonicSeconds())) {
        if (s.connection == MediaSample::Connection::Exited && coordinator_.owner() == PlaybackCoordinator::Media) {
            playback_.nowPlaying().endPlayback(); playback_.media().playerExited(false); return;
        }
        const bool connected = s.usableTimeline();
        if (connection_.observe(s)) {
            disconnectedContentCleared_ = false;
            if (!connected) updatePresentationVisibility(true, false);
            emit stateChanged();
        }
        if (connected) disconnectCleanup_.stop();
        else if (running_ && !manual_ && !disconnectedContentCleared_ && !disconnectCleanup_.isActive()) disconnectCleanup_.start();
        if (coordinator_.owner() == PlaybackCoordinator::Media) {
            if (!presentingMedia_) playback_.media().observe(s);
        }
        playback_.nowPlaying().observe(s);
    }
    if (!running_ || manual_ || s.generation != connection_.generation() ||
        s.id != boundSession())
        return;
    const double receivedAt = MediaMonitor::monotonicSeconds();
    if (!timeline_.acceptObservation(s.observedAt, receivedAt)) return;
    ++performance_.mediaSamples;
    if (!s.usableTimeline() && s.playback != MediaSample::Playback::Stopped) {
        const bool wasConnected = timeline_.connected();
        timeline_.disconnect(receivedAt);
        if (wasConnected) position_ = timeline_.position();
        playing_ = false;
        if (playbackState_ != WaitingForPlayer) {
            setPlaybackState(WaitingForPlayer);
            emit stateChanged();
            emit metricsChanged();
        }
        return;
    }
    if (!std::isfinite(s.position) || !std::isfinite(s.duration)) return;
    const bool samplePlaying = s.playback == MediaSample::Playback::Playing;
    const double rate = std::isfinite(s.rate) && s.rate > 0 ? s.rate : 1;
    // Seek confirmation sees the raw backend sample. The overlay clock compares
    // it with its prediction at acquisition, before projecting for presentation.
    double actual = std::max(0.0, s.position);
    if (s.duration > 0) actual = std::min(actual, s.duration);
    const bool stopped = s.playback == MediaSample::Playback::Stopped;
    const auto identity = coordinator_.owner() == PlaybackCoordinator::Media
        ? boundSession() + ':' + QString::number(playback_.media().taskId()) : s.identity;
    const bool changed = !timeline_.connected() || mediaIdentity_ != identity ||
                         (stopped && playbackState_ != PlayerStopped);
    const bool reset = timeline_.synchronize(actual, rate, samplePlaying, receivedAt, changed);
    if (reset) {
        ++performance_.sampleResets;
    }
    mediaIdentity_ = identity;
    mediaTitle_ = s.title;
    duration_ = s.duration;
    position_ = timeline_.position(s.duration);
    rate_ = rate;
    playing_ = samplePlaying;
    if (reset) resetDanmakuTimeline();
    if (playing_ && renderer_) renderer_->update();
    setPlaybackState(stopped ? PlayerStopped : playing_ ? Playing : Paused);
    updatePresentationVisibility(true, false);
    emit stateChanged();
    emit metricsChanged();
}
void AppController::tick() {
    if (!running_ || !renderer_)
        return;
    const bool visibilityChanged = updatePresentationVisibility();
    if (rendererSettingsPending_) applyRendererSettings();
    const auto interval = frames_.elapsedSeconds();
    if (!interval) return;
    const double elapsed = *interval;
    performance_.recordInterval(elapsed);
    if (manual_) {
        if (playing_) position_ += elapsed;
    } else if (timeline_.connected()) {
        const double now = MediaMonitor::monotonicSeconds();
        if (timeline_.expire(now)) {
            playing_ = false;
            position_ = timeline_.position();
            setPlaybackState(SyncTimeout);
            emit stateChanged();
        } else if (playing_) {
            position_ = timeline_.advance(now, duration_);
        }
    }
    if (manual_ && demo_ && position_ > duration_) {
        position_ = 0;
        engine_.seek(0);
    }
    const bool renderable = windows_.visible() && frames_.exposed();
    const double motion = manual_ ? elapsed : timeline_.takeMotion();
    QElapsedTimer stage;
    stage.start();
    engine_.tick(sourceTime(), motion, playing_,
                 [this](const auto& item) { return renderer_->measure(item); }, renderable,
                 manual_ ? danmaku::Engine::Discontinuity::Detect : danmaku::Engine::Discontinuity::Explicit);
    performance_.engineMs += stage.nsecsElapsed() * 1e-6;
    stage.restart();
    if (renderable && (playing_ || visibilityChanged || snapshotDirty_)) {
        if (danmakuVisible_) {
            renderer_->present(engine_);
        } else {
            renderer_->clearContent();
        }
        snapshotDirty_ = false;
    } else if (!renderable) snapshotDirty_ = true;
    performance_.snapshotMs += stage.nsecsElapsed() * 1e-6;
    if (manual_ && !demo_ && playing_) {
        if (engine_.finished()) {
            playing_ = false;
            loadedDuration_ = duration_ = position_;
            setPlaybackState(Completed);
            emit stateChanged();
        } else if (position_ >= duration_) {
            duration_ = position_ + 1;
            emit stateChanged();
        }
    }
    ++performance_.frames;
}
void AppController::updateMetrics() {
    metrics_ = WindowQueries::processMetrics();
    metrics_["embeddedPlayback"] = playback_.monitor().embeddedMetrics();
    metrics_["active"] = static_cast<int>(engine_.activeCount());
    metrics_["dropped"] = static_cast<qulonglong>(engine_.dropped());
    metrics_["retiredBySettings"] = static_cast<qulonglong>(engine_.retiredBySettings());
    metrics_["suppressedWhileHidden"] = static_cast<qulonglong>(engine_.suppressedWhileHidden());
    metrics_["danmakuPosition"] = danmakuPosition();
    metrics_["mediaGeneration"] = static_cast<qulonglong>(connection_.generation());
    metrics_["playbackState"] = static_cast<int>(playbackState_);
    performance_.collect(metrics_);
    if (renderer_) {
        metrics_["cacheEntries"] = renderer_->cacheEntries();
        metrics_["cacheHits"] = static_cast<qulonglong>(renderer_->cacheHits());
        metrics_["cacheMisses"] = static_cast<qulonglong>(renderer_->cacheMisses());
        metrics_["renderBackend"] = renderer_->imageBackend() ? "cached-raster" : "qt-text";
        metrics_["snapshotCount"] = renderer_->snapshotCount();
        metrics_["imageNodes"] = renderer_->imageNodeCount();
        metrics_["textFallbackNodes"] = renderer_->sceneEntries() - renderer_->imageNodeCount();
        metrics_["sceneEntries"] = renderer_->sceneEntries();
        metrics_["textureEstimatedBytes"] = renderer_->textureBytes();
        metrics_["textureBudgetBytes"] = renderer_->textureBudgetBytes();
        metrics_["textureDemandBytes"] = renderer_->textureDemandBytes();
        metrics_["textureFallbackReasons"] = renderer_->textureFallbackReasons();
    }
    if (windows_.overlay()) {
        metrics_["width"] = windows_.overlay()->width();
        metrics_["height"] = windows_.overlay()->height();
        metrics_["dpr"] = windows_.overlay()->devicePixelRatio();
    }
    updatePresentationVisibility();
    emit metricsChanged();
}
void AppController::beginDemo(int count) {
    if (!renderer_ || !windows_.overlay())
        return;
    handoff(PlaybackCoordinator::Danmaku); startup_ = false;
    if (rendererSettingsPending_) applyRendererSettings();
    const auto s = settings_.values();
    engine_.configure({s["speed"].toDouble(), s["fixedSeconds"].toDouble(), renderer_->trackHeight(),
                       s["maxTracks"].toInt(), std::clamp(count, 50, 5000), true},
                      windows_.overlay()->width(), windows_.overlay()->height());
    std::vector<danmaku::Item> items;
    for (int i = 0; i < count; ++i)
        items.push_back({0,
                         static_cast<danmaku::Mode>(i % 12 == 0   ? 5
                                                    : i % 12 == 1 ? 4
                                                                  : 1),
                         QStringLiteral("弹幕测试 %1 · Fluent / Qt Quick").arg(i).toUtf8().toStdString(),
                         0xffffff});
    rawItems_ = danmaku::Dataset::prepare(std::move(items));
    danmaku_.stage(rawItems_, QStringLiteral("弹幕预览"));
    engine_.loadDataset(rawItems_);
    applyChineseConversion();
    loadedDuration_ = duration_ = 30;
    position_ = 0;
    demo_ = true;
    start(true);
}
void AppController::writeReport(const QString& path) {
    updateMetrics();
    metrics_["sessions"] = sessions_;
    metrics_["mediaTitle"] = mediaTitle_;
    metrics_["position"] = position_;
    metrics_["duration"] = duration_;
    metrics_["playing"] = playing_;
    metrics_["status"] = status_;
    metrics_["qtVersion"] = qVersion();
    metrics_["requestedCount"] = total();
    metrics_["videoPosition"] = playback_.nowPlaying().position();
    metrics_["videoDuration"] = playback_.nowPlaying().duration();
    metrics_["videoPlaying"] = playback_.nowPlaying().playing();
    metrics_["videoActive"] = playback_.nowPlaying().active();
    metrics_["videoViewportShown"] = playback_.videoViewport().shown();
    metrics_["videoOverlayFollow"] = playback_.videoViewport().followMetrics();
    metrics_["videoHandle"] = QString::number(playback_.videoViewport().nativeHandle());
    metrics_["videoConnection"] = playback_.media().boundSession();
    metrics_["presentation"] = playback_.presentation().diagnostics();
    metrics_["fullscreen"] = playback_.presentation().fullscreen();
    metrics_["fullscreenControlsVisible"] = playback_.presentation().controlsVisible();
    metrics_["videoError"] = playback_.nowPlaying().error();
    metrics_["validationElapsedSeconds"] = property("validationElapsedSeconds");
    metrics_["validationFullscreenSamples"] = property("validationFullscreenSamples");
    metrics_["validationQmlWarning"] = property("validationQmlWarning");
    metrics_["validationPlayingSamples"] = property("validationPlayingSamples");
    metrics_["validationChecks"] = property("validationChecks");
    metrics_["metricNote"] =
        "p95/p99 are GUI tick intervals; presentedPerSecond counts overlay frameSwapped, not optical FPS; CPU normalized across logical processors";
    if (windows_.overlay()) {
        metrics_["refreshRate"] = windows_.overlay()->screen()->refreshRate();
        metrics_.insert(WindowQueries::windowMetrics(windows_.overlay()->winId()));
    }
    QSaveFile file(path);
    if (file.open(QIODevice::WriteOnly)) {
        file.write(QJsonDocument(QJsonObject::fromVariantMap(metrics_)).toJson());
        file.commit();
    }
}
void AppController::setDanmakuVisible(bool visible) {
    if (danmakuVisible_ == visible)
        return;
    danmakuVisible_ = visible;
    snapshotDirty_ = true;
    if (!danmakuVisible_ && renderer_) {
        renderer_->clearContent();
    } else if (danmakuVisible_ && renderer_) {
        renderer_->present(engine_);
    }
    frames_.requestFrame();
    emit danmakuVisibleChanged();
}
void AppController::clearActiveDanmaku() {
    engine_.clear();
    if (renderer_) {
        renderer_->clearContent();
    }
    metrics_["active"] = 0;
    emit metricsChanged();
    snapshotDirty_ = true;
    frames_.requestFrame();
}
void AppController::stepTimeOffset(double delta) {
    const double cur = settings_.values().value(QStringLiteral("timeOffset")).toDouble();
    const double next = std::clamp(std::round((cur + delta) * 10.0) / 10.0, -120.0, 120.0);
    settings_.setValue(QStringLiteral("timeOffset"), next);
}
void AppController::stepFontSize(int delta) {
    const int cur = settings_.values().value(QStringLiteral("fontSize")).toInt();
    const int next = std::clamp(cur + delta, 10, 72);
    settings_.setValue(QStringLiteral("fontSize"), next);
}
void AppController::showMainWindow() {
    emit requestShowMainWindow();
    // Explicitly opening an already-active panel can raise it without an
    // activation change. Reapply the toolbar order after the QML raise.
    windows_.invalidate();
}
void AppController::showMatchingWindow(QObject* object, int width, int height) {
    auto* window = qobject_cast<QWindow*>(object);
    if (!window || closingApplication_ || embeddedVideo() || !playback_.media().active() || !playback_.media().recovery()->active()) return;
    const auto task = playback_.media().taskId();
    const auto session = playback_.media().boundSession();
    windows_.showMatching(window, width, height, session, [this, task] {
        return playback_.media().active() && playback_.media().taskId() == task;
    });
    updatePresentationVisibility(true);
}
void AppController::showOnlineDanmakuForAnime(const QString& title, const QString& episodeTitle, double episodeNumber) {
    if (danmaku_.active()) danmaku_.searchForAnime(title, episodeTitle, episodeNumber);
    else { danmaku_.cancelPreparation(); playback_.media().searchForAnime(title, episodeTitle, episodeNumber); }
}
void AppController::clearDisconnectedContent() {
    if (!running_ || manual_ || connection_.connected()) return;
    disconnectedContentCleared_ = true;
    // Release active objects/tracks, retaining the source and remembered player for reconnect.
    engine_.seek(danmakuPosition());
    mediaIdentity_.clear();
    snapshotDirty_ = true;
    if (renderer_) { renderer_->clearContent(); renderer_->update(); }
    updatePresentationVisibility(true);
    emit metricsChanged();
}
void AppController::loadCachedDanmaku(const QString& key) {
    if (danmaku_.active()) danmaku_.loadCached(key); else { danmaku_.cancelPreparation(); playback_.media().loadCached(key); }
}
void AppController::showAutomaticDanmakuChoice() { playback_.media().showAutomaticDanmakuChoice(); }
void AppController::copyRecoveryTitle() {
    if (auto* clipboard = QGuiApplication::clipboard()) clipboard->setText(qobject_cast<AutomaticDanmaku*>(playback_.media().automatic())->playbackRecovery()->title());
}

void AppController::commitStandalone(danmaku::Dataset data, const QString& title, const QString& file) {
    file_ = file;
    commitItems(std::move(data), title);
    if (!file.isEmpty()) settings_.setValue("lastFile", file);
}
