#include "models/Violation.h"

#include "common/Errors.h"
#include "common/StringUtil.h"

namespace scp {

Violation Violation::detect(const std::string& plateNumber, std::optional<Id> ownerId, Id officerId,
                            std::optional<Id> lotId, const std::string& ruleCode, const std::string& ruleTitle,
                            const std::string& description, TimePoint detectedAt) {
    const std::string plate = normalizePlate(plateNumber);
    if (plate.empty()) {
        throw ValidationError("A plate number is required to record a violation.");
    }
    if (!isValidPlateFormat(plate)) {
        // The same rule as vehicle registration (UC-01 4a), so a mistyped or
        // overlong plate can never be stored on a ticket.
        throw ValidationError(kPlateFormatMessage);
    }
    if (trim(description).empty()) {
        // US-10 / UC-07 step 4: the officer must give textual reasoning.
        throw ValidationError("Describe what you observed before submitting the ticket.");
    }
    ViolationRecord record;
    record.plateNumber = plate;
    record.ownerId = ownerId;
    record.officerId = officerId;
    record.lotId = lotId;
    record.ruleCode = ruleCode;
    record.ruleTitle = ruleTitle;
    record.description = trim(description);
    record.issuedAt = detectedAt;
    record.dueDate = detectedAt;
    record.status = ViolationStatus::Detected;
    return Violation(record);
}

void Violation::requireStatus(ViolationStatus expected, const std::string& action) const {
    if (data_.status != expected) {
        throw InvalidStateTransitionError("Cannot " + action + " a ticket that is " + toLabel(data_.status) +
                                          " (it must be " + toLabel(expected) + ").");
    }
}

void Violation::confirm(Money fine, TimePoint dueDate) {
    requireStatus(ViolationStatus::Detected, "confirm");
    data_.fineAmount = fine;
    data_.dueDate = dueDate;
    data_.status = ViolationStatus::Unpaid;
}

void Violation::dismiss() {
    requireStatus(ViolationStatus::Detected, "dismiss");
    data_.status = ViolationStatus::Dismissed;
}

bool Violation::canBeAppealed(TimePoint now, int appealWindowDays) const {
    return data_.status == ViolationStatus::Unpaid && now <= data_.issuedAt + days(appealWindowDays);
}

void Violation::submitAppeal(TimePoint now, int appealWindowDays) {
    requireStatus(ViolationStatus::Unpaid, "appeal");
    if (!canBeAppealed(now, appealWindowDays)) {
        throw ValidationError("The appeal window of " + std::to_string(appealWindowDays) +
                              " days for this ticket has closed.");
    }
    data_.status = ViolationStatus::UnderAppeal;
}

void Violation::acceptAppeal() {
    requireStatus(ViolationStatus::UnderAppeal, "accept the appeal of");
    data_.status = ViolationStatus::Waived;
}

void Violation::rejectAppeal(TimePoint newDueDate) {
    requireStatus(ViolationStatus::UnderAppeal, "reject the appeal of");
    data_.status = ViolationStatus::Unpaid;
    data_.dueDate = newDueDate;
}

void Violation::addPhotoEvidence(const std::string& photoRef) {
    if (!trim(photoRef).empty()) {
        data_.evidencePhotos.push_back(trim(photoRef));
    }
}

bool Violation::isOutstanding() const {
    return data_.status == ViolationStatus::Unpaid || data_.status == ViolationStatus::UnderAppeal;
}

bool Violation::isOverdue(TimePoint now) const {
    // A ticket under appeal is paused (UC-04 3a "pauses late-fee escalation").
    return data_.status == ViolationStatus::Unpaid && now > data_.dueDate;
}

bool Violation::isConfirmedOffence() const {
    return data_.status == ViolationStatus::Unpaid || data_.status == ViolationStatus::UnderAppeal ||
           data_.status == ViolationStatus::Paid;
}

Money Violation::amountDue() const {
    return data_.status == ViolationStatus::Unpaid ? data_.fineAmount : Money();
}

std::string Violation::payableDescription() const {
    return "Fine: " + data_.ruleTitle + ", plate " + data_.plateNumber;
}

void Violation::markPaid(TimePoint paidAt) {
    requireStatus(ViolationStatus::Unpaid, "pay");
    data_.status = ViolationStatus::Paid;
    data_.paidAt = paidAt;
}

}  // namespace scp
