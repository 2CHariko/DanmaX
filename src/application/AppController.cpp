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
#include <QQuickWindow>
#include <QSaveFile>
#include <QScreen>
#include <QScopedValueRollback>
#include <QUrl>
#include <algorithm>
#include <cmath>
AppController::AppController(QString dataDirectory, QObject* parent, ForegroundQuery foregroundQuery,
                             QString cacheDirectory, MainForegroundQuery mainForegroundQuery,
                             ToolbarPointerMonitor::CursorQuery cursorQuery, WindowLayerController::Positioner positioner,
                             VideoOpenService::Hooks videoHooks)
    : QObject(parent), settings_(dataDirectory),
      logs_(dataDirectory),
      coordinator_(this),
      danmaku_(dataDirectory, cacheDirectory.isEmpty() ? QDir(dataDirectory).filePath("cache") : cacheDirectory, this),
      metadata_(cacheDirectory.isEmpty() ? QDir(dataDirectory).filePath("cache") : cacheDirectory, this),
      videoOpen_(this, std::move(videoHooks)),
      players_(dataDirectory, this),
      monitor_(this, QDir(cacheDirectory.isEmpty() ? QDir(dataDirectory).filePath("cache") : cacheDirectory).filePath("players/vlc")),
      seek_(&monitor_, this),
      media_(dataDirectory, cacheDirectory.isEmpty() ? QDir(dataDirectory).filePath("cache") : cacheDirectory, this, &videoOpen_, &players_, &monitor_),
      nowPlaying_(this),
      foregroundQuery_(foregroundQuery ? std::move(foregroundQuery) : ForegroundQuery(MediaMonitor::targetForeground)),
      mainForegroundQuery_(mainForegroundQuery ? std::move(mainForegroundQuery) : MainForegroundQuery([](QWindow* window) {
          return window && window->handle() && MediaMonitor::windowOrOwnerForeground(window->winId());
      })), toolbarPointer_(this, std::move(cursorQuery)), windowLayers_(this, std::move(positioner)) {
    connect(&logs_, &LogModel::writeFailed, this, [this](const QString& message) {
        error_ = message;
        emit stateChanged();
    });
    LogModel::install(&logs_);
    connect(&windowLayers_, &WindowLayerController::invalidated, this, [this] { updatePresentationVisibility(true); });
    connect(&windowLayers_, &WindowLayerController::operationFailed, this,
            [this](const QString& message) { logs_.append("WARNING", message); });
    file_ = settings_.values()["lastFile"].toString();
    danmaku_.file_ = file_;
    connect(&videoOpen_, &VideoOpenService::playerPathSelected, this, [this](const QString& path) {
        if (!players_.setExecutable(path)) {
            videoOpen_.configureProfile(players_.current()); videoOpen_.cancel(); fail(players_.error());
        }
    });
    connect(&players_, &ExternalPlayerStore::changed, this, [this] {
        if (!videoOpen_.active()) videoOpen_.configureProfile(players_.current());
    });
    connect(&videoOpen_, &VideoOpenService::managedOpenRequested, this,
            [this](const QString& adapter, const QString& executable, const QString& video) {
        monitor_.setVideoOutput(videoViewport_.nativeHandle());
        const auto result = monitor_.openManaged(adapter, executable, video);
        if (!result.error.isEmpty()) videoOpen_.backendFailed(result.error);
        else videoOpen_.backendPrepared(result.sessionId);
    });
    connect(&videoOpen_, &VideoOpenService::managedOpenCancelled, &monitor_, &MediaMonitor::cancelManagedOpen);
    connect(&monitor_, &MediaMonitor::embeddedActivityChanged, this, [this] {
        videoViewport_.setActive(monitor_.embeddedBusy());
        updateWindow(); updatePresentationVisibility(true);
        emit stateChanged();
        if (closingApplication_ && !monitor_.embeddedBusy()) emit closeReady();
    });
    connect(&videoViewport_, &VideoViewportController::interaction, &presentation_, [this] { presentation_.interact(); });
    connect(&videoViewport_, &VideoViewportController::keyPressed, &presentation_, [this](int key) { presentation_.handleKey(key); });
    connect(&videoViewport_, &VideoViewportController::changed, this, [this] { updatePresentationVisibility(true); });
    connect(&videoViewport_, &VideoViewportController::videoDropped, this, [this](const QString& path) { media_.openVideo(path); });
    connect(&monitor_, &MediaMonitor::ownedPlayerCloseFailed, this, [this](const QString& error) {
        if (monitor_.embeddedBusy()) { videoViewport_.setReleaseStatus(error); fail(error); }
    });
    connect(&monitor_, &MediaMonitor::ownedPlayerCloseFailed, this, [this](const QString& error) { logs_.append("WARNING", error); });
    connect(&monitor_, &MediaMonitor::ownedPlayerExited, this, [this](const QString& id) {
        if (media_.boundSession() != id) return;
        if (!media_.active()) {
            media_.status_ = QStringLiteral("播放器已退出，观看进度已保留"); emit media_.stateChanged(); return;
        }
        if (coordinator_.owner() != PlaybackCoordinator::Media) return;
        const bool opening = videoOpen_.pending();
        nowPlaying_.endPlayback();
        media_.status_ = QStringLiteral("播放器已退出，观看进度已保留");
        if (opening) media_.error_ = QStringLiteral("播放器在视频就绪前退出，请重新打开视频");
        emit media_.stateChanged();
    });
    connect(this, &AppController::stateChanged, &danmaku_, &DanmakuSession::changed);
    connect(this, &AppController::metricsChanged, &danmaku_, &DanmakuSession::changed);
    connect(&settings_, &SettingsStore::changed, this, &AppController::configure);
    connect(&settings_, &SettingsStore::errorChanged, this, [this] {
        if (!settings_.error().isEmpty())
            logs_.append("ERROR", settings_.error());
    });
    connect(&monitor_, &MediaMonitor::sessionsChanged, this, [this](QVariantList list) {
        sessions_ = std::move(list);
        emit sessionsChanged();
    });
    connect(&monitor_, &MediaMonitor::sampleReceived, this, &AppController::onSample);
    connect(&monitor_, &MediaMonitor::errorOccurred, this,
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
    timer_.setTimerType(Qt::PreciseTimer);
    timer_.setInterval(33);
    disconnectCleanup_.setSingleShot(true);
    disconnectCleanup_.setInterval(1500);
    connect(&disconnectCleanup_, &QTimer::timeout, this, &AppController::clearDisconnectedContent);
    // Hidden/paused windows have no continuous frame callbacks. Keep media and
    // foreground tracking alive without driving a second visible animation loop.
    connect(&timer_, &QTimer::timeout, this, [this] {
        updatePresentationVisibility();
        if (!overlay_ || !overlay_->isVisible() || !overlay_->isExposed() || !visible_ || !playing_) {
            ++maintenanceTicks_;
            tick();
        } else if (frameTime_.isValid() && frameTime_.elapsed() > 100) {
            // Recovery after exposure/device scheduling changes: request a frame,
            // never advance a second animation clock from this timer.
            if (auto* quick = qobject_cast<QQuickWindow*>(overlay_.data()))
                quick->update();
        }
    });
    connectionTimer_.setInterval(1000);
    connect(&connectionTimer_, &QTimer::timeout, this, [this] {
        if (targetSessionConnected_ && MediaMonitor::monotonicSeconds() - connectionObservedAt_ > danmaku::TimelinePolicy::maxSampleAge) {
            targetSessionConnected_ = false;
            disconnectedContentCleared_ = false;
            auto missing = media_.latest_;
            missing.found = false; missing.observedAt = MediaMonitor::monotonicSeconds(); missing.generation = mediaGeneration_;
            if (coordinator_.owner() == PlaybackCoordinator::Media) media_.observe(missing);
            updatePresentationVisibility(true, false);
            if (running_ && !manual_ && !disconnectCleanup_.isActive()) disconnectCleanup_.start();
            emit stateChanged();
        }
    });
    connectionTimer_.start();
    metricsTimer_.setInterval(1000);
    connect(&metricsTimer_, &QTimer::timeout, this, &AppController::updateMetrics);
    metricsTime_.start();
    metricsTimer_.start();
    videoOpen_.configureProfile(players_.current());
    configure();
    logs_.append("INFO", QStringLiteral("DanmaX 已启动"));
}
AppController::~AppController() {
    seek_.cancelAll();
    danmaku_.deactivate();
    media_.deactivate();
    windowLayers_.attachMatching(nullptr);
    windowLayers_.attach(nullptr, nullptr, nullptr);
    settings_.flushPending();
    discardLoad();
    LogModel::uninstall();
}
bool AppController::requestClose() {
    if (!closingApplication_) {
        closingApplication_ = true;
        presentation_.setWatching(false);
        nowPlaying_.endPlayback(); stop(); monitor_.cancelManagedOpen();
    }
    return !monitor_.embeddedBusy();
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
    if (mainWindow_) disconnect(mainWindow_, nullptr, this, nullptr);
    renderer_ = qobject_cast<DanmakuItem*>(renderer);
    overlay_ = qobject_cast<QWindow*>(overlay);
    toolbarWindow_ = qobject_cast<QWindow*>(toolbar);
    mainWindow_ = qobject_cast<QWindow*>(mainWindow);
    videoViewport_.setOverlay(overlay_);
    if (!renderer_ || !overlay_) {
        fail(QStringLiteral("弹幕窗口初始化失败"));
        return;
    }
    toolbarInputFilter_.attach(toolbarWindow_);
    toolbarPointer_.attach(overlay_, toolbarWindow_);
    windowLayers_.attach(mainWindow_, overlay_, toolbarWindow_);
    if (mainWindow_) {
        connect(mainWindow_, &QWindow::activeChanged, this, [this] { updatePresentationVisibility(true); });
        connect(mainWindow_, &QWindow::visibleChanged, this, [this] { updatePresentationVisibility(true); });
        connect(mainWindow_, &QWindow::windowStateChanged, this, [this] { updatePresentationVisibility(true); });
        connect(mainWindow_, &QObject::destroyed, this, [this] { updatePresentationVisibility(true); });
    }
    connect(overlay_, &QWindow::widthChanged, this, [this] { configure(); });
    connect(overlay_, &QWindow::heightChanged, this, [this] { configure(); });
    connect(overlay_, &QWindow::visibleChanged, this, [this](bool shown) {
        if (!embeddedVideo()) windowLayers_.reconcile(settings_.values()["onTop"].toBool(), panelForeground_, desiredOverlayAllowed_);
        toolbarPointer_.setEnabled(toolbarAllowed_ && shown);
        snapshotDirty_ = true;
        if (shown && running_ && visible_ && renderer_) {
            // Replace the last visible snapshot before exposure, including paused reappearance.
            renderer_->present(engine_);
        }
    });
    if (auto* quick = qobject_cast<QQuickWindow*>(overlay)) {
        connect(quick, &QQuickWindow::afterAnimating, this, [this, quick] {
            ++animationCallbacks_;
            if (running_ && visible_ && quick->isVisible() && quick->isExposed() && (playing_ || snapshotDirty_)) {
                if (playing_) ++frameTicks_;
                tick();
            }
        });
        connect(
            quick, &QQuickWindow::frameSwapped, this, [this, quick] {
                ++renderedFrames_;
                // Item::update during afterAnimating can be consumed by the current
                // sync. Request the NEXT frame after presentation, on the GUI thread.
                if (running_ && playing_ && visible_ && quick->isExposed())
                    quick->update();
            }, Qt::QueuedConnection);
    }
    configure();
}
void AppController::fail(const QString& message, bool danmaku) {
    if (danmaku) { danmaku_.error_ = message; danmaku_.status_ = message; }
    error_ = message;
    logs_.append("ERROR", message);
    emit stateChanged();
}
void AppController::clearError() {
    error_.clear();
    danmaku_.error_.clear();
    emit stateChanged();
}
void AppController::configure() {
    const auto s = settings_.values();
    media_.configure(s["danmakuServers"].toStringList());
    danmaku_.configure(s["danmakuServers"].toStringList());
    metadata_.setShowChineseAnime(s["homeShowChineseAnime"].toBool());
    logs_.configure(s["logToFile"].toBool(), s["logLevel"].toString());
    if (running_ && !manual_ && lastSettings_.value("timeOffset") != s["timeOffset"]) {
        if (syncConnected_) {
            mediaClock_.advance(MediaMonitor::monotonicSeconds());
            position_ = mediaClock_.position();
        }
        resetDanmakuTimeline();
        emit metricsChanged();
    }
    if (lastSettings_.value("chineseConversion") != s["chineseConversion"]) {
        applyChineseConversion();
    }
    const QStringList rendererKeys{"fontFamily", "fontSize", "strokeWidth", "speed", "fixedSeconds",
                                   "maxActive", "maxTracks", "lineSpacing", "overlap", "opacity",
                                   "textureBudgetAuto", "textureBudgetMiB"};
    bool changed = appliedRendererSettings_.isEmpty();
    for (const auto& key : rendererKeys)
        if (appliedRendererSettings_.value(key) != s[key]) changed = true;
    if (renderer_) {
        changed = changed || (overlay_ && (appliedRendererSettings_.value("width").toInt() != overlay_->width() ||
                                          appliedRendererSettings_.value("height").toInt() != overlay_->height()));
        if (changed && !rendererSettingsPending_) {
            // Merge rapid edits and paired width/height notifications before rebuilding geometry.
            rendererSettingsPending_ = true;
            QTimer::singleShot(0, this, [this] {
                if (rendererSettingsPending_) applyRendererSettings();
            });
        }
    }
    lastSettings_ = s;
    updateWindow();
    updatePresentationVisibility(true, false);
    emit stateChanged();
}
bool AppController::updatePresentationVisibility(bool forceForeground, bool notify) {
    if (presentationUpdating_) return false;
    QScopedValueRollback guard(presentationUpdating_, true);
    const bool panelForeground = mainWindow_ && mainWindow_->isVisible() &&
                                mainWindow_->windowState() != Qt::WindowMinimized &&
                                mainForegroundQuery_(mainWindow_);
    // Leaving the panel must not reuse its preceding player foreground sample.
    forceForeground = forceForeground || (panelForeground_ && !panelForeground);
    panelForeground_ = panelForeground;
    if (embeddedVideo()) {
        // The owned overlay belongs above the video, below popup windows. It
        // never participates in desktop-wide topmost ordering or player focus.
        windowLayers_.reconcile(false, false, false);
        videoViewport_.synchronize();
        const bool show = running_ && videoViewport_.shown();
        const bool changed = show != visible_ || toolbarAllowed_;
        visible_ = desiredOverlayAllowed_ = show; toolbarAllowed_ = false;
        toolbarPointer_.setEnabled(false);
        if (toolbarWindow_) toolbarWindow_->hide();
        if (changed) snapshotDirty_ = true;
        if (changed && notify) emit stateChanged();
        return changed;
    }
    const bool checkForeground = !manual_ && settings_.values()["foregroundOnly"].toBool();
    if (running_ && checkForeground &&
        (forceForeground || !foregroundTime_.isValid() || foregroundTime_.elapsed() >= 250)) {
        foreground_ = foregroundQuery_(boundSession());
        foregroundTime_.start();
    }
    const double connectionAge = MediaMonitor::monotonicSeconds() - connectionObservedAt_;
    const bool mediaAvailable = targetSessionConnected_ && danmaku::TimelinePolicy::fresh(connectionAge);
    desiredOverlayAllowed_ = running_ && (manual_ || mediaAvailable) && (!checkForeground || foreground_ || panelForeground_);
    const bool layerReady = windowLayers_.reconcile(settings_.values()["onTop"].toBool(),
                                                   panelForeground_, desiredOverlayAllowed_);
    const bool show = desiredOverlayAllowed_ && (!panelForeground_ || layerReady);
    const bool toolbarAllowed = show;
    const bool changed = show != visible_ || toolbarAllowed != toolbarAllowed_;
    visible_ = show;
    toolbarAllowed_ = toolbarAllowed;
    if (changed) snapshotDirty_ = true;
    toolbarPointer_.setEnabled(toolbarAllowed_ && overlay_ && overlay_->isVisible());
    if (changed && notify) emit stateChanged();
    return changed;
}
void AppController::applyRendererSettings() {
    rendererSettingsPending_ = false;
    if (!renderer_) return;
    const auto s = settings_.values();
    const bool measure = renderer_->configure(s);
    const danmaku::Options o{s["speed"].toDouble(), s["fixedSeconds"].toDouble(), renderer_->trackHeight(),
                            s["maxTracks"].toInt(), s["maxActive"].toInt(), s["overlap"].toBool()};
    const QStringList engineKeys{"speed", "fixedSeconds", "maxTracks", "maxActive", "overlap"};
    bool engineChanged = measure || appliedRendererSettings_.isEmpty();
    for (const auto& key : engineKeys)
        if (s[key] != appliedRendererSettings_.value(key)) engineChanged = true;
    engineChanged = engineChanged || (overlay_ && (appliedRendererSettings_.value("width").toInt() != overlay_->width() ||
                                                  appliedRendererSettings_.value("height").toInt() != overlay_->height()));
    if (engineChanged)
        engine_.reconfigure(o, overlay_ ? overlay_->width() : 1920, overlay_ ? overlay_->height() : 1080,
                            measure ? danmaku::Engine::Measure([this](const auto& item) { return renderer_->measure(item); })
                                    : danmaku::Engine::Measure{});
    // Present even while paused; appearance edits must not depend on playback resuming.
    renderer_->present(engine_);
    appliedRendererSettings_ = s;
    if (overlay_) {
        appliedRendererSettings_["width"] = overlay_->width();
        appliedRendererSettings_["height"] = overlay_->height();
    }
    metrics_["active"] = static_cast<int>(engine_.activeCount());
    metrics_["retiredBySettings"] = static_cast<qulonglong>(engine_.retiredBySettings());
    emit metricsChanged();
}
void AppController::updateWindow() {
    if (!overlay_)
        return;
    if (embeddedVideo()) { videoViewport_.synchronize(); return; }
    overlay_->setTransientParent(nullptr);
    const auto s = settings_.values();
    const auto list = qGuiApp->screens();
    if (list.isEmpty())
        return;
    auto* screen = list[std::clamp(s["screenIndex"].toInt(), 0, static_cast<int>(list.size()) - 1)];
    if (overlay_->screen() != screen)
        overlay_->setScreen(screen);
    if (overlay_->geometry() != screen->geometry())
        overlay_->setGeometry(screen->geometry());
    const bool top = s["onTop"].toBool();
    if (overlay_->flags().testFlag(Qt::WindowStaysOnTopHint) != top)
        overlay_->setFlag(Qt::WindowStaysOnTopHint, top);
    if (toolbarWindow_) {
        if (toolbarWindow_->screen() != screen)
            toolbarWindow_->setScreen(screen);
        if (toolbarWindow_->flags().testFlag(Qt::WindowStaysOnTopHint) != top)
            toolbarWindow_->setFlag(Qt::WindowStaysOnTopHint, top);
    }
}
void AppController::loadFile(const QString& input) {
    const auto path = localPath(input);
    if (path.isEmpty())
        return;
    unloadDanmaku();
    const auto generation = ++loadGeneration_;
    loading_ = true;
    progress_ = 0;
    error_.clear();
    status_ = QStringLiteral("读取并索引 XML…");
    danmaku_.error_.clear(); danmaku_.status_ = status_;
    emit stateChanged();
    pendingLoad_ = std::make_shared<XmlResult>();
    loader_ = std::jthread([this, path, generation, pending = pendingLoad_](std::stop_token token) {
        *pending = readDanmakuXml(path, token, [this, generation](int progress) {
            QMetaObject::invokeMethod(
                this,
                [this, generation, progress] {
                    if (generation == loadGeneration_) {
                        progress_ = progress;
                        emit stateChanged();
                    }
                },
                Qt::QueuedConnection);
        });
        QMetaObject::invokeMethod(
            this,
            [this, path, generation, weak = std::weak_ptr<XmlResult>(pending)] {
                if (generation != loadGeneration_)
                    return;
                const auto pending = weak.lock();
                if (!pending) return;
                auto& result = *pending;
                pendingLoad_.reset();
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
                danmaku_.file_ = path;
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
                danmaku_.status_ = status_;
                emit stateChanged();
                emit loadCompleted(true);
            },
            Qt::QueuedConnection);
    });
}
void AppController::cancelLoad() {
    automaticSource_ = false;
    discardLoad();
    status_ = QStringLiteral("已取消载入");
    emit stateChanged();
}
void AppController::discardLoad() {
    ++loadGeneration_;
    loader_.request_stop();
    if (loader_.joinable()) loader_.join();
    loader_ = std::jthread{};
    // Queued completion callbacks hold only a weak pointer, never the XML payload.
    pendingLoad_.reset();
    loading_ = false;
    progress_ = 0;
}
void AppController::start(bool manual) {
    if (!presentingMedia_) danmaku_.manual_ = manual;
    if (!presentingMedia_) {
        if ((!manual && renderTestSession_.isEmpty()) || loading_ || danmaku_.items_.empty()) { fail(QStringLiteral("请通过打开视频开始播放")); return; }
        if (coordinator_.owner() == PlaybackCoordinator::Media) handoff(PlaybackCoordinator::Danmaku);
        else coordinator_.acquire(PlaybackCoordinator::Danmaku);
        manual_ = danmaku_.manual_ = manual;
        if (engine_.items().empty()) commitItems(danmaku_.items_, danmaku_.title_);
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
    mediaClock_ = {};
    syncConnected_ = false;
    lastSampleObservedAt_ = 0;
    mediaGeneration_ = monitor_.select(boundSession(), !automaticCommit_);
    awaitingInitialExposure_ = manual && overlay_ && !overlay_->isExposed();
    if (auto* quick = qobject_cast<QQuickWindow*>(overlay_.data())) {
        quick->setPersistentSceneGraph(true);
        quick->setPersistentGraphics(true);
    }
    running_ = true;
    playing_ = manual;
    snapshotDirty_ = true;
    rate_ = 1;
    mediaIdentity_.clear();
    sampleTime_.invalidate();
    engine_.seek(danmakuPosition());
    renderer_->present(engine_);
    updatePresentationVisibility(true, false);
    setPlaybackState(manual ? Playing : WaitingForPlayer);
    frameTime_.start();
    timer_.start();
    emit stateChanged();
    emit metricsChanged();
}
void AppController::stop() {
    if (coordinator_.owner() == PlaybackCoordinator::Media || danmaku_.active()) {
        nowPlaying_.endPlayback();
        return;
    }
    danmaku_.cancelPreparation();
    videoOpen_.cancel();
    automaticSource_ = false;
    discardLoad();
    resetPlayback(false);
}
void AppController::unload() {
    if (coordinator_.owner() == PlaybackCoordinator::Media) { media_.unload(); return; }
    if (danmaku_.active()) { danmaku_.unload(); return; }
    unloadDanmaku();
}
void AppController::unloadDanmaku() {
    automaticSource_ = false;
    discardLoad();
    danmaku_.items_.clear(); danmaku_.title_.clear(); danmaku_.status_ = QStringLiteral("请选择弹幕来源");
    danmaku_.metadata_.clear();
    danmaku_.error_.clear();
    if (coordinator_.owner() != PlaybackCoordinator::Media) resetPlayback(true);
    emit danmaku_.changed();
}
void AppController::setManualMode(bool manual) {
    if (coordinator_.owner() == PlaybackCoordinator::Media) { danmaku_.manual_ = manual; emit danmaku_.changed(); return; }
    if (running_ || manual_ == manual) return;
    danmaku_.manual_ = manual;
    if (manual) { videoOpen_.cancel(); automaticSource_ = false; }
    manual_ = manual;
    emit stateChanged();
}
void AppController::commitItems(std::vector<danmaku::Item> items, const QString& title) {
    resetPlayback(true);
    rawItems_ = items;
    auto convertedItems = std::move(items);
    const auto mode = danmax::parseChineseConversion(settings_.values()["chineseConversion"].toString());
    if (mode != danmax::ChineseConversion::Off) {
        for (auto& item : convertedItems) {
            item.text = danmax::convertChinese(item.text, mode);
        }
    }
    engine_.load(std::move(convertedItems));
    sourceTitle_ = title;
    loadedDuration_ = duration_ = engine_.items().empty() ? 0 : engine_.items().back().time + 15;
    playbackState_ = Ready;
    status_ = QStringLiteral("已载入 %1 条，选择播放方式后开始播放").arg(total());
    error_.clear();
    logs_.append("INFO", status_);
    emit stateChanged();
}
void AppController::commitDanmakuItems(std::vector<danmaku::Item> items, const QString& title, const QVariantMap& metadata) {
    danmaku_.metadata_ = metadata;
    danmaku_.items_ = items; danmaku_.title_ = title;
    danmaku_.error_.clear();
    danmaku_.status_ = QStringLiteral("已载入 %1 条弹幕，可开始播放").arg(items.size());
    if (coordinator_.owner() != PlaybackCoordinator::Media) commitItems(std::move(items), title);
    emit danmaku_.changed();
}
QString AppController::boundSession() const {
    return coordinator_.owner() == PlaybackCoordinator::Media ? media_.boundSession() : renderTestSession_;
}
void AppController::handoff(PlaybackCoordinator::Owner owner) {
    seek_.cancelAll();
    danmaku_.deactivate();
    if (coordinator_.owner() == PlaybackCoordinator::Media) media_.deactivate();
    discardLoad();
    automaticSource_ = false; resetPlayback(true); coordinator_.acquire(owner);
    if (owner == PlaybackCoordinator::Danmaku) videoOpen_.cancel();
}
void AppController::bindMedia(const QString& id) {
    setDanmakuVisible(true);
    manual_ = false; mediaGeneration_ = monitor_.select(id, true);
    targetSessionConnected_ = false; connectionObservedAt_ = 0; error_.clear(); emit stateChanged();
}
void AppController::presentMedia(std::vector<danmaku::Item> items, const QString& title, MediaSample sample) {
    if (coordinator_.owner() != PlaybackCoordinator::Media) return;
    QScopedValueRollback presenting(presentingMedia_, true);
    QScopedValueRollback commit(automaticCommit_, true);
    QScopedValueRollback source(automaticSource_, true);
    commitItems(std::move(items), title); start(false); sample.generation = mediaGeneration_; onSample(sample);
}
void AppController::clearMediaItems() {
    if (coordinator_.owner() != PlaybackCoordinator::Media) return;
    QScopedValueRollback source(automaticSource_, true); resetPlayback(true);
}
void AppController::applyChineseConversion() {
    if (rawItems_.empty()) return;
    const auto mode = danmax::parseChineseConversion(settings_.values()["chineseConversion"].toString());
    std::vector<std::string> convertedTexts;
    convertedTexts.reserve(rawItems_.size());
    for (const auto& item : rawItems_) {
        convertedTexts.push_back(danmax::convertChinese(item.text, mode));
    }
    engine_.updateItemTexts(convertedTexts);
    if (renderer_) {
        renderer_->invalidateLayoutCache();
        applyRendererSettings();
    }
}
void AppController::resetPlayback(bool unloadSource) {
    disconnectCleanup_.stop();
    disconnectedContentCleared_ = false;
    timer_.stop();
    running_ = playing_ = visible_ = demo_ = false;
    toolbarAllowed_ = desiredOverlayAllowed_ = false;
    windowLayers_.reconcile(settings_.values()["onTop"].toBool(), false, false);
    toolbarPointer_.setEnabled(false);
    awaitingInitialExposure_ = false;
    snapshotDirty_ = true;
    if (unloadSource) {
        engine_.unload();
        rawItems_.clear();
        sourceTitle_.clear();
        loadedDuration_ = 0;
    } else engine_.seek(0);
    if (renderer_) renderer_->clearContent();
    if (auto* quick = qobject_cast<QQuickWindow*>(overlay_.data())) {
        // Hiding alone retains Qt's scene graph. Release it on its own render thread,
        // also when foreground tracking has already hidden the overlay.
        quick->setPersistentSceneGraph(false);
        quick->setPersistentGraphics(false);
        quick->hide();
        quick->releaseResources();
    } else if (overlay_) overlay_->hide();
    mediaClock_ = {};
    syncConnected_ = false;
    lastSampleObservedAt_ = 0;
    mediaGeneration_ = monitor_.select(boundSession(), !automaticSource_);
    mediaIdentity_.clear();
    mediaTitle_.clear();
    position_ = 0;
    duration_ = loadedDuration_;
    rate_ = 1;
    frameTime_.invalidate();
    sampleTime_.invalidate();
    foregroundTime_.invalidate();
    foreground_ = true;
    std::vector<double>().swap(frameTimes_);
    frames_ = 0;
    engineMs_ = snapshotMs_ = 0;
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
    frameTime_.restart();
    setPlaybackState(playing_ ? Playing : Paused);
    emit stateChanged();
    emit metricsChanged();
}
void AppController::seek(double position) {
    if (!manual_ || !running_ || !std::isfinite(position))
        return;
    position_ = std::clamp(position, 0.0, std::max(0.0, duration_));
    resetDanmakuTimeline();
    frameTime_.restart();
    if (playbackState_ == Completed) {
        setPlaybackState(Paused);
        emit stateChanged();
    }
    emit metricsChanged();
}
void AppController::setRenderTestSession(const QString& id) {
    if (coordinator_.owner() == PlaybackCoordinator::Media) return;
    renderTestSession_ = id; mediaGeneration_ = monitor_.select(id, true);
    targetSessionConnected_ = false; connectionObservedAt_ = 0;
    if (!manual_) {
        syncConnected_ = false; mediaClock_ = {}; lastSampleObservedAt_ = 0;
        position_ = 0; duration_ = 0; mediaIdentity_.clear(); sampleTime_.invalidate();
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
    mediaClock_.takeMotion();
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
    const double connectionAge = MediaMonitor::monotonicSeconds() - s.observedAt;
    if (s.generation == mediaGeneration_ &&
        s.id == boundSession() && !s.id.isEmpty() &&
        std::isfinite(s.observedAt) && s.observedAt > connectionObservedAt_ &&
        danmaku::TimelinePolicy::fresh(connectionAge)) {
        if (s.connection == MediaSample::Connection::Exited && coordinator_.owner() == PlaybackCoordinator::Media) {
            nowPlaying_.endPlayback(); media_.status_ = QStringLiteral("播放器已退出，观看进度已保留");
            emit media_.stateChanged(); return;
        }
        connectionObservedAt_ = s.observedAt;
        const bool connected = s.usableTimeline();
        if (targetSessionConnected_ != connected) {
            targetSessionConnected_ = connected;
            disconnectedContentCleared_ = false;
            if (!connected) updatePresentationVisibility(true, false);
            emit stateChanged();
        }
        if (connected) disconnectCleanup_.stop();
        else if (running_ && !manual_ && !disconnectedContentCleared_ && !disconnectCleanup_.isActive()) disconnectCleanup_.start();
        if (coordinator_.owner() == PlaybackCoordinator::Media) {
            if (!presentingMedia_) media_.observe(s);
        }
        nowPlaying_.observe(s);
    }
    if (!running_ || manual_ || s.generation != mediaGeneration_ ||
        s.id != boundSession() ||
        !std::isfinite(s.observedAt) || s.observedAt <= lastSampleObservedAt_)
        return;
    const double receivedAt = MediaMonitor::monotonicSeconds();
    const double age = receivedAt - s.observedAt;
    if (!danmaku::TimelinePolicy::fresh(age)) return;
    lastSampleObservedAt_ = s.observedAt;
    sampleAgeAtReceive_ = age;
    ++mediaSamples_;
    if (!s.usableTimeline() && s.playback != MediaSample::Playback::Stopped) {
        mediaClock_.freeze(receivedAt);
        if (syncConnected_) position_ = mediaClock_.position();
        syncConnected_ = false;
        playing_ = false;
        sampleTime_.invalidate();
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
        ? boundSession() + ':' + QString::number(media_.taskId()) : s.identity;
    const bool changed = !syncConnected_ || mediaIdentity_ != identity ||
                         (stopped && playbackState_ != PlayerStopped);
    const bool reset = mediaClock_.synchronize(actual, rate, samplePlaying, s.observedAt, receivedAt, changed);
    if (reset) {
        ++sampleResets_;
    }
    mediaIdentity_ = identity;
    mediaTitle_ = s.title;
    duration_ = s.duration;
    position_ = s.duration > 0 ? std::min(mediaClock_.position(), s.duration) : mediaClock_.position();
    rate_ = rate;
    playing_ = samplePlaying;
    syncConnected_ = true;
    if (reset) resetDanmakuTimeline();
    if (playing_ && renderer_) renderer_->update();
    sampleTime_.start();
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
    // Independent playback begins on first exposure. Before that, the hidden-window
    // maintenance path must not consume time-zero comments. Later hides still advance.
    if (awaitingInitialExposure_ && (!overlay_ || !overlay_->isVisible() || !overlay_->isExposed())) {
        frameTime_.restart();
        return;
    }
    const double elapsed = awaitingInitialExposure_ ? 0 : frameTime_.nsecsElapsed() * 1e-9;
    awaitingInitialExposure_ = false;
    frameTime_.restart();
    if (elapsed > 0 && elapsed < 5) {
        frameTimes_.push_back(elapsed * 1000);
        if (frameTimes_.size() > 3600)
            frameTimes_.erase(frameTimes_.begin(), frameTimes_.begin() + 600);
    }
    if (!manual_ && syncConnected_ && sampleTime_.isValid() &&
        sampleTime_.elapsed() * 1e-3 + sampleAgeAtReceive_ > danmaku::TimelinePolicy::maxSampleAge) {
        mediaClock_.freeze(MediaMonitor::monotonicSeconds());
        playing_ = false;
        position_ = mediaClock_.position();
        syncConnected_ = false;
        setPlaybackState(SyncTimeout);
        emit stateChanged();
    }
    if (playing_) {
        if (manual_)
            position_ += elapsed;
        else if (sampleTime_.isValid()) {
            mediaClock_.advance(MediaMonitor::monotonicSeconds());
            position_ = duration_ > 0 ? std::min(mediaClock_.position(), duration_) : mediaClock_.position();
        }
    }
    if (manual_ && demo_ && position_ > duration_) {
        position_ = 0;
        engine_.seek(0);
    }
    const bool renderable = visible_ && overlay_ && overlay_->isVisible() && overlay_->isExposed();
    const double motion = manual_ ? elapsed : mediaClock_.takeMotion();
    QElapsedTimer stage;
    stage.start();
    engine_.tick(sourceTime(), motion, playing_,
                 [this](const auto& item) { return renderer_->measure(item); }, renderable,
                 manual_ ? danmaku::Engine::Discontinuity::Detect : danmaku::Engine::Discontinuity::Explicit);
    engineMs_ += stage.nsecsElapsed() * 1e-6;
    stage.restart();
    if (renderable && (playing_ || visibilityChanged || snapshotDirty_)) {
        if (danmakuVisible_) {
            renderer_->present(engine_);
        } else {
            renderer_->clearContent();
        }
        snapshotDirty_ = false;
    } else if (!renderable) snapshotDirty_ = true;
    snapshotMs_ += stage.nsecsElapsed() * 1e-6;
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
    ++frames_;
}
void AppController::updateMetrics() {
    metrics_ = MediaMonitor::processMetrics();
    metrics_["embeddedPlayback"] = monitor_.embeddedMetrics();
    metrics_["active"] = static_cast<int>(engine_.activeCount());
    metrics_["dropped"] = static_cast<qulonglong>(engine_.dropped());
    metrics_["retiredBySettings"] = static_cast<qulonglong>(engine_.retiredBySettings());
    metrics_["suppressedWhileHidden"] = static_cast<qulonglong>(engine_.suppressedWhileHidden());
    const double interval = metricsTime_.nsecsElapsed() * 1e-9;
    metricsTime_.restart();
    metrics_["updatesPerSecond"] = interval > 0 ? frames_ / interval : 0;
    metrics_["presentedPerSecond"] = interval > 0 ? (renderedFrames_ - lastMetricsRenderedFrames_) / interval : 0;
    lastMetricsRenderedFrames_ = renderedFrames_;
    metrics_["presentedFrames"] = static_cast<qulonglong>(renderedFrames_);
    metrics_["animationCallbacks"] = static_cast<qulonglong>(animationCallbacks_);
    metrics_["mediaSamples"] = static_cast<qulonglong>(mediaSamples_);
    metrics_["sampleResets"] = static_cast<qulonglong>(sampleResets_);
    metrics_["danmakuPosition"] = danmakuPosition();
    metrics_["mediaGeneration"] = static_cast<qulonglong>(mediaGeneration_);
    metrics_["playbackState"] = static_cast<int>(playbackState_);
    metrics_["frameTicks"] = static_cast<qulonglong>(frameTicks_);
    metrics_["maintenanceTicks"] = static_cast<qulonglong>(maintenanceTicks_);
    metrics_["engineMeanMs"] = frames_ ? engineMs_ / frames_ : 0;
    metrics_["snapshotMeanMs"] = frames_ ? snapshotMs_ / frames_ : 0;
    engineMs_ = snapshotMs_ = 0;
    frames_ = 0;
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
    auto sorted = frameTimes_;
    std::sort(sorted.begin(), sorted.end());
    if (!sorted.empty()) {
        metrics_["p95Ms"] = sorted[static_cast<std::size_t>((sorted.size() - 1) * 0.95)];
        metrics_["p99Ms"] = sorted[static_cast<std::size_t>((sorted.size() - 1) * 0.99)];
    }
    if (overlay_) {
        metrics_["width"] = overlay_->width();
        metrics_["height"] = overlay_->height();
        metrics_["dpr"] = overlay_->devicePixelRatio();
    }
    updatePresentationVisibility();
    emit metricsChanged();
}
void AppController::beginDemo(int count) {
    if (!renderer_ || !overlay_)
        return;
    handoff(PlaybackCoordinator::Danmaku); startup_ = false;
    if (rendererSettingsPending_) applyRendererSettings();
    const auto s = settings_.values();
    engine_.configure({s["speed"].toDouble(), s["fixedSeconds"].toDouble(), renderer_->trackHeight(),
                       s["maxTracks"].toInt(), std::clamp(count, 50, 5000), true},
                      overlay_->width(), overlay_->height());
    std::vector<danmaku::Item> items;
    for (int i = 0; i < count; ++i)
        items.push_back({0,
                         static_cast<danmaku::Mode>(i % 12 == 0   ? 5
                                                    : i % 12 == 1 ? 4
                                                                  : 1),
                         QStringLiteral("弹幕测试 %1 · Fluent / Qt Quick").arg(i).toUtf8().toStdString(),
                         0xffffff});
    rawItems_ = items;
    danmaku_.items_ = items; danmaku_.title_ = QStringLiteral("弹幕预览");
    auto convertedItems = std::move(items);
    const auto mode = danmax::parseChineseConversion(settings_.values()["chineseConversion"].toString());
    if (mode != danmax::ChineseConversion::Off) {
        for (auto& item : convertedItems) {
            item.text = danmax::convertChinese(item.text, mode);
        }
    }
    engine_.load(std::move(convertedItems));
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
    metrics_["videoPosition"] = nowPlaying_.position();
    metrics_["videoDuration"] = nowPlaying_.duration();
    metrics_["videoPlaying"] = nowPlaying_.playing();
    metrics_["videoActive"] = nowPlaying_.active();
    metrics_["videoViewportShown"] = videoViewport_.shown();
    metrics_["videoOverlayFollow"] = videoViewport_.followMetrics();
    metrics_["videoHandle"] = QString::number(videoViewport_.nativeHandle());
    metrics_["videoConnection"] = media_.boundSession();
    metrics_["presentation"] = presentation_.diagnostics();
    metrics_["fullscreen"] = presentation_.fullscreen();
    metrics_["fullscreenControlsVisible"] = presentation_.controlsVisible();
    metrics_["videoError"] = nowPlaying_.error();
    metrics_["validationElapsedSeconds"] = property("validationElapsedSeconds");
    metrics_["validationFullscreenSamples"] = property("validationFullscreenSamples");
    metrics_["validationQmlWarning"] = property("validationQmlWarning");
    metrics_["validationPlayingSamples"] = property("validationPlayingSamples");
    metrics_["validationChecks"] = property("validationChecks");
    metrics_["metricNote"] =
        "p95/p99 are GUI tick intervals; presentedPerSecond counts overlay frameSwapped, not optical FPS; CPU normalized across logical processors";
    if (overlay_) {
        metrics_["refreshRate"] = overlay_->screen()->refreshRate();
        metrics_.insert(MediaMonitor::windowMetrics(overlay_->winId()));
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
    if (overlay_) {
        if (auto* quick = qobject_cast<QQuickWindow*>(overlay_))
            quick->update();
    }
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
    if (overlay_) {
        if (auto* quick = qobject_cast<QQuickWindow*>(overlay_))
            quick->update();
    }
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
    windowLayers_.invalidate();
}
void AppController::showMatchingWindow(QObject* object, int width, int height) {
    auto* window = qobject_cast<QWindow*>(object);
    if (!window || closingApplication_ || embeddedVideo() || !media_.active() || !media_.automatic_.playbackRecovery()->active()) return;
    const auto task = media_.taskId();
    const auto session = media_.boundSession();
    const bool activate = MediaMonitor::playerWindowForeground(session);
    const auto name = MediaMonitor::playerScreenName(session);
    auto* screen = mainWindow_ && mainWindow_->screen() ? mainWindow_->screen() : qGuiApp->primaryScreen();
    for (auto* candidate : qGuiApp->screens()) if (candidate->name() == name) { screen = candidate; break; }
    if (screen) {
        window->setScreen(screen);
        const auto area = screen->availableGeometry().adjusted(16, 24, -16, -24);
        const QSize size(std::clamp(width, 1, std::max(1, area.width())), std::clamp(height, 1, std::max(1, area.height())));
        window->resize(size);
        window->setPosition(area.center() - QPoint(size.width() / 2, size.height() / 2));
    }
    windowLayers_.attachMatching(window, [this, task, session](quintptr foreground) {
        return media_.active() && media_.taskId() == task && MediaMonitor::windowMatchesSession(foreground, session);
    });
    windowLayers_.showMatching(window, activate);
    updatePresentationVisibility(true);
}
void AppController::showOnlineDanmakuForAnime(const QString& title, const QString& episodeTitle, double episodeNumber) {
    if (danmaku_.active()) danmaku_.searchForAnime(title, episodeTitle, episodeNumber);
    else { danmaku_.cancelPreparation(); media_.searchForAnime(title, episodeTitle, episodeNumber); }
}
void AppController::clearDisconnectedContent() {
    if (!running_ || manual_ || targetSessionConnected_) return;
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
    if (danmaku_.active()) danmaku_.loadCached(key); else { danmaku_.cancelPreparation(); media_.loadCached(key); }
}
void AppController::showAutomaticDanmakuChoice() { media_.showAutomaticDanmakuChoice(); }
void AppController::copyRecoveryTitle() {
    if (auto* clipboard = QGuiApplication::clipboard()) clipboard->setText(qobject_cast<AutomaticDanmaku*>(media_.automatic())->playbackRecovery()->title());
}
