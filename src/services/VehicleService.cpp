#include "services/VehicleService.h"

#include "common/Errors.h"
#include "common/StringUtil.h"

namespace scp {

VehicleService::VehicleService(VehicleRepository& vehicles, PermitRepository& permits, UserRepository& users,
                               AllowListSynchronizer& allowLists, const Clock& clock, const AppConfig& config)
    : vehicles_(vehicles), permits_(permits), users_(users), allowLists_(allowLists), clock_(clock), config_(config) {}

Vehicle VehicleService::registerVehicle(Id ownerId, const std::string& plateNumber, const std::string& model,
                                        const std::string& color, const std::string& documentRef) {
    if (!users_.findMemberById(ownerId).has_value()) {
        throw AuthorizationError("Only students, faculty and staff can register vehicles.");
    }

    // Step 4: format and document checks are rules of the Vehicle itself.
    const Vehicle vehicle = Vehicle::registerNew(ownerId, plateNumber, model, color, documentRef, clock_.now());

    // 4a: duplicate plate
    const std::optional<Vehicle> existing = vehicles_.findByPlate(vehicle.plateNumber());
    if (existing.has_value()) {
        throw DuplicatePlateError(existing->ownerId() == ownerId
                                      ? "You have already registered plate " + vehicle.plateNumber() + "."
                                      : "Plate " + vehicle.plateNumber() +
                                            " is already registered to another account. Contact the Parking Admin.");
    }

    // 4b: per-account limit
    if (static_cast<int>(vehicles_.findByOwner(ownerId).size()) >= config_.maxVehiclesPerAccount) {
        throw VehicleLimitExceededError("You can register at most " + std::to_string(config_.maxVehiclesPerAccount) +
                                        " vehicles per account.");
    }

    // Step 5: store and link to the owner.
    vehicles_.add(vehicle);
    return vehicle;
}

std::vector<Vehicle> VehicleService::vehiclesOf(Id ownerId) const {
    return vehicles_.findByOwner(ownerId);
}

std::optional<Vehicle> VehicleService::findByPlate(const std::string& plateNumber) const {
    return vehicles_.findByPlate(normalizePlate(plateNumber));
}

Vehicle VehicleService::requireOwnedVehicle(Id ownerId, const std::string& plateNumber) const {
    const std::optional<Vehicle> vehicle = vehicles_.findByPlate(normalizePlate(plateNumber));
    if (!vehicle.has_value() || vehicle->ownerId() != ownerId) {
        throw NotFoundError("Vehicle " + normalizePlate(plateNumber) + " is not registered to your account.");
    }
    return *vehicle;
}

Vehicle VehicleService::updateDetails(Id ownerId, const std::string& plateNumber, const std::string& model,
                                      const std::string& color) {
    Vehicle vehicle = requireOwnedVehicle(ownerId, plateNumber);
    vehicle.updateVehicleDetails(model, color);
    vehicles_.update(vehicle);
    return vehicle;
}

void VehicleService::removeVehicle(Id ownerId, const std::string& plateNumber) {
    const Vehicle vehicle = requireOwnedVehicle(ownerId, plateNumber);
    for (const DigitalPermit& permit : permits_.findByPlate(vehicle.plateNumber())) {
        const bool finished = permit.status() == PermitStatus::Expired || permit.status() == PermitStatus::Rejected;
        if (!finished) {
            throw ValidationError("Vehicle " + vehicle.plateNumber() +
                                  " is linked to a permit that is still in use. Unlink it from the permit first.");
        }
    }
    vehicles_.remove(vehicle.plateNumber());
    allowLists_.syncAllowLists();
}

}  // namespace scp
