#pragma once

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "models/Payable.h"
#include "models/Payment.h"
#include "models/Records.h"
#include "models/User.h"
#include "repositories/Repositories.h"
#include "services/Ports.h"
#include "services/SupportServices.h"

namespace scp {

/// What a PaymentProcessor needs to know about one payment attempt.
struct PaymentRequest {
    Money amount;
    std::string description;
    std::string gatewayToken;  // opaque token from the provider's page; unused for cash
};

/// What happened when a PaymentProcessor tried to take the money.
struct ProcessorOutcome {
    enum class Kind { Completed, AwaitingConfirmation, Declined };
    Kind kind = Kind::Declined;
    std::string reference;
    std::string message;
};

/// One way of paying (STRATEGY pattern).
///
/// OPEN/CLOSED: the team decided to accept cash as well as the gateway. That
/// was done by adding CashPaymentProcessor; PaymentService and
/// GatewayPaymentProcessor were not edited. A third method (for example payroll
/// deduction) would be one more subclass.
class PaymentProcessor {
public:
    virtual ~PaymentProcessor() = default;
    virtual PaymentMethod method() const = 0;
    virtual ProcessorOutcome process(const PaymentRequest& request) = 0;
};

/// Pays through the external gateway. The result is known immediately.
class GatewayPaymentProcessor : public PaymentProcessor {
public:
    explicit GatewayPaymentProcessor(PaymentGateway& gateway) : gateway_(gateway) {}
    PaymentMethod method() const override { return PaymentMethod::Gateway; }
    ProcessorOutcome process(const PaymentRequest& request) override;

private:
    PaymentGateway& gateway_;
};

/// Pays in cash at the finance office. The payment stays Pending until a
/// Finance Officer confirms that the money was received.
class CashPaymentProcessor : public PaymentProcessor {
public:
    PaymentMethod method() const override { return PaymentMethod::Cash; }
    ProcessorOutcome process(const PaymentRequest& request) override;
};

/// Implemented by the services that own something payable (OBSERVER pattern).
/// When a payment completes, each listener checks whether it is for one of its
/// own items and, if so, applies the effect (activate the permit, close the ticket).
class PaymentListener {
public:
    virtual ~PaymentListener() = default;
    virtual void onPaymentCompleted(const Payment& payment) = 0;
};

/// Takes payments for anything Payable and records them
/// (<<include>> Process payment in UC-02, UC-04 and UC-06; UC-09 Process Refunds).
///
/// Phase 2 had this logic inside Payment itself. It moved here so that Payment
/// is only a record (Single Responsibility), and it works against the Payable,
/// PaymentProcessor and PaymentGateway abstractions (Dependency Inversion).
class PaymentService {
public:
    PaymentService(PaymentRepository& payments, PaymentGateway& gateway, Notifier& notifier, AuditService& audit,
                   const Clock& clock);

    void addProcessor(std::unique_ptr<PaymentProcessor> processor);
    void addListener(PaymentListener& listener);

    /// Pays whatever `item` currently owes.
    ///  - Gateway approved: the payment is Completed and the listeners are told.
    ///  - Gateway declined: the payment is stored as Failed and PaymentDeclinedError is thrown.
    ///  - Cash: the payment is stored as Pending until confirmCashPayment().
    Payment pay(const Payable& item, PaymentMethod method, const std::string& gatewayToken);

    /// A Finance Officer confirms that cash was handed over at the office.
    Payment confirmCashPayment(Id paymentId, const User& officer);
    /// A Finance Officer cancels a cash request that was never paid.
    Payment cancelCashPayment(Id paymentId, const User& officer, const std::string& reason);

    /// UC-09: full or partial refund with a mandatory justification.
    /// Throws RefundError (3a) or PaymentDeclinedError (6a).
    Refund refund(Id paymentId, Money amount, const std::string& reason, const User& officer);

    Payment getPayment(Id paymentId) const;
    std::vector<Payment> paymentsOf(Id payerId) const;
    std::vector<Payment> allPayments() const;
    std::vector<Payment> pendingCashPayments() const;
    std::vector<Refund> refunds() const;
    /// The cash request already waiting for this item, if there is one.
    std::optional<Payment> pendingCashFor(PayableType type, Id payableId) const;
    /// The item no longer needs paying (for example its permit was given up), so a
    /// cash request still waiting at the finance office is closed as Failed.
    /// Returns false when nothing was waiting.
    bool withdrawPendingCash(PayableType type, Id payableId, const std::string& reason);

private:
    PaymentProcessor& processorFor(PaymentMethod method);
    void announceCompleted(const Payment& payment);

    PaymentRepository& payments_;
    PaymentGateway& gateway_;
    Notifier& notifier_;
    AuditService& audit_;
    const Clock& clock_;
    std::map<PaymentMethod, std::unique_ptr<PaymentProcessor>> processors_;
    std::vector<PaymentListener*> listeners_;
};

}  // namespace scp
