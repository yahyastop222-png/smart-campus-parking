// Automated versions of the eight acceptance tests of Phase 2, Section 10.
//
// Each test is named after its ID and quotes the acceptance criteria it checks.
// The hardware (cameras, barrier) and the payment provider are replaced by
// simulated or fake implementations, so these tests verify the system's
// decisions and stored data. They do not measure real camera or barrier latency.

#include <gtest/gtest.h>

#include <set>

#include "common/StringUtil.h"
#include "support/TestSystem.h"

namespace scp::test {

class AcceptanceTest : public ::testing::Test {
protected:
    TestSystem system;
    Application& app = system.app;
};

// ---------------------------------------------------------------------------
// AT-01  Automatic Gate Entry for Registered Vehicles            (FR1 GIVIAS)
// ---------------------------------------------------------------------------
// Preconditions: a student has an active permit and a registered car in PID;
//                the LPR camera, AI camera and gate controller are online.
// Input:         the registered vehicle approaches the campus entry gate.
TEST_F(AcceptanceTest, AT01_AutomaticGateEntryForRegisteredVehicle) {
    const CampusMember student = system.addStudent();
    system.registerCar(student, "ABC1234", "Toyota Corolla", "Blue");
    system.buyActivePermit(student, {"ABC1234"});
    const Id gateId = system.gateOf(ZoneType::Student);

    const GateDecision decision = app.gate().handleVehicle(
        gateId, GateDirection::Entry, TestSystem::frame("ABC 1234", true, "Blue", "Toyota Corolla"));

    // "The LPR camera captures the license plate and the AI model correctly
    //  identifies the car's color and model."
    EXPECT_EQ(decision.plate, "ABC1234");
    EXPECT_TRUE(decision.securityAlerts.empty()) << "colour and model match the registration, so no mismatch alert";

    // "GIVIAS validates the data with PID (FR3) and sends an 'allow' signal to the gate controller."
    EXPECT_EQ(decision.outcome, GateOutcome::Allowed) << decision.reason;
    EXPECT_EQ(decision.method, ValidationMethod::LicensePlate);

    // "The gate barrier opens automatically within 2.0 seconds ..."
    // (software decision time only; hardware latency is outside a prototype)
    EXPECT_TRUE(decision.barrierOpened);
    EXPECT_EQ(system.barrier.openCount(gateId), 1);
    EXPECT_LT(decision.elapsedMs, 2000);
    EXPECT_TRUE(decision.withinTimeLimit);

    // "... and the entry is recorded in the access logs."
    const std::vector<AccessLog> logs = system.logsFor("ABC1234");
    ASSERT_EQ(logs.size(), 1U);
    EXPECT_TRUE(logs.front().wasGranted());
    EXPECT_EQ(logs.front().entryTimestamp(), system.clock.now());
    EXPECT_TRUE(logs.front().isOpenSession());

    // UC-03 step 5: directions to the nearest open spot are shown.
    EXPECT_FALSE(decision.directions.empty());
}

// ---------------------------------------------------------------------------
// AT-02  Unreadable License Plate Fallback (QR Code Entry)       (FR1 GIVIAS)
// ---------------------------------------------------------------------------
// Preconditions: a registered user has a valid digital permit; the plate is
//                covered or unreadable by the LPR camera.
// Input:         the vehicle arrives; after the LPR scan fails, the driver
//                scans the backup QR code.
TEST_F(AcceptanceTest, AT02_UnreadablePlateFallsBackToQrCode) {
    const CampusMember student = system.addStudent();
    system.registerCar(student, "ABC1234");
    const DigitalPermit permit = system.buyActivePermit(student, {"ABC1234"});
    const Id gateId = system.gateOf(ZoneType::Student);

    // "The system detects the unreadable plate and prompts/waits for the QR code fallback."
    const GateDecision lprAttempt =
        app.gate().handleVehicle(gateId, GateDirection::Entry, TestSystem::frame("ABC1234", /*readable=*/false));
    EXPECT_EQ(lprAttempt.outcome, GateOutcome::QrRequired);
    EXPECT_FALSE(lprAttempt.barrierOpened);
    EXPECT_EQ(system.barrier.openCount(gateId), 0);

    // "When scanning the valid QR code, GIVIAS validates the user's permit in PID (FR3)."
    ASSERT_FALSE(permit.qrCodeData().empty());
    const GateDecision qrAttempt = app.gate().handleQrScan(gateId, GateDirection::Entry, permit.qrCodeData());
    EXPECT_EQ(qrAttempt.outcome, GateOutcome::Allowed) << qrAttempt.reason;
    EXPECT_EQ(qrAttempt.method, ValidationMethod::QrCode);

    // "The gate opens within 2.0 seconds and logs the entry successfully."
    EXPECT_TRUE(qrAttempt.barrierOpened);
    EXPECT_LT(qrAttempt.elapsedMs, 2000);
    const std::vector<AccessLog> logs = system.logsFor("ABC1234");
    ASSERT_EQ(logs.size(), 1U);
    EXPECT_TRUE(logs.front().wasGranted());
    EXPECT_EQ(logs.front().validationMethod(), ValidationMethod::QrCode);

    // A QR code that is not in PID opens nothing.
    const GateDecision forged = app.gate().handleQrScan(gateId, GateDirection::Entry, "DP-not-a-real-code");
    EXPECT_EQ(forged.outcome, GateOutcome::Denied);
}

// ---------------------------------------------------------------------------
// AT-03  Vehicle Registration & Digital Permit Purchase            (FR2 UPAM)
// ---------------------------------------------------------------------------
// Preconditions: the user has valid login credentials; the gateway is reachable.
// Input:         the user logs in, enters plate, model, colour, uploads the
//                documents, selects a monthly permit and completes payment.
TEST_F(AcceptanceTest, AT03_VehicleRegistrationAndPermitPurchase) {
    system.addStudent("omar@test.edu");

    // "User logs into the app"
    const std::unique_ptr<User> loggedIn = app.auth().login("omar@test.edu", TestSystem::kPassword);
    ASSERT_NE(loggedIn, nullptr);
    EXPECT_EQ(loggedIn->role(), UserRole::CampusMember);
    const Id userId = loggedIn->id();

    // "enters license plate, car model, color, uploads required documents" (one or more vehicles)
    app.vehicles().registerVehicle(userId, "abc-1234", "Toyota Corolla", "Blue", "registration-1.pdf");
    app.vehicles().registerVehicle(userId, "XYZ 987", "Kia Rio", "White", "registration-2.pdf");

    // "selects a monthly/term permit"
    const DigitalPermit requested =
        app.permits().requestPermit(userId, ZoneType::Student, PermitPlan::Monthly, {"ABC1234", "XYZ987"});
    EXPECT_EQ(requested.status(), PermitStatus::PendingPayment);
    EXPECT_EQ(requested.amountDue(), Money::fromEgp(800));

    // "and then completes payment"
    const Payment payment = app.payments().pay(requested, PaymentMethod::Gateway, FakePaymentGateway::kGoodToken);

    // "The payment is processed securely by the external payment service without
    //  saving credit card details on campus servers."
    ASSERT_EQ(system.gateway.charges.size(), 1U);
    EXPECT_EQ(system.gateway.charges.front().amount, Money::fromEgp(800));
    EXPECT_TRUE(payment.isCompleted());
    EXPECT_FALSE(payment.gatewayRefId().empty()) << "only the gateway's reference is kept";
    Statement schema = app.database().prepare("SELECT sql FROM sqlite_master WHERE sql IS NOT NULL");
    while (schema.step()) {
        const std::string tableDefinition = toLower(schema.text(0));
        EXPECT_EQ(tableDefinition.find("card"), std::string::npos) << tableDefinition;
        EXPECT_EQ(tableDefinition.find("cvv"), std::string::npos) << tableDefinition;
    }

    // "The user receives an active Digital Permit (DP) linked to their account on the app."
    const std::vector<DigitalPermit> permits = app.permits().permitsOf(userId);
    ASSERT_EQ(permits.size(), 1U);
    EXPECT_EQ(permits.front().status(), PermitStatus::Active);
    EXPECT_EQ(permits.front().ownerId(), userId);
    EXPECT_EQ(permits.front().expiryDate(), system.clock.now() + days(30));
    EXPECT_TRUE(contains(system.inboxTitles(*loggedIn), "Permit active"));

    // "All vehicle and permit details are sent to and being saved in PID (FR3)."
    EXPECT_EQ(app.vehicles().vehiclesOf(userId).size(), 2U);
    ASSERT_TRUE(app.vehicleRepository().findByPlate("ABC1234").has_value());
    EXPECT_EQ(app.vehicleRepository().findByPlate("ABC1234")->ownerId(), userId);
    EXPECT_TRUE(permits.front().covers("ABC1234"));
    EXPECT_TRUE(permits.front().covers("XYZ987"));
}

// ---------------------------------------------------------------------------
// AT-04  Profile Information Database Storage & Updates             (FR3 PID)
// ---------------------------------------------------------------------------
// Input: a user updates their vehicle list via UPAM (FR2), enters a gate using
//        GIVIAS (FR1), and receives a violation ticket from VLog (FR6).
TEST_F(AcceptanceTest, AT04_ProfileDatabaseStorageAndUpdates) {
    const CampusMember student = system.addStudent();
    const std::unique_ptr<User> officer = system.addOfficer();
    system.registerCar(student, "ABC1234");
    system.buyActivePermit(student, {"ABC1234"});
    const ParkingLot studentLot = system.lotOf(ZoneType::Student);
    const Id gateId = system.gateOf(ZoneType::Student);

    // The user updates their vehicle list.
    system.registerCar(student, "NEW555", "Kia Rio", "White");
    // The user enters a gate.
    const TimePoint entryTime = system.clock.now();
    ASSERT_EQ(app.gate().handleVehicle(gateId, GateDirection::Entry, TestSystem::frame("ABC1234")).outcome,
              GateOutcome::Allowed);
    // The user receives a violation ticket.
    const Violation ticket =
        app.violations().issueTicket(*officer, "ABC1234", studentLot.id(), "WRONG_ZONE", "Parked across two bays.", {});

    // "PID immediately updates the user's profile with the new vehicle details,
    //  logs the gate entry timestamp, and attaches the violation record to the user's ID."
    ASSERT_TRUE(app.vehicleRepository().findByPlate("NEW555").has_value());
    EXPECT_EQ(app.vehicleRepository().findByPlate("NEW555")->ownerId(), student.id());
    ASSERT_EQ(system.logsFor("ABC1234").size(), 1U);
    EXPECT_EQ(system.logsFor("ABC1234").front().entryTimestamp(), entryTime);
    const std::vector<Violation> tickets = app.violations().ticketsOf(student.id());
    ASSERT_EQ(tickets.size(), 1U);
    EXPECT_EQ(tickets.front().id(), ticket.id());

    // "All data is stored ... and remains strictly on campus servers."
    // The prototype keeps everything in one local SQLite file and stores
    // passwords only as salted hashes, never in clear text.
    const std::unique_ptr<User> stored = app.userRepository().findById(student.id());
    EXPECT_EQ(stored->passwordHash().size(), 64U) << "a SHA-256 digest, not the password";
    EXPECT_EQ(stored->passwordHash().find(TestSystem::kPassword), std::string::npos);

    // "Standard access logs not linked to violations are scheduled for automatic deletion after 30 days."
    system.registerCar(student, "OLD111", "Fiat Tipo", "Red");
    app.permits().linkVehicle(student.id(), app.permits().permitsOf(student.id()).front().id(), "OLD111");
    ASSERT_EQ(app.gate().handleVehicle(gateId, GateDirection::Entry, TestSystem::frame("OLD111")).outcome,
              GateOutcome::Allowed);
    ASSERT_EQ(system.logsFor("OLD111").size(), 1U);

    system.clock.advance(days(29));
    EXPECT_EQ(app.maintenance().purgeOldAccessLogs(), 0) << "nothing is purged before 30 days";

    system.clock.advance(days(2));  // 31 days after the entries
    EXPECT_EQ(app.maintenance().purgeOldAccessLogs(), 1);
    EXPECT_TRUE(system.logsFor("OLD111").empty()) << "the ordinary log is deleted";
    ASSERT_EQ(system.logsFor("ABC1234").size(), 1U) << "the log linked to a violation is kept";
    EXPECT_TRUE(system.logsFor("ABC1234").front().isLinkedToViolation());
}

// ---------------------------------------------------------------------------
// AT-05  Visitor Pass Generation & Exit Fee Calculation            (FR4 VPGen)
// ---------------------------------------------------------------------------
// Preconditions: hourly visitor parking fees are configured by the Admin.
// Input:         a visitor requests a guest pass, scans the QR code at the
//                entry gate, parks for 2 hours, and scans the same QR code at
//                the exit gate.
TEST_F(AcceptanceTest, AT05_VisitorPassGenerationAndExitFee) {
    const Id gateId = system.gateOf(ZoneType::Visitor);
    const Money hourlyRate = app.admin().feeSchedule().visitorHourlyRate(system.clock.now());
    ASSERT_EQ(hourlyRate, Money::fromEgp(10));

    // "VPGen generates a unique, (one time use) QR code for the visitor."
    VisitorPassRequest request;
    request.visitorName = "Nour Visitor";
    request.contact = "nour@example.com";
    request.plateNumber = "VIS 100";
    request.visitTime = system.clock.now();
    const VisitorPass pass = app.visitorPasses().requestPass(request);
    request.plateNumber = "VIS 200";
    const VisitorPass otherPass = app.visitorPasses().requestPass(request);
    EXPECT_FALSE(pass.qrCodeData().empty());
    EXPECT_NE(pass.qrCodeData(), otherPass.qrCodeData());

    // "Scanning at entry opens the gate and records the entry time."
    const TimePoint entryTime = system.clock.now();
    const GateDecision entry = app.gate().handleQrScan(gateId, GateDirection::Entry, pass.qrCodeData());
    EXPECT_EQ(entry.outcome, GateOutcome::Allowed) << entry.reason;
    EXPECT_TRUE(entry.barrierOpened);
    ASSERT_TRUE(app.visitorPasses().getPass(pass.id()).entryTime().has_value());
    EXPECT_EQ(*app.visitorPasses().getPass(pass.id()).entryTime(), entryTime);

    // The visitor parks for 2 hours.
    system.clock.advance(Hours(2));

    // "Scanning at exit calculates the exact 2 hour parking fee ..."
    const GateDecision feeShown = app.gate().handleQrScan(gateId, GateDirection::Exit, pass.qrCodeData());
    EXPECT_EQ(feeShown.outcome, GateOutcome::PaymentRequired);
    ASSERT_TRUE(feeShown.exitQuote.has_value());
    EXPECT_EQ(feeShown.exitQuote->parked, Minutes(120));
    EXPECT_EQ(feeShown.exitQuote->fee, Money::fromEgp(20)) << "2 hours x EGP 10 per hour";
    EXPECT_FALSE(feeShown.barrierOpened) << "the barrier stays closed until the fee is paid";

    // "... processes the payment, opens the exit gate ..."
    const GateDecision exit =
        app.gate().handleQrScan(gateId, GateDirection::Exit, pass.qrCodeData(), FakePaymentGateway::kGoodToken);
    EXPECT_EQ(exit.outcome, GateOutcome::Allowed) << exit.reason;
    EXPECT_TRUE(exit.barrierOpened);
    ASSERT_EQ(system.gateway.charges.size(), 1U);
    EXPECT_EQ(system.gateway.charges.front().amount, Money::fromEgp(20));

    // "... and deactivates the QR code so it cannot be reused."
    EXPECT_EQ(app.visitorPasses().getPass(pass.id()).status(), VisitorPassStatus::Closed);
    const GateDecision reuse = app.gate().handleQrScan(gateId, GateDirection::Entry, pass.qrCodeData());
    EXPECT_EQ(reuse.outcome, GateOutcome::Denied);
    EXPECT_NE(reuse.reason.find("already been used"), std::string::npos) << reuse.reason;
}

// ---------------------------------------------------------------------------
// AT-06  Real-Time Parking Space Tracking                            (FR5 PST)
// ---------------------------------------------------------------------------
// Input: a vehicle drives into an empty spot in the Student Parking Zone
//        (and later drives out).
TEST_F(AcceptanceTest, AT06_RealTimeParkingSpaceTracking) {
    const ParkingLot lot = system.lotOf(ZoneType::Student);
    const Id spotId = lot.spots().front().id();
    const int availableBefore = app.parking().availableInZone(ZoneType::Student);
    ASSERT_GT(availableBefore, 0);

    // "The AI tool detects the newly occupied space and decreases the available spot count by 1."
    const OccupancyUpdate arrival = app.parking().vehicleArrived(lot.id(), spotId);
    EXPECT_EQ(arrival.availability.available, availableBefore - 1);
    EXPECT_EQ(app.parking().availableInZone(ZoneType::Student), availableBefore - 1)
        << "the figure the mobile app's map reads";

    // "The updated count and map status appear on the mobile app within 3 seconds."
    // (time for the system to update its figures; the screen polls every 2 seconds)
    EXPECT_LT(arrival.elapsedMs, 3000);
    EXPECT_TRUE(arrival.withinTimeLimit);
    EXPECT_EQ(app.parking().getLot(lot.id()).spot(spotId).status(), SpotStatus::Occupied);

    // "When the car leaves the available spot count increases by 1 within also 3 seconds."
    const OccupancyUpdate departure = app.parking().vehicleDeparted(lot.id(), spotId);
    EXPECT_EQ(departure.availability.available, availableBefore);
    EXPECT_LT(departure.elapsedMs, 3000);
    EXPECT_EQ(app.parking().getLot(lot.id()).spot(spotId).status(), SpotStatus::Available);
}

// ---------------------------------------------------------------------------
// AT-07  Security Patrol License Check & Violation Logging          (FR6 VLog)
// ---------------------------------------------------------------------------
// Preconditions: a security officer is logged in; a car without a valid permit
//                is parked on campus.
// Input:         the officer scans the plate, views the invalid status, selects
//                the violation type, attaches a photo, adds a text reason and
//                submits the ticket.
TEST_F(AcceptanceTest, AT07_SecurityPatrolCheckAndViolationLogging) {
    const CampusMember student = system.addStudent();
    system.registerCar(student, "ABC1234");  // registered, but no permit was bought
    system.addOfficer();
    const std::unique_ptr<User> officer = app.auth().login("officer@test.edu", TestSystem::kPassword);
    ASSERT_EQ(officer->role(), UserRole::SecurityOfficer);
    const ParkingLot lot = system.lotOf(ZoneType::Student);

    // "The app queries PID (FR3) and immediately flags and indicate the vehicle as 'Invalid / No Permit'."
    const VehicleCheck check = app.violations().checkParkedVehicle("ABC 1234", lot.id());
    EXPECT_TRUE(check.registered);
    EXPECT_FALSE(check.hasValidPass);
    EXPECT_TRUE(check.passes.empty()) << "no permit at all is linked to this car";

    // The officer submits the ticket.
    const Violation ticket = app.violations().issueTicket(
        *officer, "ABC1234", lot.id(), "NO_PERMIT", "No permit displayed or on record.", {"evidence-abc1234.jpg"});

    // "The digital ticket, fine amount, photo of the evidence, and officer notes
    //  are saved to the user's record in PID (FR3)."
    const Violation stored = app.violations().getTicket(ticket.id());
    EXPECT_EQ(stored.status(), ViolationStatus::Unpaid);
    EXPECT_EQ(stored.fineAmount(), Money::fromEgp(200)) << "the NO_PERMIT amount from the rulebook";
    ASSERT_EQ(stored.evidencePhotos().size(), 1U);
    EXPECT_EQ(stored.evidencePhotos().front(), "evidence-abc1234.jpg");
    EXPECT_EQ(stored.description(), "No permit displayed or on record.");
    EXPECT_EQ(stored.officerId(), officer->id());
    ASSERT_TRUE(stored.ownerId().has_value());
    EXPECT_EQ(*stored.ownerId(), student.id());
    EXPECT_EQ(app.violations().ticketsOf(student.id()).size(), 1U);

    // "The vehicle owner receives a notification of the new violation in their account."
    EXPECT_TRUE(contains(system.inboxTitles(student), "New parking ticket"));

    // UC-07 3a: a car with a valid permit is shown as valid and needs no ticket.
    const CampusMember other = system.addStudent("other@test.edu");
    system.registerCar(other, "OKK777");
    system.buyActivePermit(other, {"OKK777"});
    EXPECT_TRUE(app.violations().checkParkedVehicle("OKK777", lot.id()).hasValidPass);
}

// ---------------------------------------------------------------------------
// AT-08  Repeat Violator Warning at Gate Entry           (FR6 VLog, FR1 GIVIAS)
// ---------------------------------------------------------------------------
// Preconditions: a user has an active/unpaid violation stored in PID (FR3) and
//                two cars registered under their profile.
// Input:         the user drives their second registered car up to the gate.
TEST_F(AcceptanceTest, AT08_RepeatViolatorWarningAtGateEntry) {
    const CampusMember student = system.addStudent();
    const std::unique_ptr<User> officer = system.addOfficer();
    system.registerCar(student, "CAR0001", "Toyota Corolla", "Blue");
    system.registerCar(student, "CAR0002", "Kia Rio", "White");
    system.buyActivePermit(student, {"CAR0001", "CAR0002"});
    const ParkingLot lot = system.lotOf(ZoneType::Student);
    const Id gateId = system.gateOf(ZoneType::Student);

    // The unpaid violation is on the FIRST car.
    const Violation ticket =
        app.violations().issueTicket(*officer, "CAR0001", lot.id(), "WRONG_ZONE", "Parked in a staff bay.", {});
    ASSERT_EQ(ticket.status(), ViolationStatus::Unpaid);
    const std::size_t alertsBefore = system.inboxTitles(*officer).size();

    // The user arrives in the SECOND car.
    const GateDecision decision = app.gate().handleVehicle(gateId, GateDirection::Entry, TestSystem::frame("CAR0002"));

    // "GIVIAS scans the second car's plate and matches it to the user's profile in PID (FR3)."
    EXPECT_EQ(decision.plate, "CAR0002");
    EXPECT_NE(decision.holderName.find("Test Student"), std::string::npos);

    // "The system detects the existing violation history linked to their license."
    ASSERT_EQ(decision.securityAlerts.size(), 1U);
    EXPECT_NE(decision.securityAlerts.front().find("CAR0001"), std::string::npos)
        << "the alert names the ticket from the other car: " << decision.securityAlerts.front();

    // "An automatic warning and the violation details are displayed on the security officers' mobile screens."
    const std::vector<Notification> officerInbox = app.notifications().inboxOf(*officer);
    ASSERT_EQ(officerInbox.size(), alertsBefore + 1);
    EXPECT_NE(officerInbox.front().title.find("Repeat violator"), std::string::npos);
    EXPECT_NE(officerInbox.front().body.find("Parked in the wrong zone"), std::string::npos)
        << officerInbox.front().body;

    // Team decision (docs/design_decisions.md): the fine is not overdue yet, so
    // Security is alerted but entry is still allowed.
    EXPECT_EQ(decision.outcome, GateOutcome::Allowed) << decision.reason;

    // The car leaves at the end of the day (a car that is still recorded inside
    // cannot enter a second time). Once the fine is overdue the permit is
    // suspended and the gate denies entry (STD-1, AD-2).
    app.gate().handleVehicle(gateId, GateDirection::Exit, TestSystem::frame("CAR0002"));
    system.clock.advance(days(15));
    const GateDecision later = app.gate().handleVehicle(gateId, GateDirection::Entry, TestSystem::frame("CAR0002"));
    EXPECT_EQ(later.outcome, GateOutcome::Denied);
    EXPECT_NE(later.reason.find("suspended"), std::string::npos) << later.reason;
}

}  // namespace scp::test
