#include "models/CampusMember.h"

#include <utility>

namespace scp {

CampusMember::CampusMember(UserProfile profile, std::string memberId, MemberCategory category,
                           std::string licenseNumber, std::string department)
    : User(std::move(profile)),
      memberId_(std::move(memberId)),
      category_(category),
      licenseNumber_(std::move(licenseNumber)),
      department_(std::move(department)) {}

std::vector<std::pair<std::string, std::string>> CampusMember::profileFacts() const {
    return {{"University ID", memberId_},
            {"Category", toLabel(category_)},
            {"Department", department_},
            {"Driving licence", licenseNumber_}};
}

ZoneType CampusMember::homeZone() const {
    return category_ == MemberCategory::Student ? ZoneType::Student : ZoneType::Staff;
}

}  // namespace scp
