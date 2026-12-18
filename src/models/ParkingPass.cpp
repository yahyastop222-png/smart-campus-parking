#include "models/ParkingPass.h"

#include <utility>

namespace scp {

ParkingPass::ParkingPass(Id id, std::string qrCodeData, TimePoint issueDate, TimePoint expiryDate)
    : id_(id), qrCodeData_(std::move(qrCodeData)), issueDate_(issueDate), expiryDate_(expiryDate) {}

void ParkingPass::setValidity(TimePoint issueDate, TimePoint expiryDate) {
    issueDate_ = issueDate;
    expiryDate_ = expiryDate;
}

}  // namespace scp
