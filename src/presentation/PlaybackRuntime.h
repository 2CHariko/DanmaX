#pragma once
#include "application/VideoOpenService.h"
#include "application/PlaybackCoordinator.h"
#include "application/DanmakuSession.h"
#include "application/MediaSession.h"
#include "application/NowPlayingModel.h"
#include "application/SeekController.h"
#include "infrastructure/ExternalPlayerStore.h"
#include "platform/windows/MediaMonitor.h"
#include "platform/windows/VideoViewportController.h"
#include "platform/windows/PlaybackPresentationController.h"

// The backend, seek controller, sessions and presentation share one lifetime.
// Declaration order keeps their dependencies alive through session teardown.
class PlaybackRuntime final : public QObject {
    Q_OBJECT
public:
    PlaybackRuntime(const QString& data, const QString& cache, MediaPlaybackHost& host,
                    PlaybackCoordinator& coordinator, DanmakuSession& danmaku,
                    VideoOpenService::Hooks hooks, QObject* parent);
    VideoOpenService& videoOpen() { return videoOpen_; }
    ExternalPlayerStore& players() { return players_; }
    VideoViewportController& videoViewport() { return videoViewport_; }
    PlaybackPresentationController& presentation() { return presentation_; }
    MediaMonitor& monitor() { return monitor_; }
    SeekController& seek() { return seek_; }
    MediaSession& media() { return media_; }
    NowPlayingModel& nowPlaying() { return nowPlaying_; }
    const MediaSession& media() const { return media_; }
    bool embedded() const { return media_.active() && monitor_.embedded(media_.boundSession()); }
signals:
    void activityChanged();
    void failed(const QString& message);
    void warning(const QString& message);
private:
    PlaybackCoordinator& coordinator_;
    VideoOpenService videoOpen_;
    ExternalPlayerStore players_;
    VideoViewportController videoViewport_;
    PlaybackPresentationController presentation_;
    MediaMonitor monitor_;
    SeekController seek_;
    MediaSession media_;
    NowPlayingModel nowPlaying_;
};
