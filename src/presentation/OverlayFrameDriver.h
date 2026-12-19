#pragma once
#include <QElapsedTimer>
#include <QPointer>
#include <QTimer>
#include <QWindow>
#include <functional>
#include <optional>

class PerformanceMonitor;

// GUI-thread owner of the overlay frame loop. No clock is advanced by frameSwapped.
class OverlayFrameDriver final : public QObject {
public:
    struct State { bool running, playing, visible, dirty; };
    OverlayFrameDriver(PerformanceMonitor& metrics, std::function<State()> state,
                       std::function<void()> synchronize, std::function<void()> tick);
    void attach(QWindow* window);
    void prepare(bool manual);
    void start();
    void stop();
    void release();
    void requestFrame();
    bool exposed() const;
    std::optional<double> elapsedSeconds();
    void restart() { clock_.restart(); }
private:
    PerformanceMonitor& metrics_;
    std::function<State()> state_;
    std::function<void()> tick_;
    QPointer<QWindow> window_;
    QElapsedTimer clock_;
    QTimer maintenance_;
    quint64 binding_{};
    bool waiting_{};
};
