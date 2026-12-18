#pragma once

#include <optional>
#include <string>
#include <vector>

#include "config/AppConfig.h"
#include "models/Vehicle.h"
#include "repositories/Repositories.h"
#include "services/Ports.h"

namespace scp {

/// Vehicle registration, part of UPAM (FR2). Implements UC-01 "Register Vehicles".
class VehicleService {
public:
    VehicleService(VehicleRepository& vehicles, PermitRepository& permits, UserRepository& users,
                   AllowListSynchronizer& allowLists, const Clock& clock, const AppConfig& config);

    /// UC-01 main scenario, including <<include>> Verify vehicle and information.
    /// Throws ValidationError (4a format, 4c document), DuplicatePlateError (4a)
    /// or VehicleLimitExceededError (4b).
    Vehicle registerVehicle(Id ownerId, const std::string& plateNumber, const std::string& model,
                            const std::string& color, const std::string& documentRef);

    std::vector<Vehicle> vehiclesOf(Id ownerId) const;
    std::optional<Vehicle> findByPlate(const std::string& plateNumber) const;

    /// Class diagram: Vehicle.updateVehicleDetails(model, color).
    Vehicle updateDetails(Id ownerId, const std::string& plateNumber, const std::string& model,
                          const std::string& color);

    /// Removes a vehicle that is not linked to a permit still in use.
    void removeVehicle(Id ownerId, const std::string& plateNumber);

private:
    Vehicle requireOwnedVehicle(Id ownerId, const std::string& plateNumber) const;

    VehicleRepository& vehicles_;
    PermitRepository& permits_;
    UserRepository& users_;
    AllowListSynchronizer& allowLists_;
    const Clock& clock_;
    const AppConfig& config_;
};

}  // namespace scp
