// Rule audit of 18 December 2026.
//
// A sister project that implements the same Phase 1 requirements was tested for
// rule mistakes and twelve were found. Each one was then checked against this
// code base. Most were already impossible here because of how the model is
// built (a permit checks its own zone, a waived ticket is not an offence, ...);
// two were real gaps and were fixed (a visit time in the past, an unchecked
// plate on a ticket). Every finding has a test below, so none of them can come
// back unnoticed. The numbers in the test names are the numbers of the audit
// list in docs/design_changes.md.

#include <gtest/gtest.h>

#include <memory>
#include <optional>
#include <set>
#include <string>

#include "common/Errors.h"
#include "support/TestSystem.h"

namespace scp::test {

class RuleAuditTest : public ::testing::Test {
protected:
    TestSystem system;
    Application& app = system.app;

    VisitorPassRequest visitorRequest(const std::string& plate) {
        VisitorPassRequest request;
        request.visitorName = "Nour";
        request.contact = "nour@example.com";
        request.plateNumber = plate;
        request.visitTime = system.clock.now();
        return request;
    }
};

TEST_F(RuleAuditTest, Audit01_ExitOfACarThatNeverEnteredFreesNoSpace) {
    const ParkingLot lot = system.lotOf(ZoneType::Student);
    app.parking().vehicleArrived(lot.id(), lot.spots().at(0).id());
    app.parking().vehicleArrived(lot.id(), lot.spots().at(1).id());
    const int availableBefore = app.parking().availableInZone(ZoneType::Student);

    for (int attempt = 0; attempt < 5; ++attempt) {
        const GateDecision exit = app.gate().handleVehicle(system.gateOf(ZoneType::Student), GateDirection::Exit,
                                                           TestSystem::frame("GHO5777"));
        EXPECT_EQ(exit.outcome, GateOutcome::Allowed) << "a car is never trapped inside";
    }

    EXPECT_EQ(app.parking().availableInZone(ZoneType::Student), availableBefore)
        << "occupancy comes from the bay cameras, so an exit with no matching entry changes nothing";
    EXPECT_EQ(system.logsFor("GHO5777").size(), 5U) << "each one is still on record for Security";
}

TEST_F(RuleAuditTest, Audit02_APermitIsTiedToItsZoneAndTheVisitorZoneSellsNone) {
    const CampusMember student = system.addStudent();
    system.registerCar(student, "ABC1234");
    system.buyActivePermit(student, {"ABC1234"});
    const int visitorSpacesBefore = app.parking().availableInZone(ZoneType::Visitor);

    const GateDecision atVisitorGate =
        app.gate().handleVehicle(system.gateOf(ZoneType::Visitor), GateDirection::Entry, TestSystem::frame("ABC1234"));
    EXPECT_EQ(atVisitorGate.outcome, GateOutcome::Denied);
    EXPECT_EQ(app.parking().availableInZone(ZoneType::Visitor), visitorSpacesBefore);

    EXPECT_THROW(app.permits().requestPermit(student.id(), ZoneType::Visitor, PermitPlan::Monthly, {"ABC1234"}),
                 ValidationError);
    for (const PermitOffer& offer : app.permits().offersFor(student.id())) {
        EXPECT_NE(offer.zone, ZoneType::Visitor) << "the visitor zone is not even offered";
    }
}

TEST_F(RuleAuditTest, Audit03_AVisitorPassOpensOnlyAVisitorGate) {
    const VisitorPass pass = app.visitorPasses().requestPass(visitorRequest("VIS100"));
    const int staffSpacesBefore = app.parking().availableInZone(ZoneType::Staff);

    for (const ZoneType zone : {ZoneType::Staff, ZoneType::Student}) {
        const GateDecision decision =
            app.gate().handleQrScan(system.gateOf(zone), GateDirection::Entry, pass.qrCodeData());
        EXPECT_EQ(decision.outcome, GateOutcome::Denied) << toLabel(zone);
    }
    EXPECT_EQ(app.parking().availableInZone(ZoneType::Staff), staffSpacesBefore);
    EXPECT_EQ(app.visitorPasses().getPass(pass.id()).status(), VisitorPassStatus::Issued)
        << "the one-time pass is not used up by the refused scans";

    EXPECT_EQ(
        app.gate().handleQrScan(system.gateOf(ZoneType::Visitor), GateDirection::Entry, pass.qrCodeData()).outcome,
        GateOutcome::Allowed);
}

TEST_F(RuleAuditTest, Audit04_AWaivedTicketIsNotCountedAsAnEarlierOffence) {
    const CampusMember student = system.addStudent();
    const std::unique_ptr<User> officer = system.addOfficer();
    const std::unique_ptr<User> admin = system.addAdmin();
    system.registerCar(student, "ABC1234");
    const Id lotId = system.lotOf(ZoneType::Student).id();

    const Violation first = app.violations().issueTicket(*officer, "ABC1234", lotId, "NO_PERMIT", "First.", {});
    const Appeal appeal = app.violations().submitAppeal(student.id(), first.id(), "I had a valid permit.", "");
    app.violations().decideAppeal(*admin, appeal.id(), true, "Permit confirmed.");

    const Violation next = app.violations().issueTicket(*officer, "ABC1234", lotId, "NO_PERMIT", "Second.", {});
    EXPECT_EQ(next.fineAmount(), Money::fromEgp(200)) << "base fine: the waived ticket was never an offence";
}

TEST_F(RuleAuditTest, Audit05_RepeatOffencesAreCountedPerOwnerAcrossAllTheirCars) {
    const CampusMember student = system.addStudent();
    const std::unique_ptr<User> officer = system.addOfficer();
    system.registerCar(student, "ABC1234");
    system.registerCar(student, "ABC1235");
    const Id lotId = system.lotOf(ZoneType::Student).id();

    app.violations().issueTicket(*officer, "ABC1234", lotId, "NO_PERMIT", "First car.", {});
    const Violation onSecondCar =
        app.violations().issueTicket(*officer, "ABC1235", lotId, "NO_PERMIT", "Second car.", {});
    EXPECT_EQ(onSecondCar.fineAmount(), Money::fromEgp(250)) << "+25%: same owner, another car";
}

TEST_F(RuleAuditTest, Audit06_ReceiptNumbersAreNeverRepeated) {
    const CampusMember student = system.addStudent();
    const std::unique_ptr<User> officer = system.addOfficer();
    system.registerCar(student, "ABC1234");
    const Id lotId = system.lotOf(ZoneType::Student).id();

    std::set<Id> receiptNumbers;
    for (int i = 0; i < 4; ++i) {
        const Violation ticket = app.violations().issueTicket(*officer, "ABC1234", lotId, "WRONG_ZONE", "Again.", {});
        const Payment payment = app.payments().pay(ticket, PaymentMethod::Gateway, FakePaymentGateway::kGoodToken);
        EXPECT_NE(payment.generateReceipt().find("PAY-" + std::to_string(payment.id())), std::string::npos);
        receiptNumbers.insert(payment.id());
    }
    EXPECT_EQ(receiptNumbers.size(), 4U)
        << "the receipt number is the payment's own database id, not a counter in memory";
}

TEST_F(RuleAuditTest, Audit07_HousekeepingPurgesOnlyWhatTheRetentionRuleAllows) {
    // The purge has no "run for anyone" entry point with a choice of what to delete:
    // MaintenanceService applies AccessLog::isEligibleForPurge and nothing else.
    const CampusMember student = system.addStudent();
    const std::unique_ptr<User> officer = system.addOfficer();
    system.registerCar(student, "ABC1234");
    system.registerCar(student, "ABC1235");
    system.buyActivePermit(student, {"ABC1234", "ABC1235"});
    const Id gateId = system.gateOf(ZoneType::Student);
    const Id lotId = system.lotOf(ZoneType::Student).id();

    for (const std::string plate : {"ABC1234", "ABC1235"}) {
        app.gate().handleVehicle(gateId, GateDirection::Entry, TestSystem::frame(plate));
        app.gate().handleVehicle(gateId, GateDirection::Exit, TestSystem::frame(plate));
    }
    app.violations().issueTicket(*officer, "ABC1234", lotId, "WRONG_ZONE", "Across two bays.", {});

    system.clock.advance(days(app.config().accessLogRetentionDays - 1));
    EXPECT_EQ(app.maintenance().runAll().accessLogsPurged, 0) << "nothing is purged early";

    system.clock.advance(days(2));
    EXPECT_EQ(app.maintenance().runAll().accessLogsPurged, 1);
    EXPECT_EQ(system.logsFor("ABC1234").size(), 1U) << "the log tied to a ticket is evidence and stays";
    EXPECT_TRUE(system.logsFor("ABC1235").empty());
}

TEST_F(RuleAuditTest, Audit08_TheGateNeverGrantsEntryOnAPlateItCouldNotRead) {
    const CampusMember student = system.addStudent();
    system.registerCar(student, "ABC1234");
    system.buyActivePermit(student, {"ABC1234"});
    const Id gateId = system.gateOf(ZoneType::Student);

    const GateDecision unreadable =
        app.gate().handleVehicle(gateId, GateDirection::Entry, TestSystem::frame("ABC1234", false));
    EXPECT_EQ(unreadable.outcome, GateOutcome::QrRequired);
    EXPECT_FALSE(unreadable.barrierOpened);

    app.gate().setGateOnline(gateId, false);
    const GateDecision offlineAndUnreadable =
        app.gate().handleVehicle(gateId, GateDirection::Entry, TestSystem::frame("ABC1234", false));
    EXPECT_FALSE(offlineAndUnreadable.barrierOpened);
    EXPECT_NE(offlineAndUnreadable.reason.find("manual override"), std::string::npos) << offlineAndUnreadable.reason;
}

TEST_F(RuleAuditTest, Audit09_AVisitorPassNeedsARealContactAValidPlateAndAVisitThatIsNotInThePast) {
    VisitorPassRequest request = visitorRequest("VIS100");

    request.contact = "call me maybe";
    EXPECT_THROW(app.visitorPasses().requestPass(request), ValidationError);
    request.contact = "01001112223";

    request.plateNumber = std::string(309, 'A');
    EXPECT_THROW(app.visitorPasses().requestPass(request), ValidationError);
    request.plateNumber = "VIS100";

    request.visitTime = system.clock.now() - Hours(2);
    EXPECT_THROW(app.visitorPasses().requestPass(request), ValidationError) << "a visit two hours ago";
    request.visitTime = system.clock.now() - Hours(23);
    EXPECT_THROW(app.visitorPasses().requestPass(request), ValidationError) << "was accepted before the audit";

    // The form is filled with "now"; a few minutes pass before it is sent.
    request.visitTime = system.clock.now() - Minutes(app.config().visitorLateRequestMinutes);
    EXPECT_NO_THROW(app.visitorPasses().requestPass(request));
    request.visitTime = system.clock.now() + days(3);
    EXPECT_NO_THROW(app.visitorPasses().requestPass(request)) << "a visit planned ahead";
}

TEST_F(RuleAuditTest, Audit10_ATicketNeedsAPlateInTheSameFormatAsARegisteredVehicle) {
    const std::unique_ptr<User> officer = system.addOfficer();
    const Id lotId = system.lotOf(ZoneType::Student).id();

    for (const std::string& plate : {std::string(309, 'A'), std::string("12"), std::string("TOOLONG12345")}) {
        EXPECT_THROW(app.violations().checkParkedVehicle(plate, lotId), ValidationError) << plate.size();
        EXPECT_THROW(app.violations().issueTicket(*officer, plate, lotId, "NO_PERMIT", "Parked on the grass.", {}),
                     ValidationError)
            << plate.size();
    }
    EXPECT_TRUE(app.violations().allTickets().empty()) << "nothing was stored";

    // An unregistered car with a normal plate is still ticketed (UC-07 6a).
    EXPECT_NO_THROW(app.violations().issueTicket(*officer, "gho 5777", lotId, "NO_PERMIT", "No permit shown.", {}));
}

TEST_F(RuleAuditTest, Audit11_AnAppealRejectedLateGivesAFullNewPaymentPeriod) {
    const CampusMember student = system.addStudent();
    const std::unique_ptr<User> officer = system.addOfficer();
    const std::unique_ptr<User> admin = system.addAdmin();
    system.registerCar(student, "ABC1234");
    const DigitalPermit permit = system.buyActivePermit(student, {"ABC1234"});
    const Violation ticket = app.violations().issueTicket(*officer, "ABC1234", system.lotOf(ZoneType::Student).id(),
                                                          "WRONG_ZONE", "Across two bays.", {});
    const Appeal appeal = app.violations().submitAppeal(student.id(), ticket.id(), "The lines were not visible.", "");

    // The admin only gets to it three weeks later, long after the original due date.
    system.clock.advance(days(21));
    app.violations().decideAppeal(*admin, appeal.id(), false, "The lines are clearly painted.");

    const Violation restored = app.violations().getTicket(ticket.id());
    EXPECT_EQ(restored.status(), ViolationStatus::Unpaid);
    EXPECT_EQ(restored.dueDate(), system.clock.now() + days(app.config().fineDueDays))
        << "counted from the decision, not from the day the ticket was written";
    EXPECT_FALSE(restored.isOverdue(system.clock.now()));
    app.permits().refreshStatusesFor(student.id());
    EXPECT_EQ(app.permits().getPermit(permit.id()).status(), PermitStatus::Active)
        << "the permit is not suspended for a fine that only just became payable";
}

TEST_F(RuleAuditTest, Audit12_TwoAccountsCannotShareOneUniversityIdOrEmail) {
    // Accounts come from the university's records, not from a sign-up form, so no
    // screen can attach one ID to two people. The database refuses it as well: the
    // e-mail address and the university ID are each unique.
    const CampusMember first = system.addStudent("omar@test.edu");
    EXPECT_ANY_THROW(system.addStudent("omar@test.edu"));
    EXPECT_ANY_THROW(app.userRepository().add(
        CampusMember(app.auth().createProfile("Other Person", "other@test.edu", "01000000009", TestSystem::kPassword),
                     first.memberId(), MemberCategory::Student, "DL-other", "Test Department")));

    const CampusMember other = system.addStudent("sara@test.edu");
    EXPECT_THROW(app.auth().updateProfile(other.id(), "01155555555", "OMAR@test.edu"), ValidationError);
    EXPECT_EQ(app.auth().login("omar@test.edu", TestSystem::kPassword)->id(), first.id());
}

}  // namespace scp::test
