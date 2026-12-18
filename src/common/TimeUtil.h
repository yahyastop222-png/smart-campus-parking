#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "common/Types.h"

namespace scp {

std::int64_t toEpochSeconds(TimePoint time);
TimePoint fromEpochSeconds(std::int64_t seconds);

/// "2026-12-17 18:40" in local time.
std::string formatDateTime(TimePoint time);
/// "2026-12-17" in local time.
std::string formatDate(TimePoint time);
/// "2 h 05 min".
std::string formatDuration(Minutes duration);
/// Value for an HTML <input type="datetime-local">: "2026-12-17T18:40".
std::string toDateTimeInputValue(TimePoint time);

/// Parses "YYYY-MM-DDTHH:MM" (HTML datetime-local) as local time.
std::optional<TimePoint> parseDateTimeInput(const std::string& text);
/// Parses "YYYY-MM-DD" as local midnight.
std::optional<TimePoint> parseDateInput(const std::string& text);

/// Hour of the day (0-23) in local time, used by the busy-hours report.
int localHourOf(TimePoint time);

/// Whole minutes between two instants (never negative).
Minutes minutesBetween(TimePoint from, TimePoint to);

}  // namespace scp
