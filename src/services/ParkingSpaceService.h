#pragma once

#include <optional>
#include <string>
#include <vector>

#include "config/AppConfig.h"
#include "models/ParkingLot.h"
#include "repositories/Repositories.h"
#include "services/Ports.h"

namespace scp {

/// Live numbers for one lot, as shown on the parking map.
struct LotAvailability {
    Id lotId = 0;
    std::string code;
    std::string name;
    ZoneType zone = ZoneType::Student;
    int totalCapacity = 0;
    int available = 0;
    int occupied = 0;
    int reserved = 0;
    int outOfService = 0;
};

/// A spot that was found and held for a driver (AD-3).
struct SpotAssignment {
    Id lotId = 0;
    Id spotId = 0;
    std::string spotCode;
    std::string directions;
    TimePoint heldUntil{};
};

/// The lot's numbers after a camera event, with how long the update took (NFR1: within 3.0 s).
struct OccupancyUpdate {
    LotAvailability availability;
    long long elapsedMs = 0;
    bool withinTimeLimit = true;
};

/// PST, Parking Space Tracking (FR5): "space allocation and status checks".
/// Implements activity diagram AD-3 and the transitions of STD-2.
class ParkingSpaceService {
public:
    ParkingSpaceService(ParkingLotRepository& lots, const Clock& clock, const AppConfig& config);

    std::vector<ParkingLot> lots() const;
    std::vector<ParkingLot> lotsInZone(ZoneType zone) const;
    ParkingLot getLot(Id lotId) const;
    std::vector<LotAvailability> availability() const;
    int availableInZone(ZoneType zone) const;
    int capacityOfZone(ZoneType zone) const;

    /// AD-3 "Search Nearest Available Spot" then "Lock & Reserve Spot".
    /// Returns nothing when the lot is full ("None Available").
    /// A car holds at most one spot: a hold it had in another lot is released.
    std::optional<SpotAssignment> reserveNearestSpot(Id lotId, const std::string& plate);

    /// The driver picks the spot on the map instead of taking the nearest one
    /// (team decision, 2026-12-18). Held for the same time as the nearest spot.
    /// An earlier hold of the same car moves here. Throws NotFoundError or CapacityError.
    SpotAssignment reserveChosenSpot(Id lotId, Id spotId, const std::string& plate);

    /// AD-3 "Detect Vehicle Arrival At Spot": the camera sees a car in the spot.
    OccupancyUpdate vehicleArrived(Id lotId, Id spotId);
    /// AD-3 "Detect Vehicle Departure" then "Release Spot & Mark Available".
    OccupancyUpdate vehicleDeparted(Id lotId, Id spotId);

    /// Where this car is: the spot held for it or parked in under its plate, in
    /// any lot. Nothing if no spot carries the plate ("Find my car").
    std::optional<SpotAssignment> spotHeldFor(const std::string& plate) const;

    /// Frees any spot held for this plate (the car left through the gate).
    void releaseSpotsHeldBy(const std::string& plate);
    /// STD-2 "Reserved Expiration". Returns how many reservations were released.
    int releaseExpiredReservations();
    /// STD-2 "Maintenance Needed" / "Maintenance Done".
    void setOutOfService(Id lotId, Id spotId, bool outOfService);

private:
    static LotAvailability summarise(const ParkingLot& lot);
    static SpotAssignment assignmentFor(const ParkingLot& lot, const ParkingSpot& spot, TimePoint now);
    void releaseReservationsOutside(Id keptLotId, const std::string& plate);
    OccupancyUpdate applyCameraEvent(Id lotId, Id spotId, bool arrived);

    ParkingLotRepository& lots_;
    const Clock& clock_;
    const AppConfig& config_;
};

}  // namespace scp
