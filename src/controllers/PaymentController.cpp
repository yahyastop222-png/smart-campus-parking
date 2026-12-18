#include "controllers/Controllers.h"
#include "views/Views.h"

namespace scp {

void PaymentController::registerRoutes(http::Router& router) {
    router.get(R"(/pay/(permit|ticket)/(\d+))", [this](http::RequestContext& c) { return showPayment(c); });
    router.post(R"(/pay/(permit|ticket)/(\d+))", [this](http::RequestContext& c) { return pay(c); });
    router.get("/member/payments", [this](http::RequestContext& c) { return history(c); });
    router.get(R"(/member/payments/(\d+))", [this](http::RequestContext& c) { return receipt(c); });
}

std::unique_ptr<Payable> PaymentController::loadPayable(const std::string& kind, Id itemId, Id memberId) {
    // Both kinds are returned behind the Payable interface. From here on the
    // controller, and PaymentService after it, treat them identically.
    if (kind == "permit") {
        return std::make_unique<DigitalPermit>(app_.permits().getOwnedPermit(memberId, itemId));
    }
    return std::make_unique<Violation>(app_.violations().getOwnedTicket(memberId, itemId));
}

std::string PaymentController::backPathFor(const std::string& kind, Id itemId) {
    return (kind == "permit" ? "/member/permits/" : "/member/tickets/") + std::to_string(itemId);
}

http::Response PaymentController::showPayment(http::RequestContext& context) {
    const User& member = requireRole(context, UserRole::CampusMember);
    const std::string kind = context.request.pathArgs.at(0);
    const Id itemId = context.request.idArg(1);
    const std::string backPath = backPathFor(kind, itemId);

    const std::unique_ptr<Payable> item = loadPayable(kind, itemId, member.id());
    if (!item->amountDue().isPositive()) {
        context.session.flash("warning", "There is nothing to pay for this item.");
        return http::Response::redirect(backPath);
    }
    if (app_.payments().pendingCashFor(item->payableType(), item->payableId()).has_value()) {
        context.session.flash("warning", "A cash payment for this item is already waiting at the finance office.");
        return http::Response::redirect(backPath);
    }

    views::PaymentPageModel model;
    model.kind = kind;
    model.itemId = itemId;
    model.description = item->payableDescription();
    model.amount = item->amountDue();
    model.backPath = backPath;
    return page(context, "Pay", kind == "permit" ? "/member/permits" : "/member/tickets", views::paymentPage(model));
}

http::Response PaymentController::pay(http::RequestContext& context) {
    const User& member = requireRole(context, UserRole::CampusMember);
    const std::string kind = context.request.pathArgs.at(0);
    const Id itemId = context.request.idArg(1);
    const std::string payPath = "/pay/" + kind + "/" + std::to_string(itemId);

    return attempt(context, payPath, [&] {
        const std::unique_ptr<Payable> item = loadPayable(kind, itemId, member.id());

        if (formEnum<PaymentMethod>(context.request, "method") == PaymentMethod::Cash) {
            const Payment payment = app_.payments().pay(*item, PaymentMethod::Cash, "");
            return done(context, backPathFor(kind, itemId),
                        "Cash payment PAY-" + std::to_string(payment.id()) + " reserved. Hand " +
                            payment.amount().format() + " to a Finance Officer to complete it.");
        }

        // The simulated provider page answered "approve" or "decline"; turn that
        // into the token a real provider would have returned.
        const std::string token = context.request.param("gateway") == "approve"
                                      ? SimulatedPaymentGateway::kApprovedToken
                                      : SimulatedPaymentGateway::kDeclinedToken;
        const Payment payment = app_.payments().pay(*item, PaymentMethod::Gateway, token);
        return done(context, backPathFor(kind, itemId),
                    "Payment of " + payment.amount().format() + " approved. Reference " + payment.gatewayRefId() + ".");
    });
}

http::Response PaymentController::history(http::RequestContext& context) {
    const User& member = requireRole(context, UserRole::CampusMember);
    return page(context, "Payments", "/member/payments", views::paymentsPage(app_.payments().paymentsOf(member.id())));
}

http::Response PaymentController::receipt(http::RequestContext& context) {
    const User& member = requireRole(context, UserRole::CampusMember);
    const Payment payment = app_.payments().getPayment(context.request.idArg(0));
    if (!payment.payerId().has_value() || *payment.payerId() != member.id()) {
        throw NotFoundError("That receipt was not found in your account.");
    }
    return page(context, "Receipt", "/member/payments", views::receiptPage(payment, "/member/payments"));
}

}  // namespace scp
