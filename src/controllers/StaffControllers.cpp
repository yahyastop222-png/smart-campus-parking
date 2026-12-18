// AdminController and FinanceController: the back-office screens
// (UC-08 fees and capacity, permit and appeal reviews, US-12 reports, UC-09 refunds).

#include <algorithm>
#include <initializer_list>

#include "common/StringUtil.h"
#include "common/TimeUtil.h"
#include "controllers/Controllers.h"
#include "views/Views.h"

namespace scp {

namespace {
const int kDefaultReportDays = 30;
}  // namespace

// ===========================================================================
// AdminController
// ===========================================================================

void AdminController::registerRoutes(http::Router& router) {
    router.get("/admin", [this](http::RequestContext& c) { return overview(c); });
    router.get("/admin/fees", [this](http::RequestContext& c) { return fees(c); });
    router.post("/admin/fees", [this](http::RequestContext& c) { return addTariff(c); });
    router.post("/admin/rules", [this](http::RequestContext& c) { return updateRule(c); });
    router.get("/admin/lots", [this](http::RequestContext& c) { return lots(c); });
    router.post(R"(/admin/lots/(\d+)/capacity)", [this](http::RequestContext& c) { return updateCapacity(c); });
    router.post("/admin/spots", [this](http::RequestContext& c) { return setSpotService(c); });
    router.get("/admin/permits", [this](http::RequestContext& c) { return permitRequests(c); });
    router.post(R"(/admin/permits/(\d+)/decide)", [this](http::RequestContext& c) { return decidePermit(c); });
    router.get("/admin/appeals", [this](http::RequestContext& c) { return appeals(c); });
    router.post(R"(/admin/appeals/(\d+)/decide)", [this](http::RequestContext& c) { return decideAppeal(c); });
    router.get("/admin/reports", [this](http::RequestContext& c) { return reports(c); });
    router.get("/admin/reports.csv", [this](http::RequestContext& c) { return reportsCsv(c); });
    router.get("/admin/audit", [this](http::RequestContext& c) { return audit(c); });
    router.get("/admin/logs", [this](http::RequestContext& c) { return accessLogs(c); });
}

http::Response AdminController::overview(http::RequestContext& context) {
    requireRole(context, UserRole::ParkingAdmin);
    const TimePoint now = app_.clock().now();
    const SystemReport snapshot = app_.reports().generate(now - days(kDefaultReportDays), now + days(1));

    views::AdminOverviewModel model;
    model.availability = app_.parking().availability();
    model.heldRequests = static_cast<int>(app_.permits().heldRequests().size());
    model.pendingAppeals = static_cast<int>(app_.violations().pendingAppeals().size());
    model.activePermits = snapshot.activePermits;
    for (const Violation& ticket : app_.violations().allTickets()) {
        if (ticket.isOutstanding()) {
            ++model.openTickets;
        }
    }
    model.recentAudit = app_.audit().trail();
    return page(context, "Parking administration", "/admin", views::adminOverviewPage(model));
}

// --- UC-08: fees ----------------------------------------------------------------

http::Response AdminController::fees(http::RequestContext& context) {
    requireRole(context, UserRole::ParkingAdmin);
    const TimePoint now = app_.clock().now();
    const FeeSchedule schedule = app_.admin().feeSchedule();

    views::FeesPageModel model;
    model.tariffs = app_.admin().tariffs();
    model.rules = app_.violations().rules();
    model.visitorRateNow = schedule.visitorHourlyRate(now);
    model.now = now;
    for (const ZoneType zone : {ZoneType::Student, ZoneType::Staff, ZoneType::Accessible}) {
        PermitOffer row;
        row.zone = zone;
        for (const PermitPlan plan : allValues<PermitPlan>()) {
            row.prices.emplace_back(plan, schedule.permitPrice(zone, plan, now));
        }
        model.permitPricesNow.push_back(row);
    }
    return page(context, "Fees and fines", "/admin/fees", views::feesPage(model));
}

http::Response AdminController::addTariff(http::RequestContext& context) {
    const User& admin = requireRole(context, UserRole::ParkingAdmin);
    return attempt(context, "/admin/fees", [&] {
        const http::Request& request = context.request;
        TariffInput input;
        input.kind = formEnum<TariffKind>(request, "kind");
        if (input.kind == TariffKind::PermitPrice) {
            input.zone = formEnum<ZoneType>(request, "zone");
            input.plan = formEnum<PermitPlan>(request, "plan");
        }
        input.amountText = request.param("amount");
        input.label = request.param("label");
        if (!trim(request.param("from")).empty()) {
            input.effectiveFrom = parseDateTimeInput(request.param("from"));
            if (!input.effectiveFrom.has_value()) {
                throw ValidationError("The start date is not valid.");  // UC-08 5a
            }
        }
        if (!trim(request.param("to")).empty()) {
            input.effectiveTo = parseDateTimeInput(request.param("to"));
            if (!input.effectiveTo.has_value()) {
                throw ValidationError("The end date is not valid.");
            }
        }
        const Tariff tariff = app_.admin().addTariff(admin, input);
        return done(context, "/admin/fees",
                    "Price saved: " + tariff.amount.format() + " from " + formatDateTime(tariff.effectiveFrom) + ".");
    });
}

http::Response AdminController::updateRule(http::RequestContext& context) {
    const User& admin = requireRole(context, UserRole::ParkingAdmin);
    return attempt(context, "/admin/fees", [&] {
        const ViolationRule rule =
            app_.admin().updateFineRule(admin, context.request.param("code"), context.request.param("amount"));
        return done(context, "/admin/fees", "Fine for '" + rule.title + "' is now " + rule.baseFine.format() + ".");
    });
}

// --- UC-08: capacity --------------------------------------------------------------

http::Response AdminController::lots(http::RequestContext& context) {
    requireRole(context, UserRole::ParkingAdmin);
    return page(context, "Lots and capacity", "/admin/lots", views::lotsAdminPage(app_.parking().lots()));
}

http::Response AdminController::updateCapacity(http::RequestContext& context) {
    const User& admin = requireRole(context, UserRole::ParkingAdmin);
    return attempt(context, "/admin/lots", [&] {
        const CapacityChange change =
            app_.admin().updateLotCapacity(admin, context.request.idArg(0), context.request.param("capacity"));
        if (!change.warning.empty()) {
            context.session.flash("warning", change.warning);  // UC-08 5b
            return http::Response::redirect("/admin/lots");
        }
        return done(context, "/admin/lots",
                    change.lot.name() + " now has a capacity of " + std::to_string(change.lot.totalCapacity()) + ".");
    });
}

http::Response AdminController::setSpotService(http::RequestContext& context) {
    const User& admin = requireRole(context, UserRole::ParkingAdmin);
    return attempt(context, "/admin/lots", [&] {
        const bool outOfService = context.request.param("out") == "1";
        app_.admin().setSpotOutOfService(admin, formId(context.request, "lot"), formId(context.request, "spot"),
                                         outOfService);
        return done(context, "/admin/lots",
                    outOfService ? "The bay is closed for maintenance." : "The bay is open again.");
    });
}

// --- Reviews ------------------------------------------------------------------------

http::Response AdminController::permitRequests(http::RequestContext& context) {
    requireRole(context, UserRole::ParkingAdmin);
    const std::vector<DigitalPermit> held = app_.permits().heldRequests();
    views::NameMap ownerNames;
    for (const DigitalPermit& permit : held) {
        ownerNames[permit.ownerId()] = userName(permit.ownerId());
    }
    return page(context, "Permit requests", "/admin/permits", views::permitRequestsPage(held, ownerNames));
}

http::Response AdminController::decidePermit(http::RequestContext& context) {
    const User& admin = requireRole(context, UserRole::ParkingAdmin);
    return attempt(context, "/admin/permits", [&] {
        const Id permitId = context.request.idArg(0);
        if (context.request.param("decision") == "approve") {
            app_.permits().approveHeldRequest(permitId, admin);
            return done(context, "/admin/permits", "Request approved. The member can now pay for the permit.");
        }
        app_.permits().rejectHeldRequest(permitId, admin, context.request.param("reason"));
        return done(context, "/admin/permits", "Request rejected. The member was notified.");
    });
}

http::Response AdminController::appeals(http::RequestContext& context) {
    requireRole(context, UserRole::ParkingAdmin);
    std::vector<views::AppealRow> rows;
    for (const Appeal& appeal : app_.violations().pendingAppeals()) {
        rows.push_back({appeal, app_.violations().getTicket(appeal.violationId()), userName(appeal.appellantId())});
    }
    return page(context, "Appeals", "/admin/appeals", views::appealsPage(rows));
}

http::Response AdminController::decideAppeal(http::RequestContext& context) {
    const User& admin = requireRole(context, UserRole::ParkingAdmin);
    return attempt(context, "/admin/appeals", [&] {
        const bool accepted = context.request.param("decision") == "accept";
        app_.violations().decideAppeal(admin, context.request.idArg(0), accepted, context.request.param("note"));
        return done(context, "/admin/appeals",
                    accepted ? "Appeal accepted. The fine was waived." : "Appeal rejected. The fine is due again.");
    });
}

// --- US-12: reports -------------------------------------------------------------------

AdminController::Period AdminController::readPeriod(const http::Request& request) const {
    const TimePoint now = app_.clock().now();
    Period period;
    period.fromValue = request.param("from", formatDate(now - days(kDefaultReportDays)));
    period.toValue = request.param("to", formatDate(now));
    const std::optional<TimePoint> from = parseDateInput(period.fromValue);
    const std::optional<TimePoint> to = parseDateInput(period.toValue);
    if (!from.has_value() || !to.has_value()) {
        throw ValidationError("Choose valid report dates.");
    }
    period.from = *from;
    period.to = *to + days(1);  // the "to" day is included
    return period;
}

http::Response AdminController::reports(http::RequestContext& context) {
    requireRole(context, UserRole::ParkingAdmin);
    return attempt(context, "/admin/reports", [&] {
        const Period period = readPeriod(context.request);
        const SystemReport report = app_.reports().generate(period.from, period.to);
        return page(context, "Reports", "/admin/reports", views::reportsPage(report, period.fromValue, period.toValue));
    });
}

http::Response AdminController::reportsCsv(http::RequestContext& context) {
    requireRole(context, UserRole::ParkingAdmin);
    const Period period = readPeriod(context.request);
    const SystemReport report = app_.reports().generate(period.from, period.to);
    return http::Response::download(app_.reports().toCsv(report), "text/csv; charset=utf-8",
                                    "parking-report-" + period.fromValue + "-to-" + period.toValue + ".csv");
}

http::Response AdminController::audit(http::RequestContext& context) {
    requireRole(context, UserRole::ParkingAdmin);
    return page(context, "Audit trail", "/admin/audit", views::auditPage(app_.audit().trail()));
}

http::Response AdminController::accessLogs(http::RequestContext& context) {
    requireRole(context, UserRole::ParkingAdmin);
    views::NameMap gateNames;
    for (const Gate& gate : app_.gate().gates()) {
        gateNames[gate.id()] = gate.name();
    }
    return page(context, "Access logs", "/admin/logs",
                views::accessLogsPage(app_.gate().accessLogs(), gateNames, app_.config().accessLogRetentionDays));
}

// ===========================================================================
// FinanceController
// ===========================================================================

void FinanceController::registerRoutes(http::Router& router) {
    router.get("/finance", [this](http::RequestContext& c) { return cashDesk(c); });
    router.post(R"(/finance/cash/(\d+))", [this](http::RequestContext& c) { return decideCash(c); });
    router.get("/finance/payments", [this](http::RequestContext& c) { return payments(c); });
    router.post(R"(/finance/payments/(\d+)/refund)", [this](http::RequestContext& c) { return refund(c); });
}

std::map<Id, std::string> FinanceController::payerNames(const std::vector<Payment>& payments) const {
    std::map<Id, std::string> names;
    for (const Payment& payment : payments) {
        if (payment.payerId().has_value() && names.count(*payment.payerId()) == 0) {
            names[*payment.payerId()] = userName(*payment.payerId());
        }
    }
    return names;
}

http::Response FinanceController::cashDesk(http::RequestContext& context) {
    requireRole(context, UserRole::FinanceOfficer);
    const std::vector<Payment> pending = app_.payments().pendingCashPayments();
    return page(context, "Cash desk", "/finance", views::cashDeskPage(pending, payerNames(pending)));
}

http::Response FinanceController::decideCash(http::RequestContext& context) {
    const User& officer = requireRole(context, UserRole::FinanceOfficer);
    return attempt(context, "/finance", [&] {
        const Id paymentId = context.request.idArg(0);
        if (context.request.param("action") == "confirm") {
            const Payment payment = app_.payments().confirmCashPayment(paymentId, officer);
            return done(context, "/finance",
                        "Cash received for PAY-" + std::to_string(payment.id()) + ". " + payment.description() +
                            " is now settled.");
        }
        app_.payments().cancelCashPayment(paymentId, officer, "Cancelled at the cash desk");
        return done(context, "/finance", "Cash request PAY-" + std::to_string(paymentId) + " was cancelled.");
    });
}

http::Response FinanceController::payments(http::RequestContext& context) {
    requireRole(context, UserRole::FinanceOfficer);
    const std::vector<Payment> all = app_.payments().allPayments();
    return page(context, "Payments and refunds", "/finance/payments",
                views::financePaymentsPage(all, app_.payments().refunds(), payerNames(all)));
}

http::Response FinanceController::refund(http::RequestContext& context) {
    const User& officer = requireRole(context, UserRole::FinanceOfficer);
    return attempt(context, "/finance/payments", [&] {
        const Refund refund =
            app_.payments().refund(context.request.idArg(0), Money::parse(context.request.param("amount")),
                                   context.request.param("reason"), officer);
        return done(context, "/finance/payments",
                    "Refund of " + refund.amount.format() + " issued. Reference " + refund.reference + ".");
    });
}

}  // namespace scp
