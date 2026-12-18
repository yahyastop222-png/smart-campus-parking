#include "repositories/sqlite/SqliteRepositories.h"

namespace scp {

// ===========================================================================
// Notifications (the in-app inbox)
// ===========================================================================

void SqliteNotificationRepository::add(Notification& notification) {
    Statement statement = db_.prepare(
        "INSERT INTO notifications (user_id, audience_role, title, body, link, created_at, is_read) "
        "VALUES (?, ?, ?, ?, ?, ?, ?)");
    statement.bindOptionalInt(notification.userId);
    if (notification.audienceRole.has_value()) {
        statement.bindText(toCode(*notification.audienceRole));
    } else {
        statement.bindNull();
    }
    statement.bindText(notification.title)
        .bindText(notification.body)
        .bindText(notification.link)
        .bindTime(notification.createdAt)
        .bindBool(notification.read);
    statement.execute();
    notification.id = db_.lastInsertId();
}

std::vector<Notification> SqliteNotificationRepository::findFor(Id userId, UserRole role) const {
    Statement statement = db_.prepare(
        "SELECT id, user_id, audience_role, title, body, link, created_at, is_read FROM notifications "
        "WHERE user_id = ? OR audience_role = ? ORDER BY created_at DESC, id DESC");
    statement.bindInt(userId).bindText(toCode(role));
    std::vector<Notification> notifications;
    while (statement.step()) {
        Notification notification;
        notification.id = statement.int64(0);
        notification.userId = statement.optionalInt(1);
        if (!statement.isNull(2)) {
            notification.audienceRole = fromCode<UserRole>(statement.text(2));
        }
        notification.title = statement.text(3);
        notification.body = statement.text(4);
        notification.link = statement.text(5);
        notification.createdAt = statement.time(6);
        notification.read = statement.boolean(7);
        notifications.push_back(notification);
    }
    return notifications;
}

void SqliteNotificationRepository::markRead(Id notificationId) {
    Statement statement = db_.prepare("UPDATE notifications SET is_read = 1 WHERE id = ?");
    statement.bindInt(notificationId);
    statement.execute();
}

// ===========================================================================
// Audit trail
// ===========================================================================

void SqliteAuditLogRepository::add(AuditLog& entry) {
    Statement statement =
        db_.prepare("INSERT INTO audit_logs (actor_id, actor_name, action, details, timestamp) VALUES (?, ?, ?, ?, ?)");
    statement.bindInt(entry.actorId)
        .bindText(entry.actorName)
        .bindText(entry.action)
        .bindText(entry.details)
        .bindTime(entry.timestamp);
    statement.execute();
    entry.id = db_.lastInsertId();
}

std::vector<AuditLog> SqliteAuditLogRepository::findAll() const {
    Statement statement = db_.prepare(
        "SELECT id, actor_id, actor_name, action, details, timestamp FROM audit_logs "
        "ORDER BY timestamp DESC, id DESC");
    std::vector<AuditLog> entries;
    while (statement.step()) {
        AuditLog entry;
        entry.id = statement.int64(0);
        entry.actorId = statement.int64(1);
        entry.actorName = statement.text(2);
        entry.action = statement.text(3);
        entry.details = statement.text(4);
        entry.timestamp = statement.time(5);
        entries.push_back(entry);
    }
    return entries;
}

// ===========================================================================
// Settings
// ===========================================================================

std::optional<std::string> SqliteSettingsRepository::get(const std::string& key) const {
    Statement statement = db_.prepare("SELECT value FROM settings WHERE key = ?");
    statement.bindText(key);
    if (!statement.step()) {
        return std::nullopt;
    }
    return statement.text(0);
}

void SqliteSettingsRepository::set(const std::string& key, const std::string& value) {
    Statement statement = db_.prepare(
        "INSERT INTO settings (key, value) VALUES (?, ?) ON CONFLICT(key) DO UPDATE SET value = excluded.value");
    statement.bindText(key).bindText(value);
    statement.execute();
}

}  // namespace scp
