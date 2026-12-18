#pragma once

#include <memory>
#include <string>

#include "common/Types.h"
#include "models/Money.h"

namespace scp {

/// A rule for turning "time parked" into a fee (STRATEGY pattern).
/// <<include>> Calculate parking fee in UC-06.
///
/// OPEN/CLOSED: Phase 2 had one fixed calculateDurationFee() inside
/// VisitorPass. Each rule is now its own small class, and a new rule (for
/// example a daily maximum) is added as another class without editing the
/// existing ones or VisitorPass.
class FeeStrategy {
public:
    virtual ~FeeStrategy() = default;
    virtual Money calculate(Minutes parked, Money hourlyRate) const = 0;
    /// One line for the screen and the receipt, for example "2 h 00 min at EGP 10.00 per hour".
    virtual std::string describe(Minutes parked, Money hourlyRate) const = 0;
};

/// US-08 "I only pay for the exact time I parked": the hourly rate, charged per minute.
class ProRataHourlyFee : public FeeStrategy {
public:
    Money calculate(Minutes parked, Money hourlyRate) const override;
    std::string describe(Minutes parked, Money hourlyRate) const override;
};

/// UC-06 5a "Grace Period": free if the stay is within the grace period,
/// otherwise the wrapped strategy decides (DECORATOR around another FeeStrategy).
class GracePeriodFee : public FeeStrategy {
public:
    GracePeriodFee(std::unique_ptr<FeeStrategy> inner, int graceMinutes);
    Money calculate(Minutes parked, Money hourlyRate) const override;
    std::string describe(Minutes parked, Money hourlyRate) const override;

private:
    std::unique_ptr<FeeStrategy> inner_;
    int graceMinutes_;
};

/// UC-06 5a "Host-Validated Free Pass": a faculty or staff host covers the visit.
class HostSponsoredFee : public FeeStrategy {
public:
    Money calculate(Minutes parked, Money hourlyRate) const override;
    std::string describe(Minutes parked, Money hourlyRate) const override;
};

}  // namespace scp
