#pragma once
#include "application/playback/MediaConnection.h"
#include "core/MediaTimeline.h"
#include <QTimer>
#include <functional>
#include <optional>

class PlaybackRuntime;
class PlaybackCoordinator;

class MediaSampling final : public QObject {
    Q_OBJECT
public:
    struct Context {
        QString session;
        bool tracking;
        bool presenting;
        bool stopped;
    };
    struct Projection {
        enum State { Invalid, Waiting, Stopped, Playing, Paused } state{Invalid};
        std::optional<double> position;
        bool reset{};
    };
    MediaSampling(PlaybackRuntime& playback, PlaybackCoordinator& coordinator, std::function<Context()> context);
    void select(const QString& session, bool force, bool reset = false);
    void resetTimeline();
    quint64 generation() const { return connection_.generation(); }
    bool connected() const { return connection_.connected(); }
    bool fresh() const;
    std::optional<Projection> observe(const MediaSample& sample);
    bool synchronized() const { return timeline_.connected(); }
    double advance(double now, double duration = 0) { return timeline_.advance(now, duration); }
    double takeMotion() { return timeline_.takeMotion(); }
    std::optional<double> expireTimeline(double now);
signals:
    void healthChanged(bool connected);
    void cleanupRequested();
private:
    void expireConnection();
    void scheduleCleanup();
    PlaybackRuntime& playback_;
    PlaybackCoordinator& coordinator_;
    std::function<Context()> context_;
    MediaConnection connection_;
    danmaku::MediaTimeline timeline_;
    QString identity_;
    QTimer expiration_, cleanup_;
    bool cleared_{};
};
