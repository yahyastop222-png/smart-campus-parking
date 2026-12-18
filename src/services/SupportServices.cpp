#include "services/SupportServices.h"

#include <algorithm>

namespace scp {

// ---------------------------------------------------------------------------
// NotificationService
// ---------------------------------------------------------------------------

NotificationService::NotificationService(NotificationRepository& notifications, const Clock& clock)
    : notifications_(notifications), clock_(clock) {}

void NotificationService::notifyUser(Id userId, const std::string& title, const std::string& body,
                                     const std::string& link) {
    Notification notification;
    notification.userId = userId;
    notification.title = title;
    notification.body = body;
    notification.link = link;
    notification.createdAt = clock_.now();
    notifications_.add(notification);
}

void NotificationService::notifyRole(UserRole role, const std::string& title, const std::string& body,
                                     const std::string& link) {
    Notification notification;
    notification.audienceRole = role;
    notification.title = title;
    notification.body = body;
    notification.link = link;
    notification.createdAt = clock_.now();
    notifications_.add(notification);
}

std::vector<Notification> NotificationService::inboxOf(const User& user) const {
    return notifications_.findFor(user.id(), user.role());
}

int NotificationService::unreadCount(const User& user) const {
    const std::vector<Notification> inbox = inboxOf(user);
    return static_cast<int>(std::count_if(inbox.begin(), inbox.end(), [](const Notification& n) { return !n.read; }));
}

void NotificationService::markRead(Id notificationId) {
    notifications_.markRead(notificationId);
}

// ---------------------------------------------------------------------------
// AuditService
// ---------------------------------------------------------------------------

AuditService::AuditService(AuditLogRepository& auditLogs, const Clock& clock) : auditLogs_(auditLogs), clock_(clock) {}

void AuditService::record(const User& actor, const std::string& action, const std::string& details) {
    AuditLog entry;
    entry.actorId = actor.id();
    entry.actorName = actor.name() + " (" + actor.roleTitle() + ")";
    entry.action = action;
    entry.details = details;
    entry.timestamp = clock_.now();
    auditLogs_.add(entry);
}

std::vector<AuditLog> AuditService::trail() const {
    return auditLogs_.findAll();
}

// ---------------------------------------------------------------------------
// AllowListService
// ---------------------------------------------------------------------------

AllowListService::AllowListService(GateRepository& gates, ParkingLotRepository& lots, PermitRepository& permits)
    : gates_(gates), lots_(lots), permits_(permits) {}

void AllowListService::syncAllowLists() {
    const std::vector<DigitalPermit> permits = permits_.findAll();
    for (Gate& gate : gates_.findAll()) {
        const std::optional<ParkingLot> lot = lots_.findById(gate.lotId());
        if (!lot.has_value()) {
            continue;
        }
        std::vector<std::string> authorisedPlates;
        for (const DigitalPermit& permit : permits) {
            if (permit.status() == PermitStatus::Active && permit.zone() == lot->zone()) {
                authorisedPlates.insert(authorisedPlates.end(), permit.vehiclePlates().begin(),
                                        permit.vehiclePlates().end());
            }
        }
        gate.syncOfflineAllowList(authorisedPlates);
        gates_.save(gate);
    }
}

}  // namespace scp
