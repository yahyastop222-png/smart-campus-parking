#include <algorithm>
#include <sstream>

#include "common/TimeUtil.h"
#include "views/Components.h"
#include "views/Views.h"

namespace scp::views {

namespace {

std::string gateOptions(const std::vector<Gate>& gates, Id selected) {
    std::vector<std::pair<std::string, std::string>> options;
    for (const Gate& gate : gates) {
        options.emplace_back(std::to_string(gate.id()), gate.name() + (gate.isOnline() ? "" : " - OFFLINE"));
    }
    return selectOptions(options, std::to_string(selected));
}

std::string directionChoice(const std::string& selected) {
    return selectOptions({{"ENTRY", "Entering"}, {"EXIT", "Leaving"}}, selected);
}

/// The gate's display board and barrier arm for one decision.
std::string gateStage(const GatePageModel& model) {
    std::ostringstream html;
    html << "<div class=\"gate-stage\">";
    // The strip under the display is a side view of the gate: the plate camera
    // on its pole, the barrier, and the car. style.css plays the scene from the
    // classes set here; nothing in it decides anything.
    const std::string camera = "<span class=\"cam\"></span><span class=\"beam\"></span>";
    if (!model.decision.has_value()) {
        html << "<div class=\"display waiting\"><h2>Waiting for a vehicle</h2><p>Use one of the forms below to send a "
             << "vehicle to a gate or to scan a QR code.</p></div>"
             << "<div class=\"barrier idle\">" << camera
             << "<span class=\"post\"></span><span class=\"arm\"></span><span "
                "class=\"state\">Barrier closed</span></div></div>";
        return html.str();
    }

    const GateDecision& decision = *model.decision;
    std::string tone = "denied";
    std::string headline = "Access denied";
    switch (decision.outcome) {
        case GateOutcome::Allowed:
            tone = "allowed";
            headline = decision.direction == GateDirection::Entry ? "Access granted" : "Exit granted";
            break;
        case GateOutcome::Denied:
            headline = decision.direction == GateDirection::Entry ? "Access denied" : "Exit denied";
            break;
        case GateOutcome::QrRequired:
            tone = "waiting";
            headline = "Scan your QR code";
            break;
        case GateOutcome::PaymentRequired:
            tone = "waiting";
            headline = "Parking fee due";
            break;
    }

    const bool byQr = decision.method == ValidationMethod::QrCode;
    html << "<div class=\"display " << tone << "\"><p class=\"checking\" aria-hidden=\"true\">"
         << (byQr ? "Reading the code" : "Reading the plate") << "</p><h2>" << headline << "</h2>";
    if (!decision.plate.empty() || !decision.holderName.empty()) {
        html << "<p>" << (decision.plate.empty() ? "" : plateBadge(decision.plate) + " ") << esc(decision.holderName)
             << "</p>";
    }
    if (!decision.reason.empty()) {
        html << "<p>" << esc(decision.reason) << "</p>";
    }
    if (!decision.directions.empty()) {
        html << "<p><strong>" << esc(decision.directions) << "</strong></p>";
    }
    if (decision.barrierFault) {
        html << "<p>The barrier did not respond. Security has been alerted for a manual override.</p>";
    }
    html << "<p class=\"timing\">" << esc(decision.gateName) << ", " << esc(toLabel(decision.method)) << ". Decided in "
         << decision.elapsedMs << " ms (limit 2,000 ms)" << (decision.withinTimeLimit ? "." : ", over the limit.")
         << (decision.offlineMode ? " Gate offline." : "") << "</p></div>";

    // What the car does: drives on once the arm is up, backs away after a
    // refusal, and otherwise waits at the arm (QR needed, fee due, barrier fault).
    const char* carMove = decision.barrierOpened ? " go" : decision.outcome == GateOutcome::Denied ? " back" : " wait";
    html << "<div class=\"barrier" << (decision.barrierOpened ? " open" : "") << carMove
         << (decision.direction == GateDirection::Exit ? " leaving" : "") << (byQr ? " by-qr" : "") << "\">" << camera
         << "<span class=\"scene-car\"><i>" << esc(decision.plate.empty() ? "QR" : decision.plate) << "</i></span>"
         << "<span class=\"post\"></span><span class=\"arm\"></span><span class=\"state\">"
         << (decision.barrierOpened ? "Barrier raised" : "Barrier closed") << "</span></div></div>";

    // UC-03 step 5: the way to the bay that was held at the gate.
    if (decision.spot.has_value() && model.guideLot.has_value()) {
        html << "<details class=\"guide-reveal\"><summary><span class=\"btn paint\">Guide me to my bay</span>"
             << "<span class=\"muted small\">Bay " << esc(decision.spot->spotCode) << " is held until "
             << esc(formatDateTime(decision.spot->heldUntil)) << "</span></summary>"
             << bayGuide(*model.guideLot, decision.spot->spotId, decision.plate) << "</details>";
    }
    return html.str();
}

}  // namespace

// ---------------------------------------------------------------------------
// Visitor portal (UC-05)
// ---------------------------------------------------------------------------

std::string visitorPortalPage(const VisitorPortalModel& model) {
    std::ostringstream html;
    html << pageHead("Visitor pass", "Visiting the campus? Get a one-time QR pass. No account is needed.")
         << "<div class=\"split\"><section class=\"panel\"><h2>Request a pass</h2>";
    if (model.spacesAvailable == 0) {
        html << "<p class=\"note warn\">Visitor parking is full at the moment. You can still fill in the form "
                "later.</p>";
    }
    html << "<form method=\"post\" action=\"/visitor/passes\" class=\"stack\">"
         << "<div class=\"field\"><label for=\"name\">Your name</label><input type=\"text\" id=\"name\" name=\"name\" "
            "value=\""
         << esc(model.name) << "\" required></div>"
         << "<div class=\"field\"><label for=\"contact\">Phone number or e-mail</label><input type=\"text\" "
            "id=\"contact\" name=\"contact\" value=\""
         << esc(model.contact) << "\" required><p class=\"hint\">Where the pass is sent.</p></div>"
         << "<div class=\"row\"><div class=\"field\"><label for=\"plate\">Licence plate</label><input type=\"text\" "
            "id=\"plate\" name=\"plate\" value=\""
         << esc(model.plate) << "\" required placeholder=\"VIS 100\"></div>"
         << "<div class=\"field\"><label for=\"visit\">Visit date and time</label><input type=\"datetime-local\" "
            "id=\"visit\" name=\"visit\" value=\""
         << esc(model.visitTime) << "\" required></div></div>"
         << "<div class=\"field\"><label for=\"host\">Host's university e-mail (optional)</label><input type=\"email\" "
            "id=\"host\" name=\"host\" value=\""
         << esc(model.hostEmail)
         << "\"><p class=\"hint\">A faculty or staff host can choose to cover your parking fee.</p></div>"
         << "<div><button class=\"btn\">Get my pass</button></div></form></section>";

    html << "<section class=\"panel quiet\"><h2>How it works</h2><ol style=\"margin:0;padding-left:1.2rem\">"
         << "<li>Scan the QR code at the visitor gate when you arrive.</li>"
         << "<li>Park in Visitor Lot C. The screen shows you the nearest free spot.</li>"
         << "<li>Scan the same code when you leave and pay for the time you parked.</li></ol>"
         << "<dl class=\"facts\" style=\"margin-top:1rem\"><dt>Rate</dt><dd>" << esc(model.hourlyRate.format())
         << " per hour, charged by the minute</dd><dt>Free period</dt><dd>First " << model.graceMinutes
         << " minutes</dd><dt>Spaces free now</dt><dd>" << model.spacesAvailable << "</dd></dl></section></div>";
    return html.str();
}

std::string visitorPassPage(const VisitorPass& pass, const std::optional<ExitQuote>& quote,
                            const VisitorSpotPicker& picker) {
    std::ostringstream html;
    html << pageHead("Your visitor pass", "Keep this page open on your phone, or save the link.")
         << "<section class=\"panel\"><div class=\"pass\">" << qrPanel(pass.qrCodeData()) << "<div><dl class=\"facts\">"
         << "<dt>Status</dt><dd>" << statusChip(pass.status()) << "</dd><dt>Visitor</dt><dd>" << esc(pass.visitorName())
         << "</dd><dt>Vehicle</dt><dd>" << plateBadge(pass.visitorPlate()) << "</dd><dt>Visit</dt><dd>"
         << dateTime(pass.visitTime()) << "</dd><dt>Use before</dt><dd>" << dateTime(pass.expiryDate()) << "</dd>";
    if (pass.entryTime().has_value()) {
        html << "<dt>Entered</dt><dd>" << dateTime(*pass.entryTime()) << "</dd>";
    }
    if (pass.status() == VisitorPassStatus::Closed && pass.exitTime().has_value()) {
        html << "<dt>Left</dt><dd>" << dateTime(*pass.exitTime()) << "</dd><dt>Fee paid</dt><dd>"
             << esc(pass.calculatedFee().format()) << "</dd>";
    }
    if (pass.isHostSponsored()) {
        html << "<dt>Parking fee</dt><dd>" << chip("Covered by your host", "ok") << "</dd>";
    }
    html << "</dl>";

    switch (pass.status()) {
        case VisitorPassStatus::Issued:
            html << "<p class=\"note\">Scan this code at the visitor gate to enter. It works once.</p>"
                 << "<div class=\"actions-row\"><a class=\"btn secondary\" "
                    "href=\"/gate?direction=ENTRY&amp;zone=VISITOR&amp;qr="
                 << esc(pass.qrCodeData()) << "\">Try it at the simulated gate</a></div>";
            break;
        case VisitorPassStatus::Inside:
            if (quote.has_value()) {
                html << "<p class=\"note\">If you left now you would pay <strong>" << esc(quote->fee.format())
                     << "</strong> (" << esc(quote->explanation) << ").</p>";
            }
            html << "<div class=\"actions-row\"><a class=\"btn secondary\" "
                    "href=\"/gate?direction=EXIT&amp;zone=VISITOR&amp;qr="
                 << esc(pass.qrCodeData()) << "\">Leave through the simulated gate</a></div>";
            break;
        case VisitorPassStatus::Closed:
            html
                << "<p class=\"note\">This pass has been used and cannot be scanned again. Thank you for visiting.</p>";
            break;
        case VisitorPassStatus::Expired:
            html << "<p class=\"note warn\">This pass expired before it was used. <a href=\"/visitor\">Request a new "
                    "pass</a>.</p>";
            break;
    }
    html << "</div></div></section>";

    // The visitor chooses where to park, like a member on the parking map. The
    // map sits inside the form so a click on a free bay sends that bay.
    if (!picker.lots.empty()) {
        std::vector<std::pair<std::string, std::string>> lotOptions;
        MapControls controls;
        for (const ParkingLot& lot : picker.lots) {
            lotOptions.emplace_back(std::to_string(lot.id()),
                                    lot.name() + " (" + std::to_string(lot.availableSpotsCount()) + " free)");
            controls.choosableLots.push_back(lot.id());
        }
        html << "<form method=\"post\" action=\"/visitor/passes/" << esc(pass.qrCodeData())
             << "/spot\"><section class=\"panel\"><h2>Choose where to park</h2>"
             << "<p>Click a free bay with a dashed yellow outline to hold it for " << plateBadge(pass.visitorPlate())
             << ", or let us hold the free bay nearest the gate. The bay is held for " << picker.holdMinutes
             << " minutes. Choosing another bay moves the hold.</p><div class=\"inline-form\">";
        if (lotOptions.size() > 1) {
            html << "<select name=\"lot\" aria-label=\"Lot\">" << selectOptions(lotOptions) << "</select>";
        } else {
            html << hiddenField("lot", lotOptions.front().first);
        }
        html << "<button class=\"btn\">Hold the nearest spot</button></div></section>"
             << "<div data-refresh-url=\"/visitor/passes/" << esc(pass.qrCodeData()) << "/live\">"
             << lotsFragment(picker.lots, pass.visitorPlate(), controls) << "</div></form>" << mapLegend(true);
    }
    return html.str();
}

// ---------------------------------------------------------------------------
// Gate simulator (UC-03, UC-06)
// ---------------------------------------------------------------------------

std::string gatePage(const GatePageModel& model) {
    std::ostringstream html;
    html << pageHead("Gate",
                     "This page stands in for the gate hardware: the plate camera, the QR scanner, the display and the "
                     "barrier.")
         << gateStage(model);

    // A visitor who owes a fee pays here, on the (simulated) provider page, before the barrier opens.
    if (model.decision.has_value() && model.decision->outcome == GateOutcome::PaymentRequired &&
        model.decision->exitQuote.has_value()) {
        html << "<section class=\"panel\"><h2>Pay to exit</h2>"
             << gatewayPanel("/gate/qr",
                             {{"gate", std::to_string(model.decision->gateId)},
                              {"direction", "EXIT"},
                              {"qr", model.decision->qrToken}},
                             model.decision->exitQuote->fee)
             << "</section>";
    }
    if (model.decision.has_value() && !model.decision->securityAlerts.empty()) {
        html << "<section class=\"panel\"><h2>Sent to Security Officers</h2><ul class=\"alert-list\">";
        for (const std::string& alert : model.decision->securityAlerts) {
            html << "<li>" << esc(alert) << "</li>";
        }
        html << "</ul></section>";
    }

    html << "<div class=\"columns\"><section class=\"panel\"><h2>A vehicle reaches the gate</h2>"
         << "<form method=\"post\" action=\"/gate/vehicle\" class=\"stack\"><div class=\"row\">"
         << "<div class=\"field\"><label for=\"gate1\">Gate</label><select id=\"gate1\" name=\"gate\">"
         << gateOptions(model.gates, model.selectedGateId) << "</select></div>"
         << "<div class=\"field\"><label for=\"dir1\">Direction</label><select id=\"dir1\" name=\"direction\">"
         << directionChoice(model.direction) << "</select></div></div>"
         << "<div class=\"field\"><label for=\"plate\">Plate on the car</label><input type=\"text\" id=\"plate\" "
            "name=\"plate\" value=\""
         << esc(model.plate) << "\" placeholder=\"ABC 1234\"></div>"
         << "<label class=\"choice\"><input type=\"checkbox\" name=\"unreadable\" value=\"1\""
         << (model.plateReadable ? "" : " checked")
         << "><span>The plate is covered in mud or hidden by rain, so the camera cannot read it</span></label>"
         << "<div class=\"row\"><div class=\"field\"><label for=\"color\">Colour the AI camera sees</label><input "
            "type=\"text\" id=\"color\" name=\"color\" value=\""
         << esc(model.color) << "\" placeholder=\"optional\"></div>"
         << "<div class=\"field\"><label for=\"model\">Model the AI camera sees</label><input type=\"text\" "
            "id=\"model\" name=\"model\" value=\""
         << esc(model.model) << "\" placeholder=\"optional\"></div></div>"
         << "<div><button class=\"btn\">Send vehicle to the gate</button></div></form></section>";

    html << "<section class=\"panel\"><h2>A QR code is scanned</h2>"
         << "<form method=\"post\" action=\"/gate/qr\" class=\"stack\"><div class=\"row\">"
         << "<div class=\"field\"><label for=\"gate2\">Gate</label><select id=\"gate2\" name=\"gate\">"
         << gateOptions(model.gates, model.selectedGateId) << "</select></div>"
         << "<div class=\"field\"><label for=\"dir2\">Direction</label><select id=\"dir2\" name=\"direction\">"
         << directionChoice(model.direction) << "</select></div></div>"
         << "<div class=\"field\"><label for=\"qr\">Code</label><input type=\"text\" id=\"qr\" name=\"qr\" value=\""
         << esc(model.qrToken)
         << "\" placeholder=\"DP-... or VP-...\"><p class=\"hint\">Paste the code shown under a permit's "
         << "or visitor pass's QR image. A member's permit code is the fallback for an unreadable plate.</p></div>"
         << "<div><button class=\"btn\">Scan code</button></div></form></section></div>";

    html << "<section class=\"panel quiet\"><h2>Latest gate events</h2>";
    if (model.recentLogs.empty()) {
        html << emptyState("No gate events yet.");
    } else {
        html << "<div "
                "class=\"table-wrap\"><table><thead><tr><th>Time</th><th>Gate</th><th>Plate</th><th>Direction</"
                "th><th>Checked by</th><th>Result</th><th>Left at</th></tr></thead><tbody>";
        for (const AccessLog& log : model.recentLogs) {
            html << "<tr><td>" << dateTime(log.entryTimestamp()) << "</td><td>"
                 << esc(nameOf(model.gateNames, log.gateId())) << "</td><td>" << plateBadge(log.plateNumber())
                 << "</td><td>" << esc(toLabel(log.direction())) << "</td><td>" << esc(toLabel(log.validationMethod()))
                 << "</td><td>" << (log.wasGranted() ? chip("Granted", "ok") : chip("Denied", "bad"))
                 << (log.note().empty() ? "" : "<br><span class=\"muted small\">" + esc(log.note()) + "</span>")
                 << "</td><td>" << (log.exitTimestamp().has_value() ? dateTime(*log.exitTimestamp()) : "")
                 << "</td></tr>";
        }
        html << "</tbody></table></div>";
    }
    html << "</section>";
    return html.str();
}

// ---------------------------------------------------------------------------
// Cameras, clock and devices
// ---------------------------------------------------------------------------

std::string simulatorPage(const SimulatorPageModel& model) {
    std::ostringstream html;
    html << pageHead("Cameras, clock and devices",
                     "Controls for everything a prototype cannot include: the parking cameras, the passage of time, "
                     "network outages and hardware faults.");

    html << "<section class=\"panel\"><h2>Parking cameras</h2><p>Select a bay to make the camera report that a car "
         << "arrived there, or that the parked car left. The <a href=\"/parking\">parking map</a> follows within "
            "seconds.</p>"
         << lotsFragment(model.lots, "", MapControls{true, {}}) << "</section>";

    html << "<div class=\"columns\"><section class=\"panel\"><h2>Clock</h2><dl class=\"facts\"><dt>System time</dt><dd>"
         << esc(model.currentTime) << "</dd><dt>Offset</dt><dd>" << esc(model.offsetDescription) << "</dd></dl>"
         << "<p class=\"muted small\" style=\"margin-top:.6rem\">Jump ahead to see time-based rules: a visitor's fee "
            "after "
         << "two hours, a fine becoming overdue after 14 days, access logs purged after 30 days.</p>"
         << "<form method=\"post\" action=\"/simulator/clock\" class=\"actions-row\">"
         << "<button class=\"btn secondary\" name=\"advance\" value=\"900\">+15 minutes</button>"
         << "<button class=\"btn secondary\" name=\"advance\" value=\"7200\">+2 hours</button>"
         << "<button class=\"btn secondary\" name=\"advance\" value=\"86400\">+1 day</button>"
         << "<button class=\"btn secondary\" name=\"advance\" value=\"1296000\">+15 days</button>"
         << "<button class=\"btn secondary\" name=\"advance\" value=\"2678400\">+31 days</button>"
         << "<button class=\"btn danger\" name=\"advance\" value=\"reset\">Back to real time</button></form></section>";

    std::ostringstream gatesPanel;
    gatesPanel
        << "<section class=\"panel\"><h2>Gates</h2><div class=\"table-wrap\"><table><thead><tr><th>Gate</th><th>Server "
           "link</th><th>Barrier</th><th>Backup list</th></tr></thead><tbody>";
    for (const Gate& gate : model.gates) {
        const auto fault = model.barrierFaults.find(gate.id());
        const bool faulty = fault != model.barrierFaults.end() && fault->second;
        gatesPanel << "<tr><td>" << esc(gate.name())
                   << "</td><td><form method=\"post\" action=\"/simulator/gates\" class=\"inline-form\">"
                   << hiddenField("gate", std::to_string(gate.id()))
                   << hiddenField("online", gate.isOnline() ? "0" : "1")
                   << (gate.isOnline() ? chip("Online", "ok") : chip("Offline", "bad"))
                   << "<button class=\"btn secondary small\">" << (gate.isOnline() ? "Cut the link" : "Restore")
                   << "</button></form></td><td>"
                   << "<form method=\"post\" action=\"/simulator/barrier\" class=\"inline-form\">"
                   << hiddenField("gate", std::to_string(gate.id())) << hiddenField("fault", faulty ? "0" : "1")
                   << (faulty ? chip("Faulty", "bad") : chip("Working", "ok"))
                   << "<button class=\"btn secondary small\">" << (faulty ? "Repair" : "Break")
                   << "</button></form></td><td class=\"small\">" << gate.offlineAllowList().size()
                   << " plate(s)</td></tr>";
    }
    gatesPanel
        << "</tbody></table></div><p class=\"muted small\" style=\"margin-top:.6rem\">An offline gate can only use its "
        << "backup list of authorised plates. A faulty barrier alerts Security for a manual override.</p></section>";

    html << "<section class=\"panel\"><h2>Payment gateway refunds</h2><form method=\"post\" "
            "action=\"/simulator/gateway\" class=\"inline-form\">"
         << hiddenField("refunds", model.refundsAvailable ? "0" : "1")
         << (model.refundsAvailable ? chip("Responding", "ok") : chip("Not responding", "bad"))
         << "<button class=\"btn secondary small\">" << (model.refundsAvailable ? "Make refunds fail" : "Restore")
         << "</button></form>"
         << "<h2 style=\"margin-top:1.25rem\">Housekeeping</h2><p class=\"small muted\">Purges old access logs, "
            "releases expired spot "
         << "holds, expires permits and unused visitor passes. It also runs by itself about once a minute.</p>"
         << "<form method=\"post\" action=\"/simulator/maintenance\"><button class=\"btn secondary\">Run housekeeping "
            "now</button></form>";
    if (model.lastMaintenance.has_value()) {
        html << "<p class=\"note\">Last run: " << model.lastMaintenance->accessLogsPurged << " access log(s) purged, "
             << model.lastMaintenance->reservationsReleased << " spot hold(s) released, "
             << model.lastMaintenance->permitOwnersUpdated << " member(s) with permit changes, "
             << model.lastMaintenance->visitorPassesExpired << " visitor pass(es) expired.</p>";
    }
    html << "</section></div>" << gatesPanel.str();
    return html.str();
}

}  // namespace scp::views
