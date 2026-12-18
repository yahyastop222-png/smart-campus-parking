#pragma once

#include <optional>
#include <string>

#include "common/Types.h"
#include "models/Enums.h"
#include "models/Money.h"

namespace scp {

/// Plain data of a payment, used by the repository.
///
/// NFR4: there is deliberately no card number, expiry date or CVV field here or
/// anywhere else in the system. The only link to the card payment is the
/// reference returned by the external gateway.
struct PaymentRecord {
    Id id = 0;
    std::optional<Id> payerId;  // empty for a visitor
    PayableType payableType = PayableType::Permit;
    Id payableId = 0;
    std::string description;
    Money amount;
    PaymentMethod method = PaymentMethod::Gateway;
    PaymentStatus status = PaymentStatus::Pending;
    std::string gatewayRefId;
    TimePoint createdAt{};
    std::optional<TimePoint> completedAt;
    Money refundedAmount;
    std::optional<Id> confirmedBy;  // finance officer who confirmed a cash payment
    std::string failureReason;
};

/// The record of one payment (class diagram: Payment).
///
/// Phase 2 had processGatewayPayment(externalToken) and issueRefund() here,
/// which made a data record talk to an external service. That logic moved to
/// PaymentService and the PaymentProcessor classes (Single Responsibility).
/// Payment now only records what happened and guards its own status.
class Payment {
public:
    static Payment create(std::optional<Id> payerId, PayableType payableType, Id payableId,
                          const std::string& description, Money amount, PaymentMethod method, TimePoint createdAt);

    explicit Payment(const PaymentRecord& record) : data_(record) {}
    const PaymentRecord& record() const { return data_; }

    Id id() const { return data_.id; }
    std::optional<Id> payerId() const { return data_.payerId; }
    PayableType payableType() const { return data_.payableType; }
    Id payableId() const { return data_.payableId; }
    const std::string& description() const { return data_.description; }
    Money amount() const { return data_.amount; }
    PaymentMethod method() const { return data_.method; }
    PaymentStatus status() const { return data_.status; }
    const std::string& gatewayRefId() const { return data_.gatewayRefId; }
    TimePoint createdAt() const { return data_.createdAt; }
    std::optional<TimePoint> completedAt() const { return data_.completedAt; }
    Money refundedAmount() const { return data_.refundedAmount; }
    std::optional<Id> confirmedBy() const { return data_.confirmedBy; }
    const std::string& failureReason() const { return data_.failureReason; }

    void assignId(Id id) { data_.id = id; }

    bool isCompleted() const { return data_.status == PaymentStatus::Completed; }
    bool isPendingCash() const;

    /// Pending -> Completed. `reference` is the gateway reference or the cash receipt number.
    void complete(const std::string& reference, TimePoint completedAt, std::optional<Id> confirmedBy = std::nullopt);
    /// Pending -> Failed (declined, timed out or cash request cancelled).
    void fail(const std::string& reason);

    /// How much of this payment can still be refunded (UC-09 3a).
    Money refundableAmount() const;
    /// Completed/PartiallyRefunded -> PartiallyRefunded or Refunded. Throws RefundError if too much.
    void applyRefund(Money amount);

    /// Class diagram: generateReceipt(). Plain-text receipt shown to the payer.
    std::string generateReceipt() const;

private:
    PaymentRecord data_;
};

}  // namespace scp
