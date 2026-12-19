#include "platform/windows/OverlayCoordinator.h"
#include "platform/windows/VideoViewportController.h"
#include "platform/windows/WindowQueries.h"
#include <QGuiApplication>
#include <QScreen>
#include <algorithm>
#include <utility>

OverlayCoordinator::OverlayCoordinator(VideoViewportController& viewport, ForegroundQuery foregroundQuery,
                                       MainForegroundQuery mainForegroundQuery, ToolbarPointerMonitor::CursorQuery cursor,
                                       WindowLayerController::Positioner positioner, QObject* parent)
    : QObject(parent), viewport_(viewport),
      foregroundQuery_(foregroundQuery ? std::move(foregroundQuery) : ForegroundQuery(WindowQueries::targetForeground)),
      mainForegroundQuery_(mainForegroundQuery ? std::move(mainForegroundQuery) : MainForegroundQuery([](QWindow* window) {
          return window && window->handle() && WindowQueries::windowOrOwnerForeground(window->winId());
      })), toolbarPointer_(this, std::move(cursor)), windowLayers_(this, std::move(positioner)) {
    connect(&windowLayers_, &WindowLayerController::invalidated, this, &OverlayCoordinator::invalidated);
    connect(&windowLayers_, &WindowLayerController::operationFailed, this, &OverlayCoordinator::operationFailed);
}

void OverlayCoordinator::detach() {
    if (mainWindow_) disconnect(mainWindow_, nullptr, this, nullptr);
    if (overlay_) disconnect(overlay_, nullptr, this, nullptr);
    windowLayers_.attachMatching(nullptr);
    windowLayers_.attach(nullptr, nullptr, nullptr);
    toolbarPointer_.attach(nullptr, nullptr);
    toolbarInputFilter_.attach(nullptr);
    mainWindow_ = toolbarWindow_ = overlay_ = nullptr;
}

void OverlayCoordinator::releaseSurfaces() {
    if (!overlay_ && !toolbarWindow_) return;
    // Windows destroys owned HWNDs with their owner, even if hidden. Let Qt
    // release each surface first, without creating one for an unused window.
    const auto toolbar = toolbarWindow_;
    const auto overlay = overlay_;
    detach();
    viewport_.setOverlay(nullptr);
    if (toolbar && toolbar->handle()) toolbar->destroy();
    if (overlay && overlay->handle()) overlay->destroy();
}

void OverlayCoordinator::attach(QWindow* overlay, QWindow* toolbar, QWindow* main) {
    if (overlay_ || mainWindow_ || toolbarWindow_) detach();
    overlay_ = overlay;
    toolbarWindow_ = toolbar;
    mainWindow_ = main;
    viewport_.setOverlay(overlay);
    if (!overlay) return;
    toolbarInputFilter_.attach(toolbarWindow_);
    toolbarPointer_.attach(overlay_, toolbarWindow_);
    windowLayers_.attach(mainWindow_, overlay_, toolbarWindow_);
    if (mainWindow_) {
        connect(mainWindow_, &QWindow::activeChanged, this, [this] { emit invalidated(); });
        connect(mainWindow_, &QWindow::visibleChanged, this, [this] { emit invalidated(); });
        connect(mainWindow_, &QWindow::windowStateChanged, this, [this] { emit invalidated(); });
        connect(mainWindow_, &QObject::destroyed, this, [this] { emit invalidated(); });
    }
    connect(overlay_, &QWindow::widthChanged, this, [this] { emit resized(); });
    connect(overlay_, &QWindow::heightChanged, this, [this] { emit resized(); });
    connect(overlay_, &QWindow::visibleChanged, this, [this](bool shown) {
        if (!embedded_) windowLayers_.reconcile(onTop_, panelForeground_, desiredOverlayAllowed_);
        toolbarPointer_.setEnabled(toolbarAllowed_ && shown);
        emit exposureChanged(shown);
    });
}

void OverlayCoordinator::reset(bool onTop) {
    visible_ = toolbarAllowed_ = desiredOverlayAllowed_ = false;
    windowLayers_.reconcile(onTop, false, false);
    toolbarPointer_.setEnabled(false);
    foregroundTime_.invalidate();
    foreground_ = true;
}

