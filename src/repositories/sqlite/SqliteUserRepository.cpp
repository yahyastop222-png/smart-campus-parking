#include <stdexcept>

#include "repositories/sqlite/SqliteRepositories.h"

namespace scp {

namespace {

// All four user types share one table ("single-table inheritance"): the common
// columns are always filled, the role-specific ones only for that role.
const char* const kUserColumns =
    "id, role, name, email, phone, password_hash, password_salt, member_id, category, license_number, "
    "department, badge_number, assigned_zone, admin_id, role_level, employee_id";

const char* const kInsertUser =
    "INSERT INTO users (role, name, email, phone, password_hash, password_salt, member_id, category, "
    "license_number, department, badge_number, assigned_zone, admin_id, role_level, employee_id) "
    "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)";

/// Binds the six columns every user has.
void bindCommon(Statement& statement, const User& user) {
    statement.bindText(toCode(user.role()))
        .bindText(user.name())
        .bindText(user.email())
        .bindText(user.phoneNumber())
        .bindText(user.passwordHash())
        .bindText(user.passwordSalt());
}

void bindNulls(Statement& statement, int count) {
    for (int i = 0; i < count; ++i) {
        statement.bindNull();
    }
}

UserProfile readProfile(const Statement& row) {
    UserProfile profile;
    profile.id = row.int64(0);
    profile.name = row.text(2);
    profile.email = row.text(3);
    profile.phoneNumber = row.text(4);
    profile.passwordHash = row.text(5);
    profile.passwordSalt = row.text(6);
    return profile;
}

CampusMember readMember(const Statement& row) {
    return CampusMember(readProfile(row), row.text(7), fromCode<MemberCategory>(row.text(8)), row.text(9),
                        row.text(10));
}

/// Builds the right subclass for the row's role and returns it behind a User pointer.
std::unique_ptr<User> readUser(const Statement& row) {
    switch (fromCode<UserRole>(row.text(1))) {
        case UserRole::CampusMember:
            return std::make_unique<CampusMember>(readMember(row));
        case UserRole::SecurityOfficer:
            return std::make_unique<SecurityOfficer>(readProfile(row), row.text(11), fromCode<ZoneType>(row.text(12)));
        case UserRole::ParkingAdmin:
            return std::make_unique<ParkingAdmin>(readProfile(row), row.text(13), row.text(14));
        case UserRole::FinanceOfficer:
            return std::make_unique<FinanceOfficer>(readProfile(row), row.text(15));
    }
    throw std::logic_error("Unhandled user role in SqliteUserRepository");
}

}  // namespace

Id SqliteUserRepository::add(const CampusMember& member) {
    Statement statement = db_.prepare(kInsertUser);
    bindCommon(statement, member);
    statement.bindText(member.memberId())
        .bindText(toCode(member.category()))
        .bindText(member.licenseNumber())
        .bindText(member.department());
    bindNulls(statement, 5);
    statement.execute();
    return db_.lastInsertId();
}

Id SqliteUserRepository::add(const SecurityOfficer& officer) {
    Statement statement = db_.prepare(kInsertUser);
    bindCommon(statement, officer);
    bindNulls(statement, 4);
    statement.bindText(officer.badgeNumber()).bindText(toCode(officer.assignedZone()));
    bindNulls(statement, 3);
    statement.execute();
    return db_.lastInsertId();
}

Id SqliteUserRepository::add(const ParkingAdmin& admin) {
    Statement statement = db_.prepare(kInsertUser);
    bindCommon(statement, admin);
    bindNulls(statement, 6);
    statement.bindText(admin.adminId()).bindText(admin.roleLevel());
    bindNulls(statement, 1);
    statement.execute();
    return db_.lastInsertId();
}

Id SqliteUserRepository::add(const FinanceOfficer& officer) {
    Statement statement = db_.prepare(kInsertUser);
    bindCommon(statement, officer);
    bindNulls(statement, 8);
    statement.bindText(officer.employeeId());
    statement.execute();
    return db_.lastInsertId();
}

std::unique_ptr<User> SqliteUserRepository::findById(Id id) const {
    Statement statement = db_.prepare(std::string("SELECT ") + kUserColumns + " FROM users WHERE id = ?");
    statement.bindInt(id);
    return statement.step() ? readUser(statement) : nullptr;
}

std::unique_ptr<User> SqliteUserRepository::findByEmail(const std::string& email) const {
    Statement statement = db_.prepare(std::string("SELECT ") + kUserColumns + " FROM users WHERE email = ?");
    statement.bindText(email);
    return statement.step() ? readUser(statement) : nullptr;
}

std::optional<CampusMember> SqliteUserRepository::findMemberById(Id id) const {
    Statement statement = db_.prepare(std::string("SELECT ") + kUserColumns + " FROM users WHERE id = ? AND role = ?");
    statement.bindInt(id).bindText(toCode(UserRole::CampusMember));
    if (!statement.step()) {
        return std::nullopt;
    }
    return readMember(statement);
}

std::optional<CampusMember> SqliteUserRepository::findMemberByEmail(const std::string& email) const {
    Statement statement =
        db_.prepare(std::string("SELECT ") + kUserColumns + " FROM users WHERE email = ? AND role = ?");
    statement.bindText(email).bindText(toCode(UserRole::CampusMember));
    if (!statement.step()) {
        return std::nullopt;
    }
    return readMember(statement);
}

void SqliteUserRepository::updateProfile(const User& user) {
    Statement statement = db_.prepare(
        "UPDATE users SET name = ?, email = ?, phone = ?, password_hash = ?, password_salt = ? WHERE id = ?");
    statement.bindText(user.name())
        .bindText(user.email())
        .bindText(user.phoneNumber())
        .bindText(user.passwordHash())
        .bindText(user.passwordSalt())
        .bindInt(user.id());
    statement.execute();
}

int SqliteUserRepository::count() const {
    Statement statement = db_.prepare("SELECT COUNT(*) FROM users");
    statement.step();
    return statement.integer(0);
}

}  // namespace scp
