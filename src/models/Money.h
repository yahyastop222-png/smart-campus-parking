#pragma once

#include <cstdint>
#include <string>

namespace scp {

/// An amount of Egyptian pounds stored as a whole number of piasters.
///
/// Phase 2 used `double` for fees and fines. Binary floating point cannot
/// represent 0.10 exactly, so sums drift by fractions of a piaster. Money keeps
/// an exact integer and is the only type used for prices, fees and fines.
class Money {
public:
    Money() = default;

    static Money fromPiasters(std::int64_t piasters);
    static Money fromEgp(std::int64_t pounds, int piasters = 0);

    /// Parses text such as "4000", "12.5" or "12.50". Throws ValidationError if it
    /// is not a non-negative amount with at most two decimals (UC-08 5a).
    static Money parse(const std::string& text);

    std::int64_t piasters() const { return piasters_; }
    bool isZero() const { return piasters_ == 0; }
    bool isPositive() const { return piasters_ > 0; }

    Money operator+(Money other) const { return Money(piasters_ + other.piasters_); }
    Money operator-(Money other) const { return Money(piasters_ - other.piasters_); }
    Money& operator+=(Money other);
    Money& operator-=(Money other);

    /// This amount multiplied by numerator/denominator, rounded to the nearest piaster.
    Money scaled(std::int64_t numerator, std::int64_t denominator) const;
    /// `percent` per cent of this amount.
    Money percent(int percent) const;

    bool operator==(Money other) const { return piasters_ == other.piasters_; }
    bool operator!=(Money other) const { return piasters_ != other.piasters_; }
    bool operator<(Money other) const { return piasters_ < other.piasters_; }
    bool operator<=(Money other) const { return piasters_ <= other.piasters_; }
    bool operator>(Money other) const { return piasters_ > other.piasters_; }
    bool operator>=(Money other) const { return piasters_ >= other.piasters_; }

    /// "EGP 4,000.00"
    std::string format() const;
    /// "4000.00" (for form fields and CSV)
    std::string plain() const;

private:
    explicit Money(std::int64_t piasters) : piasters_(piasters) {}

    std::int64_t piasters_ = 0;
};

}  // namespace scp
