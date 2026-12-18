#include "repositories/sqlite/SqliteRepositories.h"

namespace scp {

// ===========================================================================
// Digital permits
// ===========================================================================

namespace {

const char* const kPermitColumns =
    "p.id, p.qr_code, p.issue_date, p.expiry_date, p.owner_id, p.zone, p.plan, p.status, p.amount_due, "
    "p.fee_paid, p.pending_renewal_plan, p.held_for_review, p.status_note, p.requested_at";

void bindPermit(Statement& statement, const DigitalPermitRecord& record) {
    statement.bindText(record.qrCodeData)
        .bindTime(record.issueDate)
        .bindTime(record.expiryDate)
        .bindInt(record.ownerId)
        .bindText(toCode(record.zone))
        .bindText(toCode(record.plan))
        .bindText(toCode(record.status))
        .bindMoney(record.amountDue)
        .bindMoney(record.feePaid);
    if (record.pendingRenewalPlan.has_value()) {
        statement.bindText(toCode(*record.pendingRenewalPlan));
    } else {
        statement.bindNull();
    }
    statement.bindBool(record.heldForReview).bindText(record.statusNote).bindTime(record.requestedAt);
}

DigitalPermitRecord readPermitRow(const Statement& row) {
    DigitalPermitRecord record;
    record.id = row.int64(0);
    record.qrCodeData = row.text(1);
    record.issueDate = row.time(2);
    record.expiryDate = row.time(3);
    record.ownerId = row.int64(4);
    record.zone = fromCode<ZoneType>(row.text(5));
    record.plan = fromCode<PermitPlan>(row.text(6));
    record.status = fromCode<PermitStatus>(row.text(7));
    record.amountDue = row.money(8);
    record.feePaid = row.money(9);
    if (!row.isNull(10)) {
        record.pendingRenewalPlan = fromCode<PermitPlan>(row.text(10));
    }
    record.heldForReview = row.boolean(11);
    record.statusNote = row.text(12);
    record.requestedAt = row.time(13);
    return record;
}

}  // namespace

void SqlitePermitRepository::replaceVehicles(Id permitId, const std::vector<std::string>& plates) {
    Statement clear = db_.prepare("DELETE FROM permit_vehicles WHERE permit_id = ?");
    clear.bindInt(permitId);
    clear.execute();
    for (const std::string& plate : plates) {
        Statement insert = db_.prepare("INSERT INTO permit_vehicles (permit_id, plate) VALUES (?, ?)");
        insert.bindInt(permitId).bindText(plate);
        insert.execute();
    }
}

void SqlitePermitRepository::add(DigitalPermit& permit) {
    Transaction transaction(db_);
    Statement statement = db_.prepare(
        "INSERT INTO permits (qr_code, issue_date, expiry_date, owner_id, zone, plan, status, amount_due, "
        "fee_paid, pending_renewal_plan, held_for_review, status_note, requested_at) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)");
    bindPermit(statement, permit.toRecord());
    statement.execute();
    permit.assignId(db_.lastInsertId());
    replaceVehicles(permit.id(), permit.vehiclePlates());
    transaction.commit();
}

void SqlitePermitRepository::update(const DigitalPermit& permit) {
    Transaction transaction(db_);
    Statement statement = db_.prepare(
        "UPDATE permits SET qr_code = ?, issue_date = ?, expiry_date = ?, owner_id = ?, zone = ?, plan = ?, "
        "status = ?, amount_due = ?, fee_paid = ?, pending_renewal_plan = ?, held_for_review = ?, "
        "status_note = ?, requested_at = ? WHERE id = ?");
    bindPermit(statement, permit.toRecord());
    statement.bindInt(permit.id());
    statement.execute();
    replaceVehicles(permit.id(), permit.vehiclePlates());
    transaction.commit();
}

std::vector<DigitalPermit> SqlitePermitRepository::query(const std::string& whereClause, const std::string& textParam,
                                                         std::optional<Id> idParam) const {
    Statement statement = db_.prepare(std::string("SELECT DISTINCT ") + kPermitColumns + " FROM permits p " +
                                      whereClause + " ORDER BY p.requested_at DESC, p.id DESC");
    if (idParam.has_value()) {
        statement.bindInt(*idParam);
    } else if (!textParam.empty()) {
        statement.bindText(textParam);
    }
    std::vector<DigitalPermitRecord> records;
    while (statement.step()) {
        records.push_back(readPermitRow(statement));
    }

    std::vector<DigitalPermit> permits;
    for (DigitalPermitRecord& record : records) {
        Statement plates = db_.prepare("SELECT plate FROM permit_vehicles WHERE permit_id = ? ORDER BY plate");
        plates.bindInt(record.id);
        while (plates.step()) {
            record.vehiclePlates.push_back(plates.text(0));
        }
        permits.emplace_back(record);
    }
    return permits;
}

std::optional<DigitalPermit> SqlitePermitRepository::findById(Id id) const {
    std::vector<DigitalPermit> found = query("WHERE p.id = ?", "", id);
    if (found.empty()) {
        return std::nullopt;
    }
    return found.front();
}

std::optional<DigitalPermit> SqlitePermitRepository::findByQrCode(const std::string& qrCodeData) const {
    if (qrCodeData.empty()) {
        return std::nullopt;
    }
    std::vector<DigitalPermit> found = query("WHERE p.qr_code = ?", qrCodeData, std::nullopt);
    if (found.empty()) {
        return std::nullopt;
    }
    return found.front();
}

std::vector<DigitalPermit> SqlitePermitRepository::findByOwner(Id ownerId) const {
    return query("WHERE p.owner_id = ?", "", ownerId);
}

std::vector<DigitalPermit> SqlitePermitRepository::findByPlate(const std::string& plateNumber) const {
    if (plateNumber.empty()) {
        return {};
    }
    return query("JOIN permit_vehicles v ON v.permit_id = p.id WHERE v.plate = ?", plateNumber, std::nullopt);
}

std::vector<DigitalPermit> SqlitePermitRepository::findAll() const {
    return query("", "", std::nullopt);
}

// ===========================================================================
// Visitor passes
// ===========================================================================

namespace {

const char* const kVisitorPassColumns =
    "id, qr_code, issue_date, expiry_date, visitor_name, visitor_plate, contact, visit_time, status, "
    "entry_time, exit_time, hourly_rate, calculated_fee, host_member_id, host_sponsored, lot_id";

void bindVisitorPass(Statement& statement, const VisitorPassRecord& record) {
    statement.bindText(record.qrCodeData)
        .bindTime(record.issueDate)
        .bindTime(record.expiryDate)
        .bindText(record.visitorName)
        .bindText(record.visitorPlate)
        .bindText(record.contact)
        .bindTime(record.visitTime)
        .bindText(toCode(record.status))
        .bindOptionalTime(record.entryTime)
        .bindOptionalTime(record.exitTime)
        .bindMoney(record.hourlyRate)
        .bindMoney(record.calculatedFee)
        .bindOptionalInt(record.hostMemberId)
        .bindBool(record.hostSponsored)
        .bindOptionalInt(record.lotId);
}

VisitorPass readVisitorPass(const Statement& row) {
    VisitorPassRecord record;
    record.id = row.int64(0);
    record.qrCodeData = row.text(1);
    record.issueDate = row.time(2);
    record.expiryDate = row.time(3);
    record.visitorName = row.text(4);
    record.visitorPlate = row.text(5);
    record.contact = row.text(6);
    record.visitTime = row.time(7);
    record.status = fromCode<VisitorPassStatus>(row.text(8));
    record.entryTime = row.optionalTime(9);
    record.exitTime = row.optionalTime(10);
    record.hourlyRate = row.money(11);
    record.calculatedFee = row.money(12);
    record.hostMemberId = row.optionalInt(13);
    record.hostSponsored = row.boolean(14);
    record.lotId = row.optionalInt(15);
    return VisitorPass(record);
}

}  // namespace

void SqliteVisitorPassRepository::add(VisitorPass& pass) {
    Statement statement = db_.prepare(
        "INSERT INTO visitor_passes (qr_code, issue_date, expiry_date, visitor_name, visitor_plate, contact, "
        "visit_time, status, entry_time, exit_time, hourly_rate, calculated_fee, host_member_id, "
        "host_sponsored, lot_id) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)");
    bindVisitorPass(statement, pass.toRecord());
    statement.execute();
    pass.assignId(db_.lastInsertId());
}

void SqliteVisitorPassRepository::update(const VisitorPass& pass) {
    Statement statement = db_.prepare(
        "UPDATE visitor_passes SET qr_code = ?, issue_date = ?, expiry_date = ?, visitor_name = ?, "
        "visitor_plate = ?, contact = ?, visit_time = ?, status = ?, entry_time = ?, exit_time = ?, "
        "hourly_rate = ?, calculated_fee = ?, host_member_id = ?, host_sponsored = ?, lot_id = ? WHERE id = ?");
    bindVisitorPass(statement, pass.toRecord());
    statement.bindInt(pass.id());
    statement.execute();
}

std::vector<VisitorPass> SqliteVisitorPassRepository::query(const std::string& whereClause,
                                                            const std::string& textParam,
                                                            std::optional<Id> idParam) const {
    Statement statement = db_.prepare(std::string("SELECT ") + kVisitorPassColumns + " FROM visitor_passes " +
                                      whereClause + " ORDER BY issue_date DESC, id DESC");
    if (idParam.has_value()) {
        statement.bindInt(*idParam);
    } else if (!textParam.empty()) {
        statement.bindText(textParam);
    }
    std::vector<VisitorPass> passes;
    while (statement.step()) {
        passes.push_back(readVisitorPass(statement));
    }
    return passes;
}

std::optional<VisitorPass> SqliteVisitorPassRepository::findById(Id id) const {
    std::vector<VisitorPass> found = query("WHERE id = ?", "", id);
    if (found.empty()) {
        return std::nullopt;
    }
    return found.front();
}

std::optional<VisitorPass> SqliteVisitorPassRepository::findByQrCode(const std::string& qrCodeData) const {
    if (qrCodeData.empty()) {
        return std::nullopt;
    }
    std::vector<VisitorPass> found = query("WHERE qr_code = ?", qrCodeData, std::nullopt);
    if (found.empty()) {
        return std::nullopt;
    }
    return found.front();
}

std::vector<VisitorPass> SqliteVisitorPassRepository::findByPlate(const std::string& plateNumber) const {
    if (plateNumber.empty()) {
        return {};
    }
    return query("WHERE visitor_plate = ?", plateNumber, std::nullopt);
}

std::vector<VisitorPass> SqliteVisitorPassRepository::findByHost(Id hostMemberId) const {
    return query("WHERE host_member_id = ?", "", hostMemberId);
}

std::vector<VisitorPass> SqliteVisitorPassRepository::findAll() const {
    return query("", "", std::nullopt);
}

}  // namespace scp
