#include <algorithm>
#include <cstddef>
#include <sstream>

#include "common/TimeUtil.h"
#include "views/Components.h"
#include "views/Views.h"

namespace scp::views {

namespace {

std::string lotOptions(const std::vector<ParkingLot>& lots, Id selected) {
    std::vector<std::pair<std::string, std::string>> options;
    for (const ParkingLot& lot : lots) {
        options.emplace_back(std::to_string(lot.id()), lot.name());
    }
    return selectOptions(options, std::to_string(selected));
}

std::string zoneOptions(bool includeVisitor) {
    std::vector<std::pair<std::string, std::string>> options;
    for (const ZoneType zone : allValues<ZoneType>()) {
        if (zone != ZoneType::Visitor || includeVisitor) {
            options.emplace_back(toCode(zone), toLabel(zone));
        }
    }
    return selectOptions(options);
}

}  // namespace

// ===========================================================================
// Security officer (UC-07)
// ===========================================================================

std::string securityAlertsFragment(const std::vector<Notification>& alerts) {
    if (alerts.empty()) {
        return emptyState("No alerts. Repeat violators and gate faults appear here as they happen.");
    }
    std::ostringstream html;
    html << "<ul class=\"alert-list\">";
    const std::size_t shown = std::min<std::size_t>(alerts.size(), 8);
    for (std::size_t i = 0; i < shown; ++i) {
        const Notification& alert = alerts[i];
        html << "<li" << (alert.read ? "" : " class=\"unread\"") << "><strong>" << esc(alert.title) << "</strong><br>"
             << esc(alert.body) << "<time>" << esc(formatDateTime(alert.createdAt)) << "</time></li>";
    }
    html << "</ul>";
    return html.str();
}

std::string securityPage(const SecurityPageModel& model) {
    std::ostringstream html;
    html << pageHead("Patrol", "Check a parked vehicle, issue a ticket, and watch for gate alerts.")
         << "<div class=\"split\"><div><section class=\"panel\"><h2>Check a parked vehicle</h2>"
         << "<form method=\"post\" action=\"/security/check\" class=\"inline-form\">"
         << "<input type=\"text\" name=\"plate\" placeholder=\"Plate, e.g. ABC 1234\" aria-label=\"Plate\" required "
            "value=\""
         << esc(model.check.has_value() ? model.check->plate : "") << "\"><select name=\"lot\" aria-label=\"Lot\">"
         << lotOptions(model.lots, model.checkedLotId) << "</select><button class=\"btn\">Check vehicle</button></form>"
         << "<p class=\"muted small\" style=\"margin-top:.5rem\">On the patrol phone this is a camera scan of the "
            "plate.</p>";

    if (model.check.has_value()) {
        const VehicleCheck& check = *model.check;
        html << "<hr style=\"border:0;border-top:1px solid var(--rule);margin:1rem 0\">"
             << plateBadge(check.plate, true) << "<br>" << "<span class=\"verdict "
             << (check.hasValidPass ? "ok" : "bad") << "\">"
             << (check.hasValidPass ? "Valid for " + esc(check.lotName)
                                    : "Invalid: no valid permit or pass for " + esc(check.lotName))
             << "</span><dl class=\"facts\"><dt>Registration</dt><dd>"
             << (check.registered ? esc(check.vehicleDescription) + ", owner " + esc(check.ownerName)
                                  : std::string("Not registered on campus"))
             << "</dd><dt>Open tickets</dt><dd>" << check.outstandingTickets << "</dd></dl>";
        if (!check.passes.empty()) {
            html << "<div class=\"table-wrap\" style=\"margin-top:.75rem\"><table><thead><tr><th>Permit or "
                    "pass</th><th>Status</th><th>For this lot</th></tr></thead><tbody>";
            for (const PassCheckLine& line : check.passes) {
                html << "<tr><td>" << esc(line.title) << "</td><td>" << esc(line.status) << "</td><td>"
                     << (line.valid ? chip("Valid", "ok")
                                    : chip("Not valid", "bad") + " <span class=\"muted small\">" + esc(line.reason) +
                                          "</span>")
                     << "</td></tr>";
            }
            html << "</tbody></table></div>";
        }
        html << "</section>";

        if (!check.hasValidPass) {
            std::vector<std::pair<std::string, std::string>> ruleOptions;
            for (const ViolationRule& rule : model.rules) {
                ruleOptions.emplace_back(rule.code, rule.title + " - " + rule.baseFine.format());
            }
            html
                << "<section class=\"panel\"><h2>Issue a ticket</h2>"
                << "<form method=\"post\" action=\"/security/tickets\" enctype=\"multipart/form-data\" class=\"stack\">"
                << hiddenField("plate", check.plate) << hiddenField("lot", std::to_string(model.checkedLotId))
                << "<div class=\"field\"><label for=\"rule\">Rule violated</label><select id=\"rule\" name=\"rule\">"
                << selectOptions(ruleOptions, "NO_PERMIT")
                << "</select><p class=\"hint\">The fine is taken from the rulebook. "
                << "Earlier offences by the same owner add a surcharge.</p></div>"
                << "<div class=\"field\"><label for=\"notes\">What you observed</label><textarea id=\"notes\" "
                   "name=\"notes\" required></textarea></div>"
                << "<div class=\"field\"><label for=\"photo\">Photo evidence</label><input type=\"file\" id=\"photo\" "
                   "name=\"photo\" accept=\"image/*\">"
                << "<p class=\"hint\">Vehicle, plate and nearby signage.</p></div>"
                << "<div><button class=\"btn\">Issue ticket</button></div></form></section>";
        }
    } else {
        html << "</section>";
    }
    html << "</div><div><section class=\"panel\"><h2>Alerts</h2><div data-refresh-url=\"/security/alerts\">"
         << securityAlertsFragment(model.alerts) << "</div></section>";

    std::vector<std::pair<std::string, std::string>> gateOptions;
    for (const Gate& gate : model.gates) {
        gateOptions.emplace_back(std::to_string(gate.id()), gate.name());
    }
    html << "<section class=\"panel\"><h2>Manual gate override</h2><form method=\"post\" action=\"/security/override\" "
            "class=\"stack\">"
         << "<div class=\"field\"><label for=\"gate\">Gate</label><select id=\"gate\" name=\"gate\">"
         << selectOptions(gateOptions)
         << "</select></div><div class=\"field\"><label for=\"reason\">Reason</label><input type=\"text\" "
            "id=\"reason\" name=\"reason\" required placeholder=\"Barrier motor fault\"></div>"
         << "<div class=\"field\"><label for=\"override-plate\">Plate of the car (optional)</label><input "
            "type=\"text\" id=\"override-plate\" name=\"plate\" placeholder=\"ABC 1234\"><p class=\"hint\">Name the "
            "car when the system still shows it inside although it has left. Its open entry is closed, so it can "
            "enter again.</p></div>"
         << "<div><button class=\"btn secondary\">Open gate by hand</button></div></form>"
         << "<p class=\"muted small\" style=\"margin-top:.5rem\">Every override is written to the audit "
            "trail.</p></section></div></div>";
    return html.str();
}

std::string officerTicketsPage(const std::vector<Violation>& tickets, const NameMap& lotNames) {
    std::ostringstream html;
    html << pageHead("Tickets issued", "Tickets you have written.") << "<section class=\"panel\">";
    if (tickets.empty()) {
        html << emptyState("You have not issued any tickets yet.");
    } else {
        html << "<div "
                "class=\"table-wrap\"><table><thead><tr><th>Ticket</th><th>Issued</th><th>Vehicle</th><th>Lot</"
                "th><th>Rule</th><th class=\"num\">Fine</th><th>Status</th><th>Photos</th></tr></thead><tbody>";
        for (const Violation& ticket : tickets) {
            html << "<tr><td>#" << ticket.id() << "</td><td>" << dateTime(ticket.issuedAt()) << "</td><td>"
                 << plateBadge(ticket.plateNumber()) << "</td><td>" << esc(nameOf(lotNames, ticket.lotId(), "-"))
                 << "</td><td>" << esc(ticket.ruleTitle()) << "<br><span class=\"muted small\">"
                 << esc(ticket.description()) << "</span></td><td class=\"num\">" << esc(ticket.fineAmount().format())
                 << "</td><td>" << statusChip(ticket.status()) << "</td><td>";
            for (const std::string& photo : ticket.evidencePhotos()) {
                html << "<a href=\"/uploads/" << esc(photo) << "\">Open</a> ";
            }
            html << "</td></tr>";
        }
        html << "</tbody></table></div>";
    }
    html << "</section>";
    return html.str();
}

// ===========================================================================
// Parking admin (UC-08 and the review use cases)
// ===========================================================================

std::string adminOverviewPage(const AdminOverviewModel& model) {
    std::ostringstream html;
    html << pageHead("Parking administration") << "<div class=\"figures\">"
         << "<a class=\"figure\" href=\"/admin/permits\"><b>" << model.heldRequests
         << "</b><span>permit requests to review</span></a>" << "<a class=\"figure\" href=\"/admin/appeals\"><b>"
         << model.pendingAppeals << "</b><span>appeals to decide</span></a>" << "<div class=\"figure\"><b>"
         << model.activePermits << "</b><span>active permits</span></div>" << "<div class=\"figure\"><b>"
         << model.openTickets << "</b><span>open tickets</span></div></div>";

    html << "<div class=\"columns\"><section class=\"panel\"><h2>Occupancy now</h2><div "
            "class=\"table-wrap\"><table><thead><tr><th>Lot</th><th>Zone</th><th class=\"num\">Parked</th><th "
            "class=\"num\">Held</th><th class=\"num\">Free</th><th class=\"num\">Capacity</th></tr></thead><tbody>";
    for (const LotAvailability& lot : model.availability) {
        html << "<tr><td>" << esc(lot.name) << "</td><td>" << esc(toLabel(lot.zone)) << "</td><td class=\"num\">"
             << lot.occupied << "</td><td class=\"num\">" << lot.reserved << "</td><td class=\"num\"><strong>"
             << lot.available << "</strong></td><td class=\"num\">" << lot.totalCapacity << "</td></tr>";
    }
    html << "</tbody></table></div></section><section class=\"panel\"><h2>Latest changes</h2>";
    if (model.recentAudit.empty()) {
        html << emptyState("No administrative changes yet.");
    } else {
        html << "<div class=\"table-wrap\"><table><tbody>";
        const std::size_t shown = std::min<std::size_t>(model.recentAudit.size(), 6);
        for (std::size_t i = 0; i < shown; ++i) {
            const AuditLog& entry = model.recentAudit[i];
            html << "<tr><td>" << dateTime(entry.timestamp) << "</td><td><strong>" << esc(entry.action)
                 << "</strong><br><span class=\"muted small\">" << esc(entry.details) << "</span></td></tr>";
        }
        html << "</tbody></table></div>";
    }
    html << "</section></div>";
    return html.str();
}

std::string feesPage(const FeesPageModel& model) {
    std::ostringstream html;
    html << pageHead("Fees and fines",
                     "Change prices for a special event or a new term. A new price takes effect from "
                     "its start time and applies to the next fee that is calculated.");

    html << "<div class=\"columns\"><section class=\"panel\"><h2>Prices in force now</h2><dl "
            "class=\"facts\"><dt>Visitor parking</dt><dd>"
         << esc(model.visitorRateNow.format())
         << " per hour</dd></dl><div class=\"table-wrap\" style=\"margin-top:.75rem\"><table><thead><tr><th>Permit "
            "zone</th>";
    for (const PermitPlan plan : allValues<PermitPlan>()) {
        html << "<th class=\"num\">" << esc(toLabel(plan)) << "</th>";
    }
    html << "</tr></thead><tbody>";
    for (const PermitOffer& offer : model.permitPricesNow) {
        html << "<tr><td>" << esc(toLabel(offer.zone)) << "</td>";
        for (const auto& price : offer.prices) {
            html << "<td class=\"num\">" << esc(price.second.format()) << "</td>";
        }
        html << "</tr>";
    }
    html << "</tbody></table></div></section>";

    std::vector<std::pair<std::string, std::string>> planOptions;
    for (const PermitPlan plan : allValues<PermitPlan>()) {
        planOptions.emplace_back(toCode(plan), toLabel(plan));
    }
    html << "<section class=\"panel\"><h2>Set a new price</h2><form method=\"post\" action=\"/admin/fees\" "
            "class=\"stack\">"
         << "<div class=\"field\"><label for=\"kind\">Price for</label><select id=\"kind\" name=\"kind\">"
         << selectOptions({{"VISITOR_HOURLY", "Visitor parking, per hour"}, {"PERMIT_PRICE", "A permit"}})
         << "</select></div>"
         << "<div class=\"row\"><div class=\"field\"><label for=\"zone\">Permit zone</label><select id=\"zone\" "
            "name=\"zone\">"
         << zoneOptions(false)
         << "</select></div><div class=\"field\"><label for=\"plan\">Permit plan</label><select id=\"plan\" "
            "name=\"plan\">"
         << selectOptions(planOptions, "MONTHLY") << "</select></div></div>"
         << "<p class=\"hint muted small\" style=\"margin:-.4rem 0 0\">Zone and plan are used for permit prices "
            "only.</p>"
         << "<div class=\"field\"><label for=\"amount\">Amount in EGP</label><input type=\"text\" id=\"amount\" "
            "name=\"amount\" required placeholder=\"25\"></div>"
         << "<div class=\"row\"><div class=\"field\"><label for=\"from\">Starts</label><input type=\"datetime-local\" "
            "id=\"from\" name=\"from\" value=\""
         << esc(toDateTimeInputValue(model.now))
         << "\"></div><div class=\"field\"><label for=\"to\">Ends (optional)</label><input type=\"datetime-local\" "
            "id=\"to\" name=\"to\">"
         << "</div></div><div class=\"field\"><label for=\"label\">Label</label><input type=\"text\" id=\"label\" "
            "name=\"label\" placeholder=\"Graduation day\"></div>"
         << "<div><button class=\"btn\">Save price</button></div></form></section>";

    html << "<section class=\"panel\"><h2>Fine rulebook</h2><div "
            "class=\"table-wrap\"><table><thead><tr><th>Rule</th><th>Base fine in EGP</th></tr></thead><tbody>";
    for (const ViolationRule& rule : model.rules) {
        html << "<tr><td>" << esc(rule.title)
             << "</td><td><form method=\"post\" action=\"/admin/rules\" class=\"inline-form\">"
             << hiddenField("code", rule.code) << "<input type=\"text\" name=\"amount\" value=\""
             << esc(rule.baseFine.plain()) << "\" aria-label=\"Fine for " << esc(rule.title)
             << "\" style=\"width:7rem\"><button class=\"btn secondary small\">Save</button></form></td></tr>";
    }
    html << "</tbody></table></div></section></div>";

    html << "<section class=\"panel quiet\"><h2>Price history</h2><div "
            "class=\"table-wrap\"><table><thead><tr><th>Price for</th><th "
            "class=\"num\">Amount</th><th>Starts</th><th>Ends</th><th>Label</th><th></th></tr></thead><tbody>";
    for (const Tariff& tariff : model.tariffs) {
        const std::string what =
            tariff.kind == TariffKind::VisitorHourly
                ? std::string("Visitor parking, per hour")
                : toLabel(tariff.plan.value_or(PermitPlan::Monthly)) + " permit, " + toLabel(tariff.zone) + " zone";
        html << "<tr><td>" << esc(what) << "</td><td class=\"num\">" << esc(tariff.amount.format()) << "</td><td>"
             << dateTime(tariff.effectiveFrom) << "</td><td>"
             << (tariff.effectiveTo.has_value() ? dateTime(*tariff.effectiveTo) : std::string("until replaced"))
             << "</td><td>" << esc(tariff.label) << "</td><td>"
             << (tariff.isEffectiveAt(model.now)
                     ? chip("In its period", "info")
                     : (tariff.effectiveFrom > model.now ? chip("Scheduled", "warn") : chip("Ended", "muted")))
             << "</td></tr>";
    }
    html << "</tbody></table></div></section>";
    return html.str();
}

std::string lotsAdminPage(const std::vector<ParkingLot>& lots) {
    std::ostringstream html;
    html << pageHead("Lots and capacity", "Change how many vehicles a lot may hold, or close a bay for maintenance.");
    for (const ParkingLot& lot : lots) {
        html << "<section class=\"panel\"><h2>" << esc(lot.name()) << "</h2><dl class=\"facts\"><dt>Zone</dt><dd>"
             << esc(toLabel(lot.zone())) << "</dd><dt>Now</dt><dd>" << lot.occupiedCount() << " parked, "
             << lot.reservedCount() << " held, " << lot.availableSpotsCount() << " free, " << lot.outOfServiceCount()
             << " closed</dd></dl>" << "<form method=\"post\" action=\"/admin/lots/" << lot.id()
             << "/capacity\" class=\"inline-form\" style=\"margin:.75rem 0\">" << "<label for=\"cap" << lot.id()
             << "\"><strong>Capacity</strong></label><input type=\"text\" id=\"cap" << lot.id()
             << "\" name=\"capacity\" value=\"" << lot.totalCapacity()
             << "\" style=\"width:6rem\"><button class=\"btn secondary\">Save capacity</button></form>"
             << "<div class=\"table-wrap\"><table><thead><tr><th>Bay</th><th>Status</th><th></th></tr></thead><tbody>";
        for (const ParkingSpot& spot : lot.spots()) {
            const bool canToggle = spot.status() == SpotStatus::Available || spot.status() == SpotStatus::OutOfService;
            if (!canToggle) {
                continue;  // parked or held bays cannot be closed
            }
            const bool closed = spot.status() == SpotStatus::OutOfService;
            html << "<tr><td>" << esc(spot.spotCode()) << "</td><td>"
                 << (closed ? chip("Closed", "bad") : chip("Free", "ok"))
                 << "</td><td class=\"actions\"><form method=\"post\" action=\"/admin/spots\">"
                 << hiddenField("lot", std::to_string(lot.id())) << hiddenField("spot", std::to_string(spot.id()))
                 << hiddenField("out", closed ? "0" : "1") << "<button class=\"btn secondary small\">"
                 << (closed ? "Reopen" : "Close for maintenance") << "</button></form></td></tr>";
        }
        html << "</tbody></table></div></section>";
    }
    return html.str();
}

std::string permitRequestsPage(const std::vector<DigitalPermit>& held, const NameMap& ownerNames) {
    std::ostringstream html;
    html << pageHead("Permit requests",
                     "Requests the system could not approve by itself, usually because the member asked "
                     "for a zone outside their category.")
         << "<section class=\"panel\">";
    if (held.empty()) {
        html << emptyState("No requests are waiting. Requests for a member's own zone are approved automatically.");
    } else {
        html << "<div "
                "class=\"table-wrap\"><table><thead><tr><th>Requested</th><th>Member</th><th>Permit</th><th>Vehicles</"
                "th><th>Why it was held</th><th>Decision</th></tr></thead><tbody>";
        for (const DigitalPermit& permit : held) {
            html << "<tr><td>" << dateTime(permit.requestedAt()) << "</td><td>"
                 << esc(nameOf(ownerNames, permit.ownerId())) << "</td><td>" << esc(permit.passTitle()) << "</td><td>";
            for (const std::string& plate : permit.vehiclePlates()) {
                html << plateBadge(plate) << " ";
            }
            html << "</td><td class=\"small\">" << esc(permit.statusNote())
                 << "</td><td><form method=\"post\" action=\"/admin/permits/" << permit.id()
                 << "/decide\" class=\"inline-form\"><input type=\"text\" name=\"reason\" placeholder=\"Reason, if "
                    "rejecting\" aria-label=\"Reason\">"
                 << "<button class=\"btn go small\" name=\"decision\" value=\"approve\">Approve</button>"
                 << "<button class=\"btn danger small\" name=\"decision\" "
                    "value=\"reject\">Reject</button></form></td></tr>";
        }
        html << "</tbody></table></div>";
    }
    html << "</section>";
    return html.str();
}

std::string appealsPage(const std::vector<AppealRow>& rows) {
    std::ostringstream html;
    html << pageHead("Appeals", "Tickets that members have disputed.");
    if (rows.empty()) {
        html << "<section class=\"panel\">" << emptyState("No appeals are waiting for a decision.") << "</section>";
    }
    for (const AppealRow& row : rows) {
        html << "<section class=\"panel\"><h2>Ticket #" << row.ticket.id() << ": " << esc(row.ticket.ruleTitle())
             << "</h2><div class=\"split\"><dl class=\"facts\">" << "<dt>Member</dt><dd>" << esc(row.appellantName)
             << "</dd><dt>Vehicle</dt><dd>" << plateBadge(row.ticket.plateNumber()) << "</dd><dt>Fine</dt><dd>"
             << esc(row.ticket.fineAmount().format()) << "</dd><dt>Officer's notes</dt><dd>"
             << esc(row.ticket.description()) << "</dd><dt>Officer's photos</dt><dd>";
        if (row.ticket.evidencePhotos().empty()) {
            html << "None";
        }
        for (const std::string& photo : row.ticket.evidencePhotos()) {
            html << "<a href=\"/uploads/" << esc(photo) << "\">Open</a> ";
        }
        html << "</dd><dt>Member's reason</dt><dd>" << esc(row.appeal.reason()) << "</dd><dt>Member's evidence</dt><dd>"
             << (row.appeal.evidenceRef().empty()
                     ? std::string("None")
                     : "<a href=\"/uploads/" + esc(row.appeal.evidenceRef()) + "\">Open file</a>")
             << "</dd><dt>Submitted</dt><dd>" << dateTime(row.appeal.submittedAt()) << "</dd></dl>"
             << "<form method=\"post\" action=\"/admin/appeals/" << row.appeal.id()
             << "/decide\" class=\"stack\"><div class=\"field\"><label for=\"note" << row.appeal.id()
             << "\">Decision note for the member</label><textarea id=\"note" << row.appeal.id()
             << "\" name=\"note\" required></textarea></div><div class=\"actions-row\">"
             << "<button class=\"btn go\" name=\"decision\" value=\"accept\">Accept and waive the fine</button>"
             << "<button class=\"btn danger\" name=\"decision\" value=\"reject\">Reject the "
                "appeal</button></div></form></div></section>";
    }
    return html.str();
}

std::string reportsPage(const SystemReport& report, const std::string& fromValue, const std::string& toValue) {
    const int peak = *std::max_element(report.entriesByHour.begin(), report.entriesByHour.end());
    std::ostringstream html;
    html << pageHead("Reports", "Busy parking times, revenue and enforcement for a period.")
         << "<section class=\"panel\"><form method=\"get\" action=\"/admin/reports\" class=\"inline-form\">"
         << "<label for=\"from\">From</label><input type=\"date\" id=\"from\" name=\"from\" value=\"" << esc(fromValue)
         << "\" style=\"width:auto\"><label for=\"to\">to</label><input type=\"date\" id=\"to\" name=\"to\" value=\""
         << esc(toValue)
         << "\" style=\"width:auto\"><button class=\"btn\">Show report</button><a class=\"btn secondary\" "
            "href=\"/admin/reports.csv?from="
         << esc(fromValue) << "&amp;to=" << esc(toValue) << "\">Download CSV</a></form></section>";

    html << "<div class=\"figures\"><div class=\"figure\"><b>" << report.entriesGranted
         << "</b><span>entries granted</span></div>" << "<div class=\"figure\"><b>" << report.entriesDenied
         << "</b><span>entries denied</span></div>" << "<div class=\"figure\"><b>"
         << (report.busiestHour < 0 ? std::string("-") : std::to_string(report.busiestHour) + ":00")
         << "</b><span>busiest hour</span></div><div class=\"figure\"><b>" << esc(report.netRevenue.format())
         << "</b><span>net revenue</span></div></div>";

    html << "<section class=\"panel\"><h2>Gate entries by hour of day</h2><div class=\"bars\" role=\"img\" "
            "aria-label=\"Entries per hour\">";
    for (const int count : report.entriesByHour) {
        html << "<div style=\"height:" << (peak == 0 ? 0 : count * 100 / peak) << "%\" title=\"" << count
             << " entries\"></div>";
    }
    html << "</div><div class=\"bar-labels\">";
    for (std::size_t hour = 0; hour < report.entriesByHour.size(); ++hour) {
        html << "<span>" << hour << "</span>";
    }
    html << "</div></section>";

    html << "<div class=\"columns\"><section class=\"panel\"><h2>Revenue</h2><div class=\"table-wrap\"><table><tbody>"
         << "<tr><td>Permits</td><td class=\"num\">" << esc(report.permitRevenue.format()) << "</td></tr>"
         << "<tr><td>Visitor parking</td><td class=\"num\">" << esc(report.visitorRevenue.format()) << "</td></tr>"
         << "<tr><td>Fines</td><td class=\"num\">" << esc(report.fineRevenue.format()) << "</td></tr>"
         << "<tr><td>Refunds</td><td class=\"num\">" << (report.refunded.isZero() ? "" : "-")
         << esc(report.refunded.format()) << "</td></tr>"
         << "<tr><td><strong>Net</strong></td><td class=\"num\"><strong>" << esc(report.netRevenue.format())
         << "</strong></td></tr>"
         << "</tbody></table></div></section><section class=\"panel\"><h2>Tickets issued in the period</h2><div "
            "class=\"table-wrap\"><table><tbody>"
         << "<tr><td>Issued</td><td class=\"num\">" << report.ticketsIssued
         << "</td></tr><tr><td>Paid</td><td class=\"num\">" << report.ticketsPaid
         << "</td></tr><tr><td>Unpaid</td><td class=\"num\">" << report.ticketsUnpaid
         << "</td></tr><tr><td>Under appeal</td><td class=\"num\">" << report.ticketsUnderAppeal
         << "</td></tr><tr><td>Waived</td><td class=\"num\">" << report.ticketsWaived
         << "</td></tr></tbody></table></div></section></div>";
    return html.str();
}

std::string auditPage(const std::vector<AuditLog>& entries) {
    std::ostringstream html;
    html << pageHead("Audit trail", "Who changed what, and when.") << "<section class=\"panel\">";
    if (entries.empty()) {
        html << emptyState("Nothing has been recorded yet.");
    } else {
        html << "<div "
                "class=\"table-wrap\"><table><thead><tr><th>When</th><th>Who</th><th>Action</th><th>Details</th></tr></"
                "thead><tbody>";
        for (const AuditLog& entry : entries) {
            html << "<tr><td>" << dateTime(entry.timestamp) << "</td><td>" << esc(entry.actorName) << "</td><td>"
                 << esc(entry.action) << "</td><td>" << esc(entry.details) << "</td></tr>";
        }
        html << "</tbody></table></div>";
    }
    html << "</section>";
    return html.str();
}

std::string accessLogsPage(const std::vector<AccessLog>& logs, const NameMap& gateNames, int retentionDays) {
    std::ostringstream html;
    html << pageHead("Access logs", "Gate events. Logs older than " + std::to_string(retentionDays) +
                                        " days are deleted automatically unless they are linked to a violation.")
         << "<section class=\"panel\">";
    if (logs.empty()) {
        html << emptyState("No gate events have been recorded.");
    } else {
        html << "<div "
                "class=\"table-wrap\"><table><thead><tr><th>Time</th><th>Gate</th><th>Plate</th><th>Direction</"
                "th><th>Checked by</th><th>Result</th><th>Left at</th><th>Retention</th></tr></thead><tbody>";
        for (const AccessLog& log : logs) {
            html << "<tr><td>" << dateTime(log.entryTimestamp()) << "</td><td>" << esc(nameOf(gateNames, log.gateId()))
                 << "</td><td>" << plateBadge(log.plateNumber()) << "</td><td>" << esc(toLabel(log.direction()))
                 << "</td><td>" << esc(toLabel(log.validationMethod())) << "</td><td>"
                 << (log.wasGranted() ? chip("Granted", "ok") : chip("Denied", "bad"))
                 << (log.note().empty() ? "" : "<br><span class=\"muted small\">" + esc(log.note()) + "</span>")
                 << "</td><td>" << (log.exitTimestamp().has_value() ? dateTime(*log.exitTimestamp()) : "")
                 << "</td><td>"
                 << (log.isLinkedToViolation() ? chip("Kept: ticket #" + std::to_string(*log.violationId()), "warn")
                                               : chip(std::to_string(retentionDays) + " days", "muted"))
                 << "</td></tr>";
        }
        html << "</tbody></table></div>";
    }
    html << "</section>";
    return html.str();
}

// ===========================================================================
// Finance officer (cash payments, UC-09 refunds)
// ===========================================================================

std::string cashDeskPage(const std::vector<Payment>& pendingCash, const NameMap& payerNames) {
    std::ostringstream html;
    html << pageHead("Cash desk",
                     "Members who chose to pay in cash. Confirm a payment once you have received the money.")
         << "<section class=\"panel\">";
    if (pendingCash.empty()) {
        html << emptyState("No cash payments are waiting.");
    } else {
        html << "<div "
                "class=\"table-wrap\"><table><thead><tr><th>Requested</th><th>Payment</th><th>Member</th><th>For</"
                "th><th class=\"num\">Amount</th><th></th></tr></thead><tbody>";
        for (const Payment& payment : pendingCash) {
            html << "<tr><td>" << dateTime(payment.createdAt()) << "</td><td>PAY-" << payment.id() << "</td><td>"
                 << esc(nameOf(payerNames, payment.payerId(), "Visitor")) << "</td><td>" << esc(payment.description())
                 << "</td><td class=\"num\"><strong>" << esc(payment.amount().format())
                 << "</strong></td><td class=\"actions\">" << "<form method=\"post\" action=\"/finance/cash/"
                 << payment.id() << "\">"
                 << "<button class=\"btn go small\" name=\"action\" value=\"confirm\">Cash received</button> "
                 << "<button class=\"btn danger small\" name=\"action\" value=\"cancel\">Cancel "
                    "request</button></form></td></tr>";
        }
        html << "</tbody></table></div>";
    }
    html << "</section>";
    return html.str();
}

std::string financePaymentsPage(const std::vector<Payment>& payments, const std::vector<Refund>& refunds,
                                const NameMap& payerNames) {
    std::ostringstream html;
    html << pageHead("Payments and refunds",
                     "Refund a completed payment in full or in part. A justification is required and is audited.")
         << "<section class=\"panel\"><h2>Payments</h2>";
    if (payments.empty()) {
        html << emptyState("No payments have been made yet.");
    } else {
        html << "<div "
                "class=\"table-wrap\"><table><thead><tr><th>Payment</th><th>Date</th><th>Payer</th><th>For</"
                "th><th>Method</th><th>Reference</th><th "
                "class=\"num\">Amount</th><th>Status</th><th>Refund</th></tr></thead><tbody>";
        for (const Payment& payment : payments) {
            html << "<tr><td>PAY-" << payment.id() << "</td><td>" << dateTime(payment.createdAt()) << "</td><td>"
                 << esc(nameOf(payerNames, payment.payerId(), "Visitor")) << "</td><td>" << esc(payment.description())
                 << "</td><td>" << esc(toLabel(payment.method())) << "</td><td class=\"small\">"
                 << esc(payment.gatewayRefId()) << "</td><td class=\"num\">" << esc(payment.amount().format())
                 << "</td><td>" << statusChip(payment.status());
            if (payment.refundedAmount().isPositive()) {
                html << "<br><span class=\"muted small\">" << esc(payment.refundedAmount().format())
                     << " refunded</span>";
            }
            html << "</td><td>";
            if (payment.refundableAmount().isPositive()) {
                html << "<form method=\"post\" action=\"/finance/payments/" << payment.id()
                     << "/refund\" class=\"inline-form\">" << "<input type=\"text\" name=\"amount\" value=\""
                     << esc(payment.refundableAmount().plain())
                     << "\" aria-label=\"Refund amount\" style=\"width:6rem\"><input type=\"text\" name=\"reason\" "
                        "placeholder=\"Justification\" aria-label=\"Justification\">"
                     << "<button class=\"btn secondary small\">Refund</button></form>";
            }
            html << "</td></tr>";
        }
        html << "</tbody></table></div>";
    }
    html << "</section><section class=\"panel quiet\"><h2>Refunds issued</h2>";
    if (refunds.empty()) {
        html << emptyState("No refunds have been issued.");
    } else {
        html << "<div class=\"table-wrap\"><table><thead><tr><th>Date</th><th>Payment</th><th "
                "class=\"num\">Amount</th><th>Reference</th><th>Justification</th></tr></thead><tbody>";
        for (const Refund& refund : refunds) {
            html << "<tr><td>" << dateTime(refund.createdAt) << "</td><td>PAY-" << refund.paymentId
                 << "</td><td class=\"num\">" << esc(refund.amount.format()) << "</td><td class=\"small\">"
                 << esc(refund.reference) << "</td><td>" << esc(refund.reason) << "</td></tr>";
        }
        html << "</tbody></table></div>";
    }
    html << "</section>";
    return html.str();
}

}  // namespace scp::views
