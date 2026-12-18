#include <algorithm>
#include <sstream>

#include "common/TimeUtil.h"
#include "views/Components.h"
#include "views/Views.h"

namespace scp::views {

namespace {

/// One painted bay. Its look depends only on the spot's status.
std::string bay(const ParkingSpot& spot, const std::string& highlightPlate, bool cameraControls) {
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
    }
    html << "</div>";
    return html.str();
}

}  // namespace

std::string lotsFragment(const std::vector<ParkingLot>& lots, const std::string& highlightPlate, bool cameraControls) {
    std::ostringstream html;
    html << "<div class=\"lots\">";
    for (const ParkingLot& lot : lots) {
        const int available = lot.availableSpotsCount();
        html << "<section class=\"lot\"><div class=\"lot-head\"><h3>" << esc(lot.name())
             << "</h3><span class=\"lot-free" << (available == 0 ? " full" : "") << "\">"
             << (available == 0 ? "Full" : std::to_string(available) + " free") << "</span></div><p class=\"lot-meta\">"
             << esc(toLabel(lot.zone())) << " zone, capacity " << lot.totalCapacity() << ", " << lot.occupiedCount()
             << " parked, " << lot.reservedCount() << " held</p><div class=\"bays\">";
        for (const ParkingSpot& spot : lot.spots()) {
            html << bay(spot, highlightPlate, cameraControls);
        }
        html << "</div></section>";
    }
    html << "</div>";
    return html.str();
}

std::string parkingPage(const ParkingPageModel& model) {
    std::ostringstream html;
    html << pageHead("Parking map", "Live occupancy of every lot. The map refreshes by itself every 2 seconds.");

    if (model.route.has_value()) {
        html << "<div class=\"route\"><strong>Spot " << esc(model.route->spotCode) << " is held for "
             << esc(model.routePlate) << "</strong><br>" << esc(model.route->directions) << " The hold lasts until "
             << esc(formatDateTime(model.route->heldUntil)) << ".</div>";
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
            html << "<p>The nearest free spot in a lot your permit covers is held for you for a few minutes.</p>"
                 << "<form method=\"post\" action=\"/parking/navigate\" class=\"inline-form\"><select name=\"lot\" "
                    "aria-label=\"Lot\">"
                 << selectOptions(lotOptions) << "</select><select name=\"plate\" aria-label=\"Vehicle\">"
                 << selectOptions(vehicleOptions)
                 << "</select><button class=\"btn\">Hold the nearest spot</button></form>";
        }
        html << "</section>";
    }

    html << "<div data-refresh-url=\"/parking/live"
         << (model.routePlate.empty() ? "" : "?plate=" + esc(model.routePlate)) << "\">"
         << lotsFragment(model.lots, model.routePlate, false) << "</div>"
         << "<p class=\"legend\"><span><i></i>Free</span><span><i class=\"l-occupied\"></i>Parked car</span>"
         << "<span><i class=\"l-reserved\"></i>Held for a driver</span><span><i class=\"l-out\"></i>Closed for "
            "maintenance</span>"
         << "<span><i class=\"l-accessible\"></i>Accessible bay</span></p>";
    return html.str();
}

}  // namespace scp::views
