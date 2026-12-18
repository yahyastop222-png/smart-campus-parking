#include "models/FeeSchedule.h"

#include <utility>

#include "common/Errors.h"

namespace scp {

bool Tariff::isEffectiveAt(TimePoint time) const {
    return time >= effectiveFrom && (!effectiveTo.has_value() || time < *effectiveTo);
}

FeeSchedule::FeeSchedule(std::vector<Tariff> tariffs) : tariffs_(std::move(tariffs)) {}

const Tariff* FeeSchedule::findEffective(TariffKind kind, ZoneType zone, std::optional<PermitPlan> plan,
                                         TimePoint time) const {
    const Tariff* best = nullptr;
    for (const Tariff& candidate : tariffs_) {
        if (candidate.kind != kind || candidate.zone != zone || candidate.plan != plan ||
            !candidate.isEffectiveAt(time)) {
            continue;
        }
        const bool startsLater = best == nullptr || candidate.effectiveFrom > best->effectiveFrom ||
                                 (candidate.effectiveFrom == best->effectiveFrom && candidate.id > best->id);
        if (startsLater) {
            best = &candidate;
        }
    }
    return best;
}

Money FeeSchedule::visitorHourlyRate(TimePoint time) const {
    const Tariff* tariff = findEffective(TariffKind::VisitorHourly, ZoneType::Visitor, std::nullopt, time);
    if (tariff == nullptr) {
        throw NotFoundError("No visitor hourly rate is configured.");
    }
    return tariff->amount;
}

Money FeeSchedule::permitPrice(ZoneType zone, PermitPlan plan, TimePoint time) const {
    const Tariff* tariff = findEffective(TariffKind::PermitPrice, zone, plan, time);
    if (tariff == nullptr) {
        throw NotFoundError("No price is configured for a " + toLabel(plan) + " permit in the " + toLabel(zone) +
                            " zone.");
    }
    return tariff->amount;
}

}  // namespace scp
