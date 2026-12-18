#include "common/TimeUtil.h"

#include <cctype>
#include <cstdio>
#include <ctime>

namespace scp {

namespace {

/// Thread-safe local time conversion that works on both MSVC and POSIX.
std::tm toLocalTm(TimePoint time) {
    const std::time_t seconds = std::chrono::system_clock::to_time_t(time);
    std::tm result{};
#ifdef _WIN32
    localtime_s(&result, &seconds);
#else
    localtime_r(&seconds, &result);
#endif
    return result;
}

std::string formatWith(TimePoint time, const char* pattern) {
    const std::tm local = toLocalTm(time);
    char buffer[32];
    const std::size_t written = std::strftime(buffer, sizeof(buffer), pattern, &local);
    return std::string(buffer, written);
}

/// Reads exactly `length` digits starting at `offset`; returns -1 on any other character.
int readNumber(const std::string& text, std::size_t offset, std::size_t length) {
    if (offset + length > text.size()) {
        return -1;
    }
    int value = 0;
    for (std::size_t i = offset; i < offset + length; ++i) {
        if (std::isdigit(static_cast<unsigned char>(text[i])) == 0) {
            return -1;
        }
        value = value * 10 + (text[i] - '0');
    }
    return value;
}

std::optional<TimePoint> buildLocalTime(int year, int month, int day, int hour, int minute) {
    if (year < 1970 || month < 1 || month > 12 || day < 1 || day > 31 || hour < 0 || hour > 23 || minute < 0 ||
        minute > 59) {
        return std::nullopt;
    }
    std::tm local{};
    local.tm_year = year - 1900;
    local.tm_mon = month - 1;
    local.tm_mday = day;
    local.tm_hour = hour;
    local.tm_min = minute;
    local.tm_isdst = -1;  // let the C library decide
    const std::time_t seconds = std::mktime(&local);
    if (seconds == static_cast<std::time_t>(-1)) {
        return std::nullopt;
    }
    return std::chrono::system_clock::from_time_t(seconds);
}

}  // namespace

std::int64_t toEpochSeconds(TimePoint time) {
    return std::chrono::duration_cast<std::chrono::seconds>(time.time_since_epoch()).count();
}

TimePoint fromEpochSeconds(std::int64_t seconds) {
    return TimePoint(std::chrono::seconds(seconds));
}

std::string formatDateTime(TimePoint time) {
    return formatWith(time, "%Y-%m-%d %H:%M");
}

std::string formatDate(TimePoint time) {
    return formatWith(time, "%Y-%m-%d");
}

std::string toDateTimeInputValue(TimePoint time) {
    return formatWith(time, "%Y-%m-%dT%H:%M");
}

std::string formatDuration(Minutes duration) {
    const long long total = duration.count() < 0 ? 0 : static_cast<long long>(duration.count());
    const long long hours = total / 60;
    const long long minutes = total % 60;
    char buffer[48];
    if (hours > 0) {
        std::snprintf(buffer, sizeof(buffer), "%lld h %02lld min", hours, minutes);
    } else {
        std::snprintf(buffer, sizeof(buffer), "%lld min", minutes);
    }
    return buffer;
}

std::optional<TimePoint> parseDateTimeInput(const std::string& text) {
    // Expected layout: YYYY-MM-DDTHH:MM (16 characters; seconds are ignored if present)
    if (text.size() < 16 || text[4] != '-' || text[7] != '-' || (text[10] != 'T' && text[10] != ' ') ||
        text[13] != ':') {
        return std::nullopt;
    }
    return buildLocalTime(readNumber(text, 0, 4), readNumber(text, 5, 2), readNumber(text, 8, 2),
                          readNumber(text, 11, 2), readNumber(text, 14, 2));
}

std::optional<TimePoint> parseDateInput(const std::string& text) {
    if (text.size() != 10 || text[4] != '-' || text[7] != '-') {
        return std::nullopt;
    }
    return buildLocalTime(readNumber(text, 0, 4), readNumber(text, 5, 2), readNumber(text, 8, 2), 0, 0);
}

int localHourOf(TimePoint time) {
    return toLocalTm(time).tm_hour;
}

Minutes minutesBetween(TimePoint from, TimePoint to) {
    if (to <= from) {
        return Minutes(0);
    }
    return std::chrono::duration_cast<Minutes>(to - from);
}

}  // namespace scp
