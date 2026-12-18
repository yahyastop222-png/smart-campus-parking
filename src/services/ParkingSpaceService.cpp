#include "services/ParkingSpaceService.h"

#include <chrono>
#include <cstddef>

#include "common/Errors.h"

namespace scp {

ParkingSpaceService::ParkingSpaceService(ParkingLotRepository& lots, const Clock& clock, const AppConfig& config)
    : lots_(lots), clock_(clock), config_(config) {}

LotAvailability ParkingSpaceService::summarise(const ParkingLot& lot) {
    LotAvailability summary;
    summary.lotId = lot.id();
    summary.code = lot.code();
    summary.name = lot.name();
    summary.zone = lot.zone();
    summary.totalCapacity = lot.totalCapacity();
    summary.available = lot.availableSpotsCount();
    summary.occupied = lot.occupiedCount();
    summary.reserved = lot.reservedCount();
    summary.outOfService = lot.outOfServiceCount();
    return summary;
}

std::vector<ParkingLot> ParkingSpaceService::lots() const {
    return lots_.findAll();
}

ParkingLot ParkingSpaceService::getLot(Id lotId) const {
    std::optional<ParkingLot> lot = lots_.findById(lotId);
    if (!lot.has_value()) {
        throw NotFoundError("Parking lot " + std::to_string(lotId) + " was not found.");
    }
    return *lot;
}

std::vector<LotAvailability> ParkingSpaceService::availability() const {
    std::vector<LotAvailability> result;
    for (const ParkingLot& lot : lots_.findAll()) {
        result.push_back(summarise(lot));
    }
    return result;
}

int ParkingSpaceService::availableInZone(ZoneType zone) const {
    int total = 0;
    for (const ParkingLot& lot : lots_.findAll()) {
        if (lot.zone() == zone) {
            total += lot.availableSpotsCount();
        }
    }
    return total;
}

int ParkingSpaceService::capacityOfZone(ZoneType zone) const {
    int total = 0;
    for (const ParkingLot& lot : lots_.findAll()) {
        if (lot.zone() == zone) {
            total += lot.totalCapacity();
        }
    }
    return total;
}

std::vector<ParkingLot> ParkingSpaceService::lotsInZone(ZoneType zone) const {
    std::vector<ParkingLot> result;
    for (const ParkingLot& lot : lots_.findAll()) {
        if (lot.zone() == zone) {
            result.push_back(lot);
        }
    }
    return result;
}

SpotAssignment ParkingSpaceService::assignmentFor(const ParkingLot& lot, const ParkingSpot& spot, TimePoint now) {
    SpotAssignment assignment;
    assignment.lotId = lot.id();
    assignment.spotId = spot.id();
    assignment.spotCode = spot.spotCode();
    assignment.directions = lot.directionsTo(spot);
    assignment.heldUntil = spot.reservedUntil().value_or(now);
    return assignment;
}

void ParkingSpaceService::releaseReservationsOutside(Id keptLotId, const std::string& plate) {
    for (ParkingLot& lot : lots_.findAll()) {
        if (lot.id() == keptLotId) {
            continue;
        }
        ParkingSpot* earlier = lot.findReservationFor(plate);
        if (earlier != nullptr) {
            earlier->release(clock_.now());
            lots_.save(lot);
        }
    }
}

std::optional<SpotAssignment> ParkingSpaceService::reserveNearestSpot(Id lotId, const std::string& plate) {
    ParkingLot lot = getLot(lotId);
    const TimePoint now = clock_.now();

    // A driver who already holds a spot in this lot keeps it instead of taking a second one.
    ParkingSpot* spot = lot.findSpotHeldFor(plate);
    if (spot == nullptr) {
        spot = lot.findClosestEmptySpot();
        if (spot == nullptr) {
            return std::nullopt;
        }
        spot->reserve(plate, now + Minutes(config_.spotReservationMinutes), now);
        lots_.save(lot);
        releaseReservationsOutside(lot.id(), plate);  // one hold per car
    }
    return assignmentFor(lot, *spot, now);
}

SpotAssignment ParkingSpaceService::reserveChosenSpot(Id lotId, Id spotId, const std::string& plate) {
    ParkingLot lot = getLot(lotId);
    const TimePoint now = clock_.now();

    // Clicking the spot the car already holds changes nothing.
    ParkingSpot* earlier = lot.findReservationFor(plate);
    if (earlier != nullptr && earlier->id() == spotId) {
        return assignmentFor(lot, *earlier, now);
    }
    // Moving a hold inside the same lot frees the old spot first, so a lot with
    // one place left under its capacity still lets the driver change their mind.
    // Nothing is saved if the chosen spot turns out not to be free.
    if (earlier != nullptr) {
        earlier->release(now);
    }
    ParkingSpot& chosen = lot.spotToHold(spotId);
    chosen.reserve(plate, now + Minutes(config_.spotReservationMinutes), now);
    lots_.save(lot);
    releaseReservationsOutside(lot.id(), plate);  // one hold per car
    return assignmentFor(lot, chosen, now);
}

OccupancyUpdate ParkingSpaceService::applyCameraEvent(Id lotId, Id spotId, bool arrived) {
    const auto started = std::chrono::steady_clock::now();

    ParkingLot lot = getLot(lotId);
    ParkingSpot& spot = lot.spot(spotId);
    if (arrived) {
        spot.occupy(clock_.now());
    } else {
        spot.release(clock_.now());
    }
    lots_.save(lot);

    OccupancyUpdate update;
    update.availability = summarise(lot);
    update.elapsedMs =
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count();
    update.withinTimeLimit = update.elapsedMs <= config_.occupancyUpdateLimitMs;
    return update;
}

OccupancyUpdate ParkingSpaceService::vehicleArrived(Id lotId, Id spotId) {
    return applyCameraEvent(lotId, spotId, true);
}

OccupancyUpdate ParkingSpaceService::vehicleDeparted(Id lotId, Id spotId) {
    return applyCameraEvent(lotId, spotId, false);
}

std::optional<SpotAssignment> ParkingSpaceService::spotHeldFor(const std::string& plate) const {
    for (ParkingLot& lot : lots_.findAll()) {
        const ParkingSpot* spot = lot.findSpotHeldFor(plate);
        if (spot != nullptr) {
            return assignmentFor(lot, *spot, clock_.now());
        }
    }
    return std::nullopt;
}

void ParkingSpaceService::releaseSpotsHeldBy(const std::string& plate) {
    for (ParkingLot& lot : lots_.findAll()) {
        ParkingSpot* spot = lot.findSpotHeldFor(plate);
        if (spot != nullptr) {
            spot->release(clock_.now());
            lots_.save(lot);
        }
    }
}

int ParkingSpaceService::releaseExpiredReservations() {
    int released = 0;
    const TimePoint now = clock_.now();
    for (ParkingLot& lot : lots_.findAll()) {
        int releasedInLot = 0;
        for (std::size_t index = 0; index < lot.spots().size(); ++index) {
            if (lot.spotAt(index).expireReservationIfDue(now)) {
                ++releasedInLot;
            }
        }
        if (releasedInLot > 0) {
            lots_.save(lot);
            released += releasedInLot;
        }
    }
    return released;
}

void ParkingSpaceService::setOutOfService(Id lotId, Id spotId, bool outOfService) {
    ParkingLot lot = getLot(lotId);
    ParkingSpot& spot = lot.spot(spotId);
    if (outOfService) {
        spot.takeOutOfService(clock_.now());
    } else {
        spot.returnToService(clock_.now());
    }
    lots_.save(lot);
}

}  // namespace scp
