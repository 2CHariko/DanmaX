#pragma once
#include "core/MediaClock.h"
#include "core/TimelinePolicy.h"

namespace danmaku {
// Keep the observation watermark across disconnects so delayed samples cannot revive a stale session.
class MediaTimeline {
  public:
    bool acceptObservation(double observedAt, double now) {
        if (observedAt <= observedAt_ || !TimelinePolicy::fresh(now - observedAt)) return false;
        observedAt_ = observedAt;
        return true;
    }
    bool synchronize(double position, double rate, bool playing, double now, bool changed) {
        connected_ = true;
        return clock_.synchronize(position, rate, playing, observedAt_, now, changed);
    }
    bool connected() const { return connected_; }
    void disconnect(double now) {
        clock_.freeze(now);
        connected_ = false;
    }
    bool expire(double now) {
        if (!connected_ || now - observedAt_ <= TimelinePolicy::maxSampleAge) return false;
        disconnect(now);
        return true;
    }
    double advance(double now, double duration = 0) {
        clock_.advance(now);
        return position(duration);
    }
    double position(double duration = 0) const {
        return duration > 0 ? std::min(clock_.position(), duration) : clock_.position();
    }
    double takeMotion() { return clock_.takeMotion(); }
  private:
    MediaClock clock_;
    double observedAt_{};
    bool connected_{};
};
}
