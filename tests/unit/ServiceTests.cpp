// Tests of the service layer: business rules and the exception flows of the
// use case tables. They run against the real services and an in-memory SQLite
// database; only the clock and the payment provider are fakes.

#include <gtest/gtest.h>

#include <chrono>
#include <cstdio>
#include <memory>
#include <optional>
#include <set>
#include <string>

#include "app/ShowcaseDataSeeder.h"
#include "common/Errors.h"
#include "services/FeeStrategy.h"
#include "services/FinePolicy.h"
#include "support/TestSystem.h"

namespace scp::test {

// ---------------------------------------------------------------------------
// Strategies (no database needed)
// ---------------------------------------------------------------------------

TEST(FeeStrategyTest, ProRataChargesTheExactTimeParked) {
    const ProRataHourlyFee fee;
    const Money rate = Money::fromEgp(10);
    EXPECT_EQ(fee.calculate(Minutes(120), rate), Money::fromEgp(20));
    EXPECT_EQ(fee.calculate(Minutes(90), rate), Money::fromEgp(15));
    EXPECT_EQ(fee.calculate(Minutes(45), rate), Money::fromEgp(7, 50));
    EXPECT_EQ(fee.calculate(Minutes(0), rate), Money());
}

TEST(FeeStrategyTest, GracePeriodIsFreeThenChargesTheWholeStay) {
    const GracePeriodFee fee(std::make_unique<ProRataHourlyFee>(), 15);
    const Money rate = Money::fromEgp(10);
    EXPECT_EQ(fee.calculate(Minutes(15), rate), Money()) << "UC-06 5a";
    EXPECT_EQ(fee.calculate(Minutes(16), rate), rate.scaled(16, 60));
    EXPECT_NE(fee.describe(Minutes(10), rate).find("grace"), std::string::npos);
}

TEST(FeeStrategyTest, HostSponsoredIsAlwaysFree) {
    const HostSponsoredFee fee;
    EXPECT_EQ(fee.calculate(Minutes(600), Money::fromEgp(10)), Money());
}

TEST(FinePolicyTest, RepeatOffendersPayASurchargeUpToTheCap) {
    const ViolationRule rule{"NO_PERMIT", "No valid permit", Money::fromEgp(200)};
    const RulebookFinePolicy rulebook;
    const RepeatOffenderFinePolicy policy(std::make_unique<RulebookFinePolicy>(), 25, 100);

    EXPECT_EQ(rulebook.fineFor(rule, 3), Money::fromEgp(200));
    EXPECT_EQ(policy.fineFor(rule, 0), Money::fromEgp(200));
    EXPECT_EQ(policy.fineFor(rule, 1), Money::fromEgp(250));
    EXPECT_EQ(policy.fineFor(rule, 2), Money::fromEgp(300));
    EXPECT_EQ(policy.fineFor(rule, 9), Money::fromEgp(400)) << "capped at +100%";
}

// ---------------------------------------------------------------------------
// Fixture for the tests that need the whole system
// ---------------------------------------------------------------------------

class ServiceTest : public ::testing::Test {
protected:
    TestSystem system;
    Application& app = system.app;
};

// --- Accounts ---------------------------------------------------------------

TEST_F(ServiceTest, LoginReturnsTheRightSubclassAndRejectsBadCredentials) {
    system.addStudent("omar@test.edu");
    system.addAdmin();

    EXPECT_EQ(app.auth().login("OMAR@test.edu ", TestSystem::kPassword)->homePath(), "/member");
    EXPECT_EQ(app.auth().login("admin@test.edu", TestSystem::kPassword)->homePath(), "/admin");
    EXPECT_THROW(app.auth().login("omar@test.edu", "wrong"), AuthenticationError);
    EXPECT_THROW(app.auth().login("nobody@test.edu", TestSystem::kPassword), AuthenticationError);
}

TEST_F(ServiceTest, ProfileAndPasswordCanBeChanged) {
    const CampusMember student = system.addStudent("omar@test.edu");
    system.addStudent("taken@test.edu");

    app.auth().updateProfile(student.id(), "01155555555", "omar.new@test.edu");
    EXPECT_EQ(app.auth().findUser(student.id())->email(), "omar.new@test.edu");
    EXPECT_THROW(app.auth().updateProfile(student.id(), "01155555555", "taken@test.edu"), ValidationError);

    app.auth().changePassword(student.id(), TestSystem::kPassword, "Different@456");
    EXPECT_NO_THROW(app.auth().login("omar.new@test.edu", "Different@456"));
    EXPECT_THROW(app.auth().changePassword(student.id(), "wrong", "Another@789"), AuthenticationError);
    EXPECT_THROW(app.auth().changePassword(student.id(), "Different@456", "short"), ValidationError);
}

// --- UC-01 Register Vehicles --------------------------------------------------

TEST_F(ServiceTest, UC01_RejectsDuplicatePlatesAndEnforcesTheVehicleLimit) {
    const CampusMember omar = system.addStudent("omar@test.edu");
    const CampusMember sara = system.addStudent("sara@test.edu");
    system.registerCar(omar, "ABC1234");

    EXPECT_THROW(system.registerCar(omar, "ABC1234"), DuplicatePlateError) << "4a, same account";
    EXPECT_THROW(system.registerCar(sara, "abc-1234"), DuplicatePlateError) << "4a, another account";

    system.registerCar(omar, "ABC1235");
    system.registerCar(omar, "ABC1236");
    EXPECT_THROW(system.registerCar(omar, "ABC1237"), VehicleLimitExceededError) << "4b";
    EXPECT_EQ(app.vehicles().vehiclesOf(omar.id()).size(), 3U) << "failure leaves the records unchanged";
}

TEST_F(ServiceTest, UC01_4c_RegistrationNeedsTheVehicleDocument) {
    const CampusMember omar = system.addStudent();

    EXPECT_THROW(app.vehicles().registerVehicle(omar.id(), "ABC1234", "Toyota Corolla", "Blue", ""), ValidationError)
        << "4c: no document uploaded";
    EXPECT_TRUE(app.vehicles().vehiclesOf(omar.id()).empty()) << "failure creates no vehicle record";

    const Vehicle saved = app.vehicles().registerVehicle(omar.id(), "ABC1234", "Toyota Corolla", "Blue", "reg.pdf");
    EXPECT_TRUE(saved.isVerified());
}

TEST_F(ServiceTest, UC01_RemovingAVehicleEndsThePermitThatCoveredOnlyThatVehicle) {
    const CampusMember omar = system.addStudent();
    system.registerCar(omar, "ABC1234");
    system.registerCar(omar, "ABC1235");
    system.registerCar(omar, "ABC1236");
    const DigitalPermit permit = system.buyActivePermit(omar, {"ABC1234"});
    ASSERT_EQ(app.permits().permitsEndedByRemoving(omar.id(), "ABC1234").size(), 1U) << "the page can warn first";
    EXPECT_TRUE(app.permits().permitsEndedByRemoving(omar.id(), "ABC1235").empty());

    // A car without a permit simply leaves the account.
    EXPECT_TRUE(app.vehicles().removeVehicle(omar.id(), "ABC1235").endedPermits.empty());

    // The sold car was the only one on the permit: the permit ends with it.
    const VehicleRemoval removal = app.vehicles().removeVehicle(omar.id(), "abc 1234");
    EXPECT_EQ(removal.plate, "ABC1234");
    ASSERT_EQ(removal.endedPermits.size(), 1U);
    const DigitalPermit ended = app.permits().getPermit(permit.id());
    EXPECT_EQ(ended.status(), PermitStatus::Expired);
    EXPECT_EQ(ended.expiryDate(), system.clock.now()) << "it ended today, not at its paid end date";
    EXPECT_NE(ended.statusNote().find("ABC1234"), std::string::npos) << ended.statusNote();
    EXPECT_TRUE(contains(system.inboxTitles(omar), "Permit ended"));
    EXPECT_EQ(app.vehicles().vehiclesOf(omar.id()).size(), 1U) << "two of the three places are free again";

    // The plate no longer opens the gate, and the ended permit cannot be renewed for it.
    const GateDecision atGate =
        app.gate().handleVehicle(system.gateOf(ZoneType::Student), GateDirection::Entry, TestSystem::frame("ABC1234"));
    EXPECT_EQ(atGate.outcome, GateOutcome::Denied);
    EXPECT_THROW(app.permits().requestRenewal(omar.id(), permit.id(), PermitPlan::Monthly), ValidationError);

    // The member can register the new car and buy a permit for it straight away.
    system.registerCar(omar, "NEW2026");
    EXPECT_EQ(system.buyActivePermit(omar, {"NEW2026"}).status(), PermitStatus::Active);
    EXPECT_THROW(app.vehicles().removeVehicle(omar.id(), "ZZZ999"), NotFoundError) << "not this member's car";
}

TEST_F(ServiceTest, UC01_RemovingAVehicleKeepsAPermitThatStillCoversAnotherCar) {
    const CampusMember omar = system.addStudent();
    system.registerCar(omar, "ABC1234");
    system.registerCar(omar, "ABC1235");
    const DigitalPermit permit = system.buyActivePermit(omar, {"ABC1234", "ABC1235"});

    EXPECT_TRUE(app.vehicles().removeVehicle(omar.id(), "ABC1234").endedPermits.empty());

    const DigitalPermit kept = app.permits().getPermit(permit.id());
    EXPECT_EQ(kept.status(), PermitStatus::Active);
    EXPECT_FALSE(kept.covers("ABC1234"));
    EXPECT_TRUE(kept.covers("ABC1235"));
    EXPECT_FALSE(contains(system.inboxTitles(omar), "Permit ended"));
}

TEST_F(ServiceTest, UC01_AVehicleRecordedInsideTheCampusCannotBeRemoved) {
    const CampusMember omar = system.addStudent();
    system.registerCar(omar, "ABC1234");
    system.buyActivePermit(omar, {"ABC1234"});
    const Id gateId = system.gateOf(ZoneType::Student);

    app.gate().handleVehicle(gateId, GateDirection::Entry, TestSystem::frame("ABC1234"));
    EXPECT_THROW(app.vehicles().removeVehicle(omar.id(), "ABC1234"), ValidationError);
    EXPECT_EQ(app.vehicles().vehiclesOf(omar.id()).size(), 1U) << "nothing changed";

    app.gate().handleVehicle(gateId, GateDirection::Exit, TestSystem::frame("ABC1234"));
    EXPECT_NO_THROW(app.vehicles().removeVehicle(omar.id(), "ABC1234"));
    EXPECT_FALSE(app.gate().openSessionOf("ABC1234").has_value());
}

TEST_F(ServiceTest, UC01_RemovingAVehicleWithdrawsItsUnpaidPermitAndTheCashRequest) {
    const CampusMember omar = system.addStudent();
    const std::unique_ptr<User> finance = system.addFinanceOfficer();
    system.registerCar(omar, "ABC1234");
    const DigitalPermit requested =
        app.permits().requestPermit(omar.id(), ZoneType::Student, PermitPlan::Monthly, {"ABC1234"});
    const Payment cash = app.payments().pay(requested, PaymentMethod::Cash, "");

    app.vehicles().removeVehicle(omar.id(), "ABC1234");

    const DigitalPermit withdrawn = app.permits().getPermit(requested.id());
    EXPECT_EQ(withdrawn.status(), PermitStatus::Rejected) << "it never became active";
    EXPECT_TRUE(withdrawn.amountDue().isZero());
    EXPECT_TRUE(app.payments().pendingCashPayments().empty()) << "nothing is left waiting at the finance office";
    EXPECT_EQ(app.payments().getPayment(cash.id()).status(), PaymentStatus::Failed);
    EXPECT_THROW(app.payments().confirmCashPayment(cash.id(), *finance), ValidationError);
}

// --- UC-02 Purchase / Renew Digital Permit ------------------------------------

TEST_F(ServiceTest, UC02_RequestOutsideTheMembersZoneIsHeldForTheAdmin) {
    const CampusMember student = system.addStudent();
    const std::unique_ptr<User> admin = system.addAdmin();
    system.registerCar(student, "ABC1234");

    const DigitalPermit held =
        app.permits().requestPermit(student.id(), ZoneType::Staff, PermitPlan::Monthly, {"ABC1234"});
    EXPECT_EQ(held.status(), PermitStatus::PendingValidation);
    EXPECT_TRUE(held.isHeldForReview());
    ASSERT_EQ(app.permits().heldRequests().size(), 1U);
    EXPECT_TRUE(contains(system.inboxTitles(*admin), "Permit request needs review"));

    const DigitalPermit approved = app.permits().approveHeldRequest(held.id(), *admin);
    EXPECT_EQ(approved.status(), PermitStatus::PendingPayment);
    EXPECT_EQ(approved.amountDue(), Money::fromEgp(800));
    EXPECT_TRUE(app.permits().heldRequests().empty());
    EXPECT_EQ(app.audit().trail().size(), 1U);
}

TEST_F(ServiceTest, UC02_AdminCanRejectAHeldRequestWithAReason) {
    const CampusMember student = system.addStudent();
    const std::unique_ptr<User> admin = system.addAdmin();
    system.registerCar(student, "ABC1234");
    const DigitalPermit held =
        app.permits().requestPermit(student.id(), ZoneType::Accessible, PermitPlan::Weekly, {"ABC1234"});

    EXPECT_THROW(app.permits().rejectHeldRequest(held.id(), *admin, "  "), ValidationError);
    const DigitalPermit rejected = app.permits().rejectHeldRequest(held.id(), *admin, "No supporting document.");
    EXPECT_EQ(rejected.status(), PermitStatus::Rejected);
    EXPECT_TRUE(contains(system.inboxTitles(student), "Permit request rejected"));
}

TEST_F(ServiceTest, UC02_4b_UnpaidFineBlocksPurchaseUntilItIsPaid) {
    const CampusMember student = system.addStudent();
    const std::unique_ptr<User> officer = system.addOfficer();
    system.registerCar(student, "ABC1234");
    const Violation ticket = app.violations().issueTicket(*officer, "ABC1234", system.lotOf(ZoneType::Student).id(),
                                                          "NO_PERMIT", "No permit on record.", {});

    EXPECT_THROW(app.permits().requestPermit(student.id(), ZoneType::Student, PermitPlan::Monthly, {"ABC1234"}),
                 UnpaidViolationHoldError);

    app.payments().pay(ticket, PaymentMethod::Gateway, FakePaymentGateway::kGoodToken);
    EXPECT_NO_THROW(app.permits().requestPermit(student.id(), ZoneType::Student, PermitPlan::Monthly, {"ABC1234"}));
}

TEST_F(ServiceTest, UC02_4a_ZoneAtCapacityOffersAlternatives) {
    // The accessible zone has 4 spots, so 8 permits may be sold (200%).
    const std::unique_ptr<User> admin = system.addAdmin();
    for (int i = 0; i < 8; ++i) {
        const CampusMember member = system.addFaculty("member" + std::to_string(i) + "@test.edu");
        system.registerCar(member, "ACC10" + std::to_string(i));
        const DigitalPermit held = app.permits().requestPermit(member.id(), ZoneType::Accessible, PermitPlan::Weekly,
                                                               {"ACC10" + std::to_string(i)});
        app.permits().approveHeldRequest(held.id(), *admin);
    }
    const CampusMember late = system.addFaculty("late@test.edu");
    system.registerCar(late, "LAT999");
    try {
        app.permits().requestPermit(late.id(), ZoneType::Accessible, PermitPlan::Weekly, {"LAT999"});
        FAIL() << "expected CapacityError";
    } catch (const CapacityError& error) {
        EXPECT_NE(std::string(error.what()).find("Staff"), std::string::npos) << error.what();
    }
}

TEST_F(ServiceTest, UC02_5a_DeclinedPaymentLeavesThePermitUnpaid) {
    const CampusMember student = system.addStudent();
    system.registerCar(student, "ABC1234");
    const DigitalPermit requested =
        app.permits().requestPermit(student.id(), ZoneType::Student, PermitPlan::Annual, {"ABC1234"});
    EXPECT_EQ(requested.amountDue(), Money::fromEgp(4000));

    EXPECT_THROW(app.payments().pay(requested, PaymentMethod::Gateway, FakePaymentGateway::kBadToken),
                 PaymentDeclinedError);
    EXPECT_EQ(app.permits().getPermit(requested.id()).status(), PermitStatus::PendingPayment);
    ASSERT_EQ(app.payments().paymentsOf(student.id()).size(), 1U);
    EXPECT_EQ(app.payments().paymentsOf(student.id()).front().status(), PaymentStatus::Failed);

    // The user retries and succeeds.
    app.payments().pay(app.permits().getPermit(requested.id()), PaymentMethod::Gateway, FakePaymentGateway::kGoodToken);
    EXPECT_EQ(app.permits().getPermit(requested.id()).status(), PermitStatus::Active);
}

// Team decision (18 December 2026): a year of monthly permits must cost more than the annual permit,
// in every zone, so the longer commitment is always the better deal (monthly EGP 800, annual EGP 4,000).
TEST_F(ServiceTest, UC02_AnnualPermitCostsLessThanTwelveMonthlyPermits) {
    const CampusMember student = system.addStudent();
    const std::vector<PermitOffer> offers = app.permits().offersFor(student.id());
    ASSERT_FALSE(offers.empty());
    for (const PermitOffer& offer : offers) {
        std::optional<Money> monthly;
        std::optional<Money> annual;
        for (const auto& price : offer.prices) {
            if (price.first == PermitPlan::Monthly) {
                monthly = price.second;
            } else if (price.first == PermitPlan::Annual) {
                annual = price.second;
            }
        }
        ASSERT_TRUE(monthly.has_value() && annual.has_value()) << toLabel(offer.zone);
        EXPECT_EQ(*monthly, Money::fromEgp(800)) << toLabel(offer.zone);
        EXPECT_EQ(*annual, Money::fromEgp(4000)) << toLabel(offer.zone);
        EXPECT_LT(annual->piasters(), monthly->piasters() * 12) << toLabel(offer.zone);
    }
}

// Team decision (18 December 2026): weekly permits bought for a whole month must cost more than one
// monthly permit (weekly EGP 250, monthly EGP 800). A monthly permit runs 30 days and a weekly one 7,
// so 30 days of weekly permits cost weekly x 30 / 7.
TEST_F(ServiceTest, UC02_AMonthOfWeeklyPermitsCostsMoreThanAMonthlyPermit) {
    const CampusMember student = system.addStudent();
    const std::vector<PermitOffer> offers = app.permits().offersFor(student.id());
    ASSERT_FALSE(offers.empty());
    for (const PermitOffer& offer : offers) {
        std::optional<Money> weekly;
        std::optional<Money> monthly;
        for (const auto& price : offer.prices) {
            if (price.first == PermitPlan::Weekly) {
                weekly = price.second;
            } else if (price.first == PermitPlan::Monthly) {
                monthly = price.second;
            }
        }
        ASSERT_TRUE(weekly.has_value() && monthly.has_value()) << toLabel(offer.zone);
        EXPECT_EQ(*weekly, Money::fromEgp(250)) << toLabel(offer.zone);
        EXPECT_GT(weekly->piasters() * 30, monthly->piasters() * 7) << toLabel(offer.zone);
    }
}

TEST_F(ServiceTest, CashPaymentActivatesThePermitOnlyAfterFinanceConfirms) {
    const CampusMember student = system.addStudent();
    const std::unique_ptr<User> finance = system.addFinanceOfficer();
    system.registerCar(student, "ABC1234");
    const DigitalPermit requested =
        app.permits().requestPermit(student.id(), ZoneType::Student, PermitPlan::Monthly, {"ABC1234"});

    const Payment cash = app.payments().pay(requested, PaymentMethod::Cash, "");
    EXPECT_EQ(cash.status(), PaymentStatus::Pending);
    EXPECT_TRUE(system.gateway.charges.empty()) << "cash never touches the gateway";
    EXPECT_EQ(app.permits().getPermit(requested.id()).status(), PermitStatus::PendingPayment);
    EXPECT_THROW(app.payments().pay(requested, PaymentMethod::Cash, ""), ValidationError)
        << "a second request for the same item is refused";
    ASSERT_EQ(app.payments().pendingCashPayments().size(), 1U);

    const Payment confirmed = app.payments().confirmCashPayment(cash.id(), *finance);
    EXPECT_TRUE(confirmed.isCompleted());
    ASSERT_TRUE(confirmed.confirmedBy().has_value());
    EXPECT_EQ(*confirmed.confirmedBy(), finance->id());
    EXPECT_EQ(app.permits().getPermit(requested.id()).status(), PermitStatus::Active);
    EXPECT_TRUE(app.payments().pendingCashPayments().empty());
}

TEST_F(ServiceTest, UC02_RenewalExtendsTheExpiryDate) {
    const CampusMember student = system.addStudent();
    system.registerCar(student, "ABC1234");
    const DigitalPermit permit = system.buyActivePermit(student, {"ABC1234"});
    const TimePoint firstExpiry = permit.expiryDate();

    const DigitalPermit renewal = app.permits().requestRenewal(student.id(), permit.id(), PermitPlan::Weekly);
    EXPECT_EQ(renewal.amountDue(), Money::fromEgp(250));
    app.payments().pay(renewal, PaymentMethod::Gateway, FakePaymentGateway::kGoodToken);
    EXPECT_EQ(app.permits().getPermit(permit.id()).expiryDate(), firstExpiry + days(7));
}

TEST_F(ServiceTest, STD1_PermitExpiresAtItsEndDate) {
    const CampusMember student = system.addStudent();
    system.registerCar(student, "ABC1234");
    const DigitalPermit permit = system.buyActivePermit(student, {"ABC1234"});
    const Id gateId = system.gateOf(ZoneType::Student);

    system.clock.advance(days(31));
    const GateDecision decision = app.gate().handleVehicle(gateId, GateDirection::Entry, TestSystem::frame("ABC1234"));
    EXPECT_EQ(decision.outcome, GateOutcome::Denied);
    EXPECT_EQ(app.permits().getPermit(permit.id()).status(), PermitStatus::Expired);
    EXPECT_TRUE(contains(system.inboxTitles(student), "Permit expired"));
}

TEST_F(ServiceTest, STD1_OverdueFineSuspendsAndPayingItReinstates) {
    const CampusMember student = system.addStudent();
    const std::unique_ptr<User> officer = system.addOfficer();
    system.registerCar(student, "ABC1234");
    const DigitalPermit permit = system.buyActivePermit(student, {"ABC1234"});
    const Violation ticket = app.violations().issueTicket(*officer, "ABC1234", system.lotOf(ZoneType::Student).id(),
                                                          "WRONG_ZONE", "Staff bay.", {});

    system.clock.advance(days(14));
    EXPECT_EQ(app.permits().permitsOf(student.id()).front().status(), PermitStatus::Active) << "due today, not overdue";
    system.clock.advance(days(1));
    EXPECT_EQ(app.permits().permitsOf(student.id()).front().status(), PermitStatus::Suspended);

    app.payments().pay(app.violations().getTicket(ticket.id()), PaymentMethod::Gateway, FakePaymentGateway::kGoodToken);
    EXPECT_EQ(app.permits().getPermit(permit.id()).status(), PermitStatus::Active) << "Fine Paid -> Active";
}

// --- UC-03 Enter / Exit Gate with LPR -----------------------------------------

TEST_F(ServiceTest, UC03_3c_DeniesUnknownVehiclesWrongZoneAndFullLots) {
    const CampusMember student = system.addStudent();
    system.registerCar(student, "ABC1234");
    system.buyActivePermit(student, {"ABC1234"});
    const Id studentGate = system.gateOf(ZoneType::Student);
    const Id staffGate = system.gateOf(ZoneType::Staff);

    const GateDecision unknown =
        app.gate().handleVehicle(studentGate, GateDirection::Entry, TestSystem::frame("NOP999"));
    EXPECT_EQ(unknown.outcome, GateOutcome::Denied);
    EXPECT_FALSE(unknown.barrierOpened);
    EXPECT_EQ(system.logsFor("NOP999").size(), 1U) << "the denied attempt is logged";
    EXPECT_FALSE(system.logsFor("NOP999").front().wasGranted());

    const GateDecision wrongZone =
        app.gate().handleVehicle(staffGate, GateDirection::Entry, TestSystem::frame("ABC1234"));
    EXPECT_EQ(wrongZone.outcome, GateOutcome::Denied);
    EXPECT_NE(wrongZone.reason.find("Staff"), std::string::npos) << wrongZone.reason;

    // Fill the student lot through the camera events, then try to enter.
    const ParkingLot lot = system.lotOf(ZoneType::Student);
    for (const ParkingSpot& spot : lot.spots()) {
        app.parking().vehicleArrived(lot.id(), spot.id());
    }
    const GateDecision full = app.gate().handleVehicle(studentGate, GateDirection::Entry, TestSystem::frame("ABC1234"));
    EXPECT_EQ(full.outcome, GateOutcome::Denied);
    EXPECT_NE(full.reason.find("full"), std::string::npos) << full.reason;
}

TEST_F(ServiceTest, UC03_ExitClosesTheSessionAndFreesTheSpot) {
    const CampusMember student = system.addStudent();
    system.registerCar(student, "ABC1234");
    system.buyActivePermit(student, {"ABC1234"});
    const Id gateId = system.gateOf(ZoneType::Student);
    const int availableBefore = app.parking().availableInZone(ZoneType::Student);

    app.gate().handleVehicle(gateId, GateDirection::Entry, TestSystem::frame("ABC1234"));
    EXPECT_EQ(app.parking().availableInZone(ZoneType::Student), availableBefore - 1) << "the nearest spot is reserved";

    system.clock.advance(Hours(3));
    const GateDecision exit = app.gate().handleVehicle(gateId, GateDirection::Exit, TestSystem::frame("ABC1234"));
    EXPECT_EQ(exit.outcome, GateOutcome::Allowed);
    EXPECT_EQ(app.parking().availableInZone(ZoneType::Student), availableBefore);
    ASSERT_EQ(system.logsFor("ABC1234").size(), 1U);
    ASSERT_TRUE(system.logsFor("ABC1234").front().exitTimestamp().has_value());
    EXPECT_EQ(*system.logsFor("ABC1234").front().exitTimestamp(), system.clock.now());
}

TEST_F(ServiceTest, UC03_ACarAlreadyInsideCannotEnterAgainUntilItLeaves) {
    const CampusMember student = system.addStudent();
    system.registerCar(student, "ABC1234");
    system.buyActivePermit(student, {"ABC1234"});
    const Id gateId = system.gateOf(ZoneType::Student);
    const int availableBefore = app.parking().availableInZone(ZoneType::Student);

    const GateDecision first = app.gate().handleVehicle(gateId, GateDirection::Entry, TestSystem::frame("ABC1234"));
    ASSERT_EQ(first.outcome, GateOutcome::Allowed) << first.reason;
    ASSERT_TRUE(first.spot.has_value()) << "the held bay feeds 'Guide me to my bay'";
    EXPECT_EQ(app.parking().availableInZone(ZoneType::Student), availableBefore - 1);

    // The same car asks again without having left: refused, and no second bay is taken.
    for (int attempt = 0; attempt < 3; ++attempt) {
        const GateDecision again =
            app.gate().handleVehicle(gateId, GateDirection::Entry, TestSystem::frame("abc 1234"));
        EXPECT_EQ(again.outcome, GateOutcome::Denied);
        EXPECT_FALSE(again.barrierOpened);
        EXPECT_NE(again.reason.find("already inside"), std::string::npos) << again.reason;
    }
    EXPECT_EQ(app.parking().availableInZone(ZoneType::Student), availableBefore - 1);
    int openSessions = 0;
    int refusals = 0;
    for (const AccessLog& log : system.logsFor("ABC1234")) {
        openSessions += log.isOpenSession() ? 1 : 0;
        refusals += log.wasGranted() ? 0 : 1;
    }
    EXPECT_EQ(openSessions, 1) << "one car, one open entry";
    EXPECT_EQ(refusals, 3) << "every refused attempt is logged";

    // After a normal exit the car is welcome again.
    app.gate().handleVehicle(gateId, GateDirection::Exit, TestSystem::frame("ABC1234"));
    EXPECT_EQ(app.parking().availableInZone(ZoneType::Student), availableBefore);
    const GateDecision back = app.gate().handleVehicle(gateId, GateDirection::Entry, TestSystem::frame("ABC1234"));
    EXPECT_EQ(back.outcome, GateOutcome::Allowed) << back.reason;
}

TEST_F(ServiceTest, UC03_1a_QrEntryIsRefusedOnceEveryCarOnThePermitIsInside) {
    const CampusMember student = system.addStudent();
    system.registerCar(student, "ABC1234");
    system.registerCar(student, "ABC1235");
    const DigitalPermit permit = system.buyActivePermit(student, {"ABC1234", "ABC1235"});
    const Id gateId = system.gateOf(ZoneType::Student);

    const GateDecision first = app.gate().handleQrScan(gateId, GateDirection::Entry, permit.qrCodeData());
    const GateDecision second = app.gate().handleQrScan(gateId, GateDirection::Entry, permit.qrCodeData());
    EXPECT_EQ(first.outcome, GateOutcome::Allowed) << first.reason;
    EXPECT_EQ(second.outcome, GateOutcome::Allowed) << second.reason;
    EXPECT_EQ(first.plate, "ABC1234");
    EXPECT_EQ(second.plate, "ABC1235") << "the entry is logged against the car that is not inside yet";

    const GateDecision third = app.gate().handleQrScan(gateId, GateDirection::Entry, permit.qrCodeData());
    EXPECT_EQ(third.outcome, GateOutcome::Denied);
    EXPECT_NE(third.reason.find("already inside"), std::string::npos) << third.reason;
}

TEST_F(ServiceTest, UC06_AVisitorCarStillInsideCannotEnterOnASecondPass) {
    const Id gateId = system.gateOf(ZoneType::Visitor);
    VisitorPassRequest request;
    request.visitorName = "Nour";
    request.contact = "nour@example.com";
    request.plateNumber = "VIS100";
    request.visitTime = system.clock.now();
    const VisitorPass firstPass = app.visitorPasses().requestPass(request);
    const VisitorPass secondPass = app.visitorPasses().requestPass(request);

    EXPECT_EQ(app.gate().handleQrScan(gateId, GateDirection::Entry, firstPass.qrCodeData()).outcome,
              GateOutcome::Allowed);
    const GateDecision again = app.gate().handleQrScan(gateId, GateDirection::Entry, secondPass.qrCodeData());
    EXPECT_EQ(again.outcome, GateOutcome::Denied);
    EXPECT_NE(again.reason.find("already inside"), std::string::npos) << again.reason;
    EXPECT_EQ(app.visitorPasses().getPass(secondPass.id()).status(), VisitorPassStatus::Issued)
        << "the second pass is not used up by the refused attempt";
}

TEST_F(ServiceTest, UC03_5a_OverrideForANamedCarCorrectsAMissedExit) {
    const CampusMember student = system.addStudent();
    const std::unique_ptr<User> officer = system.addOfficer();
    system.registerCar(student, "ABC1234");
    system.buyActivePermit(student, {"ABC1234"});
    const Id gateId = system.gateOf(ZoneType::Student);
    const int availableBefore = app.parking().availableInZone(ZoneType::Student);

    // The car entered, then left without the exit camera recording it.
    app.gate().handleVehicle(gateId, GateDirection::Entry, TestSystem::frame("ABC1234"));
    ASSERT_EQ(app.gate().handleVehicle(gateId, GateDirection::Entry, TestSystem::frame("ABC1234")).outcome,
              GateOutcome::Denied);

    EXPECT_THROW(app.gate().manualOverride(gateId, *officer, "Missed exit", "not a plate"), ValidationError);
    const GateDecision manual = app.gate().manualOverride(gateId, *officer, "Missed exit this morning", "abc 1234");
    EXPECT_TRUE(manual.barrierOpened);
    EXPECT_EQ(manual.plate, "ABC1234");
    EXPECT_FALSE(app.gate().openSessionOf("ABC1234").has_value()) << "the wrong record is closed";
    EXPECT_EQ(app.parking().availableInZone(ZoneType::Student), availableBefore) << "and its bay is free again";
    bool audited = false;
    for (const AuditLog& entry : app.audit().trail()) {
        audited = audited || entry.details.find("ABC1234") != std::string::npos;
    }
    EXPECT_TRUE(audited) << "the override names the car in the audit trail";

    // From now on the plate camera lets the car in as usual.
    EXPECT_EQ(app.gate().handleVehicle(gateId, GateDirection::Entry, TestSystem::frame("ABC1234")).outcome,
              GateOutcome::Allowed);
}

TEST_F(ServiceTest, UC03_3d_OfflineGateCannotSeeTheRecordSoItKeepsOneOpenEntry) {
    const CampusMember student = system.addStudent();
    system.registerCar(student, "ABC1234");
    system.buyActivePermit(student, {"ABC1234"});
    const Id gateId = system.gateOf(ZoneType::Student);
    const int availableBefore = app.parking().availableInZone(ZoneType::Student);

    app.gate().handleVehicle(gateId, GateDirection::Entry, TestSystem::frame("ABC1234"));
    app.gate().setGateOnline(gateId, false);  // the gate can no longer ask the server who is inside

    const GateDecision offline = app.gate().handleVehicle(gateId, GateDirection::Entry, TestSystem::frame("ABC1234"));
    EXPECT_EQ(offline.outcome, GateOutcome::Allowed) << "an offline gate decides from its backup list alone";
    int openSessions = 0;
    for (const AccessLog& log : system.logsFor("ABC1234")) {
        openSessions += log.isOpenSession() ? 1 : 0;
    }
    EXPECT_EQ(openSessions, 1) << "the earlier entry was closed, so the car is counted once";
    EXPECT_EQ(app.parking().availableInZone(ZoneType::Student), availableBefore - 1) << "and it holds one bay";
}

TEST_F(ServiceTest, FindMyCarKnowsTheBayHeldAtTheGate) {
    const CampusMember student = system.addStudent();
    system.registerCar(student, "ABC1234");
    system.buyActivePermit(student, {"ABC1234"});
    EXPECT_FALSE(app.parking().spotHeldFor("ABC1234").has_value());

    const GateDecision entry =
        app.gate().handleVehicle(system.gateOf(ZoneType::Student), GateDirection::Entry, TestSystem::frame("ABC1234"));
    ASSERT_TRUE(entry.spot.has_value());
    const std::optional<SpotAssignment> held = app.parking().spotHeldFor("abc-1234");
    ASSERT_TRUE(held.has_value());
    EXPECT_EQ(held->spotId, entry.spot->spotId);

    // The bay camera sees the car park: the bay keeps the plate, so the owner can still find the car.
    app.parking().vehicleArrived(held->lotId, held->spotId);
    system.clock.advance(Hours(2));
    app.maintenance().runAll();
    ASSERT_TRUE(app.parking().spotHeldFor("ABC1234").has_value());
    EXPECT_EQ(app.parking().spotHeldFor("ABC1234")->spotCode, entry.spot->spotCode);

    app.gate().handleVehicle(system.gateOf(ZoneType::Student), GateDirection::Exit, TestSystem::frame("ABC1234"));
    EXPECT_FALSE(app.parking().spotHeldFor("ABC1234").has_value());
}

TEST_F(ServiceTest, UC03_DriverChoosesAFreeSpotAndKeepsOneHoldPerCar) {
    const CampusMember student = system.addStudent();
    system.registerCar(student, "ABC1234");
    system.buyActivePermit(student, {"ABC1234"});
    const ParkingLot lot = system.lotOf(ZoneType::Student);
    const Id fifth = lot.spots().at(4).id();
    const Id seventh = lot.spots().at(6).id();
    const int availableBefore = app.parking().availableInZone(ZoneType::Student);

    const SpotAssignment chosen = app.parking().reserveChosenSpot(lot.id(), fifth, "abc 1234");
    EXPECT_EQ(chosen.spotId, fifth) << "the spot the driver clicked, not the nearest one";
    EXPECT_EQ(chosen.heldUntil, system.clock.now() + Minutes(app.config().spotReservationMinutes));
    EXPECT_EQ(app.parking().getLot(lot.id()).spot(fifth).heldForPlate(), "ABC1234");

    // Choosing another spot moves the hold.
    app.parking().reserveChosenSpot(lot.id(), seventh, "ABC1234");
    EXPECT_EQ(app.parking().getLot(lot.id()).spot(fifth).status(), SpotStatus::Available);
    EXPECT_EQ(app.parking().getLot(lot.id()).spot(seventh).status(), SpotStatus::Reserved);
    EXPECT_EQ(app.parking().availableInZone(ZoneType::Student), availableBefore - 1);

    // A spot that is not free cannot be chosen, and the existing hold is untouched.
    const Id taken = lot.spots().at(0).id();
    app.parking().vehicleArrived(lot.id(), taken);
    EXPECT_THROW(app.parking().reserveChosenSpot(lot.id(), taken, "ABC1234"), CapacityError);
    EXPECT_EQ(app.parking().getLot(lot.id()).spot(seventh).status(), SpotStatus::Reserved);

    // A hold in another lot is released too: one spot per car.
    const ParkingLot staffLot = system.lotOf(ZoneType::Staff);
    const std::optional<SpotAssignment> elsewhere = app.parking().reserveNearestSpot(staffLot.id(), "ABC1234");
    ASSERT_TRUE(elsewhere.has_value());
    EXPECT_EQ(app.parking().getLot(lot.id()).spot(seventh).status(), SpotStatus::Available);
    app.parking().reserveChosenSpot(lot.id(), seventh, "ABC1234");
    EXPECT_EQ(app.parking().getLot(staffLot.id()).spot(elsewhere->spotId).status(), SpotStatus::Available);

    // At the gate the car keeps the spot it chose (UC-03 step 5).
    const GateDecision entry =
        app.gate().handleVehicle(system.gateOf(ZoneType::Student), GateDirection::Entry, TestSystem::frame("ABC1234"));
    EXPECT_EQ(entry.outcome, GateOutcome::Allowed) << entry.reason;
    EXPECT_NE(entry.directions.find(lot.spots().at(6).spotCode()), std::string::npos) << entry.directions;
}

TEST_F(ServiceTest, UC03_3d_OfflineGateUsesItsBackupAllowList) {
    const CampusMember student = system.addStudent();
    system.registerCar(student, "ABC1234");
    system.buyActivePermit(student, {"ABC1234"});  // activating the permit syncs the allow-lists
    const Id gateId = system.gateOf(ZoneType::Student);

    app.gate().setGateOnline(gateId, false);  // "internet or server outage"

    const GateDecision known = app.gate().handleVehicle(gateId, GateDirection::Entry, TestSystem::frame("ABC1234"));
    EXPECT_EQ(known.outcome, GateOutcome::Allowed) << known.reason;
    EXPECT_EQ(known.method, ValidationMethod::OfflineAllowList);
    EXPECT_TRUE(known.offlineMode);

    const GateDecision stranger = app.gate().handleVehicle(gateId, GateDirection::Entry, TestSystem::frame("NOP999"));
    EXPECT_EQ(stranger.outcome, GateOutcome::Denied);

    const GateDecision qr = app.gate().handleQrScan(gateId, GateDirection::Entry, "DP-anything");
    EXPECT_EQ(qr.outcome, GateOutcome::Denied) << "QR codes need the server";
}

TEST_F(ServiceTest, UC03_5a_BarrierFaultAlertsSecurityAndOfficerCanOverride) {
    const CampusMember student = system.addStudent();
    const std::unique_ptr<User> officer = system.addOfficer();
    system.registerCar(student, "ABC1234");
    system.buyActivePermit(student, {"ABC1234"});
    const Id gateId = system.gateOf(ZoneType::Student);
    system.barrier.setFault(gateId, true);

    const GateDecision decision = app.gate().handleVehicle(gateId, GateDirection::Entry, TestSystem::frame("ABC1234"));
    EXPECT_EQ(decision.outcome, GateOutcome::Allowed);
    EXPECT_FALSE(decision.barrierOpened);
    EXPECT_TRUE(decision.barrierFault);
    ASSERT_FALSE(system.inboxTitles(*officer).empty());
    EXPECT_NE(system.inboxTitles(*officer).front().find("hardware fault"), std::string::npos);

    EXPECT_THROW(app.gate().manualOverride(gateId, *officer, ""), ValidationError);
    EXPECT_THROW(app.gate().manualOverride(gateId, student, "let me in"), AuthorizationError);
    const GateDecision manual = app.gate().manualOverride(gateId, *officer, "Barrier motor fault");
    EXPECT_TRUE(manual.barrierOpened);
    EXPECT_EQ(manual.method, ValidationMethod::ManualOverride);
}

TEST_F(ServiceTest, FR1_FeatureMismatchAlertsSecurity) {
    const CampusMember student = system.addStudent();
    system.registerCar(student, "ABC1234", "Toyota Corolla", "Blue");
    system.buyActivePermit(student, {"ABC1234"});

    const GateDecision decision = app.gate().handleVehicle(system.gateOf(ZoneType::Student), GateDirection::Entry,
                                                           TestSystem::frame("ABC1234", true, "Red", "BMW X5"));
    ASSERT_EQ(decision.securityAlerts.size(), 1U);
    EXPECT_NE(decision.securityAlerts.front().find("mismatch"), std::string::npos);
}

// --- UC-05 / UC-06 Visitors ----------------------------------------------------

TEST_F(ServiceTest, UC05_3b_NoPassWhenVisitorParkingIsFull) {
    const ParkingLot lot = system.lotOf(ZoneType::Visitor);
    for (const ParkingSpot& spot : lot.spots()) {
        app.parking().vehicleArrived(lot.id(), spot.id());
    }
    VisitorPassRequest request;
    request.visitorName = "Nour";
    request.contact = "01001112223";
    request.plateNumber = "VIS100";
    request.visitTime = system.clock.now();
    EXPECT_THROW(app.visitorPasses().requestPass(request), CapacityError);
}

TEST_F(ServiceTest, UC05_VisitorChoosesASpotInTheVisitorLotWhileThePassIsValid) {
    VisitorPassRequest request;
    request.visitorName = "Nour";
    request.contact = "01001112223";
    request.plateNumber = "VIS100";
    request.visitTime = system.clock.now();
    const VisitorPass pass = app.visitorPasses().requestPass(request);
    const ParkingLot visitorLot = system.lotOf(ZoneType::Visitor);
    const ParkingLot studentLot = system.lotOf(ZoneType::Student);

    EXPECT_THROW(app.visitorPasses().holdChosenSpot(pass, studentLot.id(), studentLot.spots().front().id()),
                 AuthorizationError)
        << "visitors park in the visitor lot only";

    const SpotAssignment held =
        app.visitorPasses().holdChosenSpot(pass, visitorLot.id(), visitorLot.spots().at(2).id());
    EXPECT_EQ(app.parking().getLot(visitorLot.id()).spot(held.spotId).heldForPlate(), "VIS100");
    const std::optional<SpotAssignment> nearest = app.visitorPasses().holdNearestSpot(pass, visitorLot.id());
    ASSERT_TRUE(nearest.has_value());
    EXPECT_EQ(nearest->spotId, held.spotId) << "asking for the nearest keeps the spot already held";

    // An unused pass is valid for 24 hours; after that no spot can be held for it.
    system.clock.advance(Hours(25));
    EXPECT_FALSE(app.visitorPasses().canHoldSpot(pass));
    EXPECT_THROW(app.visitorPasses().holdNearestSpot(pass, visitorLot.id()), ValidationError);
}

TEST_F(ServiceTest, UC06_5a_ExitWithinGracePeriodOrWithSponsorIsFree) {
    const Id gateId = system.gateOf(ZoneType::Visitor);
    const CampusMember host = system.addFaculty("host@test.edu");
    VisitorPassRequest request;
    request.visitorName = "Nour";
    request.contact = "01001112223";
    request.plateNumber = "VIS100";
    request.visitTime = system.clock.now();

    // Within the 15-minute grace period: no payment, barrier opens immediately.
    const VisitorPass quick = app.visitorPasses().requestPass(request);
    app.gate().handleQrScan(gateId, GateDirection::Entry, quick.qrCodeData());
    system.clock.advance(Minutes(10));
    const GateDecision quickExit = app.gate().handleQrScan(gateId, GateDirection::Exit, quick.qrCodeData());
    EXPECT_EQ(quickExit.outcome, GateOutcome::Allowed) << quickExit.reason;
    EXPECT_TRUE(system.gateway.charges.empty());
    EXPECT_EQ(app.visitorPasses().getPass(quick.id()).status(), VisitorPassStatus::Closed);

    // Sponsored by the faculty host: free however long the stay.
    request.plateNumber = "VIS200";
    request.hostEmail = "host@test.edu";
    const VisitorPass hosted = app.visitorPasses().requestPass(request);
    EXPECT_TRUE(contains(system.inboxTitles(host), "A visitor named you as host"));
    app.visitorPasses().sponsor(host.id(), hosted.id());
    app.gate().handleQrScan(gateId, GateDirection::Entry, hosted.qrCodeData());
    system.clock.advance(Hours(5));
    const GateDecision hostedExit = app.gate().handleQrScan(gateId, GateDirection::Exit, hosted.qrCodeData());
    EXPECT_EQ(hostedExit.outcome, GateOutcome::Allowed) << hostedExit.reason;
    EXPECT_TRUE(system.gateway.charges.empty());
}

TEST_F(ServiceTest, UC06_6a_DeclinedExitPaymentKeepsTheBarrierClosedAndAllowsRetry) {
    const Id gateId = system.gateOf(ZoneType::Visitor);
    VisitorPassRequest request;
    request.visitorName = "Nour";
    request.contact = "nour@example.com";
    request.plateNumber = "VIS100";
    request.visitTime = system.clock.now();
    const VisitorPass pass = app.visitorPasses().requestPass(request);
    app.gate().handleQrScan(gateId, GateDirection::Entry, pass.qrCodeData());
    system.clock.advance(Hours(1));

    const GateDecision declined =
        app.gate().handleQrScan(gateId, GateDirection::Exit, pass.qrCodeData(), FakePaymentGateway::kBadToken);
    EXPECT_EQ(declined.outcome, GateOutcome::Denied);
    EXPECT_FALSE(declined.barrierOpened);
    EXPECT_EQ(app.visitorPasses().getPass(pass.id()).status(), VisitorPassStatus::Inside);

    const GateDecision retry =
        app.gate().handleQrScan(gateId, GateDirection::Exit, pass.qrCodeData(), FakePaymentGateway::kGoodToken);
    EXPECT_EQ(retry.outcome, GateOutcome::Allowed) << retry.reason;
    EXPECT_EQ(app.visitorPasses().getPass(pass.id()).status(), VisitorPassStatus::Closed);
}

TEST_F(ServiceTest, StudentsCannotSponsorVisitors) {
    const CampusMember student = system.addStudent("host@test.edu");
    VisitorPassRequest request;
    request.visitorName = "Nour";
    request.contact = "nour@example.com";
    request.plateNumber = "VIS100";
    request.visitTime = system.clock.now();
    request.hostEmail = "host@test.edu";
    const VisitorPass pass = app.visitorPasses().requestPass(request);
    EXPECT_THROW(app.visitorPasses().sponsor(student.id(), pass.id()), AuthorizationError);

    request.hostEmail = "nobody@test.edu";
    request.plateNumber = "VIS200";
    EXPECT_THROW(app.visitorPasses().requestPass(request), ValidationError);
}

// --- UC-04 / UC-07 Violations --------------------------------------------------

TEST_F(ServiceTest, UC07_ParkedCheckTreatsPermitsAndVisitorPassesAlike) {
    const ParkingLot visitorLot = system.lotOf(ZoneType::Visitor);
    VisitorPassRequest request;
    request.visitorName = "Nour";
    request.contact = "nour@example.com";
    request.plateNumber = "VIS100";
    request.visitTime = system.clock.now();
    const VisitorPass pass = app.visitorPasses().requestPass(request);

    EXPECT_FALSE(app.violations().checkParkedVehicle("VIS100", visitorLot.id()).hasValidPass)
        << "the pass was issued but the car never came through the gate";
    app.gate().handleQrScan(system.gateOf(ZoneType::Visitor), GateDirection::Entry, pass.qrCodeData());
    const VehicleCheck parked = app.violations().checkParkedVehicle("VIS100", visitorLot.id());
    EXPECT_TRUE(parked.hasValidPass);
    EXPECT_FALSE(parked.registered);

    // The same visitor parked in the student lot is in the wrong zone.
    EXPECT_FALSE(app.violations().checkParkedVehicle("VIS100", system.lotOf(ZoneType::Student).id()).hasValidPass);
}

TEST_F(ServiceTest, UC07_6a_UnregisteredPlateIsTicketedAndFlaggedAtTheGate) {
    const std::unique_ptr<User> officer = system.addOfficer();
    const Violation ticket = app.violations().issueTicket(*officer, "GHO5777", system.lotOf(ZoneType::Staff).id(),
                                                          "NO_PERMIT", "Unknown vehicle in a staff bay.", {});
    EXPECT_FALSE(ticket.ownerId().has_value());

    const GateDecision decision =
        app.gate().handleVehicle(system.gateOf(ZoneType::Staff), GateDirection::Entry, TestSystem::frame("GHO5777"));
    EXPECT_EQ(decision.outcome, GateOutcome::Denied);
    EXPECT_EQ(decision.securityAlerts.size(), 1U);
}

TEST_F(ServiceTest, SD5_SecondOffenceCarriesTheRepeatSurcharge) {
    const CampusMember student = system.addStudent();
    const std::unique_ptr<User> officer = system.addOfficer();
    system.registerCar(student, "ABC1234");
    const Id lotId = system.lotOf(ZoneType::Student).id();

    const Violation first = app.violations().issueTicket(*officer, "ABC1234", lotId, "NO_PERMIT", "First.", {});
    const Violation second = app.violations().issueTicket(*officer, "ABC1234", lotId, "NO_PERMIT", "Second.", {});
    EXPECT_EQ(first.fineAmount(), Money::fromEgp(200));
    EXPECT_EQ(second.fineAmount(), Money::fromEgp(250));
    EXPECT_THROW(app.violations().issueTicket(student, "ABC1234", lotId, "NO_PERMIT", "x", {}), AuthorizationError);
}

TEST_F(ServiceTest, UC04_AcceptedAppealWaivesTheFineAndRejectedAppealRestoresIt) {
    const CampusMember student = system.addStudent();
    const std::unique_ptr<User> officer = system.addOfficer();
    const std::unique_ptr<User> admin = system.addAdmin();
    system.registerCar(student, "ABC1234");
    const Id lotId = system.lotOf(ZoneType::Student).id();
    const Violation first = app.violations().issueTicket(*officer, "ABC1234", lotId, "NO_PERMIT", "First.", {});
    const Violation second = app.violations().issueTicket(*officer, "ABC1234", lotId, "WRONG_ZONE", "Second.", {});

    // 3a: dispute within the window -> "Under Appeal", routed to the Parking Admin.
    const Appeal appeal =
        app.violations().submitAppeal(student.id(), first.id(), "I had a valid day pass.", "pass.jpg");
    EXPECT_EQ(app.violations().getTicket(first.id()).status(), ViolationStatus::UnderAppeal);
    EXPECT_TRUE(contains(system.inboxTitles(*admin), "New appeal to review"));
    EXPECT_THROW(app.payments().pay(app.violations().getTicket(first.id()), PaymentMethod::Gateway,
                                    FakePaymentGateway::kGoodToken),
                 ValidationError)
        << "nothing is payable while the appeal is open";

    app.violations().decideAppeal(*admin, appeal.id(), true, "Day pass confirmed.");
    EXPECT_EQ(app.violations().getTicket(first.id()).status(), ViolationStatus::Waived);
    EXPECT_TRUE(contains(system.inboxTitles(student), "Appeal accepted"));

    const Appeal weak = app.violations().submitAppeal(student.id(), second.id(), "I was only there briefly.", "");
    EXPECT_THROW(app.violations().decideAppeal(*officer, weak.id(), false, "no"), AuthorizationError);
    app.violations().decideAppeal(*admin, weak.id(), false, "Not a valid reason.");
    EXPECT_EQ(app.violations().getTicket(second.id()).status(), ViolationStatus::Unpaid);
    EXPECT_THROW(app.violations().decideAppeal(*admin, weak.id(), true, "changed my mind"),
                 InvalidStateTransitionError);

    // Another member cannot see or appeal this ticket.
    const CampusMember other = system.addStudent("other@test.edu");
    EXPECT_THROW(app.violations().submitAppeal(other.id(), second.id(), "Not mine.", ""), NotFoundError);
}

// --- UC-08 Update Parking Fees / Lot Capacity -----------------------------------

TEST_F(ServiceTest, UC08_NewTariffChangesTheNextFeeAndIsAudited) {
    const std::unique_ptr<User> admin = system.addAdmin();
    TariffInput input;
    input.kind = TariffKind::VisitorHourly;
    input.amountText = "25";
    input.label = "Graduation day";
    app.admin().addTariff(*admin, input);

    EXPECT_EQ(app.admin().feeSchedule().visitorHourlyRate(system.clock.now()), Money::fromEgp(25));
    ASSERT_EQ(app.audit().trail().size(), 1U);
    EXPECT_NE(app.audit().trail().front().details.find("EGP 25.00"), std::string::npos);
    EXPECT_NE(app.audit().trail().front().actorName.find("Test Admin"), std::string::npos);
}

TEST_F(ServiceTest, UC08_5a_InvalidInputIsRejectedAndNothingChanges) {
    const std::unique_ptr<User> admin = system.addAdmin();
    const CampusMember student = system.addStudent();
    const Id lotId = system.lotOf(ZoneType::Student).id();

    TariffInput negative;
    negative.amountText = "-10";
    EXPECT_THROW(app.admin().addTariff(*admin, negative), ValidationError);

    TariffInput badWindow;
    badWindow.amountText = "10";
    badWindow.effectiveFrom = system.clock.now();
    badWindow.effectiveTo = system.clock.now() - Hours(1);
    EXPECT_THROW(app.admin().addTariff(*admin, badWindow), ValidationError);

    EXPECT_THROW(app.admin().updateLotCapacity(*admin, lotId, "twelve"), ValidationError);
    EXPECT_THROW(app.admin().updateLotCapacity(*admin, lotId, "-3"), ValidationError);
    EXPECT_THROW(app.admin().updateLotCapacity(student, lotId, "5"), AuthorizationError);

    EXPECT_EQ(app.admin().feeSchedule().visitorHourlyRate(system.clock.now()), Money::fromEgp(10));
    EXPECT_EQ(app.parking().getLot(lotId).totalCapacity(), 12);
    EXPECT_TRUE(app.audit().trail().empty());
}

TEST_F(ServiceTest, UC08_5b_CapacityBelowOccupancyWarnsAndBlocksEntries) {
    const std::unique_ptr<User> admin = system.addAdmin();
    const CampusMember student = system.addStudent();
    system.registerCar(student, "ABC1234");
    system.buyActivePermit(student, {"ABC1234"});
    const ParkingLot lot = system.lotOf(ZoneType::Student);
    app.parking().vehicleArrived(lot.id(), lot.spots()[0].id());
    app.parking().vehicleArrived(lot.id(), lot.spots()[1].id());

    const CapacityChange change = app.admin().updateLotCapacity(*admin, lot.id(), "1");
    EXPECT_FALSE(change.warning.empty());
    EXPECT_EQ(app.parking().getLot(lot.id()).occupiedCount(), 2) << "parked cars are not removed";

    const GateDecision decision =
        app.gate().handleVehicle(system.gateOf(ZoneType::Student), GateDirection::Entry, TestSystem::frame("ABC1234"));
    EXPECT_EQ(decision.outcome, GateOutcome::Denied);
}

// --- UC-09 Process Refunds -------------------------------------------------------

TEST_F(ServiceTest, UC09_RefundsArePartialOrFullAuditedAndNeverExcessive) {
    const CampusMember student = system.addStudent();
    const std::unique_ptr<User> finance = system.addFinanceOfficer();
    system.registerCar(student, "ABC1234");
    system.buyActivePermit(student, {"ABC1234"});
    const Payment payment = app.payments().paymentsOf(student.id()).front();

    EXPECT_THROW(app.payments().refund(payment.id(), Money::fromEgp(50), "", *finance), ValidationError)
        << "the justification is mandatory";
    EXPECT_THROW(app.payments().refund(payment.id(), payment.amount() + Money::fromEgp(1), "Too much", *finance),
                 RefundError)
        << "3a: one pound more than was paid";

    const Refund partial = app.payments().refund(payment.id(), Money::fromEgp(100), "Billing overcharge", *finance);
    EXPECT_FALSE(partial.reference.empty());
    EXPECT_EQ(app.payments().getPayment(payment.id()).status(), PaymentStatus::PartiallyRefunded);
    ASSERT_EQ(system.gateway.refundedReferences.size(), 1U);
    EXPECT_EQ(system.gateway.refundedReferences.front(), payment.gatewayRefId())
        << "only the original reference is sent, no card data";

    // 6a: the gateway fails, so nothing changes.
    const Money rest = payment.amount() - Money::fromEgp(100);
    system.gateway.refundsWork = false;
    EXPECT_THROW(app.payments().refund(payment.id(), rest, "Permit cancelled", *finance), PaymentDeclinedError);
    EXPECT_EQ(app.payments().getPayment(payment.id()).refundedAmount(), Money::fromEgp(100));
    EXPECT_EQ(app.payments().refunds().size(), 1U) << "the failed refund is not recorded as a refund";
    EXPECT_TRUE(contains(system.inboxTitles(*finance), "Refund failed, retry needed"));

    system.gateway.refundsWork = true;
    app.payments().refund(payment.id(), rest, "Permit cancelled", *finance);
    EXPECT_EQ(app.payments().getPayment(payment.id()).status(), PaymentStatus::Refunded);
    EXPECT_EQ(app.payments().refunds().size(), 2U);
    EXPECT_TRUE(contains(system.inboxTitles(student), "Refund issued"));
}

// --- US-12 Reports and housekeeping ----------------------------------------------

TEST_F(ServiceTest, US12_ReportCountsEntriesRevenueAndTickets) {
    const CampusMember student = system.addStudent();
    const std::unique_ptr<User> officer = system.addOfficer();
    system.registerCar(student, "ABC1234");
    system.buyActivePermit(student, {"ABC1234"});
    const Id gateId = system.gateOf(ZoneType::Student);
    app.gate().handleVehicle(gateId, GateDirection::Entry, TestSystem::frame("ABC1234"));
    app.gate().handleVehicle(gateId, GateDirection::Entry, TestSystem::frame("NOP999"));
    app.violations().issueTicket(*officer, "ABC1234", system.lotOf(ZoneType::Student).id(), "WRONG_ZONE", "x", {});

    const SystemReport report = app.reports().generate(system.clock.now() - days(1), system.clock.now() + days(1));
    EXPECT_EQ(report.entriesGranted, 1);
    EXPECT_EQ(report.entriesDenied, 1);
    EXPECT_EQ(report.permitRevenue, Money::fromEgp(800));
    EXPECT_EQ(report.netRevenue, Money::fromEgp(800));
    EXPECT_EQ(report.ticketsIssued, 1);
    EXPECT_EQ(report.ticketsUnpaid, 1);
    EXPECT_EQ(report.activePermits, 1);
    EXPECT_NE(app.reports().toCsv(report).find("Revenue,Permits (EGP),800.00"), std::string::npos);
    EXPECT_THROW(app.reports().generate(system.clock.now(), system.clock.now()), ValidationError);
}

TEST_F(ServiceTest, MaintenanceReleasesExpiredReservationsAndExpiresUnusedPasses) {
    const CampusMember student = system.addStudent();
    system.registerCar(student, "ABC1234");
    system.buyActivePermit(student, {"ABC1234"});
    const int availableBefore = app.parking().availableInZone(ZoneType::Student);
    app.gate().handleVehicle(system.gateOf(ZoneType::Student), GateDirection::Entry, TestSystem::frame("ABC1234"));

    VisitorPassRequest request;
    request.visitorName = "Nour";
    request.contact = "nour@example.com";
    request.plateNumber = "VIS100";
    request.visitTime = system.clock.now();
    const VisitorPass pass = app.visitorPasses().requestPass(request);

    system.clock.advance(Minutes(11));  // the 10-minute hold on the spot has run out
    EXPECT_EQ(app.maintenance().runAll().reservationsReleased, 1);
    EXPECT_EQ(app.parking().availableInZone(ZoneType::Student), availableBefore);

    system.clock.advance(Hours(25));
    EXPECT_EQ(app.maintenance().runAll().visitorPassesExpired, 1);
    EXPECT_EQ(app.visitorPasses().getPass(pass.id()).status(), VisitorPassStatus::Expired);
}

TEST_F(ServiceTest, DataSurvivesClosingAndReopeningTheDatabaseFile) {
    const std::string path = ::testing::TempDir() + "scp_persistence_test.db";
    std::remove(path.c_str());
    Id studentId = 0;
    {
        Application first(
            path, ExternalSystems{system.clock, system.gateway, system.recognizer, system.barrier, system.hasher});
        DemoDataSeeder(first).seedReferenceData();
        studentId = first.userRepository().add(
            CampusMember(first.auth().createProfile("Omar", "omar@test.edu", "01000000000", TestSystem::kPassword),
                         "S1", MemberCategory::Student, "DL-1", "CS"));
        first.vehicles().registerVehicle(studentId, "ABC1234", "Toyota Corolla", "Blue", "doc.pdf");
    }  // the application and its database connection are destroyed here: "the program was closed"
    {
        Application second(
            path, ExternalSystems{system.clock, system.gateway, system.recognizer, system.barrier, system.hasher});
        EXPECT_NO_THROW(second.auth().login("omar@test.edu", TestSystem::kPassword));
        ASSERT_EQ(second.vehicles().vehiclesOf(studentId).size(), 1U);
        EXPECT_EQ(second.vehicles().vehiclesOf(studentId).front().plateNumber(), "ABC1234");
        EXPECT_EQ(second.parking().lots().size(), 4U);
    }
    std::remove(path.c_str());
}

// --- Full demo data --------------------------------------------------------------

/// The "full demo" is built only through the services, so it must run without a
/// single rule being broken and leave records of every kind for the screens.
TEST(ShowcaseDataTest, FullDemoRunsThroughTheRulesAndCoversEveryState) {
    FakeClock clock;
    SimulatedPaymentGateway gateway;  // the seeder pays with the simulated provider's tokens
    SimulatedPlateRecognizer recognizer;
    SimulatedBarrier barrier;
    Sha256PasswordHasher hasher;
    Application app(":memory:", ExternalSystems{clock, gateway, recognizer, barrier, hasher});
    const TimePoint startedAt = clock.now();

    ShowcaseDataSeeder(app, [&clock](TimePoint time) {
        clock.advance(std::chrono::duration_cast<std::chrono::seconds>(time - clock.now()));
    }).seed();
    EXPECT_EQ(clock.now(), startedAt) << "the seeder comes back to the time it started";
    app.maintenance().runAll();

    std::set<PermitStatus> permits;
    for (const DigitalPermit& permit : app.permitRepository().findAll()) {
        permits.insert(permit.status());
    }
    for (const PermitStatus status :
         {PermitStatus::Active, PermitStatus::Expired, PermitStatus::Suspended, PermitStatus::PendingValidation,
          PermitStatus::PendingPayment, PermitStatus::Rejected}) {
        EXPECT_EQ(permits.count(status), 1U) << "no permit is " << toLabel(status);
    }

    std::set<ViolationStatus> tickets;
    for (const Violation& violation : app.violations().allTickets()) {
        tickets.insert(violation.status());
    }
    for (const ViolationStatus status :
         {ViolationStatus::Unpaid, ViolationStatus::UnderAppeal, ViolationStatus::Paid, ViolationStatus::Waived}) {
        EXPECT_EQ(tickets.count(status), 1U) << "no ticket is " << toLabel(status);
    }

    std::set<VisitorPassStatus> visitors;
    for (const VisitorPass& pass : app.visitorPasses().allPasses()) {
        visitors.insert(pass.status());
    }
    EXPECT_EQ(visitors.size(), 4U) << "Issued, Inside, Closed and Expired passes";

    std::set<PaymentStatus> payments;
    for (const Payment& payment : app.payments().allPayments()) {
        payments.insert(payment.status());
    }
    EXPECT_EQ(payments.size(), 5U) << "Completed, Pending, Failed, Refunded and PartiallyRefunded payments";

    int granted = 0;
    int denied = 0;
    for (const AccessLog& log : app.gate().accessLogs()) {
        (log.wasGranted() ? granted : denied)++;
    }
    EXPECT_GT(granted, 50) << "two weeks of daily traffic";
    EXPECT_GT(denied, 0) << "refused cars are part of the story too";

    int occupied = 0;
    int held = 0;
    int closed = 0;
    for (const ParkingLot& lot : app.parking().lots()) {
        occupied += lot.occupiedCount();
        held += lot.reservedCount();
        closed += lot.outOfServiceCount();
    }
    EXPECT_GT(occupied, 5);
    EXPECT_EQ(held, 1) << "tomorrow's visitor picked a bay";
    EXPECT_EQ(closed, 2);
    EXPECT_FALSE(app.violations().pendingAppeals().empty());
    EXPECT_FALSE(app.payments().pendingCashPayments().empty());
    EXPECT_FALSE(app.permits().heldRequests().empty());
}

}  // namespace scp::test
