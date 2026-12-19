#include "presentation/OverlayFrameDriver.h"
#include "application/diagnostics/PerformanceMonitor.h"
#include <QQuickWindow>
#include <utility>

OverlayFrameDriver::OverlayFrameDriver(PerformanceMonitor& metrics, std::function<State()> state,
                                       std::function<void()> synchronize, std::function<void()> tick)
    : metrics_(metrics), state_(std::move(state)), tick_(std::move(tick)) {
    maintenance_.setTimerType(Qt::PreciseTimer);
    maintenance_.setInterval(33);
    connect(&maintenance_, &QTimer::timeout, this, [this, synchronize = std::move(synchronize)] {
        synchronize();
        const auto state = state_();
        if (!exposed() || !state.visible || !state.playing) {
            ++metrics_.maintenanceTicks;
            tick_();
        } else if (clock_.isValid() && clock_.elapsed() > 100) {
            // A stalled visible window needs a frame request, never a second animation tick.
            requestFrame();
        }
    });
}

void OverlayFrameDriver::attach(QWindow* window) {
    if (window_) disconnect(window_, nullptr, this, nullptr);
    const auto binding = ++binding_;
    window_ = window;
    auto* quick = qobject_cast<QQuickWindow*>(window);
    if (!quick) return;
    connect(quick, &QQuickWindow::afterAnimating, this, [this] {
        ++metrics_.animationCallbacks;
        const auto state = state_();
        if (state.running && state.visible && exposed() && (state.playing || state.dirty)) {
            if (state.playing) ++metrics_.frameTicks;
            tick_();
        }
    });
    connect(quick, &QQuickWindow::frameSwapped, this, [this, binding] {
        // A queued swap can arrive after disconnect, even on a rebind to the same window.
        if (binding != binding_ || !window_) return;
        ++metrics_.renderedFrames;
        const auto state = state_();
        if (state.running && state.playing && state.visible && window_->isExposed()) requestFrame();
    }, Qt::QueuedConnection);
}

void OverlayFrameDriver::prepare(bool manual) {
    waiting_ = manual && window_ && !window_->isExposed();
    if (auto* quick = qobject_cast<QQuickWindow*>(window_.data())) {
        quick->setPersistentSceneGraph(true);
        quick->setPersistentGraphics(true);
    }
}
void OverlayFrameDriver::start() {
    clock_.start();
    maintenance_.start();
}
void OverlayFrameDriver::stop() {
    maintenance_.stop();
    waiting_ = false;
    clock_.invalidate();
}
void OverlayFrameDriver::release() {
    if (auto* quick = qobject_cast<QQuickWindow*>(window_.data())) {
        quick->setPersistentSceneGraph(false);
        quick->setPersistentGraphics(false);
        quick->hide();
        quick->releaseResources();
    } else if (window_) window_->hide();
}
void OverlayFrameDriver::requestFrame() {
    if (auto* quick = qobject_cast<QQuickWindow*>(window_.data())) quick->update();
}
bool OverlayFrameDriver::exposed() const {
    return window_ && window_->isVisible() && window_->isExposed();
}
std::optional<double> OverlayFrameDriver::elapsedSeconds() {
    // The first exposed frame owns time zero. Subsequent hides still advance.
    if (waiting_ && !exposed()) {
        clock_.restart();
        return std::nullopt;
    }
    const double elapsed = waiting_ ? 0 : clock_.nsecsElapsed() * 1e-9;
    waiting_ = false;
    clock_.restart();
    return elapsed;
}
