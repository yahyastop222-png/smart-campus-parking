#pragma once

#include <string>
#include <utility>

#include "models/User.h"

namespace scp {

/// Configures fees and capacities, reviews held permit requests and appeals
/// (class diagram: ParkingAdmin).
///
/// The Phase 2 methods updateHourlyRate(), updateLotCapacity(),
/// reviewViolationAppeal() and generateSystemReport() are use cases and now live
/// in AdminService, ViolationService and ReportService.
class ParkingAdmin : public User {
public:
    ParkingAdmin(UserProfile profile, std::string adminId, std::string roleLevel)
        : User(std::move(profile)), adminId_(std::move(adminId)), roleLevel_(std::move(roleLevel)) {}

    UserRole role() const override { return UserRole::ParkingAdmin; }
    std::string roleTitle() const override { return "Parking admin"; }
    std::string homePath() const override { return "/admin"; }
    std::vector<std::pair<std::string, std::string>> profileFacts() const override {
        return {{"Admin ID", adminId_}, {"Level", roleLevel_}};
    }

    const std::string& adminId() const { return adminId_; }
    const std::string& roleLevel() const { return roleLevel_; }

private:
    std::string adminId_;
    std::string roleLevel_;
};

}  // namespace scp
