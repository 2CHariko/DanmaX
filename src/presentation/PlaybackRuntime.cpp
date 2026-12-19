#include "presentation/PlaybackRuntime.h"
#include <QDir>
#include <utility>

PlaybackRuntime::PlaybackRuntime(const QString& dataDirectory, const QString& cache, MediaPlaybackHost& host,
                                 PlaybackCoordinator& coordinator, DanmakuSession& danmaku,
                                 VideoOpenService::Hooks videoHooks, QObject* parent)
    : QObject(parent), coordinator_(coordinator),
      videoOpen_(this, std::move(videoHooks)),
      players_(dataDirectory, this),
      monitor_(this, QDir(cache).filePath("players/vlc")),
      seek_(&monitor_, this),
      media_(dataDirectory, cache, host, coordinator_, this, seek_, &videoOpen_, &players_, &monitor_),
      nowPlaying_(media_, danmaku, coordinator_, monitor_, seek_, videoOpen_, this) {
    connect(&media_, &MediaSession::endRequested, &nowPlaying_, &NowPlayingModel::endPlayback);
    connect(&videoOpen_, &VideoOpenService::playerPathSelected, this, [this](const QString& path) {
        if (!players_.setExecutable(path)) {
            videoOpen_.configureProfile(players_.current()); videoOpen_.cancel(); emit failed(players_.error());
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
        emit activityChanged();
    });
    connect(&videoViewport_, &VideoViewportController::interaction, &presentation_, [this] { presentation_.interact(); });
    connect(&videoViewport_, &VideoViewportController::keyPressed, &presentation_, [this](int key) { presentation_.handleKey(key); });
    connect(&videoViewport_, &VideoViewportController::videoDropped, this, [this](const QString& path) { media_.openVideo(path); });
    connect(&monitor_, &MediaMonitor::ownedPlayerCloseFailed, this, [this](const QString& error) {
        if (monitor_.embeddedBusy()) { videoViewport_.setReleaseStatus(error); emit failed(error); }
    });
    connect(&monitor_, &MediaMonitor::ownedPlayerCloseFailed, this, [this](const QString& error) { emit warning(error); });
    connect(&monitor_, &MediaMonitor::ownedPlayerExited, this, [this](const QString& id) {
        if (media_.boundSession() != id) return;
        if (!media_.active()) {
            media_.playerExited(false); return;
        }
        if (coordinator_.owner() != PlaybackCoordinator::Media) return;
        const bool opening = videoOpen_.pending();
        nowPlaying_.endPlayback();
        media_.playerExited(opening);
    });
    videoOpen_.configureProfile(players_.current());
}
