#pragma once

#include <string>
#include <vector>

#include "models/Records.h"
#include "models/User.h"
#include "repositories/Repositories.h"
#include "services/Ports.h"

namespace scp {

/// The in-app inbox. It implements the Notifier port, so every other service
/// sends messages through the abstraction and does not know they end up here.
class NotificationService : public Notifier {
public:
    NotificationService(NotificationRepository& notifications, const Clock& clock);

    void notifyUser(Id userId, const std::string& title, const std::string& body, const std::string& link) override;
    void notifyRole(UserRole role, const std::string& title, const std::string& body, const std::string& link) override;

    /// Messages for this user and for their role, newest first.
    std::vector<Notification> inboxOf(const User& user) const;
    int unreadCount(const User& user) const;
    void markRead(Id notificationId);

private:
    NotificationRepository& notifications_;
    const Clock& clock_;
};

/// Writes the administrative audit trail (UC-08 step 6, UC-09 step 3).
class AuditService {
public:
    AuditService(AuditLogRepository& auditLogs, const Clock& clock);

    void record(const User& actor, const std::string& action, const std::string& details);
    std::vector<AuditLog> trail() const;

private:
    AuditLogRepository& auditLogs_;
    const Clock& clock_;
};

/// Keeps every gate's offline allow-list equal to "plates on an Active permit
/// for that gate's zone" (Phase 1: "Gates also store a backup list of allowed cars").
class AllowListService : public AllowListSynchronizer {
public:
    AllowListService(GateRepository& gates, ParkingLotRepository& lots, PermitRepository& permits);

    void syncAllowLists() override;

private:
    GateRepository& gates_;
    ParkingLotRepository& lots_;
    PermitRepository& permits_;
};

}  // namespace scp
