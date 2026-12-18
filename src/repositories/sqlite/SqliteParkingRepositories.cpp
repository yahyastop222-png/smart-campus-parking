#include <cstddef>

#include "repositories/sqlite/SqliteRepositories.h"

namespace scp {

// ===========================================================================
// Parking lots and their spots (saved together: composition)
// ===========================================================================

namespace {

void bindSpot(Statement& statement, const ParkingSpotRecord& record) {
    statement.bindInt(record.lotId)
        .bindText(record.spotCode)
        .bindInt(record.position)
        .bindBool(record.accessible)
        .bindText(toCode(record.status))
        .bindTime(record.lastUpdated)
        .bindText(record.heldForPlate)
        .bindOptionalTime(record.reservedUntil);
}

}  // namespace

void SqliteParkingLotRepository::saveSpots(ParkingLot& lot) {
    for (std::size_t index = 0; index < lot.spots().size(); ++index) {
        ParkingSpot& spot = lot.spotAt(index);
        ParkingSpotRecord record = spot.record();
        record.lotId = lot.id();
        if (record.id == 0) {
            Statement insert = db_.prepare(
                "INSERT INTO spots (lot_id, spot_code, position, accessible, status, last_updated, "
                "held_for_plate, reserved_until) VALUES (?, ?, ?, ?, ?, ?, ?, ?)");
            bindSpot(insert, record);
            insert.execute();
            spot.assignIds(db_.lastInsertId(), lot.id());
        } else {
            Statement update = db_.prepare(
                "UPDATE spots SET lot_id = ?, spot_code = ?, position = ?, accessible = ?, status = ?, "
                "last_updated = ?, held_for_plate = ?, reserved_until = ? WHERE id = ?");
            bindSpot(update, record);
            update.bindInt(record.id);
            update.execute();
        }
    }
}

void SqliteParkingLotRepository::add(ParkingLot& lot) {
    Transaction transaction(db_);
    Statement statement = db_.prepare("INSERT INTO lots (code, name, zone, total_capacity) VALUES (?, ?, ?, ?)");
    statement.bindText(lot.code()).bindText(lot.name()).bindText(toCode(lot.zone())).bindInt(lot.totalCapacity());
    statement.execute();
    lot.assignId(db_.lastInsertId());
    saveSpots(lot);
    transaction.commit();
}

void SqliteParkingLotRepository::save(ParkingLot& lot) {
    Transaction transaction(db_);
    Statement statement = db_.prepare("UPDATE lots SET code = ?, name = ?, zone = ?, total_capacity = ? WHERE id = ?");
    statement.bindText(lot.code())
        .bindText(lot.name())
        .bindText(toCode(lot.zone()))
        .bindInt(lot.totalCapacity())
        .bindInt(lot.id());
    statement.execute();
    saveSpots(lot);
    transaction.commit();
}

std::vector<ParkingSpot> SqliteParkingLotRepository::loadSpots(Id lotId) const {
    Statement statement = db_.prepare(
        "SELECT id, lot_id, spot_code, position, accessible, status, last_updated, held_for_plate, "
        "reserved_until FROM spots WHERE lot_id = ? ORDER BY position");
    statement.bindInt(lotId);
    std::vector<ParkingSpot> spots;
    while (statement.step()) {
        ParkingSpotRecord record;
        record.id = statement.int64(0);
        record.lotId = statement.int64(1);
        record.spotCode = statement.text(2);
        record.position = statement.integer(3);
        record.accessible = statement.boolean(4);
        record.status = fromCode<SpotStatus>(statement.text(5));
        record.lastUpdated = statement.time(6);
        record.heldForPlate = statement.text(7);
        record.reservedUntil = statement.optionalTime(8);
        spots.emplace_back(record);
    }
    return spots;
}

std::optional<ParkingLot> SqliteParkingLotRepository::findById(Id id) const {
    Statement statement = db_.prepare("SELECT id, code, name, zone, total_capacity FROM lots WHERE id = ?");
    statement.bindInt(id);
    if (!statement.step()) {
        return std::nullopt;
    }
    return ParkingLot(statement.int64(0), statement.text(1), statement.text(2), fromCode<ZoneType>(statement.text(3)),
                      statement.integer(4), loadSpots(id));
}

std::vector<ParkingLot> SqliteParkingLotRepository::findAll() const {
    struct LotRow {
        Id id;
        std::string code;
        std::string name;
        ZoneType zone;
        int capacity;
    };
    std::vector<LotRow> rows;
    Statement statement = db_.prepare("SELECT id, code, name, zone, total_capacity FROM lots ORDER BY id");
    while (statement.step()) {
        rows.push_back({statement.int64(0), statement.text(1), statement.text(2), fromCode<ZoneType>(statement.text(3)),
                        statement.integer(4)});
    }
    std::vector<ParkingLot> lots;
    for (const LotRow& row : rows) {
        lots.emplace_back(row.id, row.code, row.name, row.zone, row.capacity, loadSpots(row.id));
    }
    return lots;
}

// ===========================================================================
// Gates and their offline allow-list
// ===========================================================================

void SqliteGateRepository::replaceAllowList(const Gate& gate) {
    Statement clear = db_.prepare("DELETE FROM gate_allow_list WHERE gate_id = ?");
    clear.bindInt(gate.id());
    clear.execute();
    for (const std::string& plate : gate.offlineAllowList()) {
        Statement insert = db_.prepare("INSERT INTO gate_allow_list (gate_id, plate) VALUES (?, ?)");
        insert.bindInt(gate.id()).bindText(plate);
        insert.execute();
    }
}

std::vector<std::string> SqliteGateRepository::loadAllowList(Id gateId) const {
    Statement statement = db_.prepare("SELECT plate FROM gate_allow_list WHERE gate_id = ? ORDER BY plate");
    statement.bindInt(gateId);
    std::vector<std::string> plates;
    while (statement.step()) {
        plates.push_back(statement.text(0));
    }
    return plates;
}

void SqliteGateRepository::add(Gate& gate) {
    Transaction transaction(db_);
    Statement statement = db_.prepare("INSERT INTO gates (name, lot_id, online) VALUES (?, ?, ?)");
    statement.bindText(gate.name()).bindInt(gate.lotId()).bindBool(gate.isOnline());
    statement.execute();
    gate.assignId(db_.lastInsertId());
    replaceAllowList(gate);
    transaction.commit();
}

void SqliteGateRepository::save(const Gate& gate) {
    Transaction transaction(db_);
    Statement statement = db_.prepare("UPDATE gates SET name = ?, lot_id = ?, online = ? WHERE id = ?");
    statement.bindText(gate.name()).bindInt(gate.lotId()).bindBool(gate.isOnline()).bindInt(gate.id());
    statement.execute();
    replaceAllowList(gate);
    transaction.commit();
}

std::optional<Gate> SqliteGateRepository::findById(Id id) const {
    Statement statement = db_.prepare("SELECT id, name, lot_id, online FROM gates WHERE id = ?");
    statement.bindInt(id);
    if (!statement.step()) {
        return std::nullopt;
    }
    return Gate(statement.int64(0), statement.text(1), statement.int64(2), statement.boolean(3), loadAllowList(id));
}

std::vector<Gate> SqliteGateRepository::findAll() const {
    std::vector<Id> ids;
    Statement statement = db_.prepare("SELECT id FROM gates ORDER BY id");
    while (statement.step()) {
        ids.push_back(statement.int64(0));
    }
    std::vector<Gate> gates;
    for (const Id id : ids) {
        gates.push_back(*findById(id));
    }
    return gates;
}

// ===========================================================================
// Access logs
// ===========================================================================

namespace {

const char* const kAccessLogColumns =
    "id, plate, gate_id, lot_id, direction, entry_ts, exit_ts, method, granted, note, violation_id";

void bindAccessLog(Statement& statement, const AccessLogRecord& record) {
    statement.bindText(record.plateNumber)
        .bindInt(record.gateId)
        .bindInt(record.lotId)
        .bindText(toCode(record.direction))
        .bindTime(record.entryTimestamp)
        .bindOptionalTime(record.exitTimestamp)
        .bindText(toCode(record.validationMethod))
        .bindBool(record.granted)
        .bindText(record.note)
        .bindOptionalInt(record.violationId);
}

AccessLog readAccessLog(const Statement& row) {
    AccessLogRecord record;
    record.id = row.int64(0);
    record.plateNumber = row.text(1);
    record.gateId = row.int64(2);
    record.lotId = row.int64(3);
    record.direction = fromCode<GateDirection>(row.text(4));
    record.entryTimestamp = row.time(5);
    record.exitTimestamp = row.optionalTime(6);
    record.validationMethod = fromCode<ValidationMethod>(row.text(7));
    record.granted = row.boolean(8);
    record.note = row.text(9);
    record.violationId = row.optionalInt(10);
    return AccessLog(record);
}

}  // namespace

void SqliteAccessLogRepository::add(AccessLog& log) {
    Statement statement = db_.prepare(
        "INSERT INTO access_logs (plate, gate_id, lot_id, direction, entry_ts, exit_ts, method, granted, note, "
        "violation_id) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)");
    bindAccessLog(statement, log.record());
    statement.execute();
    log.assignId(db_.lastInsertId());
}

void SqliteAccessLogRepository::update(const AccessLog& log) {
    Statement statement = db_.prepare(
        "UPDATE access_logs SET plate = ?, gate_id = ?, lot_id = ?, direction = ?, entry_ts = ?, exit_ts = ?, "
        "method = ?, granted = ?, note = ?, violation_id = ? WHERE id = ?");
    bindAccessLog(statement, log.record());
    statement.bindInt(log.id());
    statement.execute();
}

void SqliteAccessLogRepository::remove(Id id) {
    Statement statement = db_.prepare("DELETE FROM access_logs WHERE id = ?");
    statement.bindInt(id);
    statement.execute();
}

std::optional<AccessLog> SqliteAccessLogRepository::findOpenSession(const std::string& plateNumber) const {
    Statement statement =
        db_.prepare(std::string("SELECT ") + kAccessLogColumns +
                    " FROM access_logs WHERE plate = ? AND granted = 1 AND direction = ? AND exit_ts IS NULL "
                    "ORDER BY entry_ts DESC, id DESC LIMIT 1");
    statement.bindText(plateNumber).bindText(toCode(GateDirection::Entry));
    if (!statement.step()) {
        return std::nullopt;
    }
    return readAccessLog(statement);
}

std::optional<AccessLog> SqliteAccessLogRepository::findLatestForPlate(const std::string& plateNumber) const {
    Statement statement = db_.prepare(std::string("SELECT ") + kAccessLogColumns +
                                      " FROM access_logs WHERE plate = ? ORDER BY entry_ts DESC, id DESC LIMIT 1");
    statement.bindText(plateNumber);
    if (!statement.step()) {
        return std::nullopt;
    }
    return readAccessLog(statement);
}

std::vector<AccessLog> SqliteAccessLogRepository::findAll() const {
    Statement statement =
        db_.prepare(std::string("SELECT ") + kAccessLogColumns + " FROM access_logs ORDER BY entry_ts DESC, id DESC");
    std::vector<AccessLog> logs;
    while (statement.step()) {
        logs.push_back(readAccessLog(statement));
    }
    return logs;
}

}  // namespace scp
