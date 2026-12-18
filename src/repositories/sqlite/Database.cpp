#include "repositories/sqlite/Database.h"

#include <stdexcept>
#include <utility>

#include <sqlite3.h>

#include "common/TimeUtil.h"

namespace scp {

// ---------------------------------------------------------------------------
// Statement
// ---------------------------------------------------------------------------

Statement::Statement(sqlite3* connection, const std::string& sql) : connection_(connection) {
    const int result = sqlite3_prepare_v2(connection_, sql.c_str(), -1, &statement_, nullptr);
    if (result != SQLITE_OK) {
        throw std::runtime_error("SQL error in \"" + sql + "\": " + sqlite3_errmsg(connection_));
    }
}

Statement::~Statement() {
    sqlite3_finalize(statement_);  // safe to call with nullptr
}

Statement::Statement(Statement&& other) noexcept
    : connection_(other.connection_), statement_(other.statement_), nextParameter_(other.nextParameter_) {
    other.statement_ = nullptr;
}

void Statement::check(int resultCode) const {
    if (resultCode != SQLITE_OK) {
        throw std::runtime_error(std::string("SQLite error: ") + sqlite3_errmsg(connection_));
    }
}

Statement& Statement::bindInt(std::int64_t value) {
    check(sqlite3_bind_int64(statement_, nextParameter_++, value));
    return *this;
}

Statement& Statement::bindText(const std::string& value) {
    check(sqlite3_bind_text(statement_, nextParameter_++, value.c_str(), static_cast<int>(value.size()),
                            SQLITE_TRANSIENT));
    return *this;
}

Statement& Statement::bindBool(bool value) {
    return bindInt(value ? 1 : 0);
}

Statement& Statement::bindTime(TimePoint value) {
    return bindInt(toEpochSeconds(value));
}

Statement& Statement::bindMoney(Money value) {
    return bindInt(value.piasters());
}

Statement& Statement::bindNull() {
    check(sqlite3_bind_null(statement_, nextParameter_++));
    return *this;
}

Statement& Statement::bindOptionalInt(const std::optional<std::int64_t>& value) {
    return value.has_value() ? bindInt(*value) : bindNull();
}

Statement& Statement::bindOptionalTime(const std::optional<TimePoint>& value) {
    return value.has_value() ? bindTime(*value) : bindNull();
}

Statement& Statement::bindOptionalText(const std::optional<std::string>& value) {
    return value.has_value() ? bindText(*value) : bindNull();
}

bool Statement::step() {
    const int result = sqlite3_step(statement_);
    if (result == SQLITE_ROW) {
        return true;
    }
    if (result == SQLITE_DONE) {
        return false;
    }
    throw std::runtime_error(std::string("SQLite error: ") + sqlite3_errmsg(connection_));
}

void Statement::execute() {
    while (step()) {
        // discard any rows
    }
}

bool Statement::isNull(int column) const {
    return sqlite3_column_type(statement_, column) == SQLITE_NULL;
}

std::int64_t Statement::int64(int column) const {
    return sqlite3_column_int64(statement_, column);
}

int Statement::integer(int column) const {
    return sqlite3_column_int(statement_, column);
}

bool Statement::boolean(int column) const {
    return sqlite3_column_int(statement_, column) != 0;
}

std::string Statement::text(int column) const {
    const unsigned char* value = sqlite3_column_text(statement_, column);
    if (value == nullptr) {
        return "";
    }
    const int length = sqlite3_column_bytes(statement_, column);
    return std::string(reinterpret_cast<const char*>(value), static_cast<std::size_t>(length));
}

TimePoint Statement::time(int column) const {
    return fromEpochSeconds(int64(column));
}

Money Statement::money(int column) const {
    return Money::fromPiasters(int64(column));
}

std::optional<std::int64_t> Statement::optionalInt(int column) const {
    if (isNull(column)) {
        return std::nullopt;
    }
    return int64(column);
}

std::optional<TimePoint> Statement::optionalTime(int column) const {
    if (isNull(column)) {
        return std::nullopt;
    }
    return time(column);
}

// ---------------------------------------------------------------------------
// Database
// ---------------------------------------------------------------------------

Database::Database(const std::string& path) {
    if (sqlite3_open(path.c_str(), &connection_) != SQLITE_OK) {
        const std::string message = connection_ != nullptr ? sqlite3_errmsg(connection_) : "out of memory";
        sqlite3_close(connection_);
        throw std::runtime_error("Cannot open database '" + path + "': " + message);
    }
    execute("PRAGMA foreign_keys = ON;");
}

Database::~Database() {
    sqlite3_close(connection_);
}

void Database::execute(const std::string& sql) {
    char* errorMessage = nullptr;
    if (sqlite3_exec(connection_, sql.c_str(), nullptr, nullptr, &errorMessage) != SQLITE_OK) {
        const std::string message = errorMessage != nullptr ? errorMessage : "unknown error";
        sqlite3_free(errorMessage);
        throw std::runtime_error("SQL error: " + message);
    }
}

Statement Database::prepare(const std::string& sql) {
    return Statement(connection_, sql);
}

Id Database::lastInsertId() const {
    return sqlite3_last_insert_rowid(connection_);
}

// ---------------------------------------------------------------------------
// Transaction
// ---------------------------------------------------------------------------

Transaction::Transaction(Database& database) : database_(database) {
    database_.execute("BEGIN;");
}

Transaction::~Transaction() {
    if (!finished_) {
        try {
            database_.execute("ROLLBACK;");
        } catch (const std::exception&) {
            // A destructor must not throw; the connection is closed soon after anyway.
        }
    }
}

void Transaction::commit() {
    database_.execute("COMMIT;");
    finished_ = true;
}

}  // namespace scp
