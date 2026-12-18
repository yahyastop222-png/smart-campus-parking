#pragma once

#include <string>
#include <utility>
#include <vector>

#include "config/AppConfig.h"
#include "models/DigitalPermit.h"
#include "models/User.h"
#include "repositories/Repositories.h"
#include "services/ParkingSpaceService.h"
#include "services/PaymentService.h"
#include "services/Ports.h"
#include "services/SupportServices.h"

namespace scp {

/// One row of the "choose a permit" screen (UC-02 step 2).
struct PermitOffer {
    ZoneType zone = ZoneType::Student;
    /// True if this member gets the zone without admin review.
    bool automaticApproval = false;
    /// Permits that can still be sold for the zone before it is at capacity.
    int remainingAllocation = 0;
    std::vector<std::pair<PermitPlan, Money>> prices;
};

/// Permit processing, part of UPAM (FR2). Implements UC-02 "Purchase / Renew
/// Digital Permit", activity diagram AD-1 and state diagram STD-1.
class PermitService : public PaymentListener {
public:
    PermitService(PermitRepository& permits, VehicleRepository& vehicles, UserRepository& users,
                  ViolationRepository& violations, TariffRepository& tariffs, ParkingSpaceService& parking,
                  PaymentService& payments, Notifier& notifier, AllowListSynchronizer& allowLists, AuditService& audit,
                  const Clock& clock, const AppConfig& config);

    /// UC-02 step 2: zones, prices and remaining allocation for this member.
    std::vector<PermitOffer> offersFor(Id memberId) const;

    /// UC-02 steps 3-4 (AD-1 "Verify The Data"). The new permit is either
    /// PendingPayment (validated automatically) or held for a Parking Admin.
    /// Throws ValidationError, UnpaidViolationHoldError (4b) or CapacityError (4a).
    DigitalPermit requestPermit(Id memberId, ZoneType zone, PermitPlan plan,
                                const std::vector<std::string>& vehiclePlates);

    /// Use case "Approve permits": the admin decides a held request.
    DigitalPermit approveHeldRequest(Id permitId, const User& admin);
    DigitalPermit rejectHeldRequest(Id permitId, const User& admin, const std::string& reason);
    std::vector<DigitalPermit> heldRequests() const;

    /// UC-02 "Renew Permit": sets the price to pay; the renewal applies when the payment completes.
    DigitalPermit requestRenewal(Id memberId, Id permitId, PermitPlan plan);

    /// US-06: link another registered vehicle to an existing permit.
    DigitalPermit linkVehicle(Id memberId, Id permitId, const std::string& plateNumber);
    DigitalPermit unlinkVehicle(Id memberId, Id permitId, const std::string& plateNumber);

    /// The member's permits still in use that cover this vehicle and no other.
    /// Removing the vehicle ends them, so the Vehicles page warns before it asks.
    std::vector<DigitalPermit> permitsEndedByRemoving(Id memberId, const std::string& plateNumber) const;
    /// The vehicle is leaving the member's account (UC-01, team decision
    /// 2026-12-18). A permit that also covers another car just loses this one; a
    /// permit that covered only this car ends early, and a cash request waiting
    /// for it is withdrawn. Returns the permits that ended.
    std::vector<DigitalPermit> releaseVehicle(Id memberId, const std::string& plateNumber);

    /// The member's permits, after applying any status change that is due.
    std::vector<DigitalPermit> permitsOf(Id memberId);
    DigitalPermit getOwnedPermit(Id memberId, Id permitId);
    /// Throws ValidationError unless the member has an Active permit for `zone` that covers `plateNumber`
    /// (used before a spot is held for a driver from the parking map).
    void requireActivePermitFor(Id memberId, const std::string& plateNumber, ZoneType zone);
    DigitalPermit getPermit(Id permitId) const;

    /// STD-1 time- and fine-driven transitions for one owner: "End Date Reached",
    /// "Violation Flagged" (an overdue fine suspends) and "Fine Paid" (reinstates).
    /// Returns true if any permit changed.
    bool refreshStatusesFor(Id ownerId);
    /// The same for every owner. Returns the number of owners whose permits changed.
    int refreshAllStatuses();

    /// PaymentListener: a completed permit payment activates or renews the permit;
    /// a completed fine payment may lift a suspension.
    void onPaymentCompleted(const Payment& payment) override;

private:
    CampusMember requireMember(Id memberId) const;
    void requireNoUnpaidFines(Id memberId) const;
    void requireOwnVerifiedVehicle(Id memberId, const std::string& plateNumber) const;
    int soldPermitsInZone(ZoneType zone) const;
    int allocationLimit(ZoneType zone) const;
    FeeSchedule feeSchedule() const;

    PermitRepository& permits_;
    VehicleRepository& vehicles_;
    UserRepository& users_;
    ViolationRepository& violations_;
    TariffRepository& tariffs_;
    ParkingSpaceService& parking_;
    PaymentService& payments_;
    Notifier& notifier_;
    AllowListSynchronizer& allowLists_;
    AuditService& audit_;
    const Clock& clock_;
    const AppConfig& config_;
};

}  // namespace scp
