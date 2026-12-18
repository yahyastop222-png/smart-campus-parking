// Unit tests of the model classes: each test exercises one class by itself,
// with no database and no services.

#include <gtest/gtest.h>

#include <cstddef>

#include "common/Errors.h"
#include "common/Sha256.h"
#include "common/StringUtil.h"
#include "models/AccessLog.h"
#include "models/CampusMember.h"
#include "models/DigitalPermit.h"
#include "models/FeeSchedule.h"
#include "models/FinanceOfficer.h"
#include "models/Money.h"
#include "models/ParkingAdmin.h"
#include "models/ParkingLot.h"
#include "models/Payment.h"
#include "models/SecurityOfficer.h"
#include "models/Vehicle.h"
#include "models/Violation.h"
#include "models/VisitorPass.h"

namespace scp::test {

namespace {

const TimePoint kNow = TimePoint(std::chrono::seconds(1772442000));

DigitalPermit newPermitRequest() {
    return DigitalPermit::createRequest(7, ZoneType::Student, PermitPlan::Monthly, {"ABC1234"}, "DP-test", kNow);
}

DigitalPermit activePermit() {
    DigitalPermit permit = newPermitRequest();
    permit.approve(Money::fromEgp(300));
    permit.markPaid(kNow);
    return permit;
}

PassCheckContext contextFor(ZoneType zone, PassCheckPurpose purpose, TimePoint now, const std::string& plate = "") {
    PassCheckContext context;
    context.now = now;
    context.lotZone = zone;
    context.purpose = purpose;
    context.plate = plate;
    return context;
}

VisitorPass newVisitorPass() {
    return VisitorPass::createRequest("Nour", "nour@example.com", "VIS100", kNow, kNow, Hours(24), Minutes(15),
                                      "VP-test");
}

}  // namespace

// ---------------------------------------------------------------------------
// Money
// ---------------------------------------------------------------------------

TEST(MoneyTest, KeepsExactPiastersAndFormats) {
    EXPECT_EQ(Money::fromEgp(4000).format(), "EGP 4,000.00");
    EXPECT_EQ(Money::fromEgp(12, 5).format(), "EGP 12.05");
    EXPECT_EQ((Money::parse("0.10") + Money::parse("0.20")).piasters(), 30) << "no floating-point drift";
    EXPECT_EQ(Money::parse("12.5"), Money::fromEgp(12, 50));
}

TEST(MoneyTest, RejectsInvalidAmounts) {
    EXPECT_THROW(Money::parse("-5"), ValidationError);
    EXPECT_THROW(Money::parse("abc"), ValidationError);
    EXPECT_THROW(Money::parse("1.234"), ValidationError);
    EXPECT_THROW(Money::parse(""), ValidationError);
}

TEST(MoneyTest, ScalesWithRounding) {
    EXPECT_EQ(Money::fromEgp(10).scaled(120, 60), Money::fromEgp(20));
    EXPECT_EQ(Money::fromEgp(10).scaled(1, 60), Money::fromPiasters(17)) << "16.67 piasters rounds to 17";
    EXPECT_EQ(Money::fromEgp(200).percent(25), Money::fromEgp(50));
}

// ---------------------------------------------------------------------------
// SHA-256 and text helpers
// ---------------------------------------------------------------------------

TEST(Sha256Test, MatchesPublishedTestVectors) {
    EXPECT_EQ(sha256Hex(""), "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    EXPECT_EQ(sha256Hex("abc"), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    EXPECT_EQ(sha256Hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"),
              "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
}

TEST(StringUtilTest, NormalisesAndValidatesPlates) {
    EXPECT_EQ(normalizePlate(" abc-1234 "), "ABC1234");
    EXPECT_TRUE(isValidPlateFormat("ABC1234"));
    EXPECT_TRUE(isValidPlateFormat("AB123"));
    EXPECT_FALSE(isValidPlateFormat("A1234"));
    EXPECT_FALSE(isValidPlateFormat("ABCD123"));
    EXPECT_FALSE(isValidPlateFormat("ABC12"));
    EXPECT_FALSE(isValidPlateFormat("1234ABC"));
}

// ---------------------------------------------------------------------------
// Users: abstraction, inheritance, polymorphism
// ---------------------------------------------------------------------------

TEST(UserTest, EachSubclassAnswersTheAbstractQuestionsItsOwnWay) {
    UserProfile profile;
    profile.name = "Someone";
    profile.email = "someone@campus.edu";

    const CampusMember member(profile, "S1", MemberCategory::Student, "DL-1", "CS");
    const SecurityOfficer officer(profile, "SEC-1", ZoneType::Staff);
    const ParkingAdmin admin(profile, "ADM-1", "Senior");
    const FinanceOfficer finance(profile, "FIN-1");

    // The same call on the base type gives a different answer per subclass.
    const std::vector<const User*> users = {&member, &officer, &admin, &finance};
    std::vector<std::string> homes;
    for (const User* user : users) {
        homes.push_back(user->homePath());
    }
    EXPECT_EQ(homes, (std::vector<std::string>{"/member", "/security", "/admin", "/finance"}));
    EXPECT_EQ(member.roleTitle(), "Student");
    EXPECT_EQ(member.profileFacts().size(), 4U);
    EXPECT_EQ(finance.profileFacts().front().second, "FIN-1");
    EXPECT_EQ(member.homeZone(), ZoneType::Student);
    EXPECT_FALSE(member.canSponsorVisitors());
}

TEST(UserTest, UpdateProfileValidatesInput) {
    UserProfile profile;
    profile.email = "a@campus.edu";
    CampusMember member(profile, "S1", MemberCategory::Faculty, "DL-1", "CS");

    member.updateProfile("0100 123 4567", "New@Campus.edu");
    EXPECT_EQ(member.email(), "new@campus.edu");
    EXPECT_THROW(member.updateProfile("12", "new@campus.edu"), ValidationError);
    EXPECT_THROW(member.updateProfile("01001234567", "not-an-email"), ValidationError);
    EXPECT_EQ(member.homeZone(), ZoneType::Staff);
    EXPECT_TRUE(member.canSponsorVisitors());
}

// ---------------------------------------------------------------------------
// DigitalPermit: state diagram STD-1
// ---------------------------------------------------------------------------

TEST(DigitalPermitTest, FollowsTheHappyPathOfStd1) {
    DigitalPermit permit = newPermitRequest();
    EXPECT_EQ(permit.status(), PermitStatus::PendingValidation);

    permit.approve(Money::fromEgp(300));
    EXPECT_EQ(permit.status(), PermitStatus::PendingPayment);
    EXPECT_EQ(permit.amountDue(), Money::fromEgp(300));

    permit.markPaid(kNow);
    EXPECT_EQ(permit.status(), PermitStatus::Active);
    EXPECT_EQ(permit.expiryDate(), kNow + days(30));
    EXPECT_TRUE(permit.amountDue().isZero());
    EXPECT_EQ(permit.feePaid(), Money::fromEgp(300));

    permit.suspend("an unpaid fine is overdue");
    EXPECT_EQ(permit.status(), PermitStatus::Suspended);
    permit.reinstate();
    EXPECT_EQ(permit.status(), PermitStatus::Active);
    permit.expire();
    EXPECT_EQ(permit.status(), PermitStatus::Expired);
}

TEST(DigitalPermitTest, RefusesTransitionsTheStateDiagramDoesNotAllow) {
    DigitalPermit pending = newPermitRequest();
    EXPECT_THROW(pending.markPaid(kNow), InvalidStateTransitionError) << "cannot pay before validation";
    EXPECT_THROW(pending.suspend("x"), InvalidStateTransitionError);
    EXPECT_THROW(pending.expire(), InvalidStateTransitionError);

    DigitalPermit rejected = newPermitRequest();
    rejected.reject("Zone not allowed");
    EXPECT_EQ(rejected.status(), PermitStatus::Rejected);
    EXPECT_THROW(rejected.approve(Money::fromEgp(300)), InvalidStateTransitionError);

    DigitalPermit active = activePermit();
    EXPECT_THROW(active.approve(Money::fromEgp(300)), InvalidStateTransitionError);
    EXPECT_THROW(active.reinstate(), InvalidStateTransitionError);
}

TEST(DigitalPermitTest, ValidatePassChecksStatusZonePlateAndDate) {
    const DigitalPermit permit = activePermit();
    EXPECT_TRUE(permit.validatePass(contextFor(ZoneType::Student, PassCheckPurpose::GateEntry, kNow, "ABC1234")).valid);
    EXPECT_TRUE(permit.validatePass(contextFor(ZoneType::Student, PassCheckPurpose::GateEntry, kNow)).valid)
        << "an unread plate (QR fallback) is accepted";

    EXPECT_FALSE(permit.validatePass(contextFor(ZoneType::Staff, PassCheckPurpose::GateEntry, kNow, "ABC1234")).valid);
    EXPECT_FALSE(permit.validatePass(contextFor(ZoneType::Student, PassCheckPurpose::GateEntry, kNow, "ZZZ999")).valid);
    EXPECT_FALSE(
        permit.validatePass(contextFor(ZoneType::Student, PassCheckPurpose::GateEntry, kNow + days(31), "ABC1234"))
            .valid);

    const DigitalPermit unpaid = newPermitRequest();
    const PassCheckResult result =
        unpaid.validatePass(contextFor(ZoneType::Student, PassCheckPurpose::GateEntry, kNow, "ABC1234"));
    EXPECT_FALSE(result.valid);
    EXPECT_FALSE(result.reason.empty()) << "Liskov: an unusable pass returns a reason, it does not throw";
}

TEST(DigitalPermitTest, RenewalExtendsARunningPermitAndRestartsALapsedOne) {
    DigitalPermit running = activePermit();
    running.requestRenewal(PermitPlan::Weekly, Money::fromEgp(100));
    running.markPaid(kNow + days(10));
    EXPECT_EQ(running.expiryDate(), kNow + days(37)) << "30 days already bought + 7 more";

    DigitalPermit lapsed = activePermit();
    lapsed.expire();
    lapsed.requestRenewal(PermitPlan::Monthly, Money::fromEgp(300));
    lapsed.markPaid(kNow + days(40));
    EXPECT_EQ(lapsed.status(), PermitStatus::Active);
    EXPECT_EQ(lapsed.expiryDate(), kNow + days(70)) << "a fresh 30 days from the renewal date";
}

TEST(DigitalPermitTest, LinksASecondVehicleAndKeepsAtLeastOne) {
    DigitalPermit permit = activePermit();
    permit.linkVehicle("xyz-987");
    EXPECT_TRUE(permit.covers("XYZ987"));
    EXPECT_EQ(permit.vehiclePlates().size(), 2U);
    permit.linkVehicle("XYZ987");
    EXPECT_EQ(permit.vehiclePlates().size(), 2U) << "linking twice does not duplicate";

    permit.unlinkVehicle("ABC1234");
    EXPECT_THROW(permit.unlinkVehicle("XYZ987"), ValidationError);
}

// ---------------------------------------------------------------------------
// VisitorPass
// ---------------------------------------------------------------------------

TEST(VisitorPassTest, IsOneTimeUse) {
    VisitorPass pass = newVisitorPass();
    const PassCheckContext entry = contextFor(ZoneType::Visitor, PassCheckPurpose::GateEntry, kNow);
    const PassCheckContext exit = contextFor(ZoneType::Visitor, PassCheckPurpose::GateExit, kNow + Hours(2));

    EXPECT_TRUE(pass.validatePass(entry).valid);
    EXPECT_FALSE(pass.validatePass(exit).valid) << "cannot leave before entering";

    pass.recordEntry(kNow, Money::fromEgp(10), 3);
    EXPECT_FALSE(pass.validatePass(entry).valid) << "cannot enter twice";
    EXPECT_TRUE(pass.validatePass(exit).valid);
    EXPECT_TRUE(pass.amountDue().isZero()) << "nothing is due until the exit is recorded";

    pass.recordExit(kNow + Hours(2), Money::fromEgp(20));
    EXPECT_EQ(pass.amountDue(), Money::fromEgp(20));
    pass.markPaid(kNow + Hours(2));
    EXPECT_EQ(pass.status(), VisitorPassStatus::Closed);
    EXPECT_FALSE(pass.validatePass(entry).valid);
    EXPECT_THROW(pass.recordEntry(kNow, Money::fromEgp(10), 3), InvalidStateTransitionError);
}

TEST(VisitorPassTest, ValidatesRequestFieldsAndZone) {
    EXPECT_THROW(VisitorPass::createRequest("", "a@b.com", "VIS100", kNow, kNow, Hours(24), Minutes(15), "q"),
                 ValidationError);
    EXPECT_THROW(VisitorPass::createRequest("Nour", "nope", "VIS100", kNow, kNow, Hours(24), Minutes(15), "q"),
                 ValidationError);
    EXPECT_THROW(VisitorPass::createRequest("Nour", "a@b.com", "12", kNow, kNow, Hours(24), Minutes(15), "q"),
                 ValidationError);

    const VisitorPass pass = newVisitorPass();
    EXPECT_FALSE(pass.validatePass(contextFor(ZoneType::Student, PassCheckPurpose::GateEntry, kNow)).valid);
    EXPECT_FALSE(pass.validatePass(contextFor(ZoneType::Visitor, PassCheckPurpose::GateEntry, kNow + Hours(25))).valid)
        << "expired after the validity window";
}

TEST(VisitorPassTest, OnlyTheNamedHostCanSponsor) {
    VisitorPass pass = newVisitorPass();
    EXPECT_THROW(pass.sponsorBy(5), AuthorizationError) << "no host was named";
    pass.attachHost(5);
    EXPECT_THROW(pass.sponsorBy(6), AuthorizationError);
    pass.sponsorBy(5);
    EXPECT_TRUE(pass.isHostSponsored());
}

// ---------------------------------------------------------------------------
// ParkingSpot and ParkingLot: state diagram STD-2 and composition
// ---------------------------------------------------------------------------

TEST(ParkingSpotTest, FollowsStd2) {
    ParkingLot lot = ParkingLot::createWithSpots("A", "Lot A", ZoneType::Student, 3, kNow);
    ParkingSpot& spot = lot.spotAt(0);
    EXPECT_EQ(spot.status(), SpotStatus::Available);

    spot.reserve("ABC1234", kNow + Minutes(10), kNow);
    EXPECT_EQ(spot.status(), SpotStatus::Reserved);
    EXPECT_FALSE(spot.expireReservationIfDue(kNow + Minutes(5)));
    spot.occupy(kNow + Minutes(6));
    EXPECT_EQ(spot.status(), SpotStatus::Occupied);
    spot.release(kNow + Hours(1));
    EXPECT_EQ(spot.status(), SpotStatus::Available);

    spot.reserve("ABC1234", kNow + Minutes(10), kNow);
    EXPECT_TRUE(spot.expireReservationIfDue(kNow + Minutes(11))) << "Reserved Expiration";
    EXPECT_EQ(spot.status(), SpotStatus::Available);

    spot.takeOutOfService(kNow);
    EXPECT_THROW(spot.reserve("ABC1234", kNow, kNow), InvalidStateTransitionError);
    EXPECT_THROW(spot.occupy(kNow), InvalidStateTransitionError);
    spot.returnToService(kNow);
    EXPECT_EQ(spot.status(), SpotStatus::Available);
    EXPECT_THROW(spot.release(kNow), InvalidStateTransitionError);
}

TEST(ParkingLotTest, CountsAvailabilityFromItsSpotsAndFindsTheClosest) {
    ParkingLot lot = ParkingLot::createWithSpots("A", "Lot A", ZoneType::Student, 3, kNow);
    EXPECT_EQ(lot.availableSpotsCount(), 3);
    EXPECT_EQ(lot.findClosestEmptySpot()->spotCode(), "A-01");

    lot.spotAt(0).occupy(kNow);
    EXPECT_EQ(lot.availableSpotsCount(), 2);
    EXPECT_EQ(lot.findClosestEmptySpot()->spotCode(), "A-02");

    lot.spotAt(1).occupy(kNow);
    lot.spotAt(2).occupy(kNow);
    EXPECT_TRUE(lot.isFull());
    EXPECT_EQ(lot.findClosestEmptySpot(), nullptr);
}

TEST(ParkingLotTest, CapacityBelowOccupancyBlocksNewEntriesWithoutRemovingCars) {
    ParkingLot lot = ParkingLot::createWithSpots("A", "Lot A", ZoneType::Student, 4, kNow);
    lot.spotAt(0).occupy(kNow);
    lot.spotAt(1).occupy(kNow);

    lot.changeCapacity(1, kNow);  // UC-08 5b
    EXPECT_EQ(lot.occupiedCount(), 2);
    EXPECT_TRUE(lot.isFull());

    lot.spotAt(0).release(kNow);
    lot.spotAt(1).release(kNow);
    EXPECT_EQ(lot.availableSpotsCount(), 1) << "capacity limits it even though four spots are free";

    lot.changeCapacity(6, kNow);
    EXPECT_EQ(lot.spots().size(), 6U) << "growing the lot adds spots";
    EXPECT_THROW(lot.changeCapacity(-1, kNow), ValidationError);
}

TEST(ParkingLotTest, DriverCanChooseOnlyAFreeSpotUnderCapacity) {
    ParkingLot lot = ParkingLot::createWithSpots("A", "Lot A", ZoneType::Student, 3, kNow);
    for (int index = 0; index < 3; ++index) {
        lot.spotAt(static_cast<std::size_t>(index)).assignIds(index + 1, 1);
    }
    EXPECT_EQ(lot.spotToHold(3).spotCode(), "A-03") << "any free spot, not only the closest";

    lot.spotAt(0).occupy(kNow);
    EXPECT_THROW(lot.spotToHold(1), CapacityError) << "an occupied spot";
    EXPECT_THROW(lot.spotToHold(99), NotFoundError);

    lot.changeCapacity(1, kNow);  // UC-08 5b: the one parked car already fills the lowered capacity
    EXPECT_THROW(lot.spotToHold(2), CapacityError) << "free paint, but no room under the capacity";
}

// ---------------------------------------------------------------------------
// Violation: state diagram STD-3 with the appeal states
// ---------------------------------------------------------------------------

TEST(ViolationTest, FollowsStd3IncludingAppeals) {
    Violation ticket = Violation::detect("abc1234", 7, 9, 1, "NO_PERMIT", "No valid permit", "No permit shown", kNow);
    EXPECT_EQ(ticket.status(), ViolationStatus::Detected);
    EXPECT_TRUE(ticket.amountDue().isZero());

    ticket.confirm(Money::fromEgp(200), kNow + days(14));
    EXPECT_EQ(ticket.status(), ViolationStatus::Unpaid);
    EXPECT_EQ(ticket.amountDue(), Money::fromEgp(200));
    EXPECT_TRUE(ticket.isOutstanding());
    EXPECT_FALSE(ticket.isOverdue(kNow + days(14)));
    EXPECT_TRUE(ticket.isOverdue(kNow + days(15)));

    ticket.submitAppeal(kNow + days(2), 7);
    EXPECT_EQ(ticket.status(), ViolationStatus::UnderAppeal);
    EXPECT_FALSE(ticket.isOverdue(kNow + days(30))) << "an appeal pauses the due date";
    EXPECT_THROW(ticket.markPaid(kNow), InvalidStateTransitionError);

    ticket.rejectAppeal(kNow + days(20));
    EXPECT_EQ(ticket.status(), ViolationStatus::Unpaid);
    ticket.markPaid(kNow + days(5));
    EXPECT_EQ(ticket.status(), ViolationStatus::Paid);
    EXPECT_THROW(ticket.markPaid(kNow), InvalidStateTransitionError) << "a paid ticket cannot be paid again";
}

TEST(ViolationTest, AppealWindowAndDismissal) {
    Violation late = Violation::detect("ABC1234", 7, 9, 1, "NO_PERMIT", "No valid permit", "No permit shown", kNow);
    late.confirm(Money::fromEgp(200), kNow + days(14));
    EXPECT_THROW(late.submitAppeal(kNow + days(8), 7), ValidationError) << "the 7-day window has closed";

    Violation waived = Violation::detect("ABC1234", 7, 9, 1, "NO_PERMIT", "No valid permit", "No permit shown", kNow);
    waived.confirm(Money::fromEgp(200), kNow + days(14));
    waived.submitAppeal(kNow, 7);
    waived.acceptAppeal();
    EXPECT_EQ(waived.status(), ViolationStatus::Waived);
    EXPECT_FALSE(waived.isOutstanding());

    Violation dismissed = Violation::detect("ABC1234", 7, 9, 1, "NO_PERMIT", "No valid permit", "Checked", kNow);
    dismissed.dismiss();
    EXPECT_EQ(dismissed.status(), ViolationStatus::Dismissed);
    EXPECT_THROW(dismissed.confirm(Money::fromEgp(1), kNow), InvalidStateTransitionError);

    EXPECT_THROW(Violation::detect("ABC1234", 7, 9, 1, "NO_PERMIT", "No valid permit", "  ", kNow), ValidationError)
        << "the officer must describe what was observed";
}

// ---------------------------------------------------------------------------
// Payment, AccessLog, FeeSchedule, Vehicle
// ---------------------------------------------------------------------------

TEST(PaymentTest, RefundsNeverExceedWhatWasPaid) {
    Payment payment =
        Payment::create(7, PayableType::Permit, 1, "Monthly permit", Money::fromEgp(300), PaymentMethod::Gateway, kNow);
    EXPECT_TRUE(payment.refundableAmount().isZero()) << "a pending payment cannot be refunded";
    payment.complete("GW-1", kNow);

    payment.applyRefund(Money::fromEgp(100));
    EXPECT_EQ(payment.status(), PaymentStatus::PartiallyRefunded);
    EXPECT_EQ(payment.refundableAmount(), Money::fromEgp(200));
    EXPECT_THROW(payment.applyRefund(Money::fromEgp(201)), RefundError);

    payment.applyRefund(Money::fromEgp(200));
    EXPECT_EQ(payment.status(), PaymentStatus::Refunded);
    EXPECT_THROW(payment.applyRefund(Money::fromEgp(1)), RefundError) << "already fully refunded";
    EXPECT_NE(payment.generateReceipt().find("GW-1"), std::string::npos);
}

TEST(AccessLogTest, PurgeRuleKeepsLogsLinkedToViolations) {
    AccessLogRecord record;
    record.plateNumber = "ABC1234";
    record.entryTimestamp = kNow;
    record.granted = true;
    AccessLog ordinary(record);
    AccessLog evidence(record);
    evidence.linkToViolation(42);

    EXPECT_FALSE(ordinary.isEligibleForPurge(kNow + days(30), 30));
    EXPECT_TRUE(ordinary.isEligibleForPurge(kNow + days(31), 30));
    EXPECT_FALSE(evidence.isEligibleForPurge(kNow + days(365), 30));

    ordinary.recordExit(kNow + days(3));
    EXPECT_FALSE(ordinary.isEligibleForPurge(kNow + days(31), 30)) << "age counts from the exit";
    EXPECT_THROW(ordinary.recordExit(kNow), InvalidStateTransitionError);
}

TEST(FeeScheduleTest, SpecialEventRateTakesOverAndEndsByItself) {
    Tariff standard;
    standard.id = 1;
    standard.kind = TariffKind::VisitorHourly;
    standard.zone = ZoneType::Visitor;
    standard.amount = Money::fromEgp(10);
    standard.effectiveFrom = kNow - days(100);

    Tariff graduationDay = standard;
    graduationDay.id = 2;
    graduationDay.amount = Money::fromEgp(25);
    graduationDay.effectiveFrom = kNow + days(1);
    graduationDay.effectiveTo = kNow + days(2);

    const FeeSchedule schedule({standard, graduationDay});
    EXPECT_EQ(schedule.visitorHourlyRate(kNow), Money::fromEgp(10));
    EXPECT_EQ(schedule.visitorHourlyRate(kNow + days(1) + Hours(3)), Money::fromEgp(25));
    EXPECT_EQ(schedule.visitorHourlyRate(kNow + days(3)), Money::fromEgp(10));
    EXPECT_THROW(schedule.permitPrice(ZoneType::Staff, PermitPlan::Annual, kNow), NotFoundError);
}

TEST(VehicleTest, RegistrationRulesAndFeatureMatch) {
    EXPECT_THROW(Vehicle::registerNew(1, "12", "Kia", "Red", "doc.pdf", kNow), ValidationError);
    EXPECT_THROW(Vehicle::registerNew(1, "ABC1234", "", "Red", "doc.pdf", kNow), ValidationError);
    EXPECT_THROW(Vehicle::registerNew(1, "ABC1234", "Kia", "Red", "", kNow), ValidationError) << "UC-01 4c";

    const Vehicle vehicle = Vehicle::registerNew(1, "abc 1234", "Kia Rio", "Red", "doc.pdf", kNow);
    EXPECT_EQ(vehicle.plateNumber(), "ABC1234");
    EXPECT_TRUE(vehicle.matchesFeatures("red", "kia rio"));
    EXPECT_TRUE(vehicle.matchesFeatures("", "")) << "nothing detected is not a mismatch";
    EXPECT_FALSE(vehicle.matchesFeatures("Blue", "Kia Rio"));
}

}  // namespace scp::test
