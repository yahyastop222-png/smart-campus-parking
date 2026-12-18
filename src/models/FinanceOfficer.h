#pragma once

#include <string>
#include <utility>

#include "models/User.h"

namespace scp {

/// Confirms cash payments and processes refunds.
///
/// The Finance Officer is an actor in the use case diagram and the primary
/// actor of UC-09, but had no class in the Phase 2 class diagram. It is added
/// in the refined design as a fourth subclass of User.
class FinanceOfficer : public User {
public:
    FinanceOfficer(UserProfile profile, std::string employeeId)
        : User(std::move(profile)), employeeId_(std::move(employeeId)) {}

    UserRole role() const override { return UserRole::FinanceOfficer; }
    std::string roleTitle() const override { return "Finance officer"; }
    std::string homePath() const override { return "/finance"; }
    std::vector<std::pair<std::string, std::string>> profileFacts() const override {
        return {{"Employee ID", employeeId_}};
    }

    const std::string& employeeId() const { return employeeId_; }

private:
    std::string employeeId_;
};

}  // namespace scp
