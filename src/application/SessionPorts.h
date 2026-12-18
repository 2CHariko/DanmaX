#pragma once
#include "application/PlaybackCoordinator.h"
#include "core/DanmakuEngine.h"
#include "infrastructure/MediaPlaybackBackend.h"

class StandalonePlayback {
  public:
    virtual ~StandalonePlayback() = default;
    virtual bool loading() const = 0;
    virtual int loadProgress() const = 0;
    virtual QString status() const = 0;
    virtual bool running() const = 0;
    virtual bool playing() const = 0;
    virtual bool completed() const = 0;
    virtual double position() const = 0;
    virtual double duration() const = 0;
    virtual QString mediaTitle() const = 0;
    virtual bool targetSessionConnected() const = 0;
    virtual void start(bool manual) = 0;
    virtual void stop() = 0;
    virtual void togglePause() = 0;
    virtual void seek(double position) = 0;
    virtual void unloadDanmaku() = 0;
    virtual void resetPlayback(bool unloadSource) = 0;
    virtual void handoff(PlaybackCoordinator::Owner owner) = 0;
    virtual void commitStandalone(danmaku::Dataset data, const QString& title, const QString& file) = 0;
};

class MediaPlaybackHost {
  public:
    virtual ~MediaPlaybackHost() = default;
    virtual void handoff(PlaybackCoordinator::Owner owner) = 0;
    virtual void bindMedia(const QString& id) = 0;
    virtual void presentMedia(std::vector<danmaku::Item> items, const QString& title, MediaSample sample) = 0;
    virtual void clearMediaItems() = 0;
    virtual bool closingApplication() const = 0;
    virtual bool targetSessionConnected() const = 0;
    virtual quint64 mediaGeneration() const = 0;
};
