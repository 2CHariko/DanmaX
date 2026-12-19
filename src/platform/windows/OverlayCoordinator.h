#pragma once
#include "platform/windows/ToolbarInputFilter.h"
#include "platform/windows/ToolbarPointerMonitor.h"
#include "platform/windows/WindowLayerController.h"
#include <QElapsedTimer>

class VideoViewportController;

// Owns presentation policy, never the playback session or the renderer.
class OverlayCoordinator final : public QObject {
    Q_OBJECT
public:
    using ForegroundQuery = std::function<bool(const QString&)>;
    using MainForegroundQuery = std::function<bool(QWindow*)>;
    struct State {
        bool embedded, running, manual, mediaAvailable, foregroundOnly, onTop;
        QString session;
    };
    OverlayCoordinator(VideoViewportController& viewport, ForegroundQuery foreground,
                       MainForegroundQuery mainForeground, ToolbarPointerMonitor::CursorQuery cursor,
                       WindowLayerController::Positioner positioner, QObject* parent);
    void attach(QWindow* overlay, QWindow* toolbar, QWindow* main);
    void detach();
    void releaseSurfaces();
    void setGeometry(bool embedded, int screenIndex, bool onTop);
    bool synchronize(const State& state, bool forceForeground);
    void reset(bool onTop);
    void invalidate() { windowLayers_.invalidate(); }
    bool visible() const { return visible_; }
    bool toolbarAllowed() const { return toolbarAllowed_; }
    ToolbarInputFilter* toolbarInputFilter() { return &toolbarInputFilter_; }
    QObject* toolbarPointer() { return &toolbarPointer_; }
    QWindow* overlay() const { return overlay_; }
    void showMatching(QWindow* window, int width, int height, const QString& session,
                      std::function<bool()> stillCurrent);
signals:
    void invalidated();
    void operationFailed(const QString& message);
    void resized();
    void exposureChanged(bool shown);
private:
    VideoViewportController& viewport_;
    ForegroundQuery foregroundQuery_;
    MainForegroundQuery mainForegroundQuery_;
    QPointer<QWindow> overlay_, toolbarWindow_, mainWindow_;
    ToolbarInputFilter toolbarInputFilter_;
    ToolbarPointerMonitor toolbarPointer_;
    WindowLayerController windowLayers_;
    QElapsedTimer foregroundTime_;
    bool foreground_{true}, panelForeground_{}, desiredOverlayAllowed_{}, toolbarAllowed_{}, visible_{};
    bool embedded_{}, onTop_{};
};
