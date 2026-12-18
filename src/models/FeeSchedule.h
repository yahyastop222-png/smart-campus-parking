#pragma once

#include <optional>
#include <string>
#include <vector>

#include "common/Types.h"
#include "models/Enums.h"
#include "models/Money.h"

namespace scp {

/// One price that applies during a period of time (UC-08 step 4 "effective start/end schedule").
struct Tariff {
    Id id = 0;
    TariffKind kind = TariffKind::VisitorHourly;
    ZoneType zone = ZoneType::Visitor;
    std::optional<PermitPlan> plan;  // set for permit prices only
    Money amount;
    TimePoint effectiveFrom{};
    std::optional<TimePoint> effectiveTo;  // empty means "until replaced"
    std::string label;                     // for example "Standard rate" or "Graduation day"

    bool isEffectiveAt(TimePoint time) const;
};

/// The single source of truth for prices.
///
/// Phase 2 stored hourlyRate on both ParkingLot and VisitorPass and feePaid on
/// DigitalPermit, with no place for the admin-configured price list of UC-08.
/// FeeSchedule answers "what does this cost at this moment?" from the tariffs,
/// which is how a special-event rate (US-11) takes over and then ends by itself.
class FeeSchedule {
public:
    explicit FeeSchedule(std::vector<Tariff> tariffs);

    /// Hourly rate for visitor parking at `time`. Throws NotFoundError if none is configured.
    Money visitorHourlyRate(TimePoint time) const;
    /// Price of a permit for a zone and plan at `time`. Throws NotFoundError if none is configured.
    Money permitPrice(ZoneType zone, PermitPlan plan, TimePoint time) const;

    const std::vector<Tariff>& tariffs() const { return tariffs_; }

private:
    /// Among the matching tariffs in force at `time`, the one that started most recently wins.
    const Tariff* findEffective(TariffKind kind, ZoneType zone, std::optional<PermitPlan> plan, TimePoint time) const;

    std::vector<Tariff> tariffs_;
};

}  // namespace scp
