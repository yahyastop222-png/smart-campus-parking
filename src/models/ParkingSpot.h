#pragma once

#include <optional>
#include <string>

#include "common/Types.h"
#include "models/Enums.h"

namespace scp {

/// Plain data of a parking spot, used by the repository.
struct ParkingSpotRecord {
    Id id = 0;
    Id lotId = 0;
    std::string spotCode;
    int position = 0;  // 0 is the spot closest to the gate
    bool accessible = false;
    SpotStatus status = SpotStatus::Available;
    TimePoint lastUpdated{};
    std::string heldForPlate;
    std::optional<TimePoint> reservedUntil;
};

/// One bay in a parking lot (class diagram: ParkingSpot).
///
/// The life cycle follows state diagram STD-2:
///
///   Available --reserve--> Reserved --vehicle arrived--> Occupied --vehicle departed--> Available
///   Reserved --reservation expired--> Available
///   Available --maintenance needed--> OutOfService --maintenance done--> Available
///
/// Phase 2 had `isOccupied : boolean` and setOccupied(status). A boolean cannot
/// express Reserved or OutOfService, so it became SpotStatus with one guarded
/// method per transition (ENCAPSULATION).
class ParkingSpot {
public:
    explicit ParkingSpot(const ParkingSpotRecord& record) : data_(record) {}
    const ParkingSpotRecord& record() const { return data_; }

    Id id() const { return data_.id; }
    Id lotId() const { return data_.lotId; }
    const std::string& spotCode() const { return data_.spotCode; }
    int position() const { return data_.position; }
    bool isAccessible() const { return data_.accessible; }
    SpotStatus status() const { return data_.status; }
    TimePoint lastUpdated() const { return data_.lastUpdated; }
    const std::string& heldForPlate() const { return data_.heldForPlate; }
    std::optional<TimePoint> reservedUntil() const { return data_.reservedUntil; }

    bool isAvailable() const { return data_.status == SpotStatus::Available; }
    /// Reserved or Occupied: the spot counts against the lot's capacity.
    bool isTaken() const { return data_.status == SpotStatus::Reserved || data_.status == SpotStatus::Occupied; }

    void assignIds(Id id, Id lotId);

    /// "Spot Reserved": Available -> Reserved, held for one plate until `until`.
    void reserve(const std::string& plate, TimePoint until, TimePoint now);
    /// "Vehicle Arrived": Reserved -> Occupied. Also Available -> Occupied, because
    /// AT-06 has a car driving straight into an empty spot.
    void occupy(TimePoint now);
    /// "Vehicle Departed": Occupied -> Available. Also cancels a reservation.
    void release(TimePoint now);
    /// "Reserved Expiration": returns true and frees the spot if the hold has run out.
    bool expireReservationIfDue(TimePoint now);
    /// "Maintenance Needed": Available -> OutOfService.
    void takeOutOfService(TimePoint now);
    /// "Maintenance Done": OutOfService -> Available.
    void returnToService(TimePoint now);

private:
    void changeStatus(SpotStatus status, TimePoint now);

    ParkingSpotRecord data_;
};

}  // namespace scp
