#include "services/GateAccessService.h"

#include "common/Errors.h"
#include "common/StringUtil.h"
#include "common/TimeUtil.h"

namespace scp {

GateAccessService::GateAccessService(GateRepository& gates, ParkingLotRepository& lots, VehicleRepository& vehicles,
                                     PermitRepository& permits, UserRepository& users, AccessLogRepository& accessLogs,
                                     PermitService& permitService, VisitorPassService& visitorPasses,
                                     ViolationService& violations, ParkingSpaceService& parking,
                                     const PlateRecognizer& recognizer, Barrier& barrier, Notifier& notifier,
                                     AuditService& audit, const Clock& clock, const AppConfig& config)
    : gates_(gates),
      lots_(lots),
      vehicles_(vehicles),
      permits_(permits),
      users_(users),
      accessLogs_(accessLogs),
      permitService_(permitService),
      visitorPasses_(visitorPasses),
      violations_(violations),
      parking_(parking),
      recognizer_(recognizer),
      barrier_(barrier),
      notifier_(notifier),
      audit_(audit),
      clock_(clock),
      config_(config) {}

// ---------------------------------------------------------------------------
// Small building blocks
// ---------------------------------------------------------------------------

GateAccessService::Scene GateAccessService::openScene(Id gateId) const {
    const std::optional<Gate> gate = gates_.findById(gateId);
    if (!gate.has_value()) {
        throw NotFoundError("Gate " + std::to_string(gateId) + " was not found.");
    }
    const std::optional<ParkingLot> lot = lots_.findById(gate->lotId());
    if (!lot.has_value()) {
        throw NotFoundError("The lot behind gate " + gate->name() + " was not found.");
    }
    return Scene{*gate, *lot, std::chrono::steady_clock::now()};
}

GateDecision GateAccessService::newDecision(const Scene& scene, GateDirection direction, ValidationMethod method,
                                            const std::string& plate) const {
    GateDecision decision;
    decision.gateId = scene.gate.id();
    decision.gateName = scene.gate.name();
    decision.lotName = scene.lot.name();
    decision.direction = direction;
    decision.method = method;
    decision.plate = plate;
    decision.offlineMode = !scene.gate.isOnline();
    return decision;
}

void GateAccessService::stampTiming(const Scene& scene, GateDecision& decision) const {
    decision.elapsedMs =
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - scene.started).count();
    decision.withinTimeLimit = decision.elapsedMs <= config_.gateDecisionLimitMs;  // NFR1
}

PassCheckResult GateAccessService::checkPass(const ParkingPass& pass, const Scene& scene, PassCheckPurpose purpose,
                                             const std::string& plate) const {
    PassCheckContext context;
    context.now = clock_.now();
    context.lotZone = scene.lot.zone();
    context.purpose = purpose;
    context.plate = plate;
    return pass.validatePass(context);  // POLYMORPHISM: DigitalPermit or VisitorPass decides
}

PassCheckResult GateAccessService::findValidPermitFor(const std::string& plate, const Scene& scene) const {
    const std::vector<DigitalPermit> permits = permits_.findByPlate(plate);
    if (permits.empty()) {
        return PassCheckResult::denied("No permit is linked to vehicle " + plate + ".");
    }
    std::string reason;
    for (const DigitalPermit& permit : permits) {
        const PassCheckResult result = checkPass(permit, scene, PassCheckPurpose::GateEntry, plate);
        if (result.valid) {
            return result;
        }
        // Prefer the explanation of the permit that belongs to this lot's zone.
        if (reason.empty() || permit.zone() == scene.lot.zone()) {
            reason = result.reason;
        }
    }
    return PassCheckResult::denied(reason);
}

std::optional<AccessLog> GateAccessService::openSessionOf(const std::string& plateNumber) const {
    const std::string plate = normalizePlate(plateNumber);
    return plate.empty() ? std::nullopt : accessLogs_.findOpenSession(plate);
}

std::string GateAccessService::alreadyInsideReason(const std::string& plate) const {
    // One car is in one place: while its last entry has no exit, a second entry
    // is refused. Otherwise the same car could open the gate again and again and
    // take a new bay each time (team decision, 2026-12-18).
    const std::optional<AccessLog> session = openSessionOf(plate);
    if (!session.has_value()) {
        return "";
    }
    const std::optional<Gate> enteredAt = gates_.findById(session->gateId());
    return "Vehicle " + session->plateNumber() + " is already inside: it entered" +
           (enteredAt.has_value() ? " through " + enteredAt->name() : std::string()) + " on " +
           formatDateTime(session->entryTimestamp()) +
           " and has not left. It must exit before it can enter again. If the car is not on campus, a Security "
           "Officer can correct the record with a manual override.";
}

