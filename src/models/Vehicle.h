#pragma once

#include <string>

#include "common/Types.h"

namespace scp {

/// A car registered to a campus member (class diagram: Vehicle).
///
/// Phase 2 stored licenseNumber on both CampusMember and Vehicle. The licence
/// belongs to the person, so it is kept on CampusMember only and the vehicle
/// points to its owner. hasActiveViolations() needed the database, so it
/// became ViolationService::outstandingForOwner().
class Vehicle {
public:
    /// Validates the plate format and required fields (UC-01 step 4). Throws ValidationError.
    static Vehicle registerNew(Id ownerId, const std::string& plateNumber, const std::string& model,
                               const std::string& color, const std::string& documentRef, TimePoint registeredAt);

    Vehicle(std::string plateNumber, Id ownerId, std::string model, std::string color, bool verified,
            std::string documentRef, TimePoint registeredAt);

    const std::string& plateNumber() const { return plateNumber_; }
    Id ownerId() const { return ownerId_; }
    const std::string& model() const { return model_; }
    const std::string& color() const { return color_; }
    bool isVerified() const { return verified_; }
    const std::string& documentRef() const { return documentRef_; }
    TimePoint registeredAt() const { return registeredAt_; }

    /// Class diagram: updateVehicleDetails(model, color).
    void updateVehicleDetails(const std::string& model, const std::string& color);

    /// True when the colour and model seen by the gate's AI camera match the
    /// registration (FR1). Empty observed values are treated as "not detected".
    bool matchesFeatures(const std::string& observedColor, const std::string& observedModel) const;

private:
    std::string plateNumber_;
    Id ownerId_;
    std::string model_;
    std::string color_;
    bool verified_;
    std::string documentRef_;
    TimePoint registeredAt_;
};

}  // namespace scp
