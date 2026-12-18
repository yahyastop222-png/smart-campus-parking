#include "services/ViolationService.h"

#include <algorithm>
#include <utility>

#include "common/Errors.h"
#include "common/StringUtil.h"
#include "common/TimeUtil.h"

namespace scp {

ViolationService::ViolationService(ViolationRepository& violations, AppealRepository& appeals,
                                   ViolationRuleRepository& rules, VehicleRepository& vehicles,
                                   PermitRepository& permits, VisitorPassRepository& visitorPasses,
                                   UserRepository& users, AccessLogRepository& accessLogs, ParkingLotRepository& lots,
                                   std::unique_ptr<FinePolicy> finePolicy, Notifier& notifier, AuditService& audit,
                                   const Clock& clock, const AppConfig& config)
    : violations_(violations),
      appeals_(appeals),
      rules_(rules),
      vehicles_(vehicles),
      permits_(permits),
      visitorPasses_(visitorPasses),
      users_(users),
      accessLogs_(accessLogs),
      lots_(lots),
      finePolicy_(std::move(finePolicy)),
      notifier_(notifier),
      audit_(audit),
      clock_(clock),
      config_(config) {}

// ---------------------------------------------------------------------------
// UC-07: scan a parked vehicle
// ---------------------------------------------------------------------------

std::vector<std::unique_ptr<ParkingPass>> ViolationService::passesForPlate(const std::string& plate) const {
    std::vector<std::unique_ptr<ParkingPass>> passes;
    for (const DigitalPermit& permit : permits_.findByPlate(plate)) {
        passes.push_back(std::make_unique<DigitalPermit>(permit));
    }
    for (const VisitorPass& visitorPass : visitorPasses_.findByPlate(plate)) {
        // A pass that was used up or never used says nothing about the car parked here now.
        if (visitorPass.status() == VisitorPassStatus::Issued || visitorPass.status() == VisitorPassStatus::Inside) {
            passes.push_back(std::make_unique<VisitorPass>(visitorPass));
        }
    }
    return passes;
}

VehicleCheck ViolationService::checkParkedVehicle(const std::string& plateNumber, Id lotId) const {
    const std::string plate = normalizePlate(plateNumber);
    if (plate.empty()) {
        throw ValidationError("Enter or scan a licence plate.");
    }
    if (!isValidPlateFormat(plate)) {
        throw ValidationError(kPlateFormatMessage);  // caught here, before the officer writes a ticket
    }
    const std::optional<ParkingLot> lot = lots_.findById(lotId);
    if (!lot.has_value()) {
        throw NotFoundError("Select the lot where the vehicle is parked.");
    }

    VehicleCheck check;
    check.plate = plate;
    check.lotName = lot->name();
    check.zone = lot->zone();

    const std::optional<Vehicle> vehicle = vehicles_.findByPlate(plate);
    if (vehicle.has_value()) {
        check.registered = true;
        check.vehicleDescription = vehicle->color() + " " + vehicle->model();
        check.ownerId = vehicle->ownerId();
        const std::unique_ptr<User> owner = users_.findById(vehicle->ownerId());
        check.ownerName = owner != nullptr ? owner->name() : "Unknown";
        check.outstandingTickets = static_cast<int>(outstandingForOwner(vehicle->ownerId()).size());
    } else {
        check.outstandingTickets = static_cast<int>(outstandingForPlate(plate).size());
    }

    // POLYMORPHISM: permits and visitor passes are checked through the same
    // ParkingPass interface. This loop does not know, or need to know, which
    // kind each pass is.
    PassCheckContext context;
    context.now = clock_.now();
    context.lotZone = lot->zone();
    context.purpose = PassCheckPurpose::ParkedCheck;
    context.plate = plate;
    for (const std::unique_ptr<ParkingPass>& pass : passesForPlate(plate)) {
        const PassCheckResult result = pass->validatePass(context);
        check.passes.push_back({pass->passTitle(), pass->statusLabel(), result.valid, result.reason});
        check.hasValidPass = check.hasValidPass || result.valid;
    }
    return check;
}

// ---------------------------------------------------------------------------
// UC-07: issue a ticket
// ---------------------------------------------------------------------------

int ViolationService::priorOffences(const std::string& plate, std::optional<Id> ownerId) const {
    const std::vector<Violation> history =
        ownerId.has_value() ? violations_.findByOwner(*ownerId) : violations_.findByPlate(plate);
    return static_cast<int>(
        std::count_if(history.begin(), history.end(), [](const Violation& v) { return v.isConfirmedOffence(); }));
}

Violation ViolationService::issueTicket(const User& officer, const std::string& plateNumber, Id lotId,
                                        const std::string& ruleCode, const std::string& description,
                                        const std::vector<std::string>& photoRefs) {
    if (officer.role() != UserRole::SecurityOfficer) {
        throw AuthorizationError("Only Security Officers can issue tickets.");
    }
    const std::string plate = normalizePlate(plateNumber);
    const std::optional<ViolationRule> rule = rules_.findByCode(ruleCode);
    if (!rule.has_value()) {
        throw ValidationError("Select the rule that was violated.");
    }
    const std::optional<ParkingLot> lot = lots_.findById(lotId);
    if (!lot.has_value()) {
        throw NotFoundError("Select the lot where the vehicle is parked.");
    }

    // 6a: an unregistered plate has no owner; the ticket is recorded against the plate.
    const std::optional<Vehicle> vehicle = vehicles_.findByPlate(plate);
    const std::optional<Id> ownerId = vehicle.has_value() ? std::optional<Id>(vehicle->ownerId()) : std::nullopt;
    const TimePoint now = clock_.now();

    // STD-3: Detected -> (violation confirmed) -> Unpaid
    Violation violation =
        Violation::detect(plate, ownerId, officer.id(), lot->id(), rule->code, rule->title, description, now);
    for (const std::string& photo : photoRefs) {
        violation.addPhotoEvidence(photo);  // <<extend>> Attach digital evidence
    }
    // Step 5: the fine comes from the rulebook, adjusted for history (SD-5).
    const Money fine = finePolicy_->fineFor(*rule, priorOffences(plate, ownerId));
    violation.confirm(fine, now + days(config_.fineDueDays));
    violations_.add(violation);

    // Class diagram "correlates with": the latest gate record of this car becomes
    // evidence and is therefore exempt from the 30-day purge.
    std::optional<AccessLog> gateRecord = accessLogs_.findLatestForPlate(plate);
    if (gateRecord.has_value() && !gateRecord->isLinkedToViolation()) {
        gateRecord->linkToViolation(violation.id());
        accessLogs_.update(*gateRecord);
    }

    // Step 6: notify the owner.
    if (ownerId.has_value()) {
        notifier_.notifyUser(*ownerId, "New parking ticket",
                             rule->title + " at " + lot->name() + " for vehicle " + plate + ". Fine: " + fine.format() +
                                 ", due " + formatDate(violation.dueDate()) + ".",
                             "/member/tickets/" + std::to_string(violation.id()));
    }
    return violation;
}

std::vector<ViolationRule> ViolationService::rules() const {
    return rules_.findAll();
}

std::vector<Violation> ViolationService::ticketsIssuedBy(Id officerId) const {
    std::vector<Violation> issued;
    for (const Violation& violation : violations_.findAll()) {
        if (violation.officerId() == officerId) {
            issued.push_back(violation);
        }
    }
    return issued;
}

std::vector<Violation> ViolationService::allTickets() const {
    return violations_.findAll();
}

// ---------------------------------------------------------------------------
// UC-04: view and appeal
// ---------------------------------------------------------------------------

std::vector<Violation> ViolationService::ticketsOf(Id ownerId) const {
    return violations_.findByOwner(ownerId);
}

Violation ViolationService::getTicket(Id violationId) const {
    std::optional<Violation> violation = violations_.findById(violationId);
    if (!violation.has_value()) {
        throw NotFoundError("Ticket #" + std::to_string(violationId) + " was not found.");
    }
    return *violation;
}

Violation ViolationService::getOwnedTicket(Id ownerId, Id violationId) const {
    const Violation violation = getTicket(violationId);
    if (!violation.ownerId().has_value() || *violation.ownerId() != ownerId) {
        throw NotFoundError("Ticket #" + std::to_string(violationId) + " was not found in your account.");
    }
    return violation;
}

Appeal ViolationService::submitAppeal(Id memberId, Id violationId, const std::string& reason,
                                      const std::string& evidenceRef) {
    Violation violation = getOwnedTicket(memberId, violationId);
    const TimePoint now = clock_.now();

    Appeal appeal = Appeal::submit(violationId, memberId, reason, evidenceRef, now);  // validates the reason
    violation.submitAppeal(now, config_.appealWindowDays);                            // Unpaid -> UnderAppeal
    violations_.update(violation);
    appeals_.add(appeal);

    notifier_.notifyRole(UserRole::ParkingAdmin, "New appeal to review",
                         "Ticket #" + std::to_string(violationId) + " (" + violation.ruleTitle() + ") was appealed.",
                         "/admin/appeals");
    return appeal;
}

std::optional<Appeal> ViolationService::appealFor(Id violationId) const {
    return appeals_.findLatestForViolation(violationId);
}

std::vector<Appeal> ViolationService::pendingAppeals() const {
    std::vector<Appeal> pending;
    for (const Appeal& appeal : appeals_.findAll()) {
        if (appeal.status() == AppealStatus::Pending) {
            pending.push_back(appeal);
        }
    }
    return pending;
}

Appeal ViolationService::getAppeal(Id appealId) const {
    std::optional<Appeal> appeal = appeals_.findById(appealId);
    if (!appeal.has_value()) {
        throw NotFoundError("Appeal #" + std::to_string(appealId) + " was not found.");
    }
    return *appeal;
}

Appeal ViolationService::decideAppeal(const User& admin, Id appealId, bool accepted, const std::string& note) {
    if (admin.role() != UserRole::ParkingAdmin) {
        throw AuthorizationError("Only a Parking Admin can decide appeals.");
    }
    if (trim(note).empty()) {
        throw ValidationError("Write a short note explaining the decision.");
    }
    Appeal appeal = getAppeal(appealId);
    Violation violation = getTicket(appeal.violationId());
    const TimePoint now = clock_.now();

    appeal.decide(accepted, admin.id(), note, now);
    if (accepted) {
        violation.acceptAppeal();  // SD-6 "waiveFine": UnderAppeal -> Waived
    } else {
        violation.rejectAppeal(now + days(config_.fineDueDays));  // back to Unpaid with a fresh due date
    }
    appeals_.update(appeal);
    violations_.update(violation);

    audit_.record(admin, accepted ? "Accepted appeal" : "Rejected appeal",
                  "Ticket #" + std::to_string(violation.id()) + ": " + trim(note));
    notifier_.notifyUser(
        appeal.appellantId(), accepted ? "Appeal accepted" : "Appeal rejected",
        "Ticket #" + std::to_string(violation.id()) +
            (accepted ? " was waived. " : " stands and is due " + formatDate(violation.dueDate()) + ". ") + trim(note),
        "/member/tickets/" + std::to_string(violation.id()));
    return appeal;
}

// ---------------------------------------------------------------------------
// Queries used by the gate
// ---------------------------------------------------------------------------

std::vector<Violation> ViolationService::outstandingForOwner(Id ownerId) const {
    std::vector<Violation> outstanding;
    for (const Violation& violation : violations_.findByOwner(ownerId)) {
        if (violation.isOutstanding()) {
            outstanding.push_back(violation);
        }
    }
    return outstanding;
}

std::vector<Violation> ViolationService::outstandingForPlate(const std::string& plateNumber) const {
    std::vector<Violation> outstanding;
    for (const Violation& violation : violations_.findByPlate(normalizePlate(plateNumber))) {
        if (violation.isOutstanding()) {
            outstanding.push_back(violation);
        }
    }
    return outstanding;
}

// ---------------------------------------------------------------------------
// PaymentListener
// ---------------------------------------------------------------------------

void ViolationService::onPaymentCompleted(const Payment& payment) {
    if (payment.payableType() != PayableType::Violation) {
        return;
    }
    Violation violation = getTicket(payment.payableId());
    violation.markPaid(clock_.now());  // STD-3 "Fine Paid": Unpaid -> Paid
    violations_.update(violation);
    if (violation.ownerId().has_value()) {
        notifier_.notifyUser(*violation.ownerId(), "Fine paid",
                             "Ticket #" + std::to_string(violation.id()) + " is settled. Thank you.",
                             "/member/tickets/" + std::to_string(violation.id()));
    }
}

}  // namespace scp