void GateAccessService::raiseSecurityAlert(GateDecision& decision, const std::string& title,
                                           const std::string& details) {
    decision.securityAlerts.push_back(title + ": " + details);
    notifier_.notifyRole(UserRole::SecurityOfficer, title, details, "/security");
}

void GateAccessService::alertOnOutstandingTickets(GateDecision& decision, const std::vector<Violation>& outstanding,
                                                  const std::string& who) {
    if (outstanding.empty()) {
        return;
    }
    // UC-03 3b / AT-08: push the violation details to the Security Officers' phones.
    std::vector<std::string> lines;
    for (const Violation& violation : outstanding) {
        lines.push_back("#" + std::to_string(violation.id()) + " " + violation.ruleTitle() + " (" +
                        violation.fineAmount().format() + ", " + toLabel(violation.status()) + ", plate " +
                        violation.plateNumber() + ")");
    }
    raiseSecurityAlert(decision, "Repeat violator at " + decision.gateName,
                       who + " arrived in vehicle " + decision.plate + " with " + std::to_string(outstanding.size()) +
                           " open ticket(s): " + join(lines, "; "));
}

void GateAccessService::openBarrier(const Scene& scene, GateDecision& decision) {
    decision.barrierOpened = barrier_.open(scene.gate.id());
    if (!decision.barrierOpened) {
        // UC-03 5a: gate hardware fault
        decision.barrierFault = true;
        raiseSecurityAlert(
            decision, "Gate hardware fault at " + scene.gate.name(),
            "The barrier did not respond for vehicle " + decision.plate + ". A manual gate override is needed.");
    }
}

void GateAccessService::writeLog(const Scene& scene, const GateDecision& decision, bool granted,
                                 const std::string& note) {
    AccessLogRecord record;
    record.plateNumber = decision.plate.empty() ? "UNREAD" : decision.plate;
    record.gateId = scene.gate.id();
    record.lotId = scene.lot.id();
    record.direction = decision.direction;
    record.entryTimestamp = clock_.now();
    record.validationMethod = decision.method;
    record.granted = granted;
    record.note = note;
    AccessLog log(record);
    accessLogs_.add(log);
}

GateDecision GateAccessService::deny(const Scene& scene, GateDecision decision, const std::string& reason) {
    // UC-03 "Failure: the barrier remains closed and the denied attempt is logged".
    decision.outcome = GateOutcome::Denied;
    decision.reason = reason;
    writeLog(scene, decision, false, reason);
    stampTiming(scene, decision);
    return decision;
}

GateDecision GateAccessService::admit(const Scene& scene, GateDecision decision) {
    // Online gates refuse a car that is still recorded inside before they get
    // here (alreadyInsideReason). Only an offline gate can arrive with an open
    // session: it cannot ask the server (UC-03 3d), so the old session is closed
    // here and exactly one stays open for the car.
    std::optional<AccessLog> staleSession = accessLogs_.findOpenSession(decision.plate);
    if (staleSession.has_value()) {
        staleSession->recordExit(clock_.now());
        accessLogs_.update(*staleSession);
    }

    // UC-03 step 4: log the entry; step 5: find the nearest open spot (PST) and show the route.
    writeLog(scene, decision, true, decision.offlineMode ? "Offline mode" : "");
    if (!decision.offlineMode) {  // PST is on the campus server, so there is no guidance while offline
        const std::optional<SpotAssignment> assignment = parking_.reserveNearestSpot(scene.lot.id(), decision.plate);
        if (assignment.has_value()) {
            decision.directions = assignment->directions;
            decision.spot = assignment;
        }
    }

    decision.outcome = GateOutcome::Allowed;
    openBarrier(scene, decision);  // step 5-6: "Open Gate" command
    stampTiming(scene, decision);
    return decision;
}

GateDecision GateAccessService::letOut(const Scene& scene, GateDecision decision,
                                       const std::vector<std::string>& plates) {
    bool sessionClosed = false;
    for (const std::string& plate : plates) {
        std::optional<AccessLog> session = accessLogs_.findOpenSession(plate);
        if (session.has_value()) {
            session->recordExit(clock_.now());
            accessLogs_.update(*session);
            sessionClosed = true;
        }
        parking_.releaseSpotsHeldBy(plate);  // occupancy goes down (PST)
    }
    if (!sessionClosed) {
        writeLog(scene, decision, true, "Exit without a matching entry record");
    }
    decision.outcome = GateOutcome::Allowed;
    openBarrier(scene, decision);
    stampTiming(scene, decision);
    return decision;
}

