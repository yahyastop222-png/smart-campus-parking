#pragma once

#include <optional>
#include <string>

#include "common/Types.h"
#include "models/Enums.h"
#include "models/Money.h"

namespace scp {

// "Ports": the small interfaces through which the services reach everything
// that lies outside the model layer: the clock, the payment provider, the gate
// hardware and the message channel.
//
// DEPENDENCY INVERSION: services depend on these abstractions, never on a
// concrete device. The prototype plugs in simulated implementations
// (src/adapters); production would plug in real ones; the tests plug in fakes
// (tests/support). No service changes in any of the three cases.
//
// INTERFACE SEGREGATION: Phase 2 put camera, AI recognition, QR scanner and
// barrier into one GateController class. Here each device is its own interface,
// so a service that only opens a barrier does not depend on a camera.

/// Source of the current time. Injecting it lets a test "park for two hours"
/// or "wait 31 days" instantly and repeatably.
class Clock {
public:
    virtual ~Clock() = default;
    virtual TimePoint now() const = 0;
};

/// One-way password hashing.
class PasswordHasher {
public:
    virtual ~PasswordHasher() = default;
    virtual std::string hash(const std::string& password, const std::string& salt) const = 0;
};

/// Answer of the external payment provider.
struct GatewayResult {
    bool approved = false;
    std::string reference;  // the provider's transaction reference
    std::string message;    // reason when not approved
};

/// The external payment provider (actor "Payment Gateway" in the use case diagram).
///
/// NFR4: the campus system never sees card details. The payer enters them on
/// the provider's own page; the campus system receives only an opaque token
/// from that page and passes it back to the provider with the amount.
class PaymentGateway {
public:
    virtual ~PaymentGateway() = default;
    virtual GatewayResult charge(Money amount, const std::string& paymentToken, const std::string& description) = 0;
    virtual GatewayResult refund(const std::string& originalReference, Money amount) = 0;
};

/// What the gate cameras captured. In the prototype this is typed into the simulator.
struct CameraFrame {
    std::string plateText;
    bool plateReadable = true;  // false simulates mud or bad weather
    std::string color;
    std::string model;
};

/// Result of licence plate recognition and feature detection (FR1).
struct PlateReading {
    bool readable = false;
    std::string plate;  // normalised, empty when not readable
    std::string color;
    std::string model;
};

/// LPR camera plus the on-campus AI model that recognises colour and model.
class PlateRecognizer {
public:
    virtual ~PlateRecognizer() = default;
    virtual PlateReading recognize(const CameraFrame& frame) const = 0;
};

/// The motorised barrier arm of a gate.
class Barrier {
public:
    virtual ~Barrier() = default;
    /// Raises the barrier. Returns false if the hardware did not respond (UC-03 5a).
    virtual bool open(Id gateId) = 0;
};

/// Delivers messages to users (SMS, e-mail or push in production; an in-app inbox here).
class Notifier {
public:
    virtual ~Notifier() = default;
    virtual void notifyUser(Id userId, const std::string& title, const std::string& body, const std::string& link) = 0;
    /// Sends to everyone with a role, for example a security alert to all officers.
    virtual void notifyRole(UserRole role, const std::string& title, const std::string& body,
                            const std::string& link) = 0;
};

/// Pushes the list of authorised plates to every gate for offline use (NFR3).
class AllowListSynchronizer {
public:
    virtual ~AllowListSynchronizer() = default;
    virtual void syncAllowLists() = 0;
};

/// Keeps uploaded files (vehicle documents, evidence photos) outside the database.
class FileStorage {
public:
    virtual ~FileStorage() = default;
    /// Stores the bytes and returns the name under which they can be loaded again.
    /// Throws ValidationError for a file type that is not accepted.
    virtual std::string save(const std::string& originalName, const std::string& bytes) = 0;
    virtual std::optional<std::string> load(const std::string& storedName) const = 0;
};

}  // namespace scp
