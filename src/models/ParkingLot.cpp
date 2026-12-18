#include "models/ParkingLot.h"

#include <algorithm>
#include <utility>

#include "common/Errors.h"
#include "common/StringUtil.h"

namespace scp {

namespace {

const int kSpotsPerRow = 6;
const int kMaxCapacity = 500;

ParkingSpot makeSpot(Id lotId, const std::string& lotCode, int position, bool accessible, TimePoint now) {
    ParkingSpotRecord record;
    record.lotId = lotId;
    const int number = position + 1;
    record.spotCode = lotCode + "-" + (number < 10 ? "0" : "") + std::to_string(number);
    record.position = position;
    record.accessible = accessible;
    record.status = SpotStatus::Available;
    record.lastUpdated = now;
    return ParkingSpot(record);
}

}  // namespace

ParkingLot::ParkingLot(Id id, std::string code, std::string name, ZoneType zone, int totalCapacity,
                       std::vector<ParkingSpot> spots)
    : id_(id),
      code_(std::move(code)),
      name_(std::move(name)),
      zone_(zone),
      totalCapacity_(totalCapacity),
      spots_(std::move(spots)) {
    std::sort(spots_.begin(), spots_.end(),
              [](const ParkingSpot& a, const ParkingSpot& b) { return a.position() < b.position(); });
}

ParkingLot ParkingLot::createWithSpots(const std::string& code, const std::string& name, ZoneType zone, int capacity,
                                       TimePoint now) {
    ParkingLot lot(0, code, name, zone, 0, {});
    lot.changeCapacity(capacity, now);
    return lot;
}

void ParkingLot::assignId(Id id) {
    id_ = id;
}

int ParkingLot::countByStatus(SpotStatus status) const {
    return static_cast<int>(
        std::count_if(spots_.begin(), spots_.end(), [status](const ParkingSpot& s) { return s.status() == status; }));
}

int ParkingLot::occupiedCount() const {
    return countByStatus(SpotStatus::Occupied);
}

int ParkingLot::reservedCount() const {
    return countByStatus(SpotStatus::Reserved);
}

int ParkingLot::outOfServiceCount() const {
    return countByStatus(SpotStatus::OutOfService);
}

int ParkingLot::availableSpotsCount() const {
    const int freeSpots = countByStatus(SpotStatus::Available);
    const int roomUnderCapacity = totalCapacity_ - occupiedCount() - reservedCount();
    return std::max(0, std::min(freeSpots, roomUnderCapacity));
}

ParkingSpot* ParkingLot::findClosestEmptySpot() {
    if (isFull()) {
        return nullptr;
    }
    // spots_ is kept sorted by position, so the first Available one is the closest to the gate.
    for (ParkingSpot& candidate : spots_) {
        if (candidate.isAvailable()) {
            return &candidate;
        }
    }
    return nullptr;
}

ParkingSpot* ParkingLot::findSpotHeldFor(const std::string& plate) {
    const std::string normalized = normalizePlate(plate);
    if (normalized.empty()) {
        return nullptr;
    }
    for (ParkingSpot& candidate : spots_) {
        if (candidate.isTaken() && candidate.heldForPlate() == normalized) {
            return &candidate;
        }
    }
    return nullptr;
}

ParkingSpot* ParkingLot::findReservationFor(const std::string& plate) {
    const std::string normalized = normalizePlate(plate);
    if (normalized.empty()) {
        return nullptr;
    }
    for (ParkingSpot& candidate : spots_) {
        if (candidate.status() == SpotStatus::Reserved && candidate.heldForPlate() == normalized) {
            return &candidate;
        }
    }
    return nullptr;
}

ParkingSpot& ParkingLot::spotToHold(Id spotId) {
    ParkingSpot& chosen = spot(spotId);
    if (!chosen.isAvailable()) {
        throw CapacityError("Spot " + chosen.spotCode() + " is no longer free (" + toLabel(chosen.status()) +
                            "). Choose a spot that is shown as free on the map.");
    }
    if (isFull()) {
        throw CapacityError(name_ + " is full. Choose a spot in another lot.");
    }
    return chosen;
}

ParkingSpot& ParkingLot::spot(Id spotId) {
    for (ParkingSpot& candidate : spots_) {
        if (candidate.id() == spotId) {
            return candidate;
        }
    }
    throw NotFoundError("Spot " + std::to_string(spotId) + " does not belong to " + name_ + ".");
}

void ParkingLot::changeCapacity(int newCapacity, TimePoint now) {
    if (newCapacity < 0 || newCapacity > kMaxCapacity) {
        // UC-08 5a
        throw ValidationError("Capacity must be a whole number between 0 and " + std::to_string(kMaxCapacity) + ".");
    }
    const bool accessibleLot = zone_ == ZoneType::Accessible;
    while (static_cast<int>(spots_.size()) < newCapacity) {
        spots_.push_back(makeSpot(id_, code_, static_cast<int>(spots_.size()), accessibleLot, now));
    }
    totalCapacity_ = newCapacity;
}

int ParkingLot::spotsPerRow() {
    return kSpotsPerRow;
}

std::string ParkingLot::directionsTo(const ParkingSpot& target) const {
    const int row = target.position() / kSpotsPerRow + 1;
    const int bay = target.position() % kSpotsPerRow + 1;
    return name_ + ": drive to row " + std::to_string(row) + ", bay " + std::to_string(bay) + " (spot " +
           target.spotCode() + ").";
}

}  // namespace scp