// ---------------------------------------------------------------------------
// UC-03: licence plate recognition
// ---------------------------------------------------------------------------

GateDecision GateAccessService::handleVehicle(Id gateId, GateDirection direction, const CameraFrame& frame) {
    const Scene scene = openScene(gateId);

    // Step 1: LPR camera reads the plate; the AI model recognises colour and model.
    const PlateReading reading = recognizer_.recognize(frame);
    GateDecision decision = newDecision(scene, direction, ValidationMethod::LicensePlate, reading.plate);

    if (!reading.readable) {
        // 1a: plate unreadable due to weather or mud -> ask for the contingency QR code.
        decision.outcome = GateOutcome::QrRequired;
        decision.reason =
            scene.gate.isOnline()
                ? "The licence plate could not be read. Scan your backup QR code."
                : "The licence plate could not be read and the gate is offline. Call Security for a manual override.";
        stampTiming(scene, decision);
        return decision;
    }
    if (!scene.gate.isOnline()) {
        return handleOfflinePlate(scene, decision);  // 3d
    }
    if (direction == GateDirection::Exit) {
        return handleExitByPlate(scene, decision);
    }
    return handleMemberEntryByPlate(scene, decision, reading);
}

GateDecision GateAccessService::handleOfflinePlate(const Scene& scene, GateDecision decision) {
    // UC-03 3d / NFR3: the campus server is unreachable, so the gate decides
    // alone from its locally cached allow-list.
    decision.method = ValidationMethod::OfflineAllowList;
    if (decision.direction == GateDirection::Exit) {
        return letOut(scene, decision, {decision.plate});  // never trap a car inside
    }
    if (!scene.gate.isOnAllowList(decision.plate)) {
        return deny(
            scene, decision,
            "The campus server is unreachable and vehicle " + decision.plate + " is not on this gate's backup list.");
    }
    decision.reason = "Offline mode: validated against the gate's backup list.";
    return admit(scene, decision);
}

GateDecision GateAccessService::handleMemberEntryByPlate(const Scene& scene, GateDecision decision,
                                                         const PlateReading& reading) {
    // Step 3: <<include>> Verify vehicle and information against PID.
    const std::optional<Vehicle> vehicle = vehicles_.findByPlate(reading.plate);
    if (!vehicle.has_value()) {
        // UC-07 6a: tickets recorded against an unregistered plate still raise the alert.
        alertOnOutstandingTickets(decision, violations_.outstandingForPlate(reading.plate), "An unregistered driver");
        for (const VisitorPass& pass : visitorPasses_.allPasses()) {
            if (pass.visitorPlate() == reading.plate && pass.status() == VisitorPassStatus::Issued) {
                decision.outcome = GateOutcome::QrRequired;
                decision.reason = "This vehicle has a visitor pass. Scan the pass QR code at the visitor gate.";
                stampTiming(scene, decision);
                return decision;
            }
        }
        return deny(scene, decision, "Vehicle " + reading.plate + " is not registered.");
    }

    const std::unique_ptr<User> owner = users_.findById(vehicle->ownerId());
    decision.holderName = owner != nullptr ? owner->name() + " (" + owner->roleTitle() + ")" : "Unknown owner";

    // An overdue fine suspends the permit before it is checked (STD-1, AD-2 "Check Violation History").
    permitService_.refreshStatusesFor(vehicle->ownerId());

    // 3b / AT-08: any open ticket of this person, on any of their vehicles, alerts Security.
    alertOnOutstandingTickets(decision, violations_.outstandingForOwner(vehicle->ownerId()), decision.holderName);

    // FR1: compare what the AI camera saw with the registration.
    if (!vehicle->matchesFeatures(reading.color, reading.model)) {
        raiseSecurityAlert(decision, "Vehicle mismatch at " + scene.gate.name(),
                           "Plate " + reading.plate + " is registered as " + vehicle->color() + " " + vehicle->model() +
                               " but the camera saw " + trim(reading.color + " " + reading.model) + ".");
    }

    const std::string alreadyInside = alreadyInsideReason(reading.plate);
    if (!alreadyInside.empty()) {
        return deny(scene, decision, alreadyInside);
    }

    const PassCheckResult permitCheck = findValidPermitFor(reading.plate, scene);
    if (!permitCheck.valid) {
        return deny(scene, decision, permitCheck.reason);  // 3c
    }
    if (scene.lot.isFull()) {
        return deny(scene, decision, scene.lot.name() + " is full.");  // 3c
    }
    return admit(scene, decision);
}

