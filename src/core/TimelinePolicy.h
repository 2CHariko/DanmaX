#pragma once

namespace danmaku {
struct TimelinePolicy {
    static constexpr double maxSampleAge = 2.5;
    static constexpr bool fresh(double age) noexcept {
        return age >= 0 && age <= maxSampleAge;
    }
    // A negative result keeps the zero-time comment pending until the offset expires.
    static constexpr double sourceTime(double position, double offset, bool manual) noexcept {
        return manual ? position : position + offset;
    }
};
}
