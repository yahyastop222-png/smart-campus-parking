#include "models/ParkingSpot.h"

#include "common/Errors.h"
#include "common/StringUtil.h"

namespace scp {

void ParkingSpot::assignIds(Id id, Id lotId) {
    data_.id = id;
    data_.lotId = lotId;
}

void ParkingSpot::changeStatus(SpotStatus status, TimePoint now) {
    data_.status = status;
    data_.lastUpdated = now;
}

void ParkingSpot::reserve(const std::string& plate, TimePoint until, TimePoint now) {
    if (data_.status != SpotStatus::Available) {
        throw InvalidStateTransitionError("Spot " + data_.spotCode + " is " + toLabel(data_.status) +
                                          " and cannot be reserved.");
    }
    data_.heldForPlate = normalizePlate(plate);
    data_.reservedUntil = until;
    changeStatus(SpotStatus::Reserved, now);
}

void ParkingSpot::occupy(TimePoint now) {
    if (data_.status != SpotStatus::Available && data_.status != SpotStatus::Reserved) {
        throw InvalidStateTransitionError("Spot " + data_.spotCode + " is " + toLabel(data_.status) +
                                          " and cannot be occupied.");
    }
    data_.reservedUntil.reset();
    changeStatus(SpotStatus::Occupied, now);
}

void ParkingSpot::release(TimePoint now) {
    if (!isTaken()) {
        throw InvalidStateTransitionError("Spot " + data_.spotCode + " is " + toLabel(data_.status) +
                                          " and has nothing to release.");
    }
    data_.heldForPlate.clear();
    data_.reservedUntil.reset();
    changeStatus(SpotStatus::Available, now);
}

bool ParkingSpot::expireReservationIfDue(TimePoint now) {
    const bool due =
        data_.status == SpotStatus::Reserved && data_.reservedUntil.has_value() && now >= *data_.reservedUntil;
    if (due) {
        release(now);
    }
    return due;
}

void ParkingSpot::takeOutOfService(TimePoint now) {
    if (data_.status != SpotStatus::Available) {
        throw InvalidStateTransitionError("Only an Available spot can be taken out of service; " + data_.spotCode +
                                          " is " + toLabel(data_.status) + ".");
    }
    changeStatus(SpotStatus::OutOfService, now);
}

void ParkingSpot::returnToService(TimePoint now) {
    if (data_.status != SpotStatus::OutOfService) {
        throw InvalidStateTransitionError("Spot " + data_.spotCode + " is not out of service.");
    }
    changeStatus(SpotStatus::Available, now);
}

}  // namespace scp
