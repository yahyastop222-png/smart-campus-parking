#include "models/Money.h"

#include <cctype>
#include <cstddef>

#include "common/Errors.h"
#include "common/StringUtil.h"

namespace scp {

namespace {

const std::int64_t kPiastersPerPound = 100;
const std::size_t kMaxWholeDigits = 9;  // keeps every amount far below the int64 limit

std::string wholePartWithSeparators(std::int64_t pounds) {
    const std::string digits = std::to_string(pounds);
    std::string grouped;
    for (std::size_t i = 0; i < digits.size(); ++i) {
        if (i > 0 && (digits.size() - i) % 3 == 0) {
            grouped.push_back(',');
        }
        grouped.push_back(digits[i]);
    }
    return grouped;
}

std::string twoDigits(std::int64_t value) {
    return (value < 10 ? "0" : "") + std::to_string(value);
}

}  // namespace

Money Money::fromPiasters(std::int64_t piasters) {
    return Money(piasters);
}

Money Money::fromEgp(std::int64_t pounds, int piasters) {
    return Money(pounds * kPiastersPerPound + piasters);
}

Money Money::parse(const std::string& text) {
    const std::string cleaned = trim(text);
    if (cleaned.empty()) {
        throw ValidationError("Amount is required.");
    }
    const std::size_t dot = cleaned.find('.');
    const std::string whole = cleaned.substr(0, dot);
    const std::string fraction = dot == std::string::npos ? "" : cleaned.substr(dot + 1);

    const auto allDigits = [](const std::string& part) {
        for (const char c : part) {
            if (std::isdigit(static_cast<unsigned char>(c)) == 0) {
                return false;
            }
        }
        return true;
    };
    if (whole.empty() || whole.size() > kMaxWholeDigits || fraction.size() > 2 || !allDigits(whole) ||
        !allDigits(fraction)) {
        throw ValidationError("'" + cleaned +
                              "' is not a valid amount. Use a non-negative number such as 150 or 12.50.");
    }

    std::int64_t piasters = std::stoll(whole) * kPiastersPerPound;
    if (fraction.size() == 1) {
        piasters += (fraction[0] - '0') * 10;
    } else if (fraction.size() == 2) {
        piasters += std::stoll(fraction);
    }
    return Money(piasters);
}

Money& Money::operator+=(Money other) {
    piasters_ += other.piasters_;
    return *this;
}

Money& Money::operator-=(Money other) {
    piasters_ -= other.piasters_;
    return *this;
}

Money Money::scaled(std::int64_t numerator, std::int64_t denominator) const {
    if (denominator <= 0) {
        throw ValidationError("Money cannot be divided by zero or a negative number.");
    }
    const std::int64_t product = piasters_ * numerator;
    // Round half up for non-negative amounts, which is all the system produces.
    return Money((product + denominator / 2) / denominator);
}

Money Money::percent(int percentValue) const {
    return scaled(percentValue, 100);
}

std::string Money::format() const {
    const bool negative = piasters_ < 0;
    const std::int64_t absolute = negative ? -piasters_ : piasters_;
    return std::string(negative ? "-" : "") + "EGP " + wholePartWithSeparators(absolute / kPiastersPerPound) + "." +
           twoDigits(absolute % kPiastersPerPound);
}

std::string Money::plain() const {
    const bool negative = piasters_ < 0;
    const std::int64_t absolute = negative ? -piasters_ : piasters_;
    return std::string(negative ? "-" : "") + std::to_string(absolute / kPiastersPerPound) + "." +
           twoDigits(absolute % kPiastersPerPound);
}

}  // namespace scp
