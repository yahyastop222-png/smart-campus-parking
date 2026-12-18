#include "models/Payment.h"

#include "common/Errors.h"
#include "common/TimeUtil.h"

namespace scp {

Payment Payment::create(std::optional<Id> payerId, PayableType payableType, Id payableId,
                        const std::string& description, Money amount, PaymentMethod method, TimePoint createdAt) {
    if (!amount.isPositive()) {
        throw ValidationError("There is nothing to pay.");
    }
    PaymentRecord record;
    record.payerId = payerId;
    record.payableType = payableType;
    record.payableId = payableId;
    record.description = description;
    record.amount = amount;
    record.method = method;
    record.status = PaymentStatus::Pending;
    record.createdAt = createdAt;
    return Payment(record);
}

bool Payment::isPendingCash() const {
    return data_.status == PaymentStatus::Pending && data_.method == PaymentMethod::Cash;
}

void Payment::complete(const std::string& reference, TimePoint completedAt, std::optional<Id> confirmedBy) {
    if (data_.status != PaymentStatus::Pending) {
        throw InvalidStateTransitionError("Only a pending payment can be completed; this one is " +
                                          toLabel(data_.status) + ".");
    }
    data_.status = PaymentStatus::Completed;
    data_.gatewayRefId = reference;
    data_.completedAt = completedAt;
    data_.confirmedBy = confirmedBy;
}

void Payment::fail(const std::string& reason) {
    if (data_.status != PaymentStatus::Pending) {
        throw InvalidStateTransitionError("Only a pending payment can fail; this one is " + toLabel(data_.status) +
                                          ".");
    }
    data_.status = PaymentStatus::Failed;
    data_.failureReason = reason;
}

Money Payment::refundableAmount() const {
    const bool refundable =
        data_.status == PaymentStatus::Completed || data_.status == PaymentStatus::PartiallyRefunded;
    return refundable ? data_.amount - data_.refundedAmount : Money();
}

void Payment::applyRefund(Money amount) {
    if (!amount.isPositive()) {
        throw RefundError("Refund amount must be greater than zero.");
    }
    if (amount > refundableAmount()) {
        // UC-09 3a: excessive or duplicate refund attempt
        throw RefundError("Refund of " + amount.format() + " exceeds the refundable amount of " +
                          refundableAmount().format() + ".");
    }
    data_.refundedAmount += amount;
    data_.status = data_.refundedAmount == data_.amount ? PaymentStatus::Refunded : PaymentStatus::PartiallyRefunded;
}

std::string Payment::generateReceipt() const {
    std::string receipt;
    receipt += "SMART CAMPUS PARKING - RECEIPT\n";
    receipt += "Receipt no.   : PAY-" + std::to_string(data_.id) + "\n";
    receipt += "Date          : " + formatDateTime(data_.completedAt.value_or(data_.createdAt)) + "\n";
    receipt += "Item          : " + data_.description + "\n";
    receipt += "Amount        : " + data_.amount.format() + "\n";
    receipt += "Paid by       : " + toLabel(data_.method) + "\n";
    receipt += "Reference     : " + (data_.gatewayRefId.empty() ? std::string("-") : data_.gatewayRefId) + "\n";
    receipt += "Status        : " + toLabel(data_.status) + "\n";
    if (data_.refundedAmount.isPositive()) {
        receipt += "Refunded      : " + data_.refundedAmount.format() + "\n";
    }
    receipt += "No card details are stored by the campus system.\n";
    return receipt;
}

}  // namespace scp
