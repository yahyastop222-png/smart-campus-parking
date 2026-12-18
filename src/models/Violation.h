#pragma once

#include <optional>
#include <string>
#include <vector>

#include "common/Types.h"
#include "models/Enums.h"
#include "models/Payable.h"

namespace scp {

/// Plain data of a violation ticket, used by the repository.
struct ViolationRecord {
    Id id = 0;
    std::string plateNumber;
    std::optional<Id> ownerId;  // empty for an unregistered plate (UC-07 6a)
    Id officerId = 0;
    std::optional<Id> lotId;
    std::string ruleCode;
    std::string ruleTitle;
    std::string description;
    Money fineAmount;
    TimePoint issuedAt{};
    TimePoint dueDate{};
    std::optional<TimePoint> paidAt;
    std::vector<std::string> evidencePhotos;
    ViolationStatus status = ViolationStatus::Detected;
};

/// A parking ticket (class diagram: Violation, FR6 VLog).
///
/// The life cycle follows state diagram STD-3, extended with the two states
/// that UC-04 and SD-6 require but STD-3 left out:
///
///   Detected --no violation--> Dismissed
///   Detected --violation confirmed--> Unpaid --fine paid--> Paid
///   Unpaid --appeal submitted--> UnderAppeal --accepted--> Waived
///                                UnderAppeal --rejected--> Unpaid
///
/// Phase 2 had calculateFine(ruleCode) here. The price list is not the ticket's
/// responsibility, so it moved to FinePolicy (Single Responsibility, Open/Closed).
/// `appealReason : String` became its own Appeal class.
class Violation : public Payable {
public:
    /// STD-3 "Incident Captured": a new record in the Detected state.
    static Violation detect(const std::string& plateNumber, std::optional<Id> ownerId, Id officerId,
                            std::optional<Id> lotId, const std::string& ruleCode, const std::string& ruleTitle,
                            const std::string& description, TimePoint detectedAt);

    explicit Violation(const ViolationRecord& record) : data_(record) {}
    const ViolationRecord& record() const { return data_; }

    Id id() const { return data_.id; }
    const std::string& plateNumber() const { return data_.plateNumber; }
    std::optional<Id> ownerId() const { return data_.ownerId; }
    Id officerId() const { return data_.officerId; }
    std::optional<Id> lotId() const { return data_.lotId; }
    const std::string& ruleCode() const { return data_.ruleCode; }
    const std::string& ruleTitle() const { return data_.ruleTitle; }
    const std::string& description() const { return data_.description; }
    Money fineAmount() const { return data_.fineAmount; }
    TimePoint issuedAt() const { return data_.issuedAt; }
    TimePoint dueDate() const { return data_.dueDate; }
    std::optional<TimePoint> paidAt() const { return data_.paidAt; }
    const std::vector<std::string>& evidencePhotos() const { return data_.evidencePhotos; }
    ViolationStatus status() const { return data_.status; }

    void assignId(Id id) { data_.id = id; }

    // --- STD-3 transitions ---------------------------------------------------
    /// "Violation Confirmed": Detected -> Unpaid with the fine from the rulebook.
    void confirm(Money fine, TimePoint dueDate);
    /// "No Violation": Detected -> Dismissed.
    void dismiss();
    /// UC-04 3a: a ticket can be disputed while it is Unpaid and inside the appeal window.
    bool canBeAppealed(TimePoint now, int appealWindowDays) const;
    /// UC-04 3a: Unpaid -> UnderAppeal, only inside the appeal window.
    void submitAppeal(TimePoint now, int appealWindowDays);
    /// SD-6 "appeal accepted": UnderAppeal -> Waived.
    void acceptAppeal();
    /// UnderAppeal -> Unpaid again, with a fresh due date.
    void rejectAppeal(TimePoint newDueDate);

    /// Class diagram: addPhotoEvidence(photoUrl).
    void addPhotoEvidence(const std::string& photoRef);

    /// Unpaid or UnderAppeal: the owner still has an open ticket (triggers the gate alert, AT-08).
    bool isOutstanding() const;
    /// Unpaid and past its due date: suspends the owner's permits (STD-1).
    bool isOverdue(TimePoint now) const;
    /// Counts as a previous offence for the repeat-offender surcharge (SD-5).
    bool isConfirmedOffence() const;

    // --- Payable -------------------------------------------------------------
    PayableType payableType() const override { return PayableType::Violation; }
    Id payableId() const override { return data_.id; }
    Money amountDue() const override;
    std::string payableDescription() const override;
    std::optional<Id> payerUserId() const override { return data_.ownerId; }
    /// "Fine Paid": Unpaid -> Paid.
    void markPaid(TimePoint paidAt) override;

private:
    void requireStatus(ViolationStatus expected, const std::string& action) const;

    ViolationRecord data_;
};

}  // namespace scp
