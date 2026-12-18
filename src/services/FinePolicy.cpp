#include "services/FinePolicy.h"

#include <algorithm>
#include <utility>

namespace scp {

Money RulebookFinePolicy::fineFor(const ViolationRule& rule, int /*priorOffences*/) const {
    return rule.baseFine;
}

RepeatOffenderFinePolicy::RepeatOffenderFinePolicy(std::unique_ptr<FinePolicy> base, int surchargePercentPerOffence,
                                                   int capPercent)
    : base_(std::move(base)), surchargePercentPerOffence_(surchargePercentPerOffence), capPercent_(capPercent) {}

Money RepeatOffenderFinePolicy::fineFor(const ViolationRule& rule, int priorOffences) const {
    const Money baseFine = base_->fineFor(rule, priorOffences);
    const int surchargePercent = std::min(capPercent_, std::max(0, priorOffences) * surchargePercentPerOffence_);
    return baseFine + baseFine.percent(surchargePercent);
}

}  // namespace scp
