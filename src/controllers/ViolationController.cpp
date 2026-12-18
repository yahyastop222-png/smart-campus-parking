#include <string>

#include "common/StringUtil.h"
#include "controllers/Controllers.h"
#include "views/Views.h"

namespace scp {

void ViolationController::registerRoutes(http::Router& router) {
    // Member: UC-04 View Violation / Fine
    router.get("/member/tickets", [this](http::RequestContext& c) { return myTickets(c); });
    router.get(R"(/member/tickets/(\d+))", [this](http::RequestContext& c) { return ticketDetail(c); });
    router.post(R"(/member/tickets/(\d+)/appeal)", [this](http::RequestContext& c) { return appeal(c); });
    // Security officer: UC-07 File Violation Tickets
    router.get("/security", [this](http::RequestContext& c) { return patrol(c); });
    router.post("/security/check", [this](http::RequestContext& c) { return checkVehicle(c); });
    router.post("/security/tickets", [this](http::RequestContext& c) { return issueTicket(c); });
    router.get("/security/tickets", [this](http::RequestContext& c) { return issuedTickets(c); });
    router.post("/security/override", [this](http::RequestContext& c) { return overrideGate(c); });
    router.get("/security/alerts", [this](http::RequestContext& c) { return alerts(c); });
}

// ---------------------------------------------------------------------------
// Member
// ---------------------------------------------------------------------------

http::Response ViolationController::myTickets(http::RequestContext& context) {
    const User& member = requireRole(context, UserRole::CampusMember);
    return page(context, "Tickets", "/member/tickets", views::ticketsPage(app_.violations().ticketsOf(member.id())));
}

http::Response ViolationController::ticketDetail(http::RequestContext& context) {
    const User& member = requireRole(context, UserRole::CampusMember);
    const Violation ticket = app_.violations().getOwnedTicket(member.id(), context.request.idArg(0));

    views::TicketDetailModel model{
        ticket, "Campus", app_.violations().appealFor(ticket.id()), false, app_.config().appealWindowDays, false};
    if (ticket.lotId().has_value()) {
        model.lotName = app_.parking().getLot(*ticket.lotId()).name();
    }
    model.canAppeal = ticket.canBeAppealed(app_.clock().now(), app_.config().appealWindowDays);
    model.cashPending = app_.payments().pendingCashFor(PayableType::Violation, ticket.id()).has_value();
    return page(context, "Ticket #" + std::to_string(ticket.id()), "/member/tickets", views::ticketDetailPage(model));
}

http::Response ViolationController::appeal(http::RequestContext& context) {
    const User& member = requireRole(context, UserRole::CampusMember);
    const std::string ticketPath = "/member/tickets/" + std::to_string(context.request.idArg(0));
    return attempt(context, ticketPath, [&] {
        const std::string evidenceRef = storeUpload(context.request, "evidence");
        app_.violations().submitAppeal(member.id(), context.request.idArg(0), context.request.param("reason"),
                                       evidenceRef);
        return done(context, ticketPath, "Appeal submitted. A Parking Admin will review it; the due date is paused.");
    });
}

// ---------------------------------------------------------------------------
// Security officer
// ---------------------------------------------------------------------------

http::Response ViolationController::renderPatrol(http::RequestContext& context,
                                                 const std::optional<VehicleCheck>& check, Id lotId) {
    const User& officer = requireRole(context, UserRole::SecurityOfficer);

    views::SecurityPageModel model;
    model.lots = app_.parking().lots();
    model.gates = app_.gate().gates();
    model.rules = app_.violations().rules();
    model.alerts = app_.notifications().inboxOf(officer);
    model.check = check;
    model.checkedLotId = lotId;
    return page(context, "Patrol", "/security", views::securityPage(model));
}

http::Response ViolationController::patrol(http::RequestContext& context) {
    return renderPatrol(context, std::nullopt, 0);
}

http::Response ViolationController::checkVehicle(http::RequestContext& context) {
    requireRole(context, UserRole::SecurityOfficer);
    return attempt(context, "/security", [&] {
        const Id lotId = formId(context.request, "lot");
        const VehicleCheck check = app_.violations().checkParkedVehicle(context.request.param("plate"), lotId);
        return renderPatrol(context, check, lotId);
    });
}

http::Response ViolationController::issueTicket(http::RequestContext& context) {
    const User& officer = requireRole(context, UserRole::SecurityOfficer);
    return attempt(context, "/security", [&] {
        const http::Request& request = context.request;
        std::vector<std::string> photos;
        const std::string photoRef = storeUpload(request, "photo");
        if (!photoRef.empty()) {
            photos.push_back(photoRef);
        }
        const Violation ticket = app_.violations().issueTicket(officer, request.param("plate"), formId(request, "lot"),
                                                               request.param("rule"), request.param("notes"), photos);
        return done(context, "/security/tickets",
                    "Ticket #" + std::to_string(ticket.id()) + " issued for " + ticket.plateNumber() +
                        ". Fine: " + ticket.fineAmount().format() + ".");
    });
}

http::Response ViolationController::issuedTickets(http::RequestContext& context) {
    const User& officer = requireRole(context, UserRole::SecurityOfficer);
    views::NameMap lotNames;
    for (const ParkingLot& lot : app_.parking().lots()) {
        lotNames[lot.id()] = lot.name();
    }
    return page(context, "Tickets issued", "/security/tickets",
                views::officerTicketsPage(app_.violations().ticketsIssuedBy(officer.id()), lotNames));
}

http::Response ViolationController::overrideGate(http::RequestContext& context) {
    const User& officer = requireRole(context, UserRole::SecurityOfficer);
    return attempt(context, "/security", [&] {
        const GateDecision decision = app_.gate().manualOverride(
            formId(context.request, "gate"), officer, context.request.param("reason"), context.request.param("plate"));
        const std::string plate = normalizePlate(context.request.param("plate"));
        return done(context, "/security",
                    decision.gateName + " was opened by hand" +
                        (plate.empty() ? std::string() : " for " + plate + "; its open entry record is closed") +
                        ". The override is in the audit trail.");
    });
}

http::Response ViolationController::alerts(http::RequestContext& context) {
    const User& officer = requireRole(context, UserRole::SecurityOfficer);
    return http::Response::html(views::securityAlertsFragment(app_.notifications().inboxOf(officer)));
}

}  // namespace scp
