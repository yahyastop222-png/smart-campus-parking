#include "adapters/SimulatedDevices.h"

#include "common/StringUtil.h"
#include "common/Token.h"

namespace scp {

// ---------------------------------------------------------------------------
// SimulatedPaymentGateway
// ---------------------------------------------------------------------------

const char* const SimulatedPaymentGateway::kApprovedToken = "tok_approved";
const char* const SimulatedPaymentGateway::kDeclinedToken = "tok_declined";
const char* const SimulatedPaymentGateway::kTimeoutToken = "tok_timeout";

GatewayResult SimulatedPaymentGateway::charge(Money amount, const std::string& paymentToken,
                                              const std::string& /*description*/) {
    GatewayResult result;
    if (!amount.isPositive()) {
        result.message = "The amount must be greater than zero.";
    } else if (paymentToken == kDeclinedToken) {
        result.message = "The card was declined by the issuing bank.";
    } else if (paymentToken == kTimeoutToken) {
        result.message = "The payment gateway timed out.";
    } else if (trim(paymentToken).empty()) {
        result.message = "No payment authorisation was received from the gateway.";
    } else {
        result.approved = true;
        result.reference = "GW-" + toUpper(randomToken(5));
    }
    return result;
}

GatewayResult SimulatedPaymentGateway::refund(const std::string& originalReference, Money amount) {
    GatewayResult result;
    if (!refundsAvailable_) {
        result.message = "The payment gateway is not responding. The refund can be retried later.";
    } else if (originalReference.empty() || !amount.isPositive()) {
        result.message = "The original transaction reference and a positive amount are required.";
    } else {
        result.approved = true;
        result.reference = "RF-" + toUpper(randomToken(5));
    }
    return result;
}

// ---------------------------------------------------------------------------
// SimulatedPlateRecognizer
// ---------------------------------------------------------------------------

PlateReading SimulatedPlateRecognizer::recognize(const CameraFrame& frame) const {
    PlateReading reading;
    reading.color = trim(frame.color);
    reading.model = trim(frame.model);
    const std::string plate = normalizePlate(frame.plateText);
    // Mud, rain or damage (frame.plateReadable == false) and an empty read both count as unreadable.
    reading.readable = frame.plateReadable && !plate.empty();
    if (reading.readable) {
        reading.plate = plate;
    }
    return reading;
}

// ---------------------------------------------------------------------------
// SimulatedBarrier
// ---------------------------------------------------------------------------

bool SimulatedBarrier::open(Id gateId) {
    if (hasFault(gateId)) {
        return false;
    }
    ++openCounts_[gateId];
    return true;
}

void SimulatedBarrier::setFault(Id gateId, bool faulty) {
    if (faulty) {
        faultyGates_.insert(gateId);
    } else {
        faultyGates_.erase(gateId);
    }
}

bool SimulatedBarrier::hasFault(Id gateId) const {
    return faultyGates_.count(gateId) > 0;
}

int SimulatedBarrier::openCount(Id gateId) const {
    const auto found = openCounts_.find(gateId);
    return found == openCounts_.end() ? 0 : found->second;
}

}  // namespace scp
