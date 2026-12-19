#pragma once
#include <QVariantMap>

class DanmakuItem;
class PerformanceMonitor;
class PlaybackRuntime;
class QWindow;
namespace danmaku { class Engine; }

namespace RuntimeDiagnostics {
struct Snapshot {
    QVariantList sessions;
    QString mediaTitle;
    double position;
    double duration;
    bool playing;
    QString status;
    int total;
};
QVariantMap collect(const danmaku::Engine& engine, DanmakuItem* renderer, QWindow* overlay,
                    PerformanceMonitor& performance, const QVariantMap& embedded,
                    double position, quint64 generation, int playbackState);
void writeReport(const QString& path, QVariantMap& metrics, PlaybackRuntime& playback,
                 QWindow* overlay, const QObject& validation, const Snapshot& snapshot);
}
