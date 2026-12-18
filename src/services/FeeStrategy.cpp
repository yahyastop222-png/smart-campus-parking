#include "services/FeeStrategy.h"

#include <utility>

#include "common/TimeUtil.h"

namespace scp {

namespace {
const int kMinutesPerHour = 60;
}  // namespace

Money ProRataHourlyFee::calculate(Minutes parked, Money hourlyRate) const {
    const long long minutes = parked.count() < 0 ? 0 : static_cast<long long>(parked.count());
    return hourlyRate.scaled(minutes, kMinutesPerHour);
}

std::string ProRataHourlyFee::describe(Minutes parked, Money hourlyRate) const {
    return formatDuration(parked) + " at " + hourlyRate.format() + " per hour";
}

GracePeriodFee::GracePeriodFee(std::unique_ptr<FeeStrategy> inner, int graceMinutes)
    : inner_(std::move(inner)), graceMinutes_(graceMinutes) {}

Money GracePeriodFee::calculate(Minutes parked, Money hourlyRate) const {
    if (parked.count() <= graceMinutes_) {
        return Money();
    }
    return inner_->calculate(parked, hourlyRate);
}

std::string GracePeriodFee::describe(Minutes parked, Money hourlyRate) const {
    if (parked.count() <= graceMinutes_) {
        return formatDuration(parked) + ", within the " + std::to_string(graceMinutes_) +
               "-minute grace period: no charge";
    }
    return inner_->describe(parked, hourlyRate);
}

Money HostSponsoredFee::calculate(Minutes /*parked*/, Money /*hourlyRate*/) const {
    return Money();
}

std::string HostSponsoredFee::describe(Minutes parked, Money /*hourlyRate*/) const {
    return formatDuration(parked) + ", sponsored by your campus host: no charge";
}

}  // namespace scp
