#include <string>
#include <vector>

#include "repositories/sqlite/Database.h"

namespace scp {

namespace {

// One CREATE TABLE per entry. Times are stored as whole seconds since 1970 and
// money as whole piasters, so every value is an exact integer.
//
// NFR4: no table has a column for card numbers, expiry dates or security codes.
const std::vector<std::string>& schemaStatements() {
    static const std::vector<std::string> statements = {
        R"sql(CREATE TABLE IF NOT EXISTS users (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            role TEXT NOT NULL,
            name TEXT NOT NULL,
            email TEXT NOT NULL UNIQUE,
            phone TEXT NOT NULL,
            password_hash TEXT NOT NULL,
            password_salt TEXT NOT NULL,
            member_id TEXT, category TEXT, license_number TEXT, department TEXT,
            badge_number TEXT, assigned_zone TEXT,
            admin_id TEXT, role_level TEXT,
            employee_id TEXT);)sql",

        R"sql(CREATE TABLE IF NOT EXISTS vehicles (
            plate TEXT PRIMARY KEY,
            owner_id INTEGER NOT NULL REFERENCES users(id),
            model TEXT NOT NULL,
            color TEXT NOT NULL,
            verified INTEGER NOT NULL,
            document_ref TEXT NOT NULL,
            registered_at INTEGER NOT NULL);)sql",

        R"sql(CREATE TABLE IF NOT EXISTS permits (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            qr_code TEXT NOT NULL UNIQUE,
            issue_date INTEGER NOT NULL,
            expiry_date INTEGER NOT NULL,
            owner_id INTEGER NOT NULL REFERENCES users(id),
            zone TEXT NOT NULL,
            plan TEXT NOT NULL,
            status TEXT NOT NULL,
            amount_due INTEGER NOT NULL,
            fee_paid INTEGER NOT NULL,
            pending_renewal_plan TEXT,
            held_for_review INTEGER NOT NULL,
            status_note TEXT NOT NULL,
            requested_at INTEGER NOT NULL);)sql",

        R"sql(CREATE TABLE IF NOT EXISTS permit_vehicles (
            permit_id INTEGER NOT NULL REFERENCES permits(id) ON DELETE CASCADE,
            plate TEXT NOT NULL,
            PRIMARY KEY (permit_id, plate));)sql",

        R"sql(CREATE TABLE IF NOT EXISTS visitor_passes (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            qr_code TEXT NOT NULL UNIQUE,
            issue_date INTEGER NOT NULL,
            expiry_date INTEGER NOT NULL,
            visitor_name TEXT NOT NULL,
            visitor_plate TEXT NOT NULL,
            contact TEXT NOT NULL,
            visit_time INTEGER NOT NULL,
            status TEXT NOT NULL,
            entry_time INTEGER,
            exit_time INTEGER,
            hourly_rate INTEGER NOT NULL,
            calculated_fee INTEGER NOT NULL,
            host_member_id INTEGER,
            host_sponsored INTEGER NOT NULL,
            lot_id INTEGER);)sql",

        R"sql(CREATE TABLE IF NOT EXISTS lots (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            code TEXT NOT NULL,
            name TEXT NOT NULL,
            zone TEXT NOT NULL,
            total_capacity INTEGER NOT NULL);)sql",

        R"sql(CREATE TABLE IF NOT EXISTS spots (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            lot_id INTEGER NOT NULL REFERENCES lots(id) ON DELETE CASCADE,
            spot_code TEXT NOT NULL,
            position INTEGER NOT NULL,
            accessible INTEGER NOT NULL,
            status TEXT NOT NULL,
            last_updated INTEGER NOT NULL,
            held_for_plate TEXT NOT NULL,
            reserved_until INTEGER);)sql",

        R"sql(CREATE TABLE IF NOT EXISTS gates (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            name TEXT NOT NULL,
            lot_id INTEGER NOT NULL REFERENCES lots(id),
            online INTEGER NOT NULL);)sql",

        R"sql(CREATE TABLE IF NOT EXISTS gate_allow_list (
            gate_id INTEGER NOT NULL REFERENCES gates(id) ON DELETE CASCADE,
            plate TEXT NOT NULL,
            PRIMARY KEY (gate_id, plate));)sql",

        R"sql(CREATE TABLE IF NOT EXISTS access_logs (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            plate TEXT NOT NULL,
            gate_id INTEGER NOT NULL,
            lot_id INTEGER NOT NULL,
            direction TEXT NOT NULL,
            entry_ts INTEGER NOT NULL,
            exit_ts INTEGER,
            method TEXT NOT NULL,
            granted INTEGER NOT NULL,
            note TEXT NOT NULL,
            violation_id INTEGER);)sql",

        R"sql(CREATE TABLE IF NOT EXISTS violations (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            plate TEXT NOT NULL,
            owner_id INTEGER,
            officer_id INTEGER NOT NULL,
            lot_id INTEGER,
            rule_code TEXT NOT NULL,
            rule_title TEXT NOT NULL,
            description TEXT NOT NULL,
            fine_amount INTEGER NOT NULL,
            issued_at INTEGER NOT NULL,
            due_date INTEGER NOT NULL,
            paid_at INTEGER,
            status TEXT NOT NULL);)sql",

        R"sql(CREATE TABLE IF NOT EXISTS violation_photos (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            violation_id INTEGER NOT NULL REFERENCES violations(id) ON DELETE CASCADE,
            photo_ref TEXT NOT NULL);)sql",

        R"sql(CREATE TABLE IF NOT EXISTS appeals (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            violation_id INTEGER NOT NULL REFERENCES violations(id),
            appellant_id INTEGER NOT NULL,
            reason TEXT NOT NULL,
            evidence_ref TEXT NOT NULL,
            submitted_at INTEGER NOT NULL,
            status TEXT NOT NULL,
            reviewer_id INTEGER,
            decision_note TEXT NOT NULL,
            decided_at INTEGER);)sql",

        R"sql(CREATE TABLE IF NOT EXISTS payments (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            payer_id INTEGER,
            payable_type TEXT NOT NULL,
            payable_id INTEGER NOT NULL,
            description TEXT NOT NULL,
            amount INTEGER NOT NULL,
            method TEXT NOT NULL,
            status TEXT NOT NULL,
            gateway_ref TEXT NOT NULL,
            created_at INTEGER NOT NULL,
            completed_at INTEGER,
            refunded_amount INTEGER NOT NULL,
            confirmed_by INTEGER,
            failure_reason TEXT NOT NULL);)sql",

        R"sql(CREATE TABLE IF NOT EXISTS refunds (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            payment_id INTEGER NOT NULL REFERENCES payments(id),
            amount INTEGER NOT NULL,
            reason TEXT NOT NULL,
            officer_id INTEGER NOT NULL,
            reference TEXT NOT NULL,
            created_at INTEGER NOT NULL);)sql",

        R"sql(CREATE TABLE IF NOT EXISTS violation_rules (
            code TEXT PRIMARY KEY,
            title TEXT NOT NULL,
            base_fine INTEGER NOT NULL);)sql",

        R"sql(CREATE TABLE IF NOT EXISTS tariffs (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            kind TEXT NOT NULL,
            zone TEXT NOT NULL,
            plan TEXT,
            amount INTEGER NOT NULL,
            effective_from INTEGER NOT NULL,
            effective_to INTEGER,
            label TEXT NOT NULL);)sql",

        R"sql(CREATE TABLE IF NOT EXISTS notifications (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            user_id INTEGER,
            audience_role TEXT,
            title TEXT NOT NULL,
            body TEXT NOT NULL,
            link TEXT NOT NULL,
            created_at INTEGER NOT NULL,
            is_read INTEGER NOT NULL);)sql",

        R"sql(CREATE TABLE IF NOT EXISTS audit_logs (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            actor_id INTEGER NOT NULL,
            actor_name TEXT NOT NULL,
            action TEXT NOT NULL,
            details TEXT NOT NULL,
            timestamp INTEGER NOT NULL);)sql",

        R"sql(CREATE TABLE IF NOT EXISTS settings (
            key TEXT PRIMARY KEY,
            value TEXT NOT NULL);)sql",

        // One university ID belongs to one person. Staff rows leave member_id
        // empty, so the rule covers campus members only.
        R"sql(CREATE UNIQUE INDEX IF NOT EXISTS users_member_id_unique
            ON users(member_id) WHERE member_id IS NOT NULL AND member_id <> '';)sql",
    };
    return statements;
}

const std::vector<std::string>& tableNames() {
    // Children before parents, so foreign keys are satisfied while deleting.
    static const std::vector<std::string> names = {
        "settings", "audit_logs",       "notifications",   "tariffs",     "violation_rules", "refunds", "payments",
        "appeals",  "violation_photos", "violations",      "access_logs", "gate_allow_list", "gates",   "spots",
        "lots",     "visitor_passes",   "permit_vehicles", "permits",     "vehicles",        "users"};
    return names;
}

}  // namespace

void createSchema(Database& database) {
    for (const std::string& statement : schemaStatements()) {
        database.execute(statement);
    }
}

void clearAllData(Database& database) {
    Transaction transaction(database);
    for (const std::string& table : tableNames()) {
        database.execute("DELETE FROM " + table + ";");
    }
    database.execute("DELETE FROM sqlite_sequence;");
    transaction.commit();
}

}  // namespace scp
