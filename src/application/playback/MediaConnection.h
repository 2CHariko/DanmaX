#pragma once
#include "core/TimelinePolicy.h"
#include "infrastructure/MediaPlaybackBackend.h"

// Session health is tracked even with no XML loaded. The animation cursor
// can independently replay the latest sample after a source replacement.
class MediaConnection {
  public:
    bool accepts(const MediaSample& sample, const QString& session, double now) const {
        return !session.isEmpty() && sample.id == session && sample.generation == generation_
            && sample.observedAt > observed_ && danmaku::TimelinePolicy::fresh(now - sample.observedAt);
    }
    bool observe(const MediaSample& sample) {
        observed_ = sample.observedAt;
        const bool previous = connected_;
        connected_ = sample.usableTimeline();
        return previous != connected_;
    }
    bool expire(double now) {
        if (!connected_ || now - observed_ <= danmaku::TimelinePolicy::maxSampleAge) return false;
        connected_ = false;
        return true;
    }
    void select(quint64 generation) {
        if (generation != generation_) reset();
        generation_ = generation;
    }
    void reset() { connected_ = false; observed_ = 0; }
    bool connected() const { return connected_; }
    bool fresh(double now) const { return connected_ && danmaku::TimelinePolicy::fresh(now - observed_); }
    quint64 generation() const { return generation_; }
  private:
    quint64 generation_{};
    double observed_{};
    bool connected_{};
};
