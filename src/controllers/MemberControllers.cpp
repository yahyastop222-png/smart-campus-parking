// MemberController, VehicleController and PermitController: the pages a
// student, faculty or staff member uses for their own account (UC-01, UC-02).

#include "common/StringUtil.h"
#include "controllers/Controllers.h"
#include "views/Views.h"

namespace scp {

// ===========================================================================
// MemberController
// ===========================================================================

void MemberController::registerRoutes(http::Router& router) {
    router.get("/member", [this](http::RequestContext& c) { return overview(c); });
    router.get("/member/visitors", [this](http::RequestContext& c) { return visitors(c); });
    router.post(R"(/member/visitors/(\d+)/sponsor)", [this](http::RequestContext& c) { return sponsorVisitor(c); });
}

http::Response MemberController::overview(http::RequestContext& context) {
    const User& member = requireRole(context, UserRole::CampusMember);

    views::MemberOverviewModel model;
    model.firstName = split(member.name(), ' ').front();
    model.vehicles = app_.vehicles().vehiclesOf(member.id());
    model.permits = app_.permits().permitsOf(member.id());
    model.tickets = app_.violations().ticketsOf(member.id());
    model.notifications = app_.notifications().inboxOf(member);
    model.availability = app_.parking().availability();
    return page(context, "Overview", "/member", views::memberOverviewPage(model));
}

http::Response MemberController::visitors(http::RequestContext& context) {
    const User& member = requireRole(context, UserRole::CampusMember);
    const bool canSponsor = app_.visitorPasses().canSponsor(member.id());
    return page(context, "My visitors", "/member/visitors",
                views::hostedVisitorsPage(app_.visitorPasses().hostedBy(member.id()), canSponsor));
}

http::Response MemberController::sponsorVisitor(http::RequestContext& context) {
    const User& member = requireRole(context, UserRole::CampusMember);
    return attempt(context, "/member/visitors", [&] {
        const VisitorPass pass = app_.visitorPasses().sponsor(member.id(), context.request.idArg(0));
        return done(context, "/member/visitors", "You are sponsoring parking for " + pass.visitorName() + ".");
    });
}

// ===========================================================================
// VehicleController (UC-01)
// ===========================================================================

void VehicleController::registerRoutes(http::Router& router) {
    router.get("/member/vehicles", [this](http::RequestContext& c) { return list(c); });
    router.post("/member/vehicles", [this](http::RequestContext& c) { return registerVehicle(c); });
    router.post(R"(/member/vehicles/([A-Za-z0-9]+)/update)", [this](http::RequestContext& c) { return update(c); });
    router.post(R"(/member/vehicles/([A-Za-z0-9]+)/remove)", [this](http::RequestContext& c) { return remove(c); });
}

http::Response VehicleController::list(http::RequestContext& context) {
    const User& member = requireRole(context, UserRole::CampusMember);
    return page(context, "Vehicles", "/member/vehicles",
                views::vehiclesPage(app_.vehicles().vehiclesOf(member.id()), app_.config().maxVehiclesPerAccount));
}

http::Response VehicleController::registerVehicle(http::RequestContext& context) {
    const User& member = requireRole(context, UserRole::CampusMember);
    return attempt(context, "/member/vehicles", [&] {
        const http::Request& request = context.request;
        const std::string documentRef = storeUpload(request, "document");
        const Vehicle vehicle = app_.vehicles().registerVehicle(
            member.id(), request.param("plate"), request.param("model"), request.param("color"), documentRef);
        return done(context, "/member/vehicles", "Vehicle " + vehicle.plateNumber() + " is registered and verified.");
    });
}

http::Response VehicleController::update(http::RequestContext& context) {
    const User& member = requireRole(context, UserRole::CampusMember);
    return attempt(context, "/member/vehicles", [&] {
        const http::Request& request = context.request;
        const Vehicle vehicle = app_.vehicles().updateDetails(member.id(), request.pathArgs.at(0),
                                                              request.param("model"), request.param("color"));
        return done(context, "/member/vehicles", "Details of " + vehicle.plateNumber() + " saved.");
    });
}

http::Response VehicleController::remove(http::RequestContext& context) {
    const User& member = requireRole(context, UserRole::CampusMember);
    return attempt(context, "/member/vehicles", [&] {
        app_.vehicles().removeVehicle(member.id(), context.request.pathArgs.at(0));
        return done(context, "/member/vehicles", "Vehicle removed.");
    });
}

// ===========================================================================
// PermitController (UC-02)
// ===========================================================================

void PermitController::registerRoutes(http::Router& router) {
    router.get("/member/permits", [this](http::RequestContext& c) { return list(c); });
    router.post("/member/permits", [this](http::RequestContext& c) { return request(c); });
    router.get(R"(/member/permits/(\d+))", [this](http::RequestContext& c) { return detail(c); });
    router.post(R"(/member/permits/(\d+)/renew)", [this](http::RequestContext& c) { return renew(c); });
    router.post(R"(/member/permits/(\d+)/vehicles)", [this](http::RequestContext& c) { return linkVehicle(c); });
    router.post(R"(/member/permits/(\d+)/vehicles/remove)",
                [this](http::RequestContext& c) { return unlinkVehicle(c); });
}

http::Response PermitController::list(http::RequestContext& context) {
    const User& member = requireRole(context, UserRole::CampusMember);

    views::PermitsPageModel model;
    model.permits = app_.permits().permitsOf(member.id());
    model.offers = app_.permits().offersFor(member.id());
    model.vehicles = app_.vehicles().vehiclesOf(member.id());
    model.memberCategory = member.roleTitle();
    return page(context, "Permits", "/member/permits", views::permitsPage(model));
}

http::Response PermitController::request(http::RequestContext& context) {
    const User& member = requireRole(context, UserRole::CampusMember);
    return attempt(context, "/member/permits", [&] {
        const http::Request& request = context.request;
        // Each ticked vehicle arrives as a form field named "plate_<PLATE>".
        std::vector<std::string> plates;
        for (const auto& field : request.form) {
            if (startsWith(field.first, "plate_")) {
                plates.push_back(field.first.substr(6));
            }
        }
        const DigitalPermit permit = app_.permits().requestPermit(member.id(), formEnum<ZoneType>(request, "zone"),
                                                                  formEnum<PermitPlan>(request, "plan"), plates);

        if (permit.status() == PermitStatus::PendingPayment) {
            return done(context, "/pay/permit/" + std::to_string(permit.id()),
                        "Your request was validated. Choose how to pay to activate the permit.");
        }
        return done(context, "/member/permits",
                    "Your request was sent to the Parking Admin. You will be notified of the decision.");
    });
}

http::Response PermitController::detail(http::RequestContext& context) {
    const User& member = requireRole(context, UserRole::CampusMember);
    const DigitalPermit permit = app_.permits().getOwnedPermit(member.id(), context.request.idArg(0));

    views::PermitDetailModel model{permit, app_.vehicles().vehiclesOf(member.id()), {}, false};
    for (const PermitOffer& offer : app_.permits().offersFor(member.id())) {
        if (offer.zone == permit.zone()) {
            model.renewalPrices = offer.prices;
        }
    }
    model.cashPending = app_.payments().pendingCashFor(PayableType::Permit, permit.id()).has_value();
    return page(context, permit.passTitle(), "/member/permits", views::permitDetailPage(model));
}

http::Response PermitController::renew(http::RequestContext& context) {
    const User& member = requireRole(context, UserRole::CampusMember);
    const std::string permitPath = "/member/permits/" + std::to_string(context.request.idArg(0));
    return attempt(context, permitPath, [&] {
        const DigitalPermit permit = app_.permits().requestRenewal(member.id(), context.request.idArg(0),
                                                                   formEnum<PermitPlan>(context.request, "plan"));
        return done(context, "/pay/permit/" + std::to_string(permit.id()),
                    "Renewal ready. Pay " + permit.amountDue().format() + " to extend the permit.");
    });
}

http::Response PermitController::linkVehicle(http::RequestContext& context) {
    const User& member = requireRole(context, UserRole::CampusMember);
    const std::string permitPath = "/member/permits/" + std::to_string(context.request.idArg(0));
    return attempt(context, permitPath, [&] {
        app_.permits().linkVehicle(member.id(), context.request.idArg(0), context.request.param("plate"));
        return done(context, permitPath, "Vehicle linked. The gates now recognise it too.");
    });
}

http::Response PermitController::unlinkVehicle(http::RequestContext& context) {
    const User& member = requireRole(context, UserRole::CampusMember);
    const std::string permitPath = "/member/permits/" + std::to_string(context.request.idArg(0));
    return attempt(context, permitPath, [&] {
        app_.permits().unlinkVehicle(member.id(), context.request.idArg(0), context.request.param("plate"));
        return done(context, permitPath, "Vehicle unlinked from the permit.");
    });
}

}  // namespace scp
