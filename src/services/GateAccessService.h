#pragma once

#include <chrono>
#include <optional>
#include <string>
#include <vector>

#include "config/AppConfig.h"
#include "models/AccessLog.h"
#include "models/Gate.h"
#include "models/ParkingPass.h"
#include "repositories/Repositories.h"
#include "services/ParkingSpaceService.h"
#include "services/PermitService.h"
#include "services/Ports.h"
#include "services/SupportServices.h"
#include "services/ViolationService.h"
#include "services/VisitorPassService.h"

namespace scp {

enum class GateOutcome {
    Allowed,         // barrier is told to open
    Denied,          // barrier stays closed; `reason` says why
    QrRequired,      // plate could not be read: scan the backup QR code (UC-03 1a)
    PaymentRequired  // visitor exit: the fee must be paid first (UC-06 step 6)
};

/// Everything the gate display, the simulator screen and the tests need to know
/// about one decision ("allow or deny commands" sent to the Gate Controller).
struct GateDecision {
    GateOutcome outcome = GateOutcome::Denied;
    Id gateId = 0;
    std::string gateName;
    std::string lotName;
    GateDirection direction = GateDirection::Entry;
    ValidationMethod method = ValidationMethod::LicensePlate;
    std::string plate;
    std::string holderName;
    std::string reason;
    std::string directions;                   // route to the reserved spot (UC-03 step 5)
    std::optional<SpotAssignment> spot;       // the bay held for the car: drawn by "Guide me to my bay"
    std::vector<std::string> securityAlerts;  // alerts pushed to Security Officers (UC-03 3b, AT-08)
    bool barrierOpened = false;
    bool barrierFault = false;  // UC-03 5a
    bool offlineMode = false;   // UC-03 3d
    long long elapsedMs = 0;
    bool withinTimeLimit = true;         // NFR1: decision within 2.0 s
    std::optional<ExitQuote> exitQuote;  // visitor exit
    std::string qrToken;
};

/// GIVIAS, Gate Interaction & Vehicle Identification Automated System (FR1).
/// Implements UC-03 "Enter / Exit Gate with LPR", the gate side of UC-06,
/// sequence diagrams SD-1 and SD-3 and activity diagram AD-2.
///
/// As FR1 says, GIVIAS itself only identifies the vehicle; "validation and gate
/// action occur based on interaction with FR2, FR3 and FR4". That is why this
/// class mostly coordinates other services and repositories.
class GateAccessService {
public:
    GateAccessService(GateRepository& gates, ParkingLotRepository& lots, VehicleRepository& vehicles,
                      PermitRepository& permits, UserRepository& users, AccessLogRepository& accessLogs,
                      PermitService& permitService, VisitorPassService& visitorPasses, ViolationService& violations,
                      ParkingSpaceService& parking, const PlateRecognizer& recognizer, Barrier& barrier,
                      Notifier& notifier, AuditService& audit, const Clock& clock, const AppConfig& config);

    /// A vehicle reaches the gate sensor and the cameras capture it (UC-03 steps 1-6).
    GateDecision handleVehicle(Id gateId, GateDirection direction, const CameraFrame& frame);

    /// A QR code is scanned: a member's backup code (UC-03 1a <<extend>> Use
    /// contingency QR code) or a visitor's one-time pass (UC-06).
    /// `gatewayToken` is only needed to pay a visitor's exit fee.
    GateDecision handleQrScan(Id gateId, GateDirection direction, const std::string& qrToken,
                              const std::string& gatewayToken = "");

    /// Use case "Override gate" (UC-03 5a): a Security Officer opens the gate by hand.
    /// `plateNumber` is optional. When the officer names the car, the override is
    /// logged against that plate and an entry record that still shows the car
    /// inside is closed: this is how a missed exit is corrected.
    GateDecision manualOverride(Id gateId, const User& officer, const std::string& reason,
                                const std::string& plateNumber = "");

    /// The granted entry of this car that has no exit yet: the car is on campus.
    std::optional<AccessLog> openSessionOf(const std::string& plateNumber) const;

    std::vector<Gate> gates() const;
    /// False simulates "internet or server outage" at that gate (UC-03 3d).
    void setGateOnline(Id gateId, bool online);
    /// Newest first.
    std::vector<AccessLog> accessLogs() const;

private:
    /// The gate and its lot for one request, plus when processing started.
    struct Scene {
        Gate gate;
        ParkingLot lot;
        std::chrono::steady_clock::time_point started;
    };

    Scene openScene(Id gateId) const;
    GateDecision newDecision(const Scene& scene, GateDirection direction, ValidationMethod method,
                             const std::string& plate) const;
    void stampTiming(const Scene& scene, GateDecision& decision) const;

    /// The one place a pass is validated at the gate. It takes the abstract
    /// ParkingPass, so it works for a DigitalPermit and a VisitorPass alike.
    PassCheckResult checkPass(const ParkingPass& pass, const Scene& scene, PassCheckPurpose purpose,
                              const std::string& plate) const;
    PassCheckResult findValidPermitFor(const std::string& plate, const Scene& scene) const;
    /// Why this car may not enter again, or an empty string if it is not recorded inside.
    std::string alreadyInsideReason(const std::string& plate) const;

    GateDecision handleOfflinePlate(const Scene& scene, GateDecision decision);
    GateDecision handleMemberEntryByPlate(const Scene& scene, GateDecision decision, const PlateReading& reading);
    GateDecision handleExitByPlate(const Scene& scene, GateDecision decision);
    GateDecision handlePermitQr(const Scene& scene, GateDecision decision, const DigitalPermit& scanned);
    GateDecision handleVisitorQr(const Scene& scene, GateDecision decision, const VisitorPass& pass,
                                 const std::string& gatewayToken);

    GateDecision admit(const Scene& scene, GateDecision decision);
    GateDecision letOut(const Scene& scene, GateDecision decision, const std::vector<std::string>& plates);
    GateDecision deny(const Scene& scene, GateDecision decision, const std::string& reason);

    void raiseSecurityAlert(GateDecision& decision, const std::string& title, const std::string& details);
    void alertOnOutstandingTickets(GateDecision& decision, const std::vector<Violation>& outstanding,
                                   const std::string& who);
    void openBarrier(const Scene& scene, GateDecision& decision);
    void writeLog(const Scene& scene, const GateDecision& decision, bool granted, const std::string& note);

    GateRepository& gates_;
    ParkingLotRepository& lots_;
    VehicleRepository& vehicles_;
    PermitRepository& permits_;
    UserRepository& users_;
    AccessLogRepository& accessLogs_;
    PermitService& permitService_;
    VisitorPassService& visitorPasses_;
    ViolationService& violations_;
    ParkingSpaceService& parking_;
    const PlateRecognizer& recognizer_;
    Barrier& barrier_;
    Notifier& notifier_;
    AuditService& audit_;
    const Clock& clock_;
    const AppConfig& config_;
};

}  // namespace scp
