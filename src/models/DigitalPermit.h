#pragma once

#include <optional>
#include <string>
#include <vector>

#include "models/ParkingPass.h"

namespace scp {

/// How long each subscription plan lasts (Phase 1: "paid once a week, month or even a year").
Hours planDuration(PermitPlan plan);

/// Plain data of a permit, used by the repository to load and store it.
struct DigitalPermitRecord {
    Id id = 0;
    std::string qrCodeData;
    TimePoint issueDate{};
    TimePoint expiryDate{};
    Id ownerId = 0;
    ZoneType zone = ZoneType::Student;
    PermitPlan plan = PermitPlan::Monthly;
    PermitStatus status = PermitStatus::PendingValidation;
    std::vector<std::string> vehiclePlates;
    Money amountDue;
    Money feePaid;
    std::optional<PermitPlan> pendingRenewalPlan;
    bool heldForReview = false;
    std::string statusNote;
    TimePoint requestedAt{};
};

/// A subscription permit for a campus member (class diagram: DigitalPermit).
///
/// The life cycle follows state diagram STD-1:
///
///   PendingValidation --approve--> PendingPayment --paid--> Active
///   PendingValidation --reject---> Rejected
///   Active --overdue fine--> Suspended --fine paid--> Active
///   Active/Suspended --end date reached--> Expired
///   any permit still in use --given up by the member--> Rejected (pending) or Expired (running)
///
/// ENCAPSULATION: the status can only change through the methods below, and each
/// method refuses a transition the state diagram does not allow.
class DigitalPermit : public ParkingPass {
public:
    /// STD-1 "Submit": a new request starts in PendingValidation.
    static DigitalPermit createRequest(Id ownerId, ZoneType zone, PermitPlan plan,
                                       const std::vector<std::string>& vehiclePlates, const std::string& qrCodeData,
                                       TimePoint requestedAt);

    /// Rebuilds a permit from stored data.
    explicit DigitalPermit(const DigitalPermitRecord& record);
    DigitalPermitRecord toRecord() const;

    Id ownerId() const { return ownerId_; }
    PermitPlan plan() const { return plan_; }
    PermitStatus status() const { return status_; }
    const std::vector<std::string>& vehiclePlates() const { return vehiclePlates_; }
    Money feePaid() const { return feePaid_; }
    bool isHeldForReview() const { return heldForReview_; }
    const std::string& statusNote() const { return statusNote_; }
    TimePoint requestedAt() const { return requestedAt_; }
    std::optional<PermitPlan> pendingRenewalPlan() const { return pendingRenewalPlan_; }
    bool isRenewalPending() const { return pendingRenewalPlan_.has_value(); }

    // --- STD-1 transitions -------------------------------------------------
    /// "Valid": PendingValidation -> PendingPayment, with the price to pay.
    void approve(Money price);
    /// Stays in PendingValidation but is flagged for a Parking Admin decision.
    void holdForReview(const std::string& note);
    /// "Invalid": PendingValidation -> Rejected.
    void reject(const std::string& reason);
    /// "Violation Flagged": Active -> Suspended (gate access blocked).
    void suspend(const std::string& reason);
    /// "Fine Paid": Suspended -> Active.
    void reinstate();
    /// "End Date Reached": Active or Suspended -> Expired.
    void expire();
    /// UC-02 "Renew Permit": an Active or Expired permit asks to be extended.
    void requestRenewal(PermitPlan plan, Money price);
    /// The member gives the permit up before its end date, because its only
    /// vehicle was removed from the account. A request that was still waiting for
    /// validation or payment is withdrawn (-> Rejected); a running permit ends
    /// today (-> Expired). Nothing stays payable. Phase 3 addition to STD-1.
    void endEarly(const std::string& reason, TimePoint now);

    // --- Vehicles (US-06 "link a second car to my permit") ------------------
    /// Class diagram: linkToVehicle(plateNumber).
    void linkVehicle(const std::string& plateNumber);
    void unlinkVehicle(const std::string& plateNumber);
    bool covers(const std::string& plateNumber) const;

    // --- ParkingPass ---------------------------------------------------------
    PassCheckResult validatePass(const PassCheckContext& context) const override;
    ZoneType zone() const override { return zone_; }
    std::string passTitle() const override;
    std::string statusLabel() const override { return toLabel(status_); }

    // --- Payable -------------------------------------------------------------
    PayableType payableType() const override { return PayableType::Permit; }
    Money amountDue() const override { return amountDue_; }
    std::string payableDescription() const override;
    std::optional<Id> payerUserId() const override { return ownerId_; }
    /// "Paid": PendingPayment -> Active, or applies a pending renewal.
    void markPaid(TimePoint paidAt) override;

private:
    void activate(TimePoint now);
    void applyRenewal(TimePoint now);
    void requireStatus(PermitStatus expected, const std::string& action) const;

    Id ownerId_;
    ZoneType zone_;
    PermitPlan plan_;
    PermitStatus status_;
    std::vector<std::string> vehiclePlates_;
    Money amountDue_;
    Money feePaid_;
    std::optional<PermitPlan> pendingRenewalPlan_;
    bool heldForReview_;
    std::string statusNote_;
    TimePoint requestedAt_;
};

}  // namespace scp
