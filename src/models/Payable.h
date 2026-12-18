#pragma once

#include <optional>
#include <string>

#include "common/Types.h"
#include "models/Enums.h"
#include "models/Money.h"

namespace scp {

/// Anything that can be paid for: a permit, a visitor parking fee or a fine.
///
/// In Phase 2, Payment had three separate "settles" associations. Payable
/// replaces them with one small interface (Interface Segregation), and
/// PaymentService::pay(const Payable&) works for all three without knowing
/// which one it received (Polymorphism, Dependency Inversion).
class Payable {
public:
    virtual ~Payable() = default;

    virtual PayableType payableType() const = 0;
    virtual Id payableId() const = 0;
    /// How much is owed right now. Zero means there is nothing to pay.
    virtual Money amountDue() const = 0;
    /// One line for the receipt, for example "Monthly permit, Student zone".
    virtual std::string payableDescription() const = 0;
    /// The account that owes the money. Empty for a visitor, who has no account.
    virtual std::optional<Id> payerUserId() const = 0;
    /// Applies the effect of a completed payment (activate, close, mark paid).
    virtual void markPaid(TimePoint paidAt) = 0;
};

}  // namespace scp
