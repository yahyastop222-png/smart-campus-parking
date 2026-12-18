#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "config/AppConfig.h"
#include "models/Appeal.h"
#include "models/ParkingPass.h"
#include "models/Violation.h"
#include "repositories/Repositories.h"
#include "services/FinePolicy.h"
#include "services/PaymentService.h"
#include "services/Ports.h"
#include "services/SupportServices.h"

namespace scp {

/// One pass found for a plate and what validatePass() said about it.
struct PassCheckLine {
    std::string title;
    std::string status;
    bool valid = false;
    std::string reason;
};

/// What the officer sees after scanning a parked vehicle (UC-07 steps 2-3, SD-5 "checkResult").
struct VehicleCheck {
    std::string plate;
    std::string lotName;
    ZoneType zone = ZoneType::Student;
    bool registered = false;
    std::string vehicleDescription;  // "Blue Toyota Corolla"
    std::string ownerName;
    std::optional<Id> ownerId;
    std::vector<PassCheckLine> passes;
    bool hasValidPass = false;
    int outstandingTickets = 0;
};

/// VLog, Violation Logging & Ticket Management (FR6): "violation/fine
/// processing". Implements UC-07 "File Violation Tickets", the ticket side of
/// UC-04 "View Violation / Fine" with <<extend>> Appeal violation, activity
/// diagram AD-4 and state diagram STD-3.
class ViolationService : public PaymentListener {
public:
    ViolationService(ViolationRepository& violations, AppealRepository& appeals, ViolationRuleRepository& rules,
                     VehicleRepository& vehicles, PermitRepository& permits, VisitorPassRepository& visitorPasses,
                     UserRepository& users, AccessLogRepository& accessLogs, ParkingLotRepository& lots,
                     std::unique_ptr<FinePolicy> finePolicy, Notifier& notifier, AuditService& audit,
                     const Clock& clock, const AppConfig& config);

    // --- Security officer (UC-07) ---------------------------------------------
    /// <<include>> Scan parked vehicle: looks up the plate and checks every pass it has.
    VehicleCheck checkParkedVehicle(const std::string& plateNumber, Id lotId) const;

    /// UC-07 steps 4-6 with <<extend>> Attach digital evidence.
    Violation issueTicket(const User& officer, const std::string& plateNumber, Id lotId, const std::string& ruleCode,
                          const std::string& description, const std::vector<std::string>& photoRefs);

    std::vector<ViolationRule> rules() const;
    std::vector<Violation> ticketsIssuedBy(Id officerId) const;
    std::vector<Violation> allTickets() const;

    // --- Member (UC-04) ---------------------------------------------------------
    std::vector<Violation> ticketsOf(Id ownerId) const;
    Violation getTicket(Id violationId) const;
    Violation getOwnedTicket(Id ownerId, Id violationId) const;
    /// UC-04 3a <<extend>> Appeal violation.
    Appeal submitAppeal(Id memberId, Id violationId, const std::string& reason, const std::string& evidenceRef);
    std::optional<Appeal> appealFor(Id violationId) const;

    // --- Parking admin ("Review appeals") ----------------------------------------
    std::vector<Appeal> pendingAppeals() const;
    Appeal getAppeal(Id appealId) const;
    Appeal decideAppeal(const User& admin, Id appealId, bool accepted, const std::string& note);

    // --- Used by the gate (AT-08) ---------------------------------------------------
    /// Open tickets of one person, across all of their vehicles.
    std::vector<Violation> outstandingForOwner(Id ownerId) const;
    /// Open tickets recorded against a plate (covers unregistered vehicles, UC-07 6a).
    std::vector<Violation> outstandingForPlate(const std::string& plateNumber) const;

    /// PaymentListener: a completed fine payment marks the ticket Paid.
    void onPaymentCompleted(const Payment& payment) override;

private:
    /// Every pass that names this plate: permits and visitor passes together, behind the base class.
    std::vector<std::unique_ptr<ParkingPass>> passesForPlate(const std::string& plate) const;
    int priorOffences(const std::string& plate, std::optional<Id> ownerId) const;

    ViolationRepository& violations_;
    AppealRepository& appeals_;
    ViolationRuleRepository& rules_;
    VehicleRepository& vehicles_;
    PermitRepository& permits_;
    VisitorPassRepository& visitorPasses_;
    UserRepository& users_;
    AccessLogRepository& accessLogs_;
    ParkingLotRepository& lots_;
    std::unique_ptr<FinePolicy> finePolicy_;
    Notifier& notifier_;
    AuditService& audit_;
    const Clock& clock_;
    const AppConfig& config_;
};

}  // namespace scp
