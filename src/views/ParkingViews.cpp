#include <algorithm>
#include <sstream>

#include "common/TimeUtil.h"
#include "views/Components.h"
#include "views/Views.h"

namespace scp::views {

namespace {

/// One painted bay. Its look depends only on the spot's status.
/// `choosable`: the bay is free in a lot the driver may use, so clicking it holds it.
std::string bay(const ParkingSpot& spot, const std::string& highlightPlate, bool cameraControls, bool choosable) {
    std::string classes = "bay";
    std::string inside;
    std::string label = spot.spotCode() + ", " + toLabel(spot.status());
    switch (spot.status()) {
        case SpotStatus::Available:
            break;
        case SpotStatus::Occupied:
            classes += " occupied";
            inside = "<span class=\"car\"></span>";
            break;
        case SpotStatus::Reserved:
            classes += " reserved";
            inside =
                "<span class=\"hold\">" + esc(spot.heldForPlate().empty() ? "Held" : spot.heldForPlate()) + "</span>";
            break;
        case SpotStatus::OutOfService:
            classes += " out";
            inside = "<span class=\"closed\">Closed</span>";
            break;
    }
    if (spot.isAccessible()) {
        classes += " accessible";
    }
    if (!highlightPlate.empty() && spot.isTaken() && spot.heldForPlate() == highlightPlate) {
        classes += " mine";
    }
    if (choosable) {
        classes += " choosable";
    }

    std::ostringstream html;
    html << "<div class=\"" << classes << "\" title=\"" << esc(label) << "\">" << inside << "<span>"
         << esc(spot.spotCode()) << "</span>";
    if (cameraControls && spot.status() != SpotStatus::OutOfService) {
        // Simulated parking camera: clicking a bay reports "a car arrived" or "the car left".
        const bool taken = spot.isTaken() && spot.status() == SpotStatus::Occupied;
        html << "<form method=\"post\" action=\"/simulator/spots\">" << hiddenField("lot", std::to_string(spot.lotId()))
             << hiddenField("spot", std::to_string(spot.id())) << hiddenField("event", taken ? "depart" : "arrive")
             << "<button class=\"bay-toggle\" aria-label=\"" << esc(spot.spotCode())
             << (taken ? ": car leaves" : ": car arrives") << "\">toggle</button></form>";
    } else if (choosable) {
        // The driver picks this bay. The button belongs to the form around the whole map,
        // which also carries the vehicle (members) or the pass (visitors).
        html << "<button class=\"bay-pick\" name=\"spot\" value=\"" << spot.lotId() << "-" << spot.id()
             << "\" aria-label=\"Hold spot " << esc(spot.spotCode()) << "\">Hold</button>";
    }
    html << "</div>";
    return html.str();
}

}  // namespace

std::string lotsFragment(const std::vector<ParkingLot>& lots, const std::string& highlightPlate,
                         const MapControls& controls) {
    std::ostringstream html;
    html << "<div class=\"lots\">";
    for (const ParkingLot& lot : lots) {
        const int available = lot.availableSpotsCount();
        // A full lot (also one whose capacity was lowered, UC-08 5b) offers nothing to click.
        const bool lotChoosable = available > 0 && std::find(controls.choosableLots.begin(),
                                                             controls.choosableLots.end(),
                                                             lot.id()) != controls.choosableLots.end();
        html << "<section class=\"lot\"><div class=\"lot-head\"><h3>" << esc(lot.name())
             << "</h3><span class=\"lot-free" << (available == 0 ? " full" : "") << "\">"
             << (available == 0 ? "Full" : std::to_string(available) + " free") << "</span></div><p class=\"lot-meta\">"
             << esc(toLabel(lot.zone())) << " zone, capacity " << lot.totalCapacity() << ", " << lot.occupiedCount()
             << " parked, " << lot.reservedCount() << " held</p><div class=\"bays\">";
        for (const ParkingSpot& spot : lot.spots()) {
            html << bay(spot, highlightPlate, controls.cameraControls, lotChoosable && spot.isAvailable());
        }
        html << "</div></section>";
    }
    html << "</div>";
    return html.str();
}

std::string mapLegend(bool withChoosable) {
    return std::string("<p class=\"legend\"><span><i></i>Free</span>") +
           (withChoosable ? "<span><i class=\"l-choosable\"></i>Free, you can hold it</span>" : "") +
           "<span><i class=\"l-occupied\"></i>Parked car</span>"
           "<span><i class=\"l-reserved\"></i>Held for a driver</span><span><i class=\"l-out\"></i>Closed for "
           "maintenance</span><span><i class=\"l-accessible\"></i>Accessible bay</span></p>";
}

std::string parkingPage(const ParkingPageModel& model) {
    std::ostringstream html;
    html << pageHead("Parking map", "Live occupancy of every lot. The map refreshes by itself every 2 seconds.");

    if (model.route.has_value()) {
        html << "<div class=\"route\"><strong>Spot " << esc(model.route->spotCode) << " is held for "
             << esc(model.routePlate) << "</strong><br>" << esc(model.route->directions) << " The hold lasts until "
             << esc(formatDateTime(model.route->heldUntil)) << ".</div>";
    }

    // The whole map sits inside the form when the member can hold a spot, so a
    // click on a free bay sends the chosen bay together with the chosen vehicle.
    const bool canHold = !model.myVehicles.empty() && !model.permitZones.empty();
    if (canHold) {
        html << "<form method=\"post\" action=\"/parking/navigate\">";
    }
    if (!model.myVehicles.empty()) {
        html << "<section class=\"panel\"><h2>Find me a spot</h2>";
        if (model.permitZones.empty()) {
            html << "<p class=\"muted\">You need an active permit before a spot can be held for you. "
                 << "<a href=\"/member/permits\">Go to Permits</a>.</p>";
        } else {
            std::vector<std::pair<std::string, std::string>> lotOptions;
            for (const ParkingLot& lot : model.lots) {
                const bool allowed = std::find(model.permitZones.begin(), model.permitZones.end(), lot.zone()) !=
                                     model.permitZones.end();
                if (allowed) {
                    lotOptions.emplace_back(std::to_string(lot.id()),
                                            lot.name() + " (" + std::to_string(lot.availableSpotsCount()) + " free)");
                }
            }
            std::vector<std::pair<std::string, std::string>> vehicleOptions;
            for (const Vehicle& vehicle : model.myVehicles) {
                vehicleOptions.emplace_back(vehicle.plateNumber(), vehicle.plateNumber() + " - " + vehicle.model());
            }
            html << "<p>Click a free bay with a dashed yellow outline on the map to hold it, or let the system hold "
                    "the free bay nearest the gate. Either way it is held for your car for "
                 << model.holdMinutes << " minutes. Choosing another bay moves the hold.</p>"
                 << "<div class=\"inline-form\"><label for=\"plate\">Vehicle</label>"
                 << "<select id=\"plate\" name=\"plate\">"
                 << selectOptions(vehicleOptions) << "</select><select name=\"lot\" aria-label=\"Lot\">"
                 << selectOptions(lotOptions) << "</select><button class=\"btn\">Hold the nearest spot</button></div>";
        }
        html << "</section>";
    }

    MapControls controls;
    controls.choosableLots = model.choosableLots;
    html << "<div data-refresh-url=\"/parking/live"
         << (model.routePlate.empty() ? "" : "?plate=" + esc(model.routePlate)) << "\">"
         << lotsFragment(model.lots, model.routePlate, controls) << "</div>";
    if (canHold) {
        html << "</form>";
    }
    html << mapLegend(!model.choosableLots.empty());
    return html.str();
}

}  // namespace scp::views
