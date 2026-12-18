#pragma once

#include <map>
#include <set>
#include <string>

#include "services/Ports.h"

namespace scp {

// Simulated versions of the external systems a prototype cannot include: the
// payment provider, the cameras with their AI model, and the barrier arm.
// Each implements a port from services/Ports.h, so the services cannot tell
// them from the real thing.

/// Stands in for the external payment provider.
///
/// In real life the payer types card details on the provider's own page and the
/// campus system receives an opaque token. The simulator page offers two
/// buttons that produce such a token: "approve" and "decline".
class SimulatedPaymentGateway : public PaymentGateway {
public:
    /// Token that the simulated provider approves.
    static const char* const kApprovedToken;
    /// Token that the simulated provider declines (UC-02 5a, UC-04 5a, UC-06 6a).
    static const char* const kDeclinedToken;
    /// Token that makes the simulated provider time out.
    static const char* const kTimeoutToken;

    GatewayResult charge(Money amount, const std::string& paymentToken, const std::string& description) override;
    GatewayResult refund(const std::string& originalReference, Money amount) override;

    /// False simulates "Payment Gateway declines or times out" for refunds (UC-09 6a).
    void setRefundsAvailable(bool available) { refundsAvailable_ = available; }
    bool refundsAvailable() const { return refundsAvailable_; }

private:
    bool refundsAvailable_ = true;
};

/// Stands in for the LPR camera and the AI feature-recognition camera (FR1).
/// The "frame" is what the operator typed into the gate simulator.
class SimulatedPlateRecognizer : public PlateRecognizer {
public:
    PlateReading recognize(const CameraFrame& frame) const override;
};

/// Stands in for the motorised barrier arm. Remembers how often each gate
/// opened and can be told to fail (UC-03 5a "Gate Hardware Fault").
class SimulatedBarrier : public Barrier {
public:
    bool open(Id gateId) override;

    void setFault(Id gateId, bool faulty);
    bool hasFault(Id gateId) const;
    int openCount(Id gateId) const;

private:
    std::set<Id> faultyGates_;
    std::map<Id, int> openCounts_;
};

}  // namespace scp
