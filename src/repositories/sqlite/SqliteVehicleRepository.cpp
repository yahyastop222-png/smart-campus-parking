#include "repositories/sqlite/SqliteRepositories.h"

namespace scp {

namespace {

const char* const kVehicleColumns = "plate, owner_id, model, color, verified, document_ref, registered_at";

Vehicle readVehicle(const Statement& row) {
    return Vehicle(row.text(0), row.int64(1), row.text(2), row.text(3), row.boolean(4), row.text(5), row.time(6));
}

}  // namespace

void SqliteVehicleRepository::add(const Vehicle& vehicle) {
    Statement statement = db_.prepare(
        "INSERT INTO vehicles (plate, owner_id, model, color, verified, document_ref, registered_at) "
        "VALUES (?, ?, ?, ?, ?, ?, ?)");
    statement.bindText(vehicle.plateNumber())
        .bindInt(vehicle.ownerId())
        .bindText(vehicle.model())
        .bindText(vehicle.color())
        .bindBool(vehicle.isVerified())
        .bindText(vehicle.documentRef())
        .bindTime(vehicle.registeredAt());
    statement.execute();
}

void SqliteVehicleRepository::update(const Vehicle& vehicle) {
    Statement statement =
        db_.prepare("UPDATE vehicles SET model = ?, color = ?, verified = ?, document_ref = ? WHERE plate = ?");
    statement.bindText(vehicle.model())
        .bindText(vehicle.color())
        .bindBool(vehicle.isVerified())
        .bindText(vehicle.documentRef())
        .bindText(vehicle.plateNumber());
    statement.execute();
}

void SqliteVehicleRepository::remove(const std::string& plateNumber) {
    Statement statement = db_.prepare("DELETE FROM vehicles WHERE plate = ?");
    statement.bindText(plateNumber);
    statement.execute();
}

std::optional<Vehicle> SqliteVehicleRepository::findByPlate(const std::string& plateNumber) const {
    Statement statement = db_.prepare(std::string("SELECT ") + kVehicleColumns + " FROM vehicles WHERE plate = ?");
    statement.bindText(plateNumber);
    if (!statement.step()) {
        return std::nullopt;
    }
    return readVehicle(statement);
}

std::vector<Vehicle> SqliteVehicleRepository::findByOwner(Id ownerId) const {
    Statement statement = db_.prepare(std::string("SELECT ") + kVehicleColumns +
                                      " FROM vehicles WHERE owner_id = ? ORDER BY registered_at, plate");
    statement.bindInt(ownerId);
    std::vector<Vehicle> vehicles;
    while (statement.step()) {
        vehicles.push_back(readVehicle(statement));
    }
    return vehicles;
}

}  // namespace scp
