#pragma once

#include <string>

#include "common/Types.h"
#include "models/Enums.h"
#include "models/Payable.h"

namespace scp {

/// Why a pass is being checked.
enum class PassCheckPurpose {
    GateEntry,   // the car is asking to come in
    GateExit,    // the car is asking to leave
    ParkedCheck  // a security officer is checking a car that is already parked (UC-07)
};

/// The situation in which a pass is being checked.
struct PassCheckContext {
    TimePoint now{};
    ZoneType lotZone = ZoneType::Student;
    PassCheckPurpose purpose = PassCheckPurpose::GateEntry;
    /// Plate read by the camera or typed by the officer. Empty when it could not be read (QR fallback).
    std::string plate;
};

/// The answer of ParkingPass::validatePass(): valid, or invalid with the reason
/// that is shown at the gate (UC-03 3c "displays the denial reason").
struct PassCheckResult {
    bool valid = false;
    std::string reason;

    static PassCheckResult ok() { return PassCheckResult{true, ""}; }
    static PassCheckResult denied(const std::string& why) { return PassCheckResult{false, why}; }
};

/// Abstract base of everything that lets a car into a lot (class diagram: <<abstract>> ParkingPass).
///
/// ABSTRACTION + POLYMORPHISM: the gate and the security officer's app hold a
/// ParkingPass and call validatePass(). A DigitalPermit checks its status, zone
/// and linked vehicles; a VisitorPass checks that it is unused and in date.
/// The caller contains no "if it is a permit ... else ..." logic.
///
/// LISKOV SUBSTITUTION: both subclasses honour the same contract. validatePass()
/// never throws for an unusable pass; it always returns a PassCheckResult.
///
/// Every pass is also Payable: a permit is paid for when bought or renewed, a
/// visitor pass when the visitor leaves.
///
/// Phase 2 had `isActive : boolean`. The two subclasses now carry a full status
/// enum taken from the state diagrams, so the boolean is gone.
class ParkingPass : public Payable {
public:
    Id id() const { return id_; }
    const std::string& qrCodeData() const { return qrCodeData_; }
    TimePoint issueDate() const { return issueDate_; }
    TimePoint expiryDate() const { return expiryDate_; }

    /// Called once by the repository after the first INSERT.
    void assignId(Id id) { id_ = id; }

    /// Class diagram: isExpired(currentTime).
    bool isExpired(TimePoint currentTime) const { return currentTime >= expiryDate_; }

    /// Class diagram: validatePass(). Each subclass applies its own rules.
    virtual PassCheckResult validatePass(const PassCheckContext& context) const = 0;

    /// The zone this pass gives access to.
    virtual ZoneType zone() const = 0;
    /// Short title for screens, for example "Monthly permit (Student zone)".
    virtual std::string passTitle() const = 0;
    /// Current status as text, for example "Active" or "On campus".
    virtual std::string statusLabel() const = 0;

    // Payable
    Id payableId() const override { return id_; }

protected:
    ParkingPass(Id id, std::string qrCodeData, TimePoint issueDate, TimePoint expiryDate);
    ParkingPass(const ParkingPass&) = default;
    ParkingPass& operator=(const ParkingPass&) = default;

    void setValidity(TimePoint issueDate, TimePoint expiryDate);

private:
    Id id_;
    std::string qrCodeData_;
    TimePoint issueDate_;
    TimePoint expiryDate_;
};

}  // namespace scp
