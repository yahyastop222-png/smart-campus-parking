#pragma once

#include <optional>
#include <string>
#include <vector>

#include "config/AppConfig.h"
#include "models/DigitalPermit.h"
#include "models/Vehicle.h"
#include "repositories/Repositories.h"
#include "services/PermitService.h"
#include "services/Ports.h"

namespace scp {

/// What removing a vehicle changed, so the screen can say it in one sentence.
struct VehicleRemoval {
    std::string plate;
    /// Permits that ended because this was the only vehicle they covered.
    std::vector<DigitalPermit> endedPermits;
};

/// Vehicle registration, part of UPAM (FR2). Implements UC-01 "Register Vehicles".
class VehicleService {
public:
    VehicleService(VehicleRepository& vehicles, UserRepository& users, AccessLogRepository& accessLogs,
                   PermitService& permits, const Clock& clock, const AppConfig& config);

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

    /// The member no longer drives this car (sold or replaced): it leaves the
    /// account and frees one of the vehicle places (UC-01 4b). Refused while the
    /// car is recorded inside the campus. Its permits are handled by
    /// PermitService::releaseVehicle; tickets stay with the member.
    VehicleRemoval removeVehicle(Id ownerId, const std::string& plateNumber);

    /// The member's own vehicle with this plate. Throws NotFoundError for a plate
    /// that is not registered or belongs to someone else ("Find my car").
    Vehicle requireOwnedVehicle(Id ownerId, const std::string& plateNumber) const;

private:
    VehicleRepository& vehicles_;
    UserRepository& users_;
    AccessLogRepository& accessLogs_;
    PermitService& permits_;
    const Clock& clock_;
    const AppConfig& config_;
};

}  // namespace scp
