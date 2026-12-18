#include "models/Vehicle.h"

#include <utility>

#include "common/Errors.h"
#include "common/StringUtil.h"

namespace scp {

Vehicle Vehicle::registerNew(Id ownerId, const std::string& plateNumber, const std::string& model,
                             const std::string& color, const std::string& documentRef, TimePoint registeredAt) {
    const std::string plate = normalizePlate(plateNumber);
    if (!isValidPlateFormat(plate)) {
        // UC-01 4a: invalid plate format
        throw ValidationError("Licence plate must be 2-3 letters followed by 3-4 digits, for example ABC1234.");
    }
    if (trim(model).empty() || trim(color).empty()) {
        throw ValidationError("Vehicle model and colour are required.");
    }
    if (trim(documentRef).empty()) {
        // UC-01 4c: missing registration document
        throw ValidationError("Upload the vehicle registration document before saving.");
    }
    // The document was supplied and the format checks passed, so the vehicle is verified.
    return Vehicle(plate, ownerId, trim(model), trim(color), true, trim(documentRef), registeredAt);
}

Vehicle::Vehicle(std::string plateNumber, Id ownerId, std::string model, std::string color, bool verified,
                 std::string documentRef, TimePoint registeredAt)
    : plateNumber_(std::move(plateNumber)),
      ownerId_(ownerId),
      model_(std::move(model)),
      color_(std::move(color)),
      verified_(verified),
      documentRef_(std::move(documentRef)),
      registeredAt_(registeredAt) {}

void Vehicle::updateVehicleDetails(const std::string& model, const std::string& color) {
    if (trim(model).empty() || trim(color).empty()) {
        throw ValidationError("Vehicle model and colour are required.");
    }
    model_ = trim(model);
    color_ = trim(color);
}

bool Vehicle::matchesFeatures(const std::string& observedColor, const std::string& observedModel) const {
    const bool colorMatches = trim(observedColor).empty() || toLower(trim(observedColor)) == toLower(color_);
    const bool modelMatches = trim(observedModel).empty() || toLower(trim(observedModel)) == toLower(model_);
    return colorMatches && modelMatches;
}

}  // namespace scp
