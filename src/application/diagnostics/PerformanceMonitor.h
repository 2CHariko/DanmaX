#pragma once
#include <QElapsedTimer>
#include <QVariantMap>
#include <array>
#include <vector>
#include <algorithm>

// GUI-thread counters. Lifetime totals survive playback changes.
class PerformanceMonitor {
  public:
    PerformanceMonitor() { metricsTime_.start(); }
    int frames{};
    double engineMs{}, snapshotMs{};
    quint64 renderedFrames{};
    quint64 animationCallbacks{}, mediaSamples{}, sampleResets{}, frameTicks{}, maintenanceTicks{};
    void resetWindow() {
        size_ = next_ = 0;
        frames = 0;
        engineMs = snapshotMs = 0;
    }
    void recordInterval(double seconds) {
        if (!(seconds > 0 && seconds < 5)) return;
        frameTimes_[next_] = seconds * 1000;
        next_ = (next_ + 1) % frameTimes_.size();
        size_ = std::min(size_ + 1, frameTimes_.size());
    }
    void collect(QVariantMap& metrics) {
        const double interval = metricsTime_.nsecsElapsed() * 1e-9;
        metricsTime_.restart();
        metrics["updatesPerSecond"] = interval > 0 ? frames / interval : 0;
        metrics["presentedPerSecond"] = interval > 0 ? (renderedFrames - lastMetricsRenderedFrames_) / interval : 0;
        lastMetricsRenderedFrames_ = renderedFrames;
        metrics["presentedFrames"] = static_cast<qulonglong>(renderedFrames);
        metrics["animationCallbacks"] = static_cast<qulonglong>(animationCallbacks);
        metrics["mediaSamples"] = static_cast<qulonglong>(mediaSamples);
        metrics["sampleResets"] = static_cast<qulonglong>(sampleResets);
        metrics["frameTicks"] = static_cast<qulonglong>(frameTicks);
        metrics["maintenanceTicks"] = static_cast<qulonglong>(maintenanceTicks);
        metrics["engineMeanMs"] = frames ? engineMs / frames : 0;
        metrics["snapshotMeanMs"] = frames ? snapshotMs / frames : 0;
        engineMs = snapshotMs = 0;
        frames = 0;
        std::vector<double> sorted(frameTimes_.begin(), frameTimes_.begin() + size_);
        std::sort(sorted.begin(), sorted.end());
        if (!sorted.empty()) {
            metrics["p95Ms"] = sorted[static_cast<std::size_t>((sorted.size() - 1) * 0.95)];
            metrics["p99Ms"] = sorted[static_cast<std::size_t>((sorted.size() - 1) * 0.99)];
        }
    }
  private:
    QElapsedTimer metricsTime_;
    quint64 lastMetricsRenderedFrames_{};
    std::array<double, 3600> frameTimes_{};
    std::size_t size_{}, next_{};
};
