#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "common/Types.h"
#include "models/Enums.h"
#include "models/ParkingSpot.h"

namespace scp {

/// A parking lot and the spots inside it (class diagram: ParkingLot).
///
/// COMPOSITION (the filled diamond in the class diagram): a lot owns its spots.
/// The spots are stored inside the lot object, are saved and loaded together
/// with it, and cannot exist without it.
///
/// Phase 2 kept `availableSpots : int` as a stored attribute. It is now
/// calculated from the spots, so the count can never disagree with reality.
/// `hourlyRate` moved to FeeSchedule, the single source of truth for prices.
class ParkingLot {
public:
    ParkingLot(Id id, std::string code, std::string name, ZoneType zone, int totalCapacity,
               std::vector<ParkingSpot> spots);

    /// Creates a lot with `capacity` fresh Available spots named "<code>-01", "<code>-02", ...
    static ParkingLot createWithSpots(const std::string& code, const std::string& name, ZoneType zone, int capacity,
                                      TimePoint now);

    Id id() const { return id_; }
    const std::string& code() const { return code_; }
    const std::string& name() const { return name_; }
    ZoneType zone() const { return zone_; }
    int totalCapacity() const { return totalCapacity_; }
    const std::vector<ParkingSpot>& spots() const { return spots_; }

    void assignId(Id id);

    int occupiedCount() const;
    int reservedCount() const;
    int outOfServiceCount() const;
    /// Class diagram: getAvailableSpotsCount(). Never more than the capacity allows (UC-08 5b).
    int availableSpotsCount() const;
    bool isFull() const { return availableSpotsCount() == 0; }

    /// Class diagram: findClosestEmptySpot(). Returns nullptr when the lot is full.
    ParkingSpot* findClosestEmptySpot();
    /// The spot reserved for or occupied by this plate, or nullptr.
    ParkingSpot* findSpotHeldFor(const std::string& plate);
    /// The spot reserved (held, not yet parked in) for this plate, or nullptr.
    ParkingSpot* findReservationFor(const std::string& plate);
    /// A spot the driver picked on the map. It must be free, and the lot must still
    /// have room under its capacity (UC-08 5b). Throws NotFoundError or CapacityError.
    ParkingSpot& spotToHold(Id spotId);
    /// Throws NotFoundError if the spot is not in this lot.
    ParkingSpot& spot(Id spotId);
    /// Positional access, used by the repository to give ids to newly created spots.
    ParkingSpot& spotAt(std::size_t index) { return spots_.at(index); }

    /// UC-08: changes the capacity. Adds spots when the lot grows. When it shrinks
    /// below the cars already inside, nobody is removed: the lot simply reports
    /// zero available spots until enough cars leave (UC-08 5b).
    void changeCapacity(int newCapacity, TimePoint now);

    /// Human-readable route to a spot, shown after the gate opens (UC-03 step 5).
    std::string directionsTo(const ParkingSpot& target) const;
    /// Bays painted side by side in one row. Spot positions count along the rows,
    /// so the map and the route drawing use the same layout as directionsTo().
    static int spotsPerRow();

private:
    int countByStatus(SpotStatus status) const;

    Id id_;
    std::string code_;
    std::string name_;
    ZoneType zone_;
    int totalCapacity_;
    std::vector<ParkingSpot> spots_;
};

}  // namespace scp
