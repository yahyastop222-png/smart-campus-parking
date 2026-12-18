#pragma once

#include <chrono>
#include <cstdint>

namespace scp {

/// Database identifier. 0 means "not saved yet".
using Id = std::int64_t;

/// A point in time. All services obtain "now" from a Clock, never directly.
using TimePoint = std::chrono::system_clock::time_point;

using Minutes = std::chrono::minutes;
using Hours = std::chrono::hours;

/// Number of whole days expressed as a duration (C++17 has no std::chrono::days).
inline Hours days(int count) {
    return Hours(24 * count);
}

}  // namespace scp
