#include "services/PaymentService.h"

#include <utility>

#include "common/Errors.h"
#include "common/StringUtil.h"

namespace scp {

// ---------------------------------------------------------------------------
// Payment processors
// ---------------------------------------------------------------------------

ProcessorOutcome GatewayPaymentProcessor::process(const PaymentRequest& request) {
    const GatewayResult result = gateway_.charge(request.amount, request.gatewayToken, request.description);
    ProcessorOutcome outcome;
    outcome.kind = result.approved ? ProcessorOutcome::Kind::Completed : ProcessorOutcome::Kind::Declined;
    outcome.reference = result.reference;
    outcome.message = result.message;
    return outcome;
}

ProcessorOutcome CashPaymentProcessor::process(const PaymentRequest& /*request*/) {
    ProcessorOutcome outcome;
    outcome.kind = ProcessorOutcome::Kind::AwaitingConfirmation;
    outcome.message = "Pay at the finance office. A Finance Officer will confirm the payment.";
    return outcome;
}

// ---------------------------------------------------------------------------
// PaymentService
// ---------------------------------------------------------------------------

PaymentService::PaymentService(PaymentRepository& payments, PaymentGateway& gateway, Notifier& notifier,
                               AuditService& audit, const Clock& clock)
    : payments_(payments), gateway_(gateway), notifier_(notifier), audit_(audit), clock_(clock) {}

void PaymentService::addProcessor(std::unique_ptr<PaymentProcessor> processor) {
    const PaymentMethod method = processor->method();
    processors_[method] = std::move(processor);
}

void PaymentService::addListener(PaymentListener& listener) {
    listeners_.push_back(&listener);
}

PaymentProcessor& PaymentService::processorFor(PaymentMethod method) {
    const auto found = processors_.find(method);
    if (found == processors_.end()) {
        throw ValidationError("Payment method '" + toLabel(method) + "' is not available.");
    }
    return *found->second;
}

void PaymentService::announceCompleted(const Payment& payment) {
    for (PaymentListener* listener : listeners_) {
        listener->onPaymentCompleted(payment);
    }
}

Payment PaymentService::pay(const Payable& item, PaymentMethod method, const std::string& gatewayToken) {
    const Money amount = item.amountDue();
    if (!amount.isPositive()) {
        throw ValidationError("There is nothing to pay for this item.");
    }
    if (pendingCashFor(item.payableType(), item.payableId()).has_value()) {
        throw ValidationError("A cash payment for this item is already waiting at the finance office.");
    }

    PaymentProcessor& processor = processorFor(method);
    Payment payment = Payment::create(item.payerUserId(), item.payableType(), item.payableId(),
                                      item.payableDescription(), amount, method, clock_.now());
    payments_.add(payment);

    const ProcessorOutcome outcome = processor.process({amount, item.payableDescription(), gatewayToken});
    switch (outcome.kind) {
        case ProcessorOutcome::Kind::Completed:
            payment.complete(outcome.reference, clock_.now());
            payments_.update(payment);
            announceCompleted(payment);
            break;
        case ProcessorOutcome::Kind::AwaitingConfirmation:
            break;  // stays Pending until the Finance Officer confirms
        case ProcessorOutcome::Kind::Declined:
            payment.fail(outcome.message);
            payments_.update(payment);
            throw PaymentDeclinedError("Payment was not completed: " + outcome.message);
    }
    return payment;
}

Payment PaymentService::confirmCashPayment(Id paymentId, const User& officer) {
    Payment payment = getPayment(paymentId);
    if (!payment.isPendingCash()) {
        throw ValidationError("Payment PAY-" + std::to_string(paymentId) + " is not a pending cash payment.");
    }
    payment.complete("CASH-" + std::to_string(payment.id()), clock_.now(), officer.id());
    payments_.update(payment);
    audit_.record(
        officer, "Confirmed cash payment",
        "PAY-" + std::to_string(payment.id()) + ", " + payment.amount().format() + ", " + payment.description());
    announceCompleted(payment);
    return payment;
}

Payment PaymentService::cancelCashPayment(Id paymentId, const User& officer, const std::string& reason) {
    Payment payment = getPayment(paymentId);
    if (!payment.isPendingCash()) {
        throw ValidationError("Payment PAY-" + std::to_string(paymentId) + " is not a pending cash payment.");
    }
    const std::string why = trim(reason).empty() ? "Cancelled by the finance office" : trim(reason);
    payment.fail(why);
    payments_.update(payment);
    audit_.record(officer, "Cancelled cash payment", "PAY-" + std::to_string(payment.id()) + ": " + why);
    if (payment.payerId().has_value()) {
        notifier_.notifyUser(*payment.payerId(), "Cash payment cancelled",
                             payment.description() + " (" + payment.amount().format() + "): " + why, "/member");
    }
    return payment;
}

Refund PaymentService::refund(Id paymentId, Money amount, const std::string& reason, const User& officer) {
    if (trim(reason).empty()) {
        throw ValidationError("A justification is required for every refund.");
    }
    Payment payment = getPayment(paymentId);
    payment.applyRefund(amount);  // UC-09 3a: throws RefundError if too much or already refunded

    Refund refund;
    refund.paymentId = payment.id();
    refund.amount = amount;
    refund.reason = trim(reason);
    refund.officerId = officer.id();
    refund.createdAt = clock_.now();

    if (payment.method() == PaymentMethod::Gateway) {
        // Step 5: only the original reference and the amount are sent; no card data exists here.
        const GatewayResult result = gateway_.refund(payment.gatewayRefId(), amount);
        if (!result.approved) {
            // 6a: the payment is not changed, so the original balance is preserved. The failed attempt
            // is kept in the audit trail and the finance office is told to retry.
            const std::string attempt = amount.format() + " against PAY-" + std::to_string(payment.id());
            audit_.record(officer, "Refund failed, retry needed", attempt + ": " + result.message);
            notifier_.notifyRole(UserRole::FinanceOfficer, "Refund failed, retry needed",
                                 attempt + " was not processed by the payment gateway: " + result.message,
                                 "/finance/payments");
            throw PaymentDeclinedError("The payment gateway did not process the refund: " + result.message);
        }
        refund.reference = result.reference;
    } else {
        refund.reference = "CASH-REFUND-" + std::to_string(payment.id());
    }

    payments_.update(payment);
    payments_.addRefund(refund);
    audit_.record(officer, "Issued refund",
                  amount.format() + " against PAY-" + std::to_string(payment.id()) + ": " + refund.reason);
    if (payment.payerId().has_value()) {
        notifier_.notifyUser(*payment.payerId(), "Refund issued",
                             amount.format() + " was refunded for: " + payment.description(), "/member/payments");
    }
    return refund;
}

Payment PaymentService::getPayment(Id paymentId) const {
    const std::optional<Payment> payment = payments_.findById(paymentId);
    if (!payment.has_value()) {
        throw NotFoundError("Payment PAY-" + std::to_string(paymentId) + " was not found.");
    }
    return *payment;
}

std::vector<Payment> PaymentService::paymentsOf(Id payerId) const {
    return payments_.findByPayer(payerId);
}

std::vector<Payment> PaymentService::allPayments() const {
    return payments_.findAll();
}

std::vector<Payment> PaymentService::pendingCashPayments() const {
    std::vector<Payment> pending;
    for (const Payment& payment : payments_.findAll()) {
        if (payment.isPendingCash()) {
            pending.push_back(payment);
        }
    }
    return pending;
}

std::vector<Refund> PaymentService::refunds() const {
    return payments_.findRefunds();
}

std::optional<Payment> PaymentService::pendingCashFor(PayableType type, Id payableId) const {
    for (const Payment& payment : payments_.findAll()) {
        if (payment.isPendingCash() && payment.payableType() == type && payment.payableId() == payableId) {
            return payment;
        }
    }
    return std::nullopt;
}

bool PaymentService::withdrawPendingCash(PayableType type, Id payableId, const std::string& reason) {
    std::optional<Payment> waiting = pendingCashFor(type, payableId);
    if (!waiting.has_value()) {
        return false;
    }
    waiting->fail(reason);
    payments_.update(*waiting);
    return true;
}

}  // namespace scp