bool OverlayCoordinator::synchronize(const State& state, bool forceForeground) {
    embedded_ = state.embedded;
    onTop_ = state.onTop;
    const bool panelForeground = mainWindow_ && mainWindow_->isVisible() &&
                                mainWindow_->windowState() != Qt::WindowMinimized &&
                                mainForegroundQuery_(mainWindow_);
    // Leaving the panel must not reuse its preceding player foreground sample.
    forceForeground = forceForeground || (panelForeground_ && !panelForeground);
    panelForeground_ = panelForeground;
    if (state.embedded) {
        // The owned overlay belongs above the video, below popup windows. It
        // never participates in desktop-wide topmost ordering or player focus.
        windowLayers_.reconcile(false, false, false);
        viewport_.synchronize();
        const bool show = state.running && viewport_.shown();
        const bool changed = show != visible_ || toolbarAllowed_;
        visible_ = desiredOverlayAllowed_ = show; toolbarAllowed_ = false;
        toolbarPointer_.setEnabled(false);
        if (toolbarWindow_) toolbarWindow_->hide();
        return changed;
    }
    const bool checkForeground = !state.manual && state.foregroundOnly;
    if (state.running && checkForeground &&
        (forceForeground || !foregroundTime_.isValid() || foregroundTime_.elapsed() >= 250)) {
        foreground_ = foregroundQuery_(state.session);
        foregroundTime_.start();
    }
    const bool mediaAvailable = state.mediaAvailable;
    desiredOverlayAllowed_ = state.running && (state.manual || mediaAvailable) && (!checkForeground || foreground_ || panelForeground_);
    const bool layerReady = windowLayers_.reconcile(state.onTop,
                                                   panelForeground_, desiredOverlayAllowed_);
    const bool show = desiredOverlayAllowed_ && (!panelForeground_ || layerReady);
    const bool toolbarAllowed = show;
    const bool changed = show != visible_ || toolbarAllowed != toolbarAllowed_;
    visible_ = show;
    toolbarAllowed_ = toolbarAllowed;
    toolbarPointer_.setEnabled(toolbarAllowed_ && overlay_ && overlay_->isVisible());
    return changed;
}

void OverlayCoordinator::setGeometry(bool embedded, int screenIndex, bool top) {
    embedded_ = embedded;
    onTop_ = top;
    if (!overlay_)
        return;
    if (embedded) { viewport_.synchronize(); return; }
    overlay_->setTransientParent(nullptr);
    const auto list = qGuiApp->screens();
    if (list.isEmpty())
        return;
    auto* screen = list[std::clamp(screenIndex, 0, static_cast<int>(list.size()) - 1)];
    if (overlay_->screen() != screen)
        overlay_->setScreen(screen);
    if (overlay_->geometry() != screen->geometry())
        overlay_->setGeometry(screen->geometry());
    if (overlay_->flags().testFlag(Qt::WindowStaysOnTopHint) != top)
        overlay_->setFlag(Qt::WindowStaysOnTopHint, top);
    if (toolbarWindow_) {
        if (toolbarWindow_->screen() != screen)
            toolbarWindow_->setScreen(screen);
        if (toolbarWindow_->flags().testFlag(Qt::WindowStaysOnTopHint) != top)
            toolbarWindow_->setFlag(Qt::WindowStaysOnTopHint, top);
    }
}

void OverlayCoordinator::showMatching(QWindow* window, int width, int height, const QString& session,
                                      std::function<bool()> stillCurrent) {
    const bool activate = WindowQueries::playerWindowForeground(session);
    const auto name = WindowQueries::playerScreenName(session);
    auto* screen = mainWindow_ && mainWindow_->screen() ? mainWindow_->screen() : qGuiApp->primaryScreen();
    for (auto* candidate : qGuiApp->screens()) if (candidate->name() == name) { screen = candidate; break; }
    if (screen) {
        window->setScreen(screen);
        const auto area = screen->availableGeometry().adjusted(16, 24, -16, -24);
        const QSize size(std::clamp(width, 1, std::max(1, area.width())), std::clamp(height, 1, std::max(1, area.height())));
        window->resize(size);
        window->setPosition(area.center() - QPoint(size.width() / 2, size.height() / 2));
    }
    windowLayers_.attachMatching(window, [stillCurrent = std::move(stillCurrent), session](quintptr foreground) {
        return stillCurrent() && WindowQueries::windowMatchesSession(foreground, session);
    });
    windowLayers_.showMatching(window, activate);
}
