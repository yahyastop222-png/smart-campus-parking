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

    // data-spot is what app.js follows from one refresh to the next. It does not
    // depend on the wording of the title, which the Arabic mode translates.
    std::ostringstream html;
    html << "<div class=\"" << classes << "\" data-spot=\"" << esc(spot.spotCode()) << "\" title=\"" << esc(label)
         << "\">" << inside << "<span>" << esc(spot.spotCode()) << "</span>";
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
        const bool lotChoosable =
            available > 0 && std::find(controls.choosableLots.begin(), controls.choosableLots.end(), lot.id()) !=
                                 controls.choosableLots.end();
        html << "<section class=\"lot\" data-lot=\"" << lot.id() << "\"><div class=\"lot-head\"><h3>" << esc(lot.name())
             << "</h3><span class=\"lot-free" << (available == 0 ? " full" : "") << "\" data-free=\"" << available
             << "\">" << (available == 0 ? "Full" : std::to_string(available) + " free")
             << "</span></div><p class=\"lot-meta\">" << esc(toLabel(lot.zone())) << " zone, capacity "
             << lot.totalCapacity() << ", " << lot.occupiedCount() << " parked, " << lot.reservedCount()
             << " held</p><div class=\"bays\">";
        for (const ParkingSpot& spot : lot.spots()) {
            html << bay(spot, highlightPlate, controls.cameraControls, lotChoosable && spot.isAvailable());
        }
        html << "</div></section>";
    }
    html << "</div>";
    return html.str();
}

// ---------------------------------------------------------------------------
// The way to one bay (UC-03 step 5, "Guide me to my bay" and "Find my car")
// ---------------------------------------------------------------------------

namespace {

// Sizes of the drawing, in SVG units. The lot is drawn the way directionsTo()
// describes it: the entrance at the top left, a main lane down the left side,
// and rows of bays that open onto a lane of their own.
const int kGuideBayWidth = 54;
const int kGuideBayHeight = 62;
const int kGuideLaneHeight = 40;
const int kGuideMainLaneWidth = 66;
const int kGuideTop = 44;
const int kGuidePadding = 12;

}  // namespace

