#include "app/ShowcaseDataSeeder.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <optional>
#include <utility>

#include "adapters/SimulatedDevices.h"
#include "app/DemoDataSeeder.h"
#include "common/Errors.h"
#include "common/TimeUtil.h"

namespace scp {

namespace {

const char* const kRegistrationDocument = "seed-registration.pdf";
const char* const kOfficerEmail = "officer@campus.edu";
const char* const kAdminEmail = "admin@campus.edu";
const char* const kFinanceEmail = "finance@campus.edu";

CameraFrame frameOf(const std::string& plate) {
    CameraFrame frame;
    frame.plateText = plate;
    frame.plateReadable = true;
    return frame;
}

}  // namespace

ShowcaseDataSeeder::ShowcaseDataSeeder(Application& application, SetClock setClock)
    : app_(application), setClock_(std::move(setClock)) {
    // Who drives to campus, through which gate, and on which days of the story.
    commuters_ = {
        {"ABC1234", ZoneType::Student, 0, kHistoryDays, 1},  // Omar, the main demo student
        {"KRM4521", ZoneType::Student, 0, 8, 1},             // Karim: weekly permit, keeps trying after it expires
        {"NRH7788", ZoneType::Student, 0, kHistoryDays - 1, 2},
        {"HNY6060", ZoneType::Student, 0, kHistoryDays, 1},
        {"AHS3030", ZoneType::Staff, 0, kHistoryDays, 1},
        {"KHL1001", ZoneType::Staff, 0, kHistoryDays, 1},
        {"MST9090", ZoneType::Staff, 10, kHistoryDays, 1},
    };
}

void ShowcaseDataSeeder::seed() {
    startedAt_ = app_.clock().now();
    const TimePoint back = startedAt_ - days(kHistoryDays);
    // Local midnight of the first day, so that "08:00" below is eight in the morning on the reports.
    historyStart_ = back - Hours(localHourOf(back)) - std::chrono::seconds(toEpochSeconds(back) % 3600);

    goTo(dayAt(0, 6, 0));
    DemoDataSeeder standard(app_);
    standard.seedReferenceData();
    standard.seedDemoAccounts();
    standard.seedDemoActivity();

    seedPeople();
    seedFirstMorning();
    for (int day = 0; day < kHistoryDays; ++day) {
        seedDay(day);
    }
    seedToday();
    setClock_(startedAt_);
}

// ---------------------------------------------------------------------------
// Time
// ---------------------------------------------------------------------------

TimePoint ShowcaseDataSeeder::dayAt(int day, int hour, int minute) const {
    return historyStart_ + days(day) + Hours(hour) + Minutes(minute);
}

void ShowcaseDataSeeder::goTo(TimePoint time) {
    setClock_(time);
}

// ---------------------------------------------------------------------------
// People and things
// ---------------------------------------------------------------------------

Id ShowcaseDataSeeder::addMember(const std::string& name, const std::string& email, const std::string& phone,
                                 MemberCategory category, const std::string& universityId,
                                 const std::string& department) {
    return app_.userRepository().add(
        CampusMember(app_.auth().createProfile(name, email, phone, DemoDataSeeder::kDemoPassword), universityId,
                     category, "DL-" + universityId, department));
}

Id ShowcaseDataSeeder::memberId(const std::string& email) const {
    const std::optional<CampusMember> member = app_.userRepository().findMemberByEmail(email);
    if (!member.has_value()) {
        throw NotFoundError("Full demo data: no member " + email + ".");
    }
    return member->id();
}

std::unique_ptr<User> ShowcaseDataSeeder::staffUser(const std::string& email) const {
    std::unique_ptr<User> user = app_.userRepository().findByEmail(email);
    if (user == nullptr) {
        throw NotFoundError("Full demo data: no staff account " + email + ".");
    }
    return user;
}

void ShowcaseDataSeeder::addCar(const std::string& email, const std::string& plate, const std::string& model,
                                const std::string& colour) {
    app_.vehicles().registerVehicle(memberId(email), plate, model, colour, kRegistrationDocument);
}

DigitalPermit ShowcaseDataSeeder::buyPermit(const std::string& email, ZoneType zone, PermitPlan plan,
                                            const std::string& plate) {
    const DigitalPermit requested = app_.permits().requestPermit(memberId(email), zone, plan, {plate});
    app_.payments().pay(requested, PaymentMethod::Gateway, SimulatedPaymentGateway::kApprovedToken);
    return app_.permits().getPermit(requested.id());
}

Id ShowcaseDataSeeder::lotOf(ZoneType zone) const {
    const std::vector<ParkingLot> lots = app_.parking().lotsInZone(zone);
    if (lots.empty()) {
        throw NotFoundError("Full demo data: no lot for the " + toLabel(zone) + " zone.");
    }
    return lots.front().id();
}

Id ShowcaseDataSeeder::gateOf(ZoneType zone) const {
    const Id lotId = lotOf(zone);
    for (const Gate& gate : app_.gate().gates()) {
        if (gate.lotId() == lotId) {
            return gate.id();
        }
    }
    throw NotFoundError("Full demo data: no gate for the " + toLabel(zone) + " zone.");
}

Id ShowcaseDataSeeder::spotByCode(ZoneType zone, const std::string& code) const {
    const ParkingLot lot = app_.parking().getLot(lotOf(zone));  // keep the lot alive while looping over its spots
    for (const ParkingSpot& spot : lot.spots()) {
        if (spot.spotCode() == code) {
            return spot.id();
        }
    }
    throw NotFoundError("Full demo data: no spot " + code + ".");
}

Id ShowcaseDataSeeder::paymentFor(PayableType type, Id payableId) const {
    for (const Payment& payment : app_.payments().allPayments()) {
        if (payment.payableType() == type && payment.payableId() == payableId && payment.isCompleted()) {
            return payment.id();
        }
    }
    throw NotFoundError("Full demo data: no completed payment to refund.");
}

// ---------------------------------------------------------------------------
// Events
// ---------------------------------------------------------------------------

void ShowcaseDataSeeder::driveIn(const std::string& plate, ZoneType zone) {
    const GateDecision decision = app_.gate().handleVehicle(gateOf(zone), GateDirection::Entry, frameOf(plate));
    if (decision.outcome == GateOutcome::Allowed) {
        inside_.insert(plate);
        goTo(app_.clock().now() + Minutes(3));  // the drive from the gate to the bay
        parkInHeldSpot(plate, zone);
    }
}

void ShowcaseDataSeeder::driveOut(const std::string& plate, ZoneType zone) {
    const GateDecision decision = app_.gate().handleVehicle(gateOf(zone), GateDirection::Exit, frameOf(plate));
    if (decision.outcome == GateOutcome::Allowed) {
        inside_.erase(plate);
    }
}

void ShowcaseDataSeeder::parkInHeldSpot(const std::string& plate, ZoneType zone) {
    // The bay camera sees the car in the bay the gate held for it, or (gate offline,
    // no hold) in the closest free bay.
    ParkingLot lot = app_.parking().getLot(lotOf(zone));
    ParkingSpot* spot = lot.findReservationFor(plate);
    if (spot == nullptr) {
        spot = lot.findClosestEmptySpot();
    }
    if (spot != nullptr) {
        app_.parking().vehicleArrived(lot.id(), spot->id());
    }
}

Violation ShowcaseDataSeeder::ticket(const std::string& plate, ZoneType lotZone, const std::string& ruleCode,
                                     const std::string& description) {
    return app_.violations().issueTicket(*staffUser(kOfficerEmail), plate, lotOf(lotZone), ruleCode, description,
                                         {});
}

VisitorPass ShowcaseDataSeeder::requestVisitorPass(const std::string& name, const std::string& phone,
                                                   const std::string& plate, TimePoint visitTime,
                                                   const std::string& hostEmail) {
    VisitorPassRequest request;
    request.visitorName = name;
    request.contact = phone;
    request.plateNumber = plate;
    request.visitTime = visitTime;
    request.hostEmail = hostEmail;
    const VisitorPass pass = app_.visitorPasses().requestPass(request);
    visitorPasses_[plate] = pass.id();
    return pass;
}

void ShowcaseDataSeeder::visitorIn(const VisitorPass& pass) {
    app_.gate().handleQrScan(gateOf(ZoneType::Visitor), GateDirection::Entry, pass.qrCodeData());
    goTo(app_.clock().now() + Minutes(2));
    parkInHeldSpot(pass.visitorPlate(), ZoneType::Visitor);
}

void ShowcaseDataSeeder::visitorOut(const VisitorPass& pass) {
    // The fee, if any, is paid at the exit through the (simulated) payment gateway.
    app_.gate().handleQrScan(gateOf(ZoneType::Visitor), GateDirection::Exit, pass.qrCodeData(),
                             SimulatedPaymentGateway::kApprovedToken);
}

// ---------------------------------------------------------------------------
// The story
// ---------------------------------------------------------------------------

void ShowcaseDataSeeder::seedPeople() {
    addMember("Karim Adel", "karim@campus.edu", "01001110003", MemberCategory::Student, "20250003",
              "Mechanical Engineering");
    addMember("Nour Hassan", "nour@campus.edu", "01001110004", MemberCategory::Student, "20250004", "Pharmacy");
    addMember("Hana Youssef", "hana@campus.edu", "01001110005", MemberCategory::Student, "20250005", "Architecture");
    addMember("Ali Mostafa", "ali@campus.edu", "01001110006", MemberCategory::Student, "20250006",
              "Computer Science");
    addMember("Mariam Fathy", "mariam@campus.edu", "01001110007", MemberCategory::Student, "20250007",
              "Mass Communication");
    addMember("Ahmed Samy", "ahmed.samy@campus.edu", "01001110008", MemberCategory::Staff, "S-2211",
              "Student Affairs");
    addMember("Dr. Khaled Ibrahim", "khaled@campus.edu", "01001110009", MemberCategory::Faculty, "F-1077",
              "Computer Science");
    addMember("Mostafa Tarek", "mostafa@campus.edu", "01001110010", MemberCategory::Staff, "S-2290", "Facilities");

    addCar("karim@campus.edu", "KRM4521", "Kia Cerato", "Red");
    addCar("nour@campus.edu", "NRH7788", "Nissan Sunny", "White");
    addCar("hana@campus.edu", "HNY6060", "Renault Logan", "Beige");
    addCar("ali@campus.edu", "ALI5050", "Chevrolet Aveo", "Silver");
    addCar("mariam@campus.edu", "MRM2468", "Hyundai Accent", "Blue");
    addCar("ahmed.samy@campus.edu", "AHS3030", "Toyota Yaris", "Grey");
    addCar("khaled@campus.edu", "KHL1001", "Mercedes C180", "Black");
    addCar("mostafa@campus.edu", "MST9090", "Peugeot 301", "White");
}

void ShowcaseDataSeeder::seedFirstMorning() {
    const std::unique_ptr<User> admin = staffUser(kAdminEmail);
    const std::unique_ptr<User> finance = staffUser(kFinanceEmail);

    // Two bays closed for repainting (STD-2 "Maintenance Needed").
    goTo(dayAt(0, 6, 10));
    app_.admin().setSpotOutOfService(*admin, lotOf(ZoneType::Student), spotByCode(ZoneType::Student, "A-12"), true);
    app_.admin().setSpotOutOfService(*admin, lotOf(ZoneType::Staff), spotByCode(ZoneType::Staff, "B-08"), true);

    // A special visitor rate scheduled for a day after today (the fee schedule shows it as upcoming).
    TariffInput graduation;
    graduation.kind = TariffKind::VisitorHourly;
    graduation.zone = ZoneType::Visitor;
    graduation.amountText = "20";
    graduation.effectiveFrom = dayAt(kHistoryDays + 10, 0, 0);
    graduation.effectiveTo = dayAt(kHistoryDays + 11, 0, 0);
    graduation.label = "Graduation day";
    app_.admin().addTariff(*admin, graduation);

    // Permits bought on the first morning, paid in different ways.
    goTo(dayAt(0, 6, 30));
    buyPermit("karim@campus.edu", ZoneType::Student, PermitPlan::Weekly, "KRM4521");
    buyPermit("nour@campus.edu", ZoneType::Student, PermitPlan::Monthly, "NRH7788");
    buyPermit("khaled@campus.edu", ZoneType::Staff, PermitPlan::Monthly, "KHL1001");

    // Hana's first card is declined (UC-02 5a), the second one works.
    const DigitalPermit hanaPermit =
        app_.permits().requestPermit(memberId("hana@campus.edu"), ZoneType::Student, PermitPlan::Monthly, {"HNY6060"});
    try {
        app_.payments().pay(hanaPermit, PaymentMethod::Gateway, SimulatedPaymentGateway::kDeclinedToken);
    } catch (const PaymentDeclinedError&) {
        // expected: the failed attempt stays in the payment history
    }
    app_.payments().pay(app_.permits().getPermit(hanaPermit.id()), PaymentMethod::Gateway,
                        SimulatedPaymentGateway::kApprovedToken);

    // Ahmed pays his annual permit in cash; the Finance Officer confirms it at the office.
    const DigitalPermit ahmedPermit = app_.permits().requestPermit(memberId("ahmed.samy@campus.edu"),
                                                                   ZoneType::Staff, PermitPlan::Annual, {"AHS3030"});
    const Payment cash = app_.payments().pay(ahmedPermit, PaymentMethod::Cash, "");
    goTo(dayAt(0, 6, 45));
    app_.payments().confirmCashPayment(cash.id(), *finance);

    // Requests outside the member's own zone wait for a Parking Admin.
    goTo(dayAt(0, 6, 50));
    app_.permits().requestPermit(memberId("mariam@campus.edu"), ZoneType::Accessible, PermitPlan::Monthly,
                                 {"MRM2468"});
    app_.permits().requestPermit(memberId("ali@campus.edu"), ZoneType::Staff, PermitPlan::Monthly, {"ALI5050"});
}

void ShowcaseDataSeeder::commute(int day, bool morning) {
    for (std::size_t index = 0; index < commuters_.size(); ++index) {
        const Commuter& commuter = commuters_[index];
        const int slot = static_cast<int>(index);
        const bool dayOff = (day + slot) % 7 == 6;  // everyone misses about one day a week
        if (day < commuter.firstDay || day > commuter.lastDay || day % commuter.everyNthDay != 0 || dayOff) {
            continue;
        }
        if (morning) {
            goTo(dayAt(day, 7, 40) + Minutes(12 * slot));
            driveIn(commuter.plate, commuter.zone);
        } else if (inside_.count(commuter.plate) > 0) {
            goTo(dayAt(day, 15, 0) + Minutes(15 * slot));
            driveOut(commuter.plate, commuter.zone);
        }
    }
}

void ShowcaseDataSeeder::seedDay(int day) {
    goTo(dayAt(day, 6, 30));
    app_.maintenance().runAll();  // expiries, suspensions and released holds happen overnight

    const std::unique_ptr<User> admin = staffUser(kAdminEmail);
    const std::unique_ptr<User> finance = staffUser(kFinanceEmail);
    const std::unique_ptr<User> officer = staffUser(kOfficerEmail);

    // Before the morning traffic.
    if (day == 7) {  // UC-03 3d: the student gate loses its connection and works from its allow-list
        goTo(dayAt(day, 7, 0));
        app_.gate().setGateOnline(gateOf(ZoneType::Student), false);
    }
    if (day == 10) {
        goTo(dayAt(day, 6, 45));
        buyPermit("mostafa@campus.edu", ZoneType::Staff, PermitPlan::Weekly, "MST9090");
    }

    commute(day, true);

    switch (day) {
        case 0:
            goTo(dayAt(day, 11, 0));
            ticket("NRH7788", ZoneType::Accessible, "ACCESSIBLE_MISUSE",
                   "Parked in an accessible bay without an accessible permit.");
            break;
        case 1: {
            goTo(dayAt(day, 9, 45));
            const VisitorPass visitor =
                requestVisitorPass("Mohamed Ali", "01005551001", "VIS1001", dayAt(day, 10, 0));
            goTo(dayAt(day, 10, 5));
            visitorIn(visitor);
            goTo(dayAt(day, 11, 0));
            ticket("KRM4521", ZoneType::Staff, "WRONG_ZONE", "Student car parked in the staff lot.");
            goTo(dayAt(day, 12, 0));
            for (const DigitalPermit& permit : app_.permits().heldRequests()) {
                if (permit.zone() == ZoneType::Staff) {  // Ali, a student, asked for the staff zone
                    app_.permits().rejectHeldRequest(
                        permit.id(), *admin, "Students park in the student zone. Please request a Student permit.");
                }
            }
            goTo(dayAt(day, 12, 20));
            const DigitalPermit aliPermit = app_.permits().requestPermit(
                memberId("ali@campus.edu"), ZoneType::Student, PermitPlan::Monthly, {"ALI5050"});
            app_.payments().pay(aliPermit, PaymentMethod::Cash, "");  // still waiting at the cash desk
            goTo(dayAt(day, 12, 40));
            visitorOut(app_.visitorPasses().getPass(visitor.id()));
            break;
        }
        case 2: {
            goTo(dayAt(day, 9, 30));
            const Id karim = memberId("karim@campus.edu");
            for (const Violation& violation : app_.violations().ticketsOf(karim)) {
                app_.violations().submitAppeal(karim, violation.id(),
                                               "I stopped for ten minutes to drop off a delivery for the faculty "
                                               "office.",
                                               "");
            }
            goTo(dayAt(day, 11, 20));
            ticket("ABC1234", ZoneType::Staff, "WRONG_ZONE", "Parked in the staff lot during exam week.");
            goTo(dayAt(day, 13, 0));
            for (const DigitalPermit& permit : app_.permits().permitsOf(karim)) {
                app_.payments().refund(paymentFor(PayableType::Permit, permit.id()), Money::fromEgp(50),
                                       "Off campus for half of the week; half of the price returned as agreed "
                                       "with Student Affairs.",
                                       *finance);
            }
            break;
        }
        case 3:
            goTo(dayAt(day, 9, 30));
            requestVisitorPass("Adham Fouad", "01005551004", "VIS4004", dayAt(day, 10, 0));  // never comes
            goTo(dayAt(day, 9, 40));
            for (const Violation& violation : app_.violations().ticketsOf(memberId("student@campus.edu"))) {
                app_.payments().pay(violation, PaymentMethod::Gateway, SimulatedPaymentGateway::kApprovedToken);
            }
            goTo(dayAt(day, 11, 0));
            ticket("HNY6060", ZoneType::Staff, "WRONG_ZONE", "Parked in the staff lot behind the library.");
            break;
        case 4: {
            goTo(dayAt(day, 9, 30));
            const Id hana = memberId("hana@campus.edu");
            for (const Violation& violation : app_.violations().ticketsOf(hana)) {
                app_.violations().submitAppeal(hana, violation.id(),
                                               "The sign at the lot entrance was covered by scaffolding.", "");
            }
            goTo(dayAt(day, 9, 35));
            const VisitorPass guest = requestVisitorPass("Salma Nabil", "01005551002", "VIS2002", dayAt(day, 10, 0),
                                                         "khaled@campus.edu");
            goTo(dayAt(day, 9, 40));
            app_.visitorPasses().sponsor(memberId("khaled@campus.edu"), guest.id());  // the host pays nothing either
            goTo(dayAt(day, 10, 0));
            visitorIn(app_.visitorPasses().getPass(guest.id()));
            goTo(dayAt(day, 14, 30));
            visitorOut(app_.visitorPasses().getPass(guest.id()));
            break;
        }
        case 5:
            goTo(dayAt(day, 10, 0));
            for (const Appeal& appeal : app_.violations().pendingAppeals()) {
                if (appeal.appellantId() == memberId("karim@campus.edu")) {
                    app_.violations().decideAppeal(*admin, appeal.id(), false,
                                                   "The gate log shows the car in the staff lot for three hours.");
                }
            }
            break;
        case 6: {
            goTo(dayAt(day, 10, 0));
            for (const Appeal& appeal : app_.violations().pendingAppeals()) {
                if (appeal.appellantId() == memberId("hana@campus.edu")) {
                    app_.violations().decideAppeal(*admin, appeal.id(), true,
                                                   "Confirmed: building works hid the lot sign that week.");
                }
            }
            goTo(dayAt(day, 10, 50));
            const VisitorPass quick = requestVisitorPass("Rania Adel", "01005551003", "VIS3003", dayAt(day, 11, 0));
            goTo(dayAt(day, 11, 0));
            visitorIn(quick);
            goTo(dayAt(day, 11, 10));  // inside the 15-minute grace period: free
            visitorOut(app_.visitorPasses().getPass(quick.id()));
            break;
        }
        case 7:
            goTo(dayAt(day, 9, 45));
            app_.gate().setGateOnline(gateOf(ZoneType::Student), true);
            goTo(dayAt(day, 13, 0));
            app_.gate().manualOverride(gateOf(ZoneType::Staff), *officer,
                                       "Barrier stuck after a power cut; opened by hand for a delivery van.");
            break;
        case 8: {
            goTo(dayAt(day, 11, 0));
            const Violation mostafaTicket =
                ticket("MST9090", ZoneType::Student, "WRONG_ZONE", "Staff car parked in the student lot.");
            goTo(dayAt(day, 12, 0));
            const Payment cash = app_.payments().pay(app_.violations().getTicket(mostafaTicket.id()),
                                                     PaymentMethod::Cash, "");
            goTo(dayAt(day, 12, 30));
            app_.payments().confirmCashPayment(cash.id(), *finance);
            break;
        }
        case 9:
            goTo(dayAt(day, 9, 30));
            app_.gate().handleVehicle(gateOf(ZoneType::Student), GateDirection::Entry, frameOf("GHT1122"));
            break;
        case 10: {
            goTo(dayAt(day, 10, 30));
            const Id feeId = paymentFor(PayableType::VisitorPass, visitorPasses_.at("VIS1001"));
            const Payment fee = app_.payments().getPayment(feeId);
            app_.payments().refund(fee.id(), fee.refundableAmount(),
                                   "An exit barrier fault kept the visitor waiting for 40 minutes; fee returned.",
                                   *finance);
            break;
        }
        case 11: {
            goTo(dayAt(day, 9, 50));
            const VisitorPass visitor = requestVisitorPass("Mai Sherif", "01005551005", "VIS5505", dayAt(day, 10, 0));
            goTo(dayAt(day, 10, 0));
            visitorIn(visitor);
            goTo(dayAt(day, 13, 15));
            visitorOut(app_.visitorPasses().getPass(visitor.id()));
            break;
        }
        case 12:
            goTo(dayAt(day, 11, 0));
            ticket("HNY6060", ZoneType::Staff, "WRONG_ZONE", "Parked in the staff lot.");
            break;
        case 13: {
            goTo(dayAt(day, 9, 30));
            const Id hana = memberId("hana@campus.edu");
            for (const Violation& violation : app_.violations().ticketsOf(hana)) {
                if (violation.status() == ViolationStatus::Unpaid) {
                    app_.violations().submitAppeal(
                        hana, violation.id(), "I had a meeting in the staff building and the student lot was full.",
                        "");
                }
            }
            goTo(dayAt(day, 10, 30));
            ticket("XYZ987", ZoneType::Student, "NO_PERMIT", "Unregistered car parked in the student lot.");
            break;
        }
        case 14: {
            goTo(dayAt(day, 9, 50));
            const VisitorPass visitor =
                requestVisitorPass("Sherif Kamal", "01005551006", "VIS9009", dayAt(day, 10, 0));
            goTo(dayAt(day, 10, 0));
            visitorIn(visitor);
            goTo(dayAt(day, 12, 30));
            visitorOut(app_.visitorPasses().getPass(visitor.id()));
            break;
        }
        default:
            break;
    }

    commute(day, false);
}

void ShowcaseDataSeeder::seedToday() {
    // Today's morning, squeezed before the moment the seeder started so nothing is in the future.
    const TimePoint latest = startedAt_ - Minutes(1);
    const TimePoint base = std::max(dayAt(kHistoryDays, 0, 5), startedAt_ - Minutes(150));
    const auto at = [&](int minutesAfterBase) { goTo(std::min(base + Minutes(minutesAfterBase), latest)); };

    at(0);
    app_.maintenance().runAll();  // overnight: Nour's fine is now overdue, so her permit is suspended

    int minute = 0;
    for (const Commuter& commuter : commuters_) {
        if (commuter.lastDay >= kHistoryDays) {  // the regulars are in today and have not left yet
            at(minute);
            driveIn(commuter.plate, commuter.zone);
            minute += 8;
        }
    }
    at(60);
    driveIn("NRH7788", ZoneType::Student);  // refused: suspended permit, and Security is alerted

    at(70);
    const VisitorPass visitor = requestVisitorPass("Dina Samir", "01005551007", "VIS5005", app_.clock().now());
    at(75);
    visitorIn(visitor);  // still on campus: the pass page shows what she would pay now
    at(90);
    requestVisitorPass("Hossam Fawzy", "01005551008", "VIS6006", dayAt(kHistoryDays + 1, 10, 0));

    // Cars the bay cameras see in other bays (they came in before the story's gate records).
    at(100);
    const std::vector<std::pair<ZoneType, int>> extraCars = {
        {ZoneType::Student, 4}, {ZoneType::Staff, 2}, {ZoneType::Visitor, 1}, {ZoneType::Accessible, 1}};
    for (const auto& [zone, count] : extraCars) {
        const ParkingLot lot = app_.parking().getLot(lotOf(zone));
        int parked = 0;
        for (auto spot = lot.spots().rbegin(); spot != lot.spots().rend() && parked < count; ++spot) {
            if (spot->isAvailable()) {
                app_.parking().vehicleArrived(lot.id(), spot->id());
                ++parked;
            }
        }
    }

    // Tomorrow's visitor has already picked a bay: it shows in yellow for the next minutes.
    goTo(latest);
    const ParkingLot visitorLot = app_.parking().getLot(lotOf(ZoneType::Visitor));
    for (const ParkingSpot& spot : visitorLot.spots()) {
        if (spot.isAvailable()) {
            app_.visitorPasses().holdChosenSpot(app_.visitorPasses().getPass(visitorPasses_.at("VIS6006")),
                                                visitorLot.id(), spot.id());
            break;
        }
    }
}

}  // namespace scp
