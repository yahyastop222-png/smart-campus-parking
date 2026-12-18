#pragma once

#include <chrono>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "adapters/Sha256PasswordHasher.h"
#include "adapters/SimulatedDevices.h"
#include "app/Application.h"
#include "app/DemoDataSeeder.h"
#include "common/TimeUtil.h"

namespace scp::test {

/// A clock the test controls. "Two hours later" is one call to advance(), so
/// time-based rules are tested instantly and give the same result on every run.
class FakeClock : public Clock {
public:
    // 2026-03-02 09:00:00 UTC, an ordinary Monday morning.
    FakeClock() : now_(fromEpochSeconds(1772442000)) {}

    TimePoint now() const override { return now_; }
    void advance(std::chrono::seconds amount) { now_ += amount; }

private:
    TimePoint now_;
};

/// A payment provider that remembers every request it received, so a test can
/// check exactly what the campus system sent to it.
class FakePaymentGateway : public PaymentGateway {
public:
    struct Charge {
        Money amount;
        std::string token;
        std::string description;
    };

    static constexpr const char* kGoodToken = "test-token-ok";
    static constexpr const char* kBadToken = "test-token-declined";

    GatewayResult charge(Money amount, const std::string& paymentToken, const std::string& description) override {
        charges.push_back({amount, paymentToken, description});
        GatewayResult result;
        if (paymentToken == kGoodToken) {
            result.approved = true;
            result.reference = "TEST-REF-" + std::to_string(charges.size());
        } else {
            result.message = "Declined by the test gateway.";
        }
        return result;
    }

    GatewayResult refund(const std::string& originalReference, Money amount) override {
        refundedReferences.push_back(originalReference);
        GatewayResult result;
        result.approved = refundsWork && amount.isPositive();
        result.reference = result.approved ? "TEST-REFUND-" + std::to_string(refundedReferences.size()) : "";
        result.message = result.approved ? "" : "Refunds are unavailable in this test.";
        return result;
    }

    std::vector<Charge> charges;
    std::vector<std::string> refundedReferences;
    bool refundsWork = true;
};

/// The whole model layer wired with fakes and an in-memory database.
/// This is Dependency Inversion paying off: the services under test are the
/// real ones; only the outside world is replaced.
struct TestSystem {
    static constexpr const char* kPassword = "Secret@123";

    FakeClock clock;
    FakePaymentGateway gateway;
    SimulatedPlateRecognizer recognizer;
    SimulatedBarrier barrier;
    Sha256PasswordHasher hasher;
    Application app;

    TestSystem() : app(":memory:", ExternalSystems{clock, gateway, recognizer, barrier, hasher}) {
        DemoDataSeeder(app).seedReferenceData();  // lots, gates, prices, fine rules
    }

    // --- People --------------------------------------------------------------
    CampusMember addMember(const std::string& name, const std::string& email, MemberCategory category) {
        const Id id =
            app.userRepository().add(CampusMember(app.auth().createProfile(name, email, "01000000000", kPassword),
                                                  "ID-" + email, category, "DL-" + email, "Test Department"));
        return *app.userRepository().findMemberById(id);
    }
    CampusMember addStudent(const std::string& email = "student@test.edu") {
        return addMember("Test Student", email, MemberCategory::Student);
    }
    CampusMember addFaculty(const std::string& email = "faculty@test.edu") {
        return addMember("Test Faculty", email, MemberCategory::Faculty);
    }
    std::unique_ptr<User> addOfficer() {
        const Id id = app.userRepository().add(
            SecurityOfficer(app.auth().createProfile("Test Officer", "officer@test.edu", "01000000001", kPassword),
                            "SEC-1", ZoneType::Student));
        return app.userRepository().findById(id);
    }
    std::unique_ptr<User> addAdmin() {
        const Id id = app.userRepository().add(ParkingAdmin(
            app.auth().createProfile("Test Admin", "admin@test.edu", "01000000002", kPassword), "ADM-1", "Senior"));
        return app.userRepository().findById(id);
    }
    std::unique_ptr<User> addFinanceOfficer() {
        const Id id = app.userRepository().add(FinanceOfficer(
            app.auth().createProfile("Test Finance", "finance@test.edu", "01000000003", kPassword), "FIN-1"));
        return app.userRepository().findById(id);
    }

    // --- Places --------------------------------------------------------------
    ParkingLot lotOf(ZoneType zone) {
        for (const ParkingLot& lot : app.parking().lots()) {
            if (lot.zone() == zone) {
                return lot;
            }
        }
        throw std::logic_error("No lot for the requested zone in the test data");
    }
    Id gateOf(ZoneType zone) {
        const Id lotId = lotOf(zone).id();
        for (const Gate& gate : app.gate().gates()) {
            if (gate.lotId() == lotId) {
                return gate.id();
            }
        }
        throw std::logic_error("No gate for the requested zone in the test data");
    }

    // --- Shortcuts for common preconditions ------------------------------------
    Vehicle registerCar(const CampusMember& owner, const std::string& plate,
                        const std::string& model = "Toyota Corolla", const std::string& color = "Blue") {
        return app.vehicles().registerVehicle(owner.id(), plate, model, color, "registration.pdf");
    }

    /// Requests a monthly permit for the member's own zone and pays it through the gateway.
    DigitalPermit buyActivePermit(const CampusMember& owner, const std::vector<std::string>& plates) {
        const DigitalPermit requested =
            app.permits().requestPermit(owner.id(), owner.homeZone(), PermitPlan::Monthly, plates);
        app.payments().pay(requested, PaymentMethod::Gateway, FakePaymentGateway::kGoodToken);
        return app.permits().getPermit(requested.id());
    }

    static CameraFrame frame(const std::string& plate, bool readable = true, const std::string& color = "",
                             const std::string& model = "") {
        CameraFrame cameraFrame;
        cameraFrame.plateText = plate;
        cameraFrame.plateReadable = readable;
        cameraFrame.color = color;
        cameraFrame.model = model;
        return cameraFrame;
    }

    /// Titles of the messages in a user's inbox.
    std::vector<std::string> inboxTitles(const User& user) {
        std::vector<std::string> titles;
        for (const Notification& notification : app.notifications().inboxOf(user)) {
            titles.push_back(notification.title);
        }
        return titles;
    }

    /// Access log entries recorded for one plate, newest first.
    std::vector<AccessLog> logsFor(const std::string& plate) {
        std::vector<AccessLog> logs;
        for (const AccessLog& log : app.gate().accessLogs()) {
            if (log.plateNumber() == plate) {
                logs.push_back(log);
            }
        }
        return logs;
    }
};

inline bool contains(const std::vector<std::string>& values, const std::string& wanted) {
    for (const std::string& value : values) {
        if (value == wanted) {
            return true;
        }
    }
    return false;
}

}  // namespace scp::test