std::string bayGuide(const ParkingLot& lot, Id spotId, const std::string& plate) {
    const ParkingSpot* target = nullptr;
    for (const ParkingSpot& spot : lot.spots()) {
        if (spot.id() == spotId) {
            target = &spot;
        }
    }
    if (target == nullptr) {
        return "";
    }
    const int perRow = ParkingLot::spotsPerRow();
    const int rowCount = (static_cast<int>(lot.spots().size()) + perRow - 1) / perRow;
    const int targetRow = target->position() / perRow;
    const int targetColumn = target->position() % perRow;
    const int width = kGuideMainLaneWidth + perRow * kGuideBayWidth + kGuidePadding;
    const int height = kGuideTop + rowCount * (kGuideBayHeight + kGuideLaneHeight) + kGuidePadding;

    const auto rowTop = [](int row) { return kGuideTop + row * (kGuideBayHeight + kGuideLaneHeight); };
    const auto bayLeft = [](int column) { return kGuideMainLaneWidth + column * kGuideBayWidth; };

    // The route: in at the entrance, down the main lane, along the row's lane, into the bay.
    const int laneX = kGuideMainLaneWidth / 2;
    const int laneY = rowTop(targetRow) + kGuideBayHeight + kGuideLaneHeight / 2;
    const int bayX = bayLeft(targetColumn) + kGuideBayWidth / 2;
    const int bayY = rowTop(targetRow) + kGuideBayHeight / 2;
    std::ostringstream route;
    route << "M" << laneX << " 14V" << laneY << "H" << bayX << "V" << bayY;

    std::ostringstream svg;
    svg << "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 " << width << " " << height
        << "\" role=\"img\" aria-label=\"Drawing of " << esc(lot.name()) << " with the way to bay "
        << esc(target->spotCode()) << "\"><rect class=\"g-ground\" width=\"" << width << "\" height=\"" << height
        << "\" rx=\"8\"/>"
        // The entrance: a short barrier arm across the top of the main lane.
        << "<rect class=\"g-gate\" x=\"8\" y=\"8\" width=\"" << (kGuideMainLaneWidth - 16)
        << "\" height=\"6\" rx=\"2\"/><text class=\"g-label\" x=\"" << (kGuideMainLaneWidth + 4)
        << "\" y=\"17\">Entrance</text>";
    for (int row = 0; row < rowCount; ++row) {
        svg << "<text class=\"g-row\" x=\"" << (width - kGuidePadding) << "\" y=\""
            << (rowTop(row) + kGuideBayHeight + kGuideLaneHeight / 2 + 4) << "\" text-anchor=\"end\">Row " << (row + 1)
            << "</text>";
    }
    for (const ParkingSpot& spot : lot.spots()) {
        const int left = bayLeft(spot.position() % perRow);
        const int top = rowTop(spot.position() / perRow);
        const bool isTarget = spot.id() == spotId;
        if (isTarget) {
            svg << "<rect class=\"g-target\" x=\"" << (left + 3) << "\" y=\"" << (top + 3) << "\" width=\""
                << (kGuideBayWidth - 6) << "\" height=\"" << (kGuideBayHeight - 3) << "\" rx=\"3\"/>";
        } else if (spot.status() == SpotStatus::Occupied) {
            svg << "<rect class=\"g-car\" x=\"" << (left + 13) << "\" y=\"" << (top + 8) << "\" width=\""
                << (kGuideBayWidth - 26) << "\" height=\"" << (kGuideBayHeight - 24) << "\" rx=\"6\"/>";
        }
        // Painted lines: the back and both sides of the bay; the front is open to the lane.
        svg << "<path class=\"g-line\" d=\"M" << left << " " << (top + kGuideBayHeight) << "V" << top << "h"
            << kGuideBayWidth << "v" << kGuideBayHeight << "\"/><text class=\"" << (isTarget ? "g-code mine" : "g-code")
            << "\" x=\"" << (left + kGuideBayWidth / 2) << "\" y=\"" << (top + kGuideBayHeight - 5)
            << "\" text-anchor=\"middle\">" << esc(spot.spotCode()) << "</text>";
    }
    svg << "<path class=\"g-route-base\" pathLength=\"1\" d=\"" << route.str() << "\"/>"
        << "<path class=\"g-route\" d=\"" << route.str() << "\"/>"
        << "<circle class=\"g-pin\" cx=\"" << bayX << "\" cy=\"" << bayY
        << "\" r=\"7\"/>"
        // The small car that drives the route (style.css moves it along the same path).
        << "<g class=\"g-mover\" style=\"offset-path:path('" << route.str()
        << "')\"><rect x=\"-11\" y=\"-7\" width=\"22\" height=\"14\" rx=\"4\"/><rect class=\"g-glass\" x=\"1\" "
           "y=\"-5\" width=\"5\" height=\"10\" rx=\"1.5\"/></g></svg>";

    std::ostringstream html;
    html << "<div class=\"guide\"><div class=\"guide-map\">" << svg.str() << "</div><div class=\"guide-text\">"
         << "<div class=\"guide-signs\"><span><b>" << esc(target->spotCode()) << "</b><small>Bay</small></span>"
         << "<span><b>" << (targetRow + 1) << "</b><small>Row</small></span><span><b>" << (targetColumn + 1)
         << "</b><small>Place in the row</small></span></div>";
    if (!plate.empty()) {
        html << "<p class=\"guide-for\">" << plateBadge(plate) << " <span>" << esc(lot.name()) << "</span></p>";
    }
    html << "<ol class=\"guide-steps\"><li>Drive in through the entrance, at the top left of the drawing.</li>"
         << "<li>Follow the main lane to row " << (targetRow + 1) << ".</li><li>Turn into the row. Bay "
         << esc(target->spotCode()) << " is place number " << (targetColumn + 1)
         << " from the main lane.</li></ol></div></div>";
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
        for (const ParkingLot& lot : model.lots) {
            if (lot.id() == model.route->lotId) {
                html << "<section class=\"panel\"><h2>The way to your bay</h2>"
                     << bayGuide(lot, model.route->spotId, model.routePlate) << "</section>";
            }
        }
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
                 << "<select id=\"plate\" name=\"plate\">" << selectOptions(vehicleOptions)
                 << "</select><select name=\"lot\" aria-label=\"Lot\">" << selectOptions(lotOptions)
                 << "</select><button class=\"btn\">Hold the nearest spot</button></div>";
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
