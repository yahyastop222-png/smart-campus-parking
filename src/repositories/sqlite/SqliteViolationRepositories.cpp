#include "repositories/sqlite/SqliteRepositories.h"

namespace scp {

// ===========================================================================
// Violations and their photo evidence
// ===========================================================================

namespace {

const char* const kViolationColumns =
    "id, plate, owner_id, officer_id, lot_id, rule_code, rule_title, description, fine_amount, issued_at, "
    "due_date, paid_at, status";

void bindViolation(Statement& statement, const ViolationRecord& record) {
    statement.bindText(record.plateNumber)
        .bindOptionalInt(record.ownerId)
        .bindInt(record.officerId)
        .bindOptionalInt(record.lotId)
        .bindText(record.ruleCode)
        .bindText(record.ruleTitle)
        .bindText(record.description)
        .bindMoney(record.fineAmount)
        .bindTime(record.issuedAt)
        .bindTime(record.dueDate)
        .bindOptionalTime(record.paidAt)
        .bindText(toCode(record.status));
}

ViolationRecord readViolationRow(const Statement& row) {
    ViolationRecord record;
    record.id = row.int64(0);
    record.plateNumber = row.text(1);
    record.ownerId = row.optionalInt(2);
    record.officerId = row.int64(3);
    record.lotId = row.optionalInt(4);
    record.ruleCode = row.text(5);
    record.ruleTitle = row.text(6);
    record.description = row.text(7);
    record.fineAmount = row.money(8);
    record.issuedAt = row.time(9);
    record.dueDate = row.time(10);
    record.paidAt = row.optionalTime(11);
    record.status = fromCode<ViolationStatus>(row.text(12));
    return record;
}

}  // namespace

void SqliteViolationRepository::replacePhotos(const Violation& violation) {
    Statement clear = db_.prepare("DELETE FROM violation_photos WHERE violation_id = ?");
    clear.bindInt(violation.id());
    clear.execute();
    for (const std::string& photo : violation.evidencePhotos()) {
        Statement insert = db_.prepare("INSERT INTO violation_photos (violation_id, photo_ref) VALUES (?, ?)");
        insert.bindInt(violation.id()).bindText(photo);
        insert.execute();
    }
}

void SqliteViolationRepository::add(Violation& violation) {
    Transaction transaction(db_);
    Statement statement = db_.prepare(
        "INSERT INTO violations (plate, owner_id, officer_id, lot_id, rule_code, rule_title, description, "
        "fine_amount, issued_at, due_date, paid_at, status) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)");
    bindViolation(statement, violation.record());
    statement.execute();
    violation.assignId(db_.lastInsertId());
    replacePhotos(violation);
    transaction.commit();
}

void SqliteViolationRepository::update(const Violation& violation) {
    Transaction transaction(db_);
    Statement statement = db_.prepare(
        "UPDATE violations SET plate = ?, owner_id = ?, officer_id = ?, lot_id = ?, rule_code = ?, "
        "rule_title = ?, description = ?, fine_amount = ?, issued_at = ?, due_date = ?, paid_at = ?, status = ? "
        "WHERE id = ?");
    bindViolation(statement, violation.record());
    statement.bindInt(violation.id());
    statement.execute();
    replacePhotos(violation);
    transaction.commit();
}

std::vector<Violation> SqliteViolationRepository::query(const std::string& whereClause, const std::string& textParam,
                                                        std::optional<Id> idParam) const {
    Statement statement = db_.prepare(std::string("SELECT ") + kViolationColumns + " FROM violations " + whereClause +
                                      " ORDER BY issued_at DESC, id DESC");
    if (idParam.has_value()) {
        statement.bindInt(*idParam);
    } else if (!textParam.empty()) {
        statement.bindText(textParam);
    }
    std::vector<ViolationRecord> records;
    while (statement.step()) {
        records.push_back(readViolationRow(statement));
    }

    std::vector<Violation> violations;
    for (ViolationRecord& record : records) {
        Statement photos = db_.prepare("SELECT photo_ref FROM violation_photos WHERE violation_id = ? ORDER BY id");
        photos.bindInt(record.id);
        while (photos.step()) {
            record.evidencePhotos.push_back(photos.text(0));
        }
        violations.emplace_back(record);
    }
    return violations;
}

std::optional<Violation> SqliteViolationRepository::findById(Id id) const {
    std::vector<Violation> found = query("WHERE id = ?", "", id);
    if (found.empty()) {
        return std::nullopt;
    }
    return found.front();
}

std::vector<Violation> SqliteViolationRepository::findByOwner(Id ownerId) const {
    return query("WHERE owner_id = ?", "", ownerId);
}

std::vector<Violation> SqliteViolationRepository::findByPlate(const std::string& plateNumber) const {
    if (plateNumber.empty()) {
        return {};
    }
    return query("WHERE plate = ?", plateNumber, std::nullopt);
}

std::vector<Violation> SqliteViolationRepository::findAll() const {
    return query("", "", std::nullopt);
}

// ===========================================================================
// Appeals
// ===========================================================================

namespace {

const char* const kAppealColumns =
    "id, violation_id, appellant_id, reason, evidence_ref, submitted_at, status, reviewer_id, decision_note, "
    "decided_at";

void bindAppeal(Statement& statement, const AppealRecord& record) {
    statement.bindInt(record.violationId)
        .bindInt(record.appellantId)
        .bindText(record.reason)
        .bindText(record.evidenceRef)
        .bindTime(record.submittedAt)
        .bindText(toCode(record.status))
        .bindOptionalInt(record.reviewerId)
        .bindText(record.decisionNote)
        .bindOptionalTime(record.decidedAt);
}

Appeal readAppeal(const Statement& row) {
    AppealRecord record;
    record.id = row.int64(0);
    record.violationId = row.int64(1);
    record.appellantId = row.int64(2);
    record.reason = row.text(3);
    record.evidenceRef = row.text(4);
    record.submittedAt = row.time(5);
    record.status = fromCode<AppealStatus>(row.text(6));
    record.reviewerId = row.optionalInt(7);
    record.decisionNote = row.text(8);
    record.decidedAt = row.optionalTime(9);
    return Appeal(record);
}

}  // namespace

void SqliteAppealRepository::add(Appeal& appeal) {
    Statement statement = db_.prepare(
        "INSERT INTO appeals (violation_id, appellant_id, reason, evidence_ref, submitted_at, status, "
        "reviewer_id, decision_note, decided_at) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)");
    bindAppeal(statement, appeal.record());
    statement.execute();
    appeal.assignId(db_.lastInsertId());
}

void SqliteAppealRepository::update(const Appeal& appeal) {
    Statement statement = db_.prepare(
        "UPDATE appeals SET violation_id = ?, appellant_id = ?, reason = ?, evidence_ref = ?, submitted_at = ?, "
        "status = ?, reviewer_id = ?, decision_note = ?, decided_at = ? WHERE id = ?");
    bindAppeal(statement, appeal.record());
    statement.bindInt(appeal.id());
    statement.execute();
}

std::optional<Appeal> SqliteAppealRepository::findById(Id id) const {
    Statement statement = db_.prepare(std::string("SELECT ") + kAppealColumns + " FROM appeals WHERE id = ?");
    statement.bindInt(id);
    if (!statement.step()) {
        return std::nullopt;
    }
    return readAppeal(statement);
}

std::optional<Appeal> SqliteAppealRepository::findLatestForViolation(Id violationId) const {
    Statement statement =
        db_.prepare(std::string("SELECT ") + kAppealColumns +
                    " FROM appeals WHERE violation_id = ? ORDER BY submitted_at DESC, id DESC LIMIT 1");
    statement.bindInt(violationId);
    if (!statement.step()) {
        return std::nullopt;
    }
    return readAppeal(statement);
}

std::vector<Appeal> SqliteAppealRepository::findAll() const {
    Statement statement =
        db_.prepare(std::string("SELECT ") + kAppealColumns + " FROM appeals ORDER BY submitted_at DESC, id DESC");
    std::vector<Appeal> appeals;
    while (statement.step()) {
        appeals.push_back(readAppeal(statement));
    }
    return appeals;
}

// ===========================================================================
// Fine rulebook
// ===========================================================================

void SqliteViolationRuleRepository::save(const ViolationRule& rule) {
    Statement statement = db_.prepare(
        "INSERT INTO violation_rules (code, title, base_fine) VALUES (?, ?, ?) "
        "ON CONFLICT(code) DO UPDATE SET title = excluded.title, base_fine = excluded.base_fine");
    statement.bindText(rule.code).bindText(rule.title).bindMoney(rule.baseFine);
    statement.execute();
}

std::optional<ViolationRule> SqliteViolationRuleRepository::findByCode(const std::string& code) const {
    Statement statement = db_.prepare("SELECT code, title, base_fine FROM violation_rules WHERE code = ?");
    statement.bindText(code);
    if (!statement.step()) {
        return std::nullopt;
    }
    return ViolationRule{statement.text(0), statement.text(1), statement.money(2)};
}

std::vector<ViolationRule> SqliteViolationRuleRepository::findAll() const {
    Statement statement = db_.prepare("SELECT code, title, base_fine FROM violation_rules ORDER BY base_fine, code");
    std::vector<ViolationRule> rules;
    while (statement.step()) {
        rules.push_back(ViolationRule{statement.text(0), statement.text(1), statement.money(2)});
    }
    return rules;
}

}  // namespace scp
