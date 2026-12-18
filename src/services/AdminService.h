#pragma once

#include <optional>
#include <string>
#include <vector>

#include "models/FeeSchedule.h"
#include "models/ParkingLot.h"
#include "models/Records.h"
#include "models/User.h"
#include "repositories/Repositories.h"
#include "services/ParkingSpaceService.h"
#include "services/Ports.h"
#include "services/SupportServices.h"

namespace scp {

/// What the admin typed for a new price (UC-08 steps 3-4). Text fields are
/// validated by the service, so bad input never reaches the model (5a).
struct TariffInput {
    TariffKind kind = TariffKind::VisitorHourly;
    ZoneType zone = ZoneType::Visitor;
    std::optional<PermitPlan> plan;
    std::string amountText;
    std::optional<TimePoint> effectiveFrom;  // empty means "from now"
    std::optional<TimePoint> effectiveTo;    // empty means "until replaced"
    std::string label;
};

/// Result of a capacity change, with the warning of UC-08 5b when it applies.
struct CapacityChange {
    ParkingLot lot;
    std::string warning;
};

/// Implements UC-08 "Update Parking Fees / Lot Capacity" (US-11). Every change is audited.
class AdminService {
public:
    AdminService(TariffRepository& tariffs, ViolationRuleRepository& rules, ParkingLotRepository& lots,
                 ParkingSpaceService& parking, AuditService& audit, const Clock& clock);

    /// The current price list (all tariffs, newest first).
    std::vector<Tariff> tariffs() const;
    FeeSchedule feeSchedule() const;

    /// UC-08 steps 3-6 for fees. Throws ValidationError (5a).
    Tariff addTariff(const User& admin, const TariffInput& input);

    /// UC-08 steps 3-6 for capacity. Throws ValidationError (5a); reports 5b as a warning.
    CapacityChange updateLotCapacity(const User& admin, Id lotId, const std::string& capacityText);

    /// Changes the base fine of a rule in the rulebook.
    ViolationRule updateFineRule(const User& admin, const std::string& ruleCode, const std::string& amountText);

    /// STD-2 "Maintenance Needed" / "Maintenance Done".
    void setSpotOutOfService(const User& admin, Id lotId, Id spotId, bool outOfService);

private:
    static void requireAdmin(const User& user);

    TariffRepository& tariffs_;
    ViolationRuleRepository& rules_;
    ParkingLotRepository& lots_;
    ParkingSpaceService& parking_;
    AuditService& audit_;
    const Clock& clock_;
};

}  // namespace scp