GateDecision GateAccessService::handleExitByPlate(const Scene& scene, GateDecision decision) {
    // A visitor's fee is calculated from the pass, so a visitor must scan the QR code to leave.
    for (const VisitorPass& pass : visitorPasses_.allPasses()) {
        if (pass.visitorPlate() == decision.plate && pass.status() == VisitorPassStatus::Inside) {
            decision.outcome = GateOutcome::QrRequired;
            decision.reason = "Visitors: scan your pass QR code to pay and exit.";
            stampTiming(scene, decision);
            return decision;
        }
    }
    return letOut(scene, decision, {decision.plate});
}

// ---------------------------------------------------------------------------
// QR codes: member contingency code (UC-03 1a) and visitor pass (UC-06)
// ---------------------------------------------------------------------------

GateDecision GateAccessService::handleQrScan(Id gateId, GateDirection direction, const std::string& qrToken,
                                             const std::string& gatewayToken) {
    const Scene scene = openScene(gateId);
    const std::string token = trim(qrToken);
    GateDecision decision = newDecision(scene, direction, ValidationMethod::QrCode, "");
    decision.qrToken = token;

    if (!scene.gate.isOnline()) {
        return deny(scene, decision,
                    "The gate is offline, so QR codes cannot be validated. Call Security for a manual override.");
    }
    const std::optional<DigitalPermit> permit = permits_.findByQrCode(token);
    if (permit.has_value()) {
        return handlePermitQr(scene, decision, *permit);
    }
    const std::optional<VisitorPass> visitorPass = visitorPasses_.findByQrCode(token);
    if (visitorPass.has_value()) {
        return handleVisitorQr(scene, decision, *visitorPass, gatewayToken);
    }
    return deny(scene, decision, "This QR code is not recognised.");  // UC-06 2a
}

GateDecision GateAccessService::handlePermitQr(const Scene& scene, GateDecision decision,
                                               const DigitalPermit& scanned) {
    permitService_.refreshStatusesFor(scanned.ownerId());
    const DigitalPermit permit = permitService_.getPermit(scanned.id());  // state after the refresh

    // The plate was unreadable, so the log uses the first vehicle on the permit.
    decision.plate = permit.vehiclePlates().empty() ? "" : permit.vehiclePlates().front();
    const std::unique_ptr<User> owner = users_.findById(permit.ownerId());
    decision.holderName = owner != nullptr ? owner->name() + " (" + owner->roleTitle() + ")" : "Unknown owner";

    if (decision.direction == GateDirection::Exit) {
        return letOut(scene, decision, permit.vehiclePlates());
    }

    alertOnOutstandingTickets(decision, violations_.outstandingForOwner(permit.ownerId()), decision.holderName);

    // The code does not say which of the permit's cars is at the gate, so the
    // entry is logged against the first one that is not already inside. If every
    // car on the permit is inside, this is a second entry and it is refused.
    std::string alreadyInside;
    for (const std::string& plate : permit.vehiclePlates()) {
        alreadyInside = alreadyInsideReason(plate);
        if (alreadyInside.empty()) {
            decision.plate = plate;
            break;
        }
    }
    if (!alreadyInside.empty()) {
        return deny(scene, decision, alreadyInside);
    }

    const PassCheckResult check = checkPass(permit, scene, PassCheckPurpose::GateEntry, "");
    if (!check.valid) {
        return deny(scene, decision, check.reason);
    }
    if (scene.lot.isFull()) {
        return deny(scene, decision, scene.lot.name() + " is full.");
    }
    return admit(scene, decision);  // "resumes at Step 4"
}

