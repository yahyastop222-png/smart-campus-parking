#pragma once

#include <string>
#include <utility>

#include "models/User.h"

namespace scp {

/// Patrols the lots, checks parked vehicles and issues tickets (class diagram: SecurityOfficer).
///
/// The Phase 2 methods scanVehiclePlate(), verifyPermitStatus(), issueViolation()
/// and attachEvidencePhoto() are use cases and now live in ViolationService.
class SecurityOfficer : public User {
public:
    SecurityOfficer(UserProfile profile, std::string badgeNumber, ZoneType assignedZone)
        : User(std::move(profile)), badgeNumber_(std::move(badgeNumber)), assignedZone_(assignedZone) {}

    UserRole role() const override { return UserRole::SecurityOfficer; }
    std::string roleTitle() const override { return "Security officer"; }
    std::string homePath() const override { return "/security"; }
    std::vector<std::pair<std::string, std::string>> profileFacts() const override {
        return {{"Badge number", badgeNumber_}, {"Assigned zone", toLabel(assignedZone_)}};
    }

    const std::string& badgeNumber() const { return badgeNumber_; }
    ZoneType assignedZone() const { return assignedZone_; }

private:
    std::string badgeNumber_;
    ZoneType assignedZone_;
};

}  // namespace scp
