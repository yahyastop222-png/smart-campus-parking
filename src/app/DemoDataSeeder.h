#pragma once

#include "app/Application.h"

namespace scp {

/// Fills an empty database with the data needed to try the system:
/// lots, gates, prices, the fine rulebook and one demo account per role.
class DemoDataSeeder {
public:
    /// The password of every demo account.
    static const char* const kDemoPassword;

    explicit DemoDataSeeder(Application& application) : app_(application) {}

    /// Seeds everything, but only if the database has no users yet. Returns true if it seeded.
    bool seedIfEmpty();

    /// Lots with their spots and gates, tariffs and violation rules. Needed by every scenario.
    void seedReferenceData();
    /// One account per role (two students, one faculty member).
    void seedDemoAccounts();
    /// A registered car with an active permit for the first student, and a car for the faculty member.
    void seedDemoActivity();

private:
    Application& app_;
};

}  // namespace scp
