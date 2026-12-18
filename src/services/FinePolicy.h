#pragma once

#include <memory>

#include "models/Money.h"
#include "models/Records.h"

namespace scp {

/// Decides the fine for a violation (AD-4 "Determine Fine From Rulebook",
/// SD-5 "calculatePenalty(violationType, history)").
///
/// Phase 2 had Violation.calculateFine(ruleCode): the ticket contained the
/// price list. The policy is now separate (Single Responsibility), the amounts
/// are data edited by the admin, and the way history affects the amount can be
/// swapped without touching Violation or ViolationService (Open/Closed).
class FinePolicy {
public:
    virtual ~FinePolicy() = default;
    /// `priorOffences` is the number of earlier confirmed violations by the same owner.
    virtual Money fineFor(const ViolationRule& rule, int priorOffences) const = 0;
};

/// The base amount from the rulebook, whatever the history.
class RulebookFinePolicy : public FinePolicy {
public:
    Money fineFor(const ViolationRule& rule, int priorOffences) const override;
};

/// Adds a percentage for every earlier offence, up to a cap (DECORATOR around another FinePolicy).
class RepeatOffenderFinePolicy : public FinePolicy {
public:
    RepeatOffenderFinePolicy(std::unique_ptr<FinePolicy> base, int surchargePercentPerOffence, int capPercent);
    Money fineFor(const ViolationRule& rule, int priorOffences) const override;

private:
    std::unique_ptr<FinePolicy> base_;
    int surchargePercentPerOffence_;
    int capPercent_;
};

}  // namespace scp