GateDecision GateAccessService::handleVisitorQr(const Scene& scene, GateDecision decision, const VisitorPass& pass,
                                                const std::string& gatewayToken) {
    decision.plate = pass.visitorPlate();
    decision.holderName = pass.visitorName() + " (Visitor)";

    if (decision.direction == GateDirection::Entry) {
        // UC-06 entry flow, steps 1-3.
        const PassCheckResult check = checkPass(pass, scene, PassCheckPurpose::GateEntry, pass.visitorPlate());
        if (!check.valid) {
            return deny(scene, decision, check.reason + " Request a new pass or contact Campus Security.");  // 2a
        }
        const std::string alreadyInside = alreadyInsideReason(pass.visitorPlate());
        if (!alreadyInside.empty()) {
            return deny(scene, decision, alreadyInside);  // the same car on an earlier pass that never left
        }
        if (scene.lot.isFull()) {
            return deny(scene, decision, scene.lot.name() + " is full.");
        }
        alertOnOutstandingTickets(decision, violations_.outstandingForPlate(pass.visitorPlate()), decision.holderName);
        visitorPasses_.recordEntry(pass, scene.lot.id());
        return admit(scene, decision);
    }

    // UC-06 exit flow, steps 4-7.
    const PassCheckResult check = checkPass(pass, scene, PassCheckPurpose::GateExit, pass.visitorPlate());
    if (!check.valid) {
        return deny(scene, decision, check.reason);
    }
    const ExitQuote quote = visitorPasses_.quoteExit(pass);  // <<include>> Calculate parking fee
    decision.exitQuote = quote;
    if (quote.fee.isPositive() && trim(gatewayToken).empty()) {
        decision.outcome = GateOutcome::PaymentRequired;
        decision.reason = "Parking fee due: " + quote.fee.format() + " (" + quote.explanation + ").";
        stampTiming(scene, decision);
        return decision;
    }
    try {
        visitorPasses_.completeExit(pass, gatewayToken);  // <<include>> Process payment, then close the pass
    } catch (const PaymentDeclinedError& error) {
        // 6a: the exit barrier remains closed.
        return deny(scene, decision,
                    std::string(error.what()) + " Retry with another payment method or call Security for assistance.");
    }
    return letOut(scene, decision, {pass.visitorPlate()});
}

// ---------------------------------------------------------------------------
// Manual override and gate administration
// ---------------------------------------------------------------------------

GateDecision GateAccessService::manualOverride(Id gateId, const User& officer, const std::string& reason,
                                               const std::string& plateNumber) {
    if (officer.role() != UserRole::SecurityOfficer) {
        throw AuthorizationError("Only Security Officers can override a gate.");
    }
    if (trim(reason).empty()) {
        throw ValidationError("Give a reason for the manual override.");
    }
    const std::string plate = normalizePlate(plateNumber);
    if (!trim(plateNumber).empty() && !isValidPlateFormat(plate)) {
        throw ValidationError(kPlateFormatMessage);
    }
    const Scene scene = openScene(gateId);
    const TimePoint now = clock_.now();
    GateDecision decision =
        newDecision(scene, GateDirection::Entry, ValidationMethod::ManualOverride, plate.empty() ? "MANUAL" : plate);
    decision.holderName = officer.name();

    // The officer is standing at the gate with the car, so a record that says the
    // car is still inside from an earlier entry is wrong (a missed exit): close it.
    bool closedStaleSession = false;
    std::optional<AccessLog> staleSession = openSessionOf(plate);
    if (staleSession.has_value()) {
        staleSession->recordExit(now);
        accessLogs_.update(*staleSession);
        parking_.releaseSpotsHeldBy(plate);
        closedStaleSession = true;
    }
    decision.outcome = GateOutcome::Allowed;
    decision.barrierOpened = true;  // opened by hand
    decision.reason = "Manual override: " + trim(reason);

    AccessLogRecord record;
    record.plateNumber = decision.plate;
    record.gateId = scene.gate.id();
    record.lotId = scene.lot.id();
    record.direction = GateDirection::Entry;
    record.entryTimestamp = now;
    record.exitTimestamp = now;  // a single event, not an open parking session
    record.validationMethod = ValidationMethod::ManualOverride;
    record.granted = true;
    record.note = "Override by " + officer.name() + ": " + trim(reason) +
                  (closedStaleSession ? " (closed the open entry record of " + plate + ")" : "");
    AccessLog log(record);
    accessLogs_.add(log);

    audit_.record(officer, "Manual gate override",
                  scene.gate.name() + (plate.empty() ? "" : ", vehicle " + plate) + ": " + trim(reason) +
                      (closedStaleSession ? " The car's open entry record was closed." : ""));
    stampTiming(scene, decision);
    return decision;
}

std::vector<Gate> GateAccessService::gates() const {
    return gates_.findAll();
}

void GateAccessService::setGateOnline(Id gateId, bool online) {
    std::optional<Gate> gate = gates_.findById(gateId);
    if (!gate.has_value()) {
        throw NotFoundError("Gate " + std::to_string(gateId) + " was not found.");
    }
    gate->setOnline(online);
    gates_.save(*gate);
}

std::vector<AccessLog> GateAccessService::accessLogs() const {
    return accessLogs_.findAll();
}

}  // namespace scp
