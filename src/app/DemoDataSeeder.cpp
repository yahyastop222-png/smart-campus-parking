#include "app/DemoDataSeeder.h"

#include <initializer_list>
#include <optional>
#include <string>
#include <vector>

#include "adapters/SimulatedDevices.h"
#include "common/Errors.h"

namespace scp {

const char* const DemoDataSeeder::kDemoPassword = "Parking@2026";

namespace {

struct LotSeed {
    const char* code;
    const char* name;
    ZoneType zone;
    int capacity;
};

struct RuleSeed {
    const char* code;
    const char* title;
    int fineEgp;
};

// Default prices agreed with the team (all in EGP). Each longer plan is the better deal for its length
// (team decision, 18 December 2026): a month of weekly permits (about 4.3 x 250 = 1,070) costs more than
// a monthly permit, and a year of monthly permits (12 x 800 = 9,600) costs more than the annual one.
const int kWeeklyPermitEgp = 250;
const int kMonthlyPermitEgp = 800;
const int kAnnualPermitEgp = 4000;
const int kVisitorHourlyEgp = 10;

}  // namespace

bool DemoDataSeeder::seedIfEmpty() {
    if (app_.userRepository().count() > 0) {
        return false;
    }
    seedReferenceData();
    seedDemoAccounts();
    seedDemoActivity();
    return true;
}

void DemoDataSeeder::seedReferenceData() {
    const TimePoint now = app_.clock().now();

    // Phase 1 assumption: parking is divided into Student, Staff, Visitor and Accessible areas.
    const std::vector<LotSeed> lotSeeds = {
        {"A", "Student Lot A", ZoneType::Student, 12},
        {"B", "Staff Lot B", ZoneType::Staff, 8},
        {"C", "Visitor Lot C", ZoneType::Visitor, 6},
        {"D", "Accessible Lot D", ZoneType::Accessible, 4},
    };
    int gateNumber = 1;
    for (const LotSeed& seed : lotSeeds) {
        ParkingLot lot = ParkingLot::createWithSpots(seed.code, seed.name, seed.zone, seed.capacity, now);
        app_.lotRepository().add(lot);
        Gate gate(0, "Gate " + std::to_string(gateNumber++) + " (" + seed.name + ")", lot.id(), true, {});
        app_.gateRepository().add(gate);
    }

    // Tariffs take effect a day before "now" so they are already in force.
    const TimePoint inForceSince = now - days(1);
    const auto addTariff = [&](TariffKind kind, ZoneType zone, std::optional<PermitPlan> plan, int egp) {
        Tariff tariff;
        tariff.kind = kind;
        tariff.zone = zone;
        tariff.plan = plan;
        tariff.amount = Money::fromEgp(egp);
        tariff.effectiveFrom = inForceSince;
        tariff.label = "Standard rate";
        app_.tariffRepository().add(tariff);
    };
    for (const ZoneType zone : {ZoneType::Student, ZoneType::Staff, ZoneType::Accessible}) {
        addTariff(TariffKind::PermitPrice, zone, PermitPlan::Weekly, kWeeklyPermitEgp);
        addTariff(TariffKind::PermitPrice, zone, PermitPlan::Monthly, kMonthlyPermitEgp);
        addTariff(TariffKind::PermitPrice, zone, PermitPlan::Annual, kAnnualPermitEgp);
    }
    addTariff(TariffKind::VisitorHourly, ZoneType::Visitor, std::nullopt, kVisitorHourlyEgp);

    // The fine rulebook (AD-4).
    const std::vector<RuleSeed> ruleSeeds = {
        {"EXPIRED_PASS", "Expired permit or visitor pass", 100},
        {"WRONG_ZONE", "Parked in the wrong zone", 150},
        {"NO_PERMIT", "No valid permit", 200},
        {"ACCESSIBLE_MISUSE", "Misuse of an accessible spot", 500},
    };
    for (const RuleSeed& seed : ruleSeeds) {
        app_.ruleRepository().save(ViolationRule{seed.code, seed.title, Money::fromEgp(seed.fineEgp)});
    }
}

void DemoDataSeeder::seedDemoAccounts() {
    AuthService& auth = app_.auth();
    UserRepository& users = app_.userRepository();

    users.add(CampusMember(auth.createProfile("Omar Hassan", "student@campus.edu", "01001234567", kDemoPassword),
                           "20250001", MemberCategory::Student, "DL-48213", "Computer Science"));
    users.add(CampusMember(auth.createProfile("Sara Mahmoud", "sara@campus.edu", "01007654321", kDemoPassword),
                           "20250002", MemberCategory::Student, "DL-77120", "Business Administration"));
    users.add(CampusMember(auth.createProfile("Dr. Laila Mansour", "faculty@campus.edu", "01112223334", kDemoPassword),
                           "F-1042", MemberCategory::Faculty, "DL-10358", "Engineering"));
    users.add(SecurityOfficer(auth.createProfile("Youssef Nabil", "officer@campus.edu", "01223334445", kDemoPassword),
                              "SEC-014", ZoneType::Student));
    users.add(ParkingAdmin(auth.createProfile("Mona Farouk", "admin@campus.edu", "01556667778", kDemoPassword),
                           "ADM-001", "Senior"));
    users.add(FinanceOfficer(auth.createProfile("Hany Samir", "finance@campus.edu", "01098765432", kDemoPassword),
                             "FIN-007"));
}

void DemoDataSeeder::seedDemoActivity() {
    const std::optional<CampusMember> student = app_.userRepository().findMemberByEmail("student@campus.edu");
    const std::optional<CampusMember> faculty = app_.userRepository().findMemberByEmail("faculty@campus.edu");
    if (!student.has_value() || !faculty.has_value()) {
        throw NotFoundError("Demo accounts must be seeded before demo activity.");
    }

    // Omar: a registered car and an active monthly permit, so the gate can be tried straight away.
    app_.vehicles().registerVehicle(student->id(), "ABC1234", "Toyota Corolla", "Blue", "seed-registration.pdf");
    const DigitalPermit permit =
        app_.permits().requestPermit(student->id(), ZoneType::Student, PermitPlan::Monthly, {"ABC1234"});
    app_.payments().pay(permit, PaymentMethod::Gateway, SimulatedPaymentGateway::kApprovedToken);

    // Dr. Laila: a registered car but no permit yet, to demonstrate the purchase.
    app_.vehicles().registerVehicle(faculty->id(), "STF2020", "Hyundai Elantra", "Silver", "seed-registration.pdf");
}

}  // namespace scp
