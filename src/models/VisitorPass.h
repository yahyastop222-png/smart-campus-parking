#pragma once

#include <optional>
#include <string>

#include "models/ParkingPass.h"

namespace scp {

/// Plain data of a visitor pass, used by the repository to load and store it.
struct VisitorPassRecord {
    Id id = 0;
    std::string qrCodeData;
    TimePoint issueDate{};
    TimePoint expiryDate{};
    std::string visitorName;
    std::string visitorPlate;
    std::string contact;
    TimePoint visitTime{};
    VisitorPassStatus status = VisitorPassStatus::Issued;
    std::optional<TimePoint> entryTime;
    std::optional<TimePoint> exitTime;
    Money hourlyRate;
    Money calculatedFee;
    std::optional<Id> hostMemberId;
    bool hostSponsored = false;
    std::optional<Id> lotId;
};

/// A one-time QR pass for a visitor without an account (class diagram: VisitorPass, FR4 VPGen).
///
/// Life cycle:  Issued --scan at entry--> Inside --exit + fee settled--> Closed
///              Issued --not used in time--> Expired
///
/// Phase 2 had calculateDurationFee() here. The fee rule moved to FeeStrategy
/// (Open/Closed): a new rate rule is a new strategy class, and this class does
/// not change. The pass only stores the result.
class VisitorPass : public ParkingPass {
public:
    /// UC-05 step 4: creates a new pass in the Issued state.
    /// `validity`: how long after the visit time the pass can still be used to enter.
    /// `lateAllowance`: how far before `issuedAt` the visit time may lie (UC-05 3a);
    /// anything earlier is refused as a visit in the past.
    static VisitorPass createRequest(const std::string& visitorName, const std::string& contact,
                                     const std::string& visitorPlate, TimePoint visitTime, TimePoint issuedAt,
                                     Hours validity, Minutes lateAllowance, const std::string& qrCodeData);

    explicit VisitorPass(const VisitorPassRecord& record);
    VisitorPassRecord toRecord() const;

    const std::string& visitorName() const { return visitorName_; }
    const std::string& visitorPlate() const { return visitorPlate_; }
    const std::string& contact() const { return contact_; }
    TimePoint visitTime() const { return visitTime_; }
    VisitorPassStatus status() const { return status_; }
    std::optional<TimePoint> entryTime() const { return entryTime_; }
    std::optional<TimePoint> exitTime() const { return exitTime_; }
    Money hourlyRate() const { return hourlyRate_; }
    Money calculatedFee() const { return calculatedFee_; }
    std::optional<Id> hostMemberId() const { return hostMemberId_; }
    bool isHostSponsored() const { return hostSponsored_; }
    std::optional<Id> lotId() const { return lotId_; }
    /// A spot may be held for the visitor while the pass can still be used:
    /// before entry (within its validity) or while the car is inside.
    bool canHoldSpot(TimePoint now) const;

    /// Names the campus member the visitor is coming to see (class diagram: "hosts").
    void attachHost(Id hostMemberId);
    /// UC-06 5a: the named host agrees to cover the fee.
    void sponsorBy(Id hostMemberId);

    /// Class diagram: recordEntry(time). Issued -> Inside. The hourly rate in force is frozen here.
    void recordEntry(TimePoint time, Money hourlyRate, Id lotId);
    /// Class diagram: recordExit(time). Stores the exit time and the fee worked out by the FeeStrategy.
    void recordExit(TimePoint time, Money fee);
    /// Inside -> Closed. The one-time QR code can never be used again (AT-05).
    void close();
    /// Issued -> Expired, when the visit window has passed without an entry.
    void markExpired();

    // --- ParkingPass ---------------------------------------------------------
    PassCheckResult validatePass(const PassCheckContext& context) const override;
    ZoneType zone() const override { return ZoneType::Visitor; }
    std::string passTitle() const override;
    std::string statusLabel() const override { return toLabel(status_); }

    // --- Payable -------------------------------------------------------------
    PayableType payableType() const override { return PayableType::VisitorPass; }
    Money amountDue() const override;
    std::string payableDescription() const override;
    std::optional<Id> payerUserId() const override { return std::nullopt; }
    void markPaid(TimePoint paidAt) override;

private:
    std::string visitorName_;
    std::string visitorPlate_;
    std::string contact_;
    TimePoint visitTime_;
    VisitorPassStatus status_;
    std::optional<TimePoint> entryTime_;
    std::optional<TimePoint> exitTime_;
    Money hourlyRate_;
    Money calculatedFee_;
    std::optional<Id> hostMemberId_;
    bool hostSponsored_;
    std::optional<Id> lotId_;
};

}  // namespace scp
