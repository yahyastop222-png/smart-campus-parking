#pragma once

#include <string>

#include "models/User.h"

namespace scp {

/// A student, faculty member or admin staff member who registers vehicles and
/// buys permits (class diagram: CampusMember).
///
/// Phase 2 gave this class registerVehicle(), purchasePermit(),
/// viewAvailableSpots() and appealViolation(). Those are use cases, not state,
/// so they moved to VehicleService, PermitService, ParkingSpaceService and
/// ViolationService (Single Responsibility). What stays here is what a member
/// *is*: category, licence and the zone rules that follow from the category.
class CampusMember : public User {
public:
    CampusMember(UserProfile profile, std::string memberId, MemberCategory category, std::string licenseNumber,
                 std::string department);

    UserRole role() const override { return UserRole::CampusMember; }
    std::string roleTitle() const override { return toLabel(category_); }
    std::string homePath() const override { return "/member"; }
    std::vector<std::pair<std::string, std::string>> profileFacts() const override;

    const std::string& memberId() const { return memberId_; }
    MemberCategory category() const { return category_; }
    const std::string& licenseNumber() const { return licenseNumber_; }
    const std::string& department() const { return department_; }

    /// The zone this member may buy a permit for without admin review:
    /// students -> Student zone, faculty and staff -> Staff zone.
    ZoneType homeZone() const;

    /// UC-06 5a: only faculty and staff may sponsor a visitor's parking fee.
    bool canSponsorVisitors() const { return category_ != MemberCategory::Student; }

private:
    std::string memberId_;
    MemberCategory category_;
    std::string licenseNumber_;
    std::string department_;
};

}  // namespace scp
