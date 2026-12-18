#pragma once

#include <optional>
#include <string>

#include "common/Types.h"
#include "models/Enums.h"
#include "models/Money.h"

namespace scp {

// The types in this file are plain records: they carry data but have no rules
// of their own to protect, so they are structs with public fields rather than
// classes with private state.

/// One entry of the fine rulebook (AD-4 "Determine Fine From Rulebook", UC-07 step 5).
struct ViolationRule {
    std::string code;   // for example "NO_PERMIT"
    std::string title;  // for example "No valid permit"
    Money baseFine;
};

/// A refund issued by a Finance Officer against a completed payment (UC-09).
struct Refund {
    Id id = 0;
    Id paymentId = 0;
    Money amount;
    std::string reason;
    Id officerId = 0;
    std::string reference;
    TimePoint createdAt{};
};

/// A message in the in-app inbox. Addressed to one user, or to everyone with a role
/// (security alerts go to all Security Officers).
struct Notification {
    Id id = 0;
    std::optional<Id> userId;
    std::optional<UserRole> audienceRole;
    std::string title;
    std::string body;
    std::string link;
    TimePoint createdAt{};
    bool read = false;
};

/// An entry in the administrative audit trail (UC-08 step 6, UC-09 step 3).
struct AuditLog {
    Id id = 0;
    Id actorId = 0;
    std::string actorName;
    std::string action;
    std::string details;
    TimePoint timestamp{};
};

}  // namespace scp
