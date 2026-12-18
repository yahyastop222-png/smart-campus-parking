#pragma once

#include <chrono>

#include "services/Ports.h"

namespace scp {

/// Settings key under which the simulated clock offset is remembered between runs.
inline const char* const kClockOffsetSetting = "simulated_clock_offset_seconds";

/// The real time of the computer.
class SystemClock : public Clock {
public:
    TimePoint now() const override { return std::chrono::system_clock::now(); }
};

/// Real time plus an adjustable offset. The simulator page uses it to jump
/// forward ("the visitor parked for two hours", "30 days later") so that
/// time-based rules can be demonstrated without waiting.
class AdjustableClock : public Clock {
public:
    TimePoint now() const override { return std::chrono::system_clock::now() + offset_; }

    std::chrono::seconds offset() const { return offset_; }
    void setOffset(std::chrono::seconds offset) { offset_ = offset; }
    void advance(std::chrono::seconds amount) { offset_ += amount; }
    void reset() { offset_ = std::chrono::seconds(0); }

private:
    std::chrono::seconds offset_{0};
};

}  // namespace scp
