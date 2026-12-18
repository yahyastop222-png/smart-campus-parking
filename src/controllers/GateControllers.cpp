// ParkingController, VisitorPassController, GateAccessController and
// SimulatorController: the parking map, the public visitor portal, and the
// screens that stand in for hardware.

#include <algorithm>
#include <cctype>
#include <cstddef>

#include "common/StringUtil.h"
#include "common/TimeUtil.h"
#include "controllers/Controllers.h"
#include "views/Views.h"

namespace scp {

namespace {

const std::size_t kRecentGateEvents = 12;

GateDirection directionFrom(const std::string& code) {
    return code == "EXIT" ? GateDirection::Exit : GateDirection::Entry;
}

/// A bay the driver clicked on the map.
struct SpotChoice {
    Id lotId = 0;
    Id spotId = 0;
};

/// The map's bay buttons send "spot=<lot id>-<spot id>"; the "Hold the nearest
/// spot" button sends no spot. Throws ValidationError for anything else.
std::optional<SpotChoice> chosenSpot(const http::Request& request) {
    const std::string value = trim(request.param("spot"));
    if (value.empty()) {
        return std::nullopt;
    }
    const std::size_t dash = value.find('-');
    const auto isDigitChar = [](char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; };
    const auto digitsOnly = [&isDigitChar](const std::string& text) {
        return !text.empty() && text.size() <= 15 && std::all_of(text.begin(), text.end(), isDigitChar);
    };
    if (dash == std::string::npos || !digitsOnly(value.substr(0, dash)) || !digitsOnly(value.substr(dash + 1))) {
        throw ValidationError("That spot is not valid. Click a free bay on the map.");
    }
    return SpotChoice{std::stoll(value.substr(0, dash)), std::stoll(value.substr(dash + 1))};
}

}  // namespace

// ===========================================================================
// ParkingController (US-03, SD-4)
// ===========================================================================

void ParkingController::registerRoutes(http::Router& router) {
    router.get("/parking", [this](http::RequestContext& c) { return map(c); });
    router.get("/parking/live", [this](http::RequestContext& c) { return live(c); });
    router.post("/parking/navigate", [this](http::RequestContext& c) { return navigate(c); });
}

http::Response ParkingController::renderMap(http::RequestContext& context, const std::optional<SpotAssignment>& route,
                                            const std::string& routePlate) {
    views::ParkingPageModel model;
    model.lots = app_.parking().lots();
    model.route = route;
    model.routePlate = routePlate;
    model.holdMinutes = app_.config().spotReservationMinutes;
    if (context.user != nullptr && context.user->role() == UserRole::CampusMember) {
        model.myVehicles = app_.vehicles().vehiclesOf(context.user->id());
        model.permitZones = activePermitZones(context);
        if (!model.myVehicles.empty()) {
            model.choosableLots = choosableLots(model.lots, model.permitZones);
        }
    }
    return page(context, "Parking map", "/parking", views::parkingPage(model));
}

std::vector<ZoneType> ParkingController::activePermitZones(const http::RequestContext& context) {
    // SD-4 "getPermitZone(userID)": the lots offered are those the member's permits cover.
    std::vector<ZoneType> zones;
    if (context.user != nullptr && context.user->role() == UserRole::CampusMember) {
        for (const DigitalPermit& permit : app_.permits().permitsOf(context.user->id())) {
            if (permit.status() == PermitStatus::Active) {
                zones.push_back(permit.zone());
            }
        }
    }
    return zones;
}

std::vector<Id> ParkingController::choosableLots(const std::vector<ParkingLot>& lots,
                                                 const std::vector<ZoneType>& zones) {
    std::vector<Id> ids;
    for (const ParkingLot& lot : lots) {
        if (std::find(zones.begin(), zones.end(), lot.zone()) != zones.end()) {
            ids.push_back(lot.id());
        }
    }
    return ids;
}

http::Response ParkingController::map(http::RequestContext& context) {
    return renderMap(context, std::nullopt, "");
}

http::Response ParkingController::live(http::RequestContext& context) {
    // Polled every 2 seconds by the map (NFR1: update visible within 3.0 s).
    const std::vector<ParkingLot> lots = app_.parking().lots();
    views::MapControls controls;
    if (context.user != nullptr && context.user->role() == UserRole::CampusMember &&
        !app_.vehicles().vehiclesOf(context.user->id()).empty()) {
        controls.choosableLots = choosableLots(lots, activePermitZones(context));
    }
    return http::Response::html(views::lotsFragment(lots, normalizePlate(context.request.param("plate")), controls));
}

http::Response ParkingController::navigate(http::RequestContext& context) {
    const User& member = requireRole(context, UserRole::CampusMember);
    return attempt(context, "/parking", [&] {
        const std::optional<SpotChoice> choice = chosenSpot(context.request);
        const Id lotId = choice.has_value() ? choice->lotId : formId(context.request, "lot");
        const std::string plate = normalizePlate(context.request.param("plate"));
        const ParkingLot lot = app_.parking().getLot(lotId);

        app_.permits().requireActivePermitFor(member.id(), plate, lot.zone());
        if (choice.has_value()) {  // the member clicked a free bay
            return renderMap(context, app_.parking().reserveChosenSpot(lotId, choice->spotId, plate), plate);
        }
        const std::optional<SpotAssignment> route = app_.parking().reserveNearestSpot(lotId, plate);  // AD-3
        if (!route.has_value()) {
            context.session.flash("warning", lot.name() + " is full. Choose another lot your permit covers.");
            return http::Response::redirect("/parking");
        }
        return renderMap(context, route, plate);
    });
}

// ===========================================================================
// VisitorPassController (UC-05)
// ===========================================================================

void VisitorPassController::registerRoutes(http::Router& router) {
    router.get("/visitor", [this](http::RequestContext& c) { return portal(c); });
    router.post("/visitor/passes", [this](http::RequestContext& c) { return requestPass(c); });
    router.get(R"(/visitor/passes/([A-Za-z0-9-]+))", [this](http::RequestContext& c) { return showPass(c); });
    router.post(R"(/visitor/passes/([A-Za-z0-9-]+)/spot)", [this](http::RequestContext& c) { return holdSpot(c); });
    router.get(R"(/visitor/passes/([A-Za-z0-9-]+)/live)", [this](http::RequestContext& c) { return liveMap(c); });
}

VisitorPass VisitorPassController::passFromPath(const http::RequestContext& context) {
    const std::optional<VisitorPass> pass = app_.visitorPasses().findByQrCode(context.request.pathArgs.at(0));
    if (!pass.has_value()) {
        throw NotFoundError("That visitor pass does not exist.");
    }
    return *pass;
}

http::Response VisitorPassController::portal(http::RequestContext& context) {
    const http::Request& request = context.request;
    views::VisitorPortalModel model;
    model.name = request.param("name");
    model.contact = request.param("contact");
    model.plate = request.param("plate");
    model.hostEmail = request.param("host");
    model.visitTime = request.param("visit", toDateTimeInputValue(app_.clock().now()));
    model.hourlyRate = app_.admin().feeSchedule().visitorHourlyRate(app_.clock().now());
    model.graceMinutes = app_.config().visitorGraceMinutes;
    model.spacesAvailable = app_.parking().availableInZone(ZoneType::Visitor);
    return page(context, "Visitor pass", "/visitor", views::visitorPortalPage(model));
}

http::Response VisitorPassController::requestPass(http::RequestContext& context) {
    const http::Request& request = context.request;
    try {
        const std::optional<TimePoint> visitTime = parseDateTimeInput(request.param("visit"));
        if (!visitTime.has_value()) {
            throw ValidationError("Choose the date and time of your visit.");
        }
        VisitorPassRequest passRequest;
        passRequest.visitorName = request.param("name");
        passRequest.contact = request.param("contact");
        passRequest.plateNumber = request.param("plate");
        passRequest.visitTime = *visitTime;
        passRequest.hostEmail = request.param("host");

        const VisitorPass pass = app_.visitorPasses().requestPass(passRequest);
        return done(context, "/visitor/passes/" + pass.qrCodeData(),
                    "Your pass is ready. A copy was sent to " + pass.contact() + ".");
    } catch (const DomainError& error) {
        // UC-05 3a: show the form again with what was typed and the reason.
        context.session.flash("error", error.what());
        return portal(context);
    }
}

http::Response VisitorPassController::showPass(http::RequestContext& context) {
    const VisitorPass pass = passFromPath(context);
    std::optional<ExitQuote> quote;
    if (pass.status() == VisitorPassStatus::Inside) {
        quote = app_.visitorPasses().quoteExit(pass);
    }
    views::VisitorSpotPicker picker;
    picker.holdMinutes = app_.config().spotReservationMinutes;
    if (app_.visitorPasses().canHoldSpot(pass)) {
        picker.lots = app_.parking().lotsInZone(ZoneType::Visitor);
    }
    return page(context, "Your visitor pass", "/visitor", views::visitorPassPage(pass, quote, picker));
}

http::Response VisitorPassController::holdSpot(http::RequestContext& context) {
    const VisitorPass pass = passFromPath(context);
    const std::string back = "/visitor/passes/" + pass.qrCodeData();
    return attempt(context, back, [&] {
        const std::optional<SpotChoice> choice = chosenSpot(context.request);
        std::optional<SpotAssignment> held;
        if (choice.has_value()) {  // the visitor clicked a free bay
            held = app_.visitorPasses().holdChosenSpot(pass, choice->lotId, choice->spotId);
        } else {
            held = app_.visitorPasses().holdNearestSpot(pass, formId(context.request, "lot"));
        }
        if (!held.has_value()) {
            context.session.flash("warning", "The visitor lot is full. Please try again in a few minutes.");
            return http::Response::redirect(back);
        }
        return done(context, back,
                    "Spot " + held->spotCode + " is held for you until " + formatDateTime(held->heldUntil) + ". " +
                        held->directions);
    });
}

http::Response VisitorPassController::liveMap(http::RequestContext& context) {
    // The pass page's map, polled like the parking map. Once the pass can no
    // longer be used the bays stay visible but cannot be clicked.
    const VisitorPass pass = passFromPath(context);
    views::MapControls controls;
    const std::vector<ParkingLot> lots = app_.parking().lotsInZone(ZoneType::Visitor);
    if (app_.visitorPasses().canHoldSpot(pass)) {
        for (const ParkingLot& lot : lots) {
            controls.choosableLots.push_back(lot.id());
        }
    }
    return http::Response::html(views::lotsFragment(lots, pass.visitorPlate(), controls));
}

// ===========================================================================
// GateAccessController (UC-03, UC-06)
// ===========================================================================

void GateAccessController::registerRoutes(http::Router& router) {
    router.get("/gate", [this](http::RequestContext& c) { return show(c); });
    router.post("/gate/vehicle", [this](http::RequestContext& c) { return vehicleArrives(c); });
    router.post("/gate/qr", [this](http::RequestContext& c) { return qrScanned(c); });
}

namespace {

/// Fills the parts of the gate page that every request needs.
views::GatePageModel baseGateModel(Application& app, const http::Request& request) {
    views::GatePageModel model;
    model.gates = app.gate().gates();
    for (const ParkingLot& lot : app.parking().lots()) {
        model.lotNames[lot.id()] = lot.name();
    }
    for (const Gate& gate : model.gates) {
        model.gateNames[gate.id()] = gate.name();
    }
    model.direction = request.param("direction", "ENTRY") == "EXIT" ? "EXIT" : "ENTRY";
    model.plate = request.param("plate");
    model.color = request.param("color");
    model.model = request.param("model");
    model.qrToken = request.param("qr");
    model.plateReadable = request.param("unreadable") != "1";

    const std::vector<AccessLog> logs = app.gate().accessLogs();
    model.recentLogs.assign(logs.begin(),
                            logs.begin() + static_cast<std::ptrdiff_t>(std::min(logs.size(), kRecentGateEvents)));
    return model;
}

}  // namespace

http::Response GateAccessController::show(http::RequestContext& context) {
    views::GatePageModel model = baseGateModel(app_, context.request);
    // Links from a visitor pass say "?zone=VISITOR": preselect that zone's gate.
    const std::string zoneCode = context.request.param("zone");
    for (const Gate& gate : model.gates) {
        const bool matchesZone = toCode(app_.parking().getLot(gate.lotId()).zone()) == zoneCode;
        if (model.selectedGateId == 0 || matchesZone) {
            model.selectedGateId = gate.id();
        }
        if (matchesZone) {
            break;
        }
    }
    return page(context, "Gate", "/gate", views::gatePage(model));
}

http::Response GateAccessController::vehicleArrives(http::RequestContext& context) {
    return attempt(context, "/gate", [&] {
        const http::Request& request = context.request;
        const Id gateId = formId(request, "gate");

        // What the cameras "see" is whatever was typed into the simulator form.
        CameraFrame frame;
        frame.plateText = request.param("plate");
        frame.plateReadable = request.param("unreadable") != "1";
        frame.color = request.param("color");
        frame.model = request.param("model");
        const GateDecision decision =
            app_.gate().handleVehicle(gateId, directionFrom(request.param("direction")), frame);

        views::GatePageModel model = baseGateModel(app_, request);  // built now, so it lists the new event
        model.selectedGateId = gateId;
        model.decision = decision;
        if (decision.spot.has_value()) {
            model.guideLot = app_.parking().getLot(decision.spot->lotId);
        }
        return page(context, "Gate", "/gate", views::gatePage(model));
    });
}

http::Response GateAccessController::qrScanned(http::RequestContext& context) {
    return attempt(context, "/gate", [&] {
        const http::Request& request = context.request;
        const Id gateId = formId(request, "gate");

        // Present only when the visitor has just answered on the simulated provider page.
        std::string gatewayToken;
        const std::string providerAnswer = request.param("gateway");
        if (providerAnswer == "approve") {
            gatewayToken = SimulatedPaymentGateway::kApprovedToken;
        } else if (providerAnswer == "decline") {
            gatewayToken = SimulatedPaymentGateway::kDeclinedToken;
        }
        const GateDecision decision = app_.gate().handleQrScan(gateId, directionFrom(request.param("direction")),
                                                               request.param("qr"), gatewayToken);

        views::GatePageModel model = baseGateModel(app_, request);
        model.selectedGateId = gateId;
        model.decision = decision;
        if (decision.spot.has_value()) {
            model.guideLot = app_.parking().getLot(decision.spot->lotId);
        }
        return page(context, "Gate", "/gate", views::gatePage(model));
    });
}

// ===========================================================================
// SimulatorController
// ===========================================================================

void SimulatorController::registerRoutes(http::Router& router) {
    router.get("/simulator", [this](http::RequestContext& c) { return show(c); });
    router.post("/simulator/clock", [this](http::RequestContext& c) { return moveClock(c); });
    router.post("/simulator/spots", [this](http::RequestContext& c) { return cameraEvent(c); });
    router.post("/simulator/gates", [this](http::RequestContext& c) { return setGateLink(c); });
    router.post("/simulator/barrier", [this](http::RequestContext& c) { return setBarrierFault(c); });
    router.post("/simulator/gateway", [this](http::RequestContext& c) { return setGatewayRefunds(c); });
    router.post("/simulator/maintenance", [this](http::RequestContext& c) { return runMaintenance(c); });
}

http::Response SimulatorController::show(http::RequestContext& context) {
    views::SimulatorPageModel model;
    model.currentTime = formatDateTime(web_.clock.now());
    model.offsetDescription =
        web_.clock.offset().count() == 0
            ? "Real time"
            : formatDuration(std::chrono::duration_cast<Minutes>(web_.clock.offset())) + " ahead of real time";
    model.lots = app_.parking().lots();
    model.gates = app_.gate().gates();
    for (const Gate& gate : model.gates) {
        model.barrierFaults[gate.id()] = web_.barrier.hasFault(gate.id());
    }
    model.refundsAvailable = web_.gateway.refundsAvailable();
    model.lastMaintenance = lastMaintenance_;
    return page(context, "Cameras, clock and devices", "/simulator", views::simulatorPage(model));
}

namespace {

/// One sentence saying what a housekeeping run changed.
std::string describe(const MaintenanceSummary& summary) {
    return std::to_string(summary.accessLogsPurged) + " old access-log entries removed, " +
           std::to_string(summary.reservationsReleased) + " spot holds released, " +
           std::to_string(summary.visitorPassesExpired) + " unused visitor passes expired.";
}

}  // namespace

http::Response SimulatorController::moveClock(http::RequestContext& context) {
    const std::string amount = context.request.param("advance");
    if (amount == "reset") {
        web_.clock.reset();
    } else {
        web_.clock.advance(std::chrono::seconds(formId(context.request, "advance")));
    }
    // Remember the offset so a restart continues at the same simulated time.
    app_.settings().set(kClockOffsetSetting, std::to_string(web_.clock.offset().count()));
    lastMaintenance_ = app_.maintenance().runAll();  // apply everything that became due
    return done(context, "/simulator",
                "The system time is now " + formatDateTime(web_.clock.now()) +
                    ". Housekeeping ran: " + describe(*lastMaintenance_));
}

http::Response SimulatorController::cameraEvent(http::RequestContext& context) {
    return attempt(context, "/simulator", [&] {
        const Id lotId = formId(context.request, "lot");
        const Id spotId = formId(context.request, "spot");
        const bool arrived = context.request.param("event") == "arrive";
        const OccupancyUpdate update =
            arrived ? app_.parking().vehicleArrived(lotId, spotId) : app_.parking().vehicleDeparted(lotId, spotId);
        return done(context, "/simulator",
                    std::string(arrived ? "Camera: a car arrived. " : "Camera: the car left. ") +
                        update.availability.name + " now has " + std::to_string(update.availability.available) +
                        " free (updated in " + std::to_string(update.elapsedMs) + " ms).");
    });
}

http::Response SimulatorController::setGateLink(http::RequestContext& context) {
    return attempt(context, "/simulator", [&] {
        const bool online = context.request.param("online") == "1";
        app_.gate().setGateOnline(formId(context.request, "gate"), online);
        return done(context, "/simulator",
                    online ? "The gate is back online."
                           : "The gate lost its link to the campus server. It now uses its backup list.");
    });
}

http::Response SimulatorController::setBarrierFault(http::RequestContext& context) {
    const bool faulty = context.request.param("fault") == "1";
    web_.barrier.setFault(formId(context.request, "gate"), faulty);
    return done(context, "/simulator",
                faulty ? "The barrier will not respond until it is repaired." : "The barrier is repaired.");
}

http::Response SimulatorController::setGatewayRefunds(http::RequestContext& context) {
    const bool available = context.request.param("refunds") == "1";
    web_.gateway.setRefundsAvailable(available);
    return done(context, "/simulator",
                available ? "The payment gateway answers refund requests again."
                          : "Refund requests to the gateway will now fail.");
}

http::Response SimulatorController::runMaintenance(http::RequestContext& context) {
    lastMaintenance_ = app_.maintenance().runAll();
    return done(context, "/simulator", "Housekeeping finished: " + describe(*lastMaintenance_));
}

}  // namespace scp
