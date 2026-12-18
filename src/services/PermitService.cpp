#include "services/PermitService.h"

#include <algorithm>
#include <cstddef>
#include <initializer_list>
#include <set>

#include "common/Errors.h"
#include "common/StringUtil.h"
#include "common/TimeUtil.h"
#include "common/Token.h"

namespace scp {

namespace {

/// A permit that still takes up part of the zone's allocation.
bool countsAgainstAllocation(PermitStatus status) {
    return status == PermitStatus::Active || status == PermitStatus::Suspended ||
           status == PermitStatus::PendingPayment || status == PermitStatus::PendingValidation;
}

}  // namespace

PermitService::PermitService(PermitRepository& permits, VehicleRepository& vehicles, UserRepository& users,
                             ViolationRepository& violations, TariffRepository& tariffs, ParkingSpaceService& parking,
                             PaymentService& payments, Notifier& notifier, AllowListSynchronizer& allowLists,
                             AuditService& audit, const Clock& clock, const AppConfig& config)
    : permits_(permits),
      vehicles_(vehicles),
      users_(users),
      violations_(violations),
      tariffs_(tariffs),
      parking_(parking),
      payments_(payments),
      notifier_(notifier),
      allowLists_(allowLists),
      audit_(audit),
      clock_(clock),
      config_(config) {}

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

FeeSchedule PermitService::feeSchedule() const {
    return FeeSchedule(tariffs_.findAll());
}

CampusMember PermitService::requireMember(Id memberId) const {
    std::optional<CampusMember> member = users_.findMemberById(memberId);
    if (!member.has_value()) {
        throw AuthorizationError("Only students, faculty and staff can hold permits.");
    }
    return *member;
}

void PermitService::requireNoUnpaidFines(Id memberId) const {
    int unpaid = 0;
    for (const Violation& violation : violations_.findByOwner(memberId)) {
        if (violation.status() == ViolationStatus::Unpaid) {
            ++unpaid;
        }
    }
    if (unpaid > 0) {
        // UC-02 4b
        throw UnpaidViolationHoldError(
            "You have " + std::to_string(unpaid) +
            " unpaid ticket(s). Settle them under Tickets before buying or renewing a permit.");
    }
}

void PermitService::requireOwnVerifiedVehicle(Id memberId, const std::string& plateNumber) const {
    const std::string plate = normalizePlate(plateNumber);
    const std::optional<Vehicle> vehicle = vehicles_.findByPlate(plate);
    if (!vehicle.has_value() || vehicle->ownerId() != memberId) {
        throw ValidationError("Vehicle " + plate + " is not registered to your account.");
    }
    if (!vehicle->isVerified()) {
        throw ValidationError("Vehicle " + plate + " has not been verified yet.");
    }
}

int PermitService::soldPermitsInZone(ZoneType zone) const {
    const std::vector<DigitalPermit> all = permits_.findAll();
    return static_cast<int>(std::count_if(all.begin(), all.end(), [zone](const DigitalPermit& permit) {
        return permit.zone() == zone && countsAgainstAllocation(permit.status());
    }));
}

int PermitService::allocationLimit(ZoneType zone) const {
    return parking_.capacityOfZone(zone) * config_.permitAllocationPercent / 100;
}

// ---------------------------------------------------------------------------
// UC-02: purchase
// ---------------------------------------------------------------------------

std::vector<PermitOffer> PermitService::offersFor(Id memberId) const {
    const CampusMember member = requireMember(memberId);
    const FeeSchedule schedule = feeSchedule();
    const TimePoint now = clock_.now();

    std::vector<PermitOffer> offers;
    for (const ZoneType zone : {ZoneType::Student, ZoneType::Staff, ZoneType::Accessible}) {
        PermitOffer offer;
        offer.zone = zone;
        offer.automaticApproval = zone == member.homeZone();
        offer.remainingAllocation = std::max(0, allocationLimit(zone) - soldPermitsInZone(zone));
        for (const PermitPlan plan : allValues<PermitPlan>()) {
            offer.prices.emplace_back(plan, schedule.permitPrice(zone, plan, now));
        }
        offers.push_back(offer);
    }
    return offers;
}

DigitalPermit PermitService::requestPermit(Id memberId, ZoneType zone, PermitPlan plan,
                                           const std::vector<std::string>& vehiclePlates) {
    const CampusMember member = requireMember(memberId);
    if (zone == ZoneType::Visitor) {
        throw ValidationError("Visitor parking does not use permits. Visitors request a one-time pass instead.");
    }
    if (vehiclePlates.empty()) {
        throw ValidationError("Select at least one registered vehicle for the permit.");
    }
    for (const std::string& plate : vehiclePlates) {
        requireOwnVerifiedVehicle(memberId, plate);
    }
    requireNoUnpaidFines(memberId);  // 4b

    for (const DigitalPermit& existing : permits_.findByOwner(memberId)) {
        if (existing.zone() == zone && countsAgainstAllocation(existing.status())) {
            throw ValidationError("You already have a " + toLabel(zone) + "-zone permit (" +
                                  toLabel(existing.status()) + "). Renew it instead of buying another.");
        }
    }

    if (soldPermitsInZone(zone) >= allocationLimit(zone)) {
        // 4a: tell the user which other zones still have room.
        std::vector<std::string> alternatives;
        for (const ZoneType other : {ZoneType::Student, ZoneType::Staff, ZoneType::Accessible}) {
            if (other != zone && soldPermitsInZone(other) < allocationLimit(other)) {
                alternatives.push_back(toLabel(other));
            }
        }
        throw CapacityError("The " + toLabel(zone) + " zone has no permits left." +
                            (alternatives.empty() ? std::string(" No other zone has room at the moment.")
                                                  : " Zones with room: " + join(alternatives, ", ") + "."));
    }

    const TimePoint now = clock_.now();
    DigitalPermit permit =
        DigitalPermit::createRequest(memberId, zone, plan, vehiclePlates, "DP-" + randomToken(kQrTokenBytes), now);

    if (zone == member.homeZone()) {
        // Validated automatically: straight to PendingPayment.
        permit.approve(feeSchedule().permitPrice(zone, plan, now));
        permits_.add(permit);
        notifier_.notifyUser(memberId, "Permit request approved",
                             permit.passTitle() + " is ready for payment: " + permit.amountDue().format() + ".",
                             "/member/permits");
    } else {
        // The system cannot clear this by itself: a Parking Admin decides.
        permit.holdForReview("Requested the " + toLabel(zone) + " zone as " + toLabel(member.category()) +
                             "; needs Parking Admin approval.");
        permits_.add(permit);
        notifier_.notifyRole(UserRole::ParkingAdmin, "Permit request needs review",
                             member.name() + " requested a " + permit.passTitle() + ".", "/admin/permits");
        notifier_.notifyUser(memberId, "Permit request under review",
                             "Your request for a " + permit.passTitle() + " was sent to the Parking Admin.",
                             "/member/permits");
    }
    return permit;
}

DigitalPermit PermitService::approveHeldRequest(Id permitId, const User& admin) {
    DigitalPermit permit = getPermit(permitId);
    permit.approve(feeSchedule().permitPrice(permit.zone(), permit.plan(), clock_.now()));
    permits_.update(permit);
    audit_.record(admin, "Approved permit request",
                  "Permit #" + std::to_string(permit.id()) + ", " + permit.passTitle());
    notifier_.notifyUser(permit.ownerId(), "Permit request approved",
                         permit.passTitle() + " is ready for payment: " + permit.amountDue().format() + ".",
                         "/member/permits");
    return permit;
}

DigitalPermit PermitService::rejectHeldRequest(Id permitId, const User& admin, const std::string& reason) {
    if (trim(reason).empty()) {
        throw ValidationError("Give the member a reason for the rejection.");
    }
    DigitalPermit permit = getPermit(permitId);
    permit.reject(trim(reason));
    permits_.update(permit);
    audit_.record(admin, "Rejected permit request", "Permit #" + std::to_string(permit.id()) + ": " + trim(reason));
    notifier_.notifyUser(permit.ownerId(), "Permit request rejected", permit.passTitle() + ": " + trim(reason),
                         "/member/permits");
    return permit;
}

std::vector<DigitalPermit> PermitService::heldRequests() const {
    std::vector<DigitalPermit> held;
    for (const DigitalPermit& permit : permits_.findAll()) {
        if (permit.status() == PermitStatus::PendingValidation && permit.isHeldForReview()) {
            held.push_back(permit);
        }
    }
    return held;
}

// ---------------------------------------------------------------------------
// UC-02: renewal, US-06: vehicles
// ---------------------------------------------------------------------------

DigitalPermit PermitService::requestRenewal(Id memberId, Id permitId, PermitPlan plan) {
    DigitalPermit permit = getOwnedPermit(memberId, permitId);
    requireNoUnpaidFines(memberId);  // 4b
    // A permit can outlive its car (the car was removed, the permit expired). It
    // must not come back to life for a plate that may now belong to someone else.
    for (const std::string& plate : permit.vehiclePlates()) {
        const std::optional<Vehicle> vehicle = vehicles_.findByPlate(plate);
        if (!vehicle.has_value() || vehicle->ownerId() != memberId) {
            throw ValidationError("This permit covers vehicle " + plate +
                                  ", which is no longer registered to your account. Buy a new permit for the "
                                  "vehicle you drive now.");
        }
    }
    permit.requestRenewal(plan, feeSchedule().permitPrice(permit.zone(), plan, clock_.now()));
    permits_.update(permit);
    return permit;
}

DigitalPermit PermitService::linkVehicle(Id memberId, Id permitId, const std::string& plateNumber) {
    DigitalPermit permit = getOwnedPermit(memberId, permitId);
    requireOwnVerifiedVehicle(memberId, plateNumber);
    permit.linkVehicle(plateNumber);
    permits_.update(permit);
    allowLists_.syncAllowLists();
    return permit;
}

DigitalPermit PermitService::unlinkVehicle(Id memberId, Id permitId, const std::string& plateNumber) {
    DigitalPermit permit = getOwnedPermit(memberId, permitId);
    permit.unlinkVehicle(plateNumber);
    permits_.update(permit);
    allowLists_.syncAllowLists();
    return permit;
}

std::vector<DigitalPermit> PermitService::permitsEndedByRemoving(Id memberId, const std::string& plateNumber) const {
    std::vector<DigitalPermit> ending;
    for (const DigitalPermit& permit : permits_.findByPlate(normalizePlate(plateNumber))) {
        const bool inUse = countsAgainstAllocation(permit.status());
        if (permit.ownerId() == memberId && inUse && permit.vehiclePlates().size() == 1) {
            ending.push_back(permit);
        }
    }
    return ending;
}

std::vector<DigitalPermit> PermitService::releaseVehicle(Id memberId, const std::string& plateNumber) {
    const std::string plate = normalizePlate(plateNumber);
    const TimePoint now = clock_.now();
    std::vector<DigitalPermit> ended;
    bool changed = false;

    for (DigitalPermit& permit : permits_.findByPlate(plate)) {
        // A finished permit (Expired, Rejected) keeps its plate as history.
        if (permit.ownerId() != memberId || !countsAgainstAllocation(permit.status())) {
            continue;
        }
        changed = true;
        if (permit.vehiclePlates().size() > 1) {
            permit.unlinkVehicle(plate);  // the permit goes on for the member's other car
            permits_.update(permit);
            continue;
        }
        const bool wasPaidFor = permit.feePaid().isPositive();
        payments_.withdrawPendingCash(PayableType::Permit, permit.id(),
                                      "The permit ended: vehicle " + plate + " was removed from the account.");
        permit.endEarly("Ended on " + formatDate(now) + ": its only vehicle, " + plate + ", was removed.", now);
        permits_.update(permit);
        notifier_.notifyUser(memberId, "Permit ended",
                             permit.passTitle() + " ended because its only vehicle, " + plate +
                                 ", was removed from your account." +
                                 (wasPaidFor ? " The unused time is not refunded automatically: ask the finance "
                                               "office if you want a refund."
                                             : ""),
                             "/member/permits/" + std::to_string(permit.id()));
        ended.push_back(permit);
    }
    if (changed) {
        allowLists_.syncAllowLists();  // the gates forget the plate
    }
    return ended;
}

// ---------------------------------------------------------------------------
// Queries
// ---------------------------------------------------------------------------

std::vector<DigitalPermit> PermitService::permitsOf(Id memberId) {
    refreshStatusesFor(memberId);
    return permits_.findByOwner(memberId);
}

DigitalPermit PermitService::getOwnedPermit(Id memberId, Id permitId) {
    refreshStatusesFor(memberId);
    const DigitalPermit permit = getPermit(permitId);
    if (permit.ownerId() != memberId) {
        throw NotFoundError("Permit #" + std::to_string(permitId) + " was not found in your account.");
    }
    return permit;
}

void PermitService::requireActivePermitFor(Id memberId, const std::string& plateNumber, ZoneType zone) {
    const std::string plate = normalizePlate(plateNumber);
    for (const DigitalPermit& permit : permitsOf(memberId)) {
        if (permit.status() == PermitStatus::Active && permit.zone() == zone && permit.covers(plate)) {
            return;
        }
    }
    throw ValidationError("Vehicle " + plate + " has no active " + toLabel(zone) + "-zone permit.");
}

DigitalPermit PermitService::getPermit(Id permitId) const {
    std::optional<DigitalPermit> permit = permits_.findById(permitId);
    if (!permit.has_value()) {
        throw NotFoundError("Permit #" + std::to_string(permitId) + " was not found.");
    }
    return *permit;
}

// ---------------------------------------------------------------------------
// STD-1: transitions driven by time and by fines
// ---------------------------------------------------------------------------

bool PermitService::refreshStatusesFor(Id ownerId) {
    const TimePoint now = clock_.now();

    std::optional<TimePoint> overdueSince;
    for (const Violation& violation : violations_.findByOwner(ownerId)) {
        if (violation.isOverdue(now) && (!overdueSince.has_value() || violation.dueDate() < *overdueSince)) {
            overdueSince = violation.dueDate();
        }
    }

    bool changed = false;
    for (DigitalPermit& permit : permits_.findByOwner(ownerId)) {
        const PermitStatus before = permit.status();
        const bool running = before == PermitStatus::Active || before == PermitStatus::Suspended;

        if (running && permit.isExpired(now)) {
            permit.expire();  // "End Date Reached"
            notifier_.notifyUser(ownerId, "Permit expired",
                                 permit.passTitle() + " has expired. Renew it to keep gate access.", "/member/permits");
        } else if (before == PermitStatus::Active && overdueSince.has_value()) {
            permit.suspend("an unpaid fine has been overdue since " +
                           formatDate(*overdueSince));  // "Violation Flagged"
            notifier_.notifyUser(ownerId, "Permit suspended",
                                 permit.passTitle() + " is suspended until the overdue fine is paid.",
                                 "/member/tickets");
        } else if (before == PermitStatus::Suspended && !overdueSince.has_value()) {
            permit.reinstate();  // "Fine Paid"
            notifier_.notifyUser(ownerId, "Permit reinstated", permit.passTitle() + " is active again.",
                                 "/member/permits");
        }

        if (permit.status() != before) {
            permits_.update(permit);
            changed = true;
        }
    }
    if (changed) {
        allowLists_.syncAllowLists();
    }
    return changed;
}

int PermitService::refreshAllStatuses() {
    std::set<Id> owners;
    for (const DigitalPermit& permit : permits_.findAll()) {
        owners.insert(permit.ownerId());
    }
    int ownersChanged = 0;
    for (const Id ownerId : owners) {
        if (refreshStatusesFor(ownerId)) {
            ++ownersChanged;
        }
    }
    return ownersChanged;
}

// ---------------------------------------------------------------------------
// PaymentListener
// ---------------------------------------------------------------------------

void PermitService::onPaymentCompleted(const Payment& payment) {
    if (payment.payableType() == PayableType::Permit) {
        DigitalPermit permit = getPermit(payment.payableId());
        permit.markPaid(clock_.now());  // STD-1 "Paid": activates, or applies the renewal
        permits_.update(permit);
        allowLists_.syncAllowLists();  // the gates learn about the new permit for offline use
        notifier_.notifyUser(permit.ownerId(), "Permit active",
                             permit.passTitle() + " is valid until " + formatDate(permit.expiryDate()) +
                                 ". Your backup QR code is on the permit page.",
                             "/member/permits/" + std::to_string(permit.id()));
    } else if (payment.payableType() == PayableType::Violation && payment.payerId().has_value()) {
        // ViolationService has already marked the ticket Paid (it is registered first),
        // so a permit suspended for that fine can be reinstated now.
        refreshStatusesFor(*payment.payerId());
    }
}

}  // namespace scp
