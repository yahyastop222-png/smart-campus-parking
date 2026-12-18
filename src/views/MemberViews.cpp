#include <algorithm>
#include <sstream>

#include "common/TimeUtil.h"
#include "views/Components.h"
#include "views/Views.h"

namespace scp::views {

namespace {

std::string platesOf(const std::vector<std::string>& plates) {
    std::string html;
    for (const std::string& plate : plates) {
        html += plateBadge(plate) + " ";
    }
    return html;
}

int countOpenTickets(const std::vector<Violation>& tickets) {
    return static_cast<int>(
        std::count_if(tickets.begin(), tickets.end(), [](const Violation& t) { return t.isOutstanding(); }));
}

std::string planOptions(const std::vector<std::pair<PermitPlan, Money>>& prices) {
    std::vector<std::pair<std::string, std::string>> options;
    for (const auto& price : prices) {
        options.emplace_back(toCode(price.first), toLabel(price.first) + " - " + price.second.format());
    }
    return selectOptions(options, toCode(PermitPlan::Monthly));
}

/// Plan choices without prices (the price depends on the zone; see the price table).
std::string planNames() {
    std::vector<std::pair<std::string, std::string>> options;
    for (const PermitPlan plan : allValues<PermitPlan>()) {
        options.emplace_back(toCode(plan), toLabel(plan));
    }
    return selectOptions(options, toCode(PermitPlan::Monthly));
}

}  // namespace

// ---------------------------------------------------------------------------
// Overview
// ---------------------------------------------------------------------------

std::string memberOverviewPage(const MemberOverviewModel& model) {
    const int activePermits =
        static_cast<int>(std::count_if(model.permits.begin(), model.permits.end(),
                                       [](const DigitalPermit& p) { return p.status() == PermitStatus::Active; }));
    const int openTickets = countOpenTickets(model.tickets);

    std::ostringstream html;
    html << pageHead("Hello, " + model.firstName, "Your vehicles, permits and tickets at a glance.")
         << "<div class=\"figures\">" << "<a class=\"figure\" href=\"/member/vehicles\"><b>" << model.vehicles.size()
         << "</b><span>registered vehicles</span></a>" << "<a class=\"figure\" href=\"/member/permits\"><b>"
         << activePermits << "</b><span>active permits</span></a>" << "<a class=\"figure\" href=\"/member/tickets\"><b>"
         << openTickets << "</b><span>open tickets</span></a>" << "</div>";

    if (model.vehicles.empty()) {
        html << "<p class=\"note\">Start by <a href=\"/member/vehicles\">registering your vehicle</a>. "
             << "The gate recognises a registered plate automatically once you have a permit.</p>";
    } else if (model.permits.empty()) {
        html << "<p class=\"note\">Your vehicle is registered. <a href=\"/member/permits\">Buy a permit</a> to use the "
                "gates.</p>";
    }
    if (openTickets > 0) {
        html << "<p class=\"note warn\">You have " << openTickets
             << " open ticket(s). Unpaid tickets block permit purchases, and an overdue fine suspends your permit. "
             << "<a href=\"/member/tickets\">Review tickets</a>.</p>";
    }

    html << "<div class=\"columns\"><section class=\"panel\"><h2>Permits</h2>";
    if (model.permits.empty()) {
        html << emptyState("No permits yet.");
    } else {
        html << "<div class=\"table-wrap\"><table><tbody>";
        for (const DigitalPermit& permit : model.permits) {
            html << "<tr><td><a href=\"/member/permits/" << permit.id() << "\">" << esc(permit.passTitle())
                 << "</a></td><td>" << statusChip(permit.status()) << "</td><td class=\"muted small\">"
                 << (permit.status() == PermitStatus::Active ? "until " + esc(formatDate(permit.expiryDate())) : "")
                 << "</td></tr>";
        }
        html << "</tbody></table></div>";
    }
    html << "</section><section class=\"panel\"><h2>Free spaces right now</h2><div class=\"table-wrap\"><table><tbody>";
    for (const LotAvailability& lot : model.availability) {
        html << "<tr><td>" << esc(lot.name) << "</td><td class=\"num\"><strong>" << lot.available << "</strong> of "
             << lot.totalCapacity << "</td></tr>";
    }
    html << "</tbody></table></div><div class=\"actions-row\"><a class=\"btn secondary\" href=\"/parking\">Open the "
            "parking map</a></div></section></div>";

    html << "<section class=\"panel\"><h2>Latest messages</h2>";
    if (model.notifications.empty()) {
        html << emptyState("No messages yet.");
    } else {
        html << "<div class=\"table-wrap\"><table><tbody>";
        const std::size_t shown = std::min<std::size_t>(model.notifications.size(), 5);
        for (std::size_t i = 0; i < shown; ++i) {
            const Notification& notification = model.notifications[i];
            html << "<tr><td>" << dateTime(notification.createdAt) << "</td><td><strong>" << esc(notification.title)
                 << "</strong><br><span class=\"muted\">" << esc(notification.body) << "</span></td></tr>";
        }
        html << "</tbody></table></div>";
    }
    html << "</section>";
    return html.str();
}

// ---------------------------------------------------------------------------
// Vehicles (UC-01)
// ---------------------------------------------------------------------------

namespace {

/// Where a vehicle is right now, for the vehicles table.
std::string whereabouts(const VehicleRow& row) {
    const std::string findLink = "<a class=\"btn secondary small\" href=\"/member/vehicles/" +
                                 esc(row.vehicle.plateNumber()) + "/find\">Find my car</a>";
    if (row.session.has_value()) {
        return chip("On campus", "info") + " <span class=\"muted small\">since " +
               dateTime(row.session->entryTimestamp()) + "</span><br>" + findLink;
    }
    if (row.bay.has_value()) {
        return chip("Bay " + row.bay->spotCode + " held", "warn") + "<br>" + findLink;
    }
    return "<span class=\"muted small\">Not on campus</span>";
}

/// The question asked before a vehicle is removed. It says what else ends with it.
std::string removalQuestion(const VehicleRow& row) {
    std::string question = "Remove vehicle " + row.vehicle.plateNumber() + "?";
    for (const DigitalPermit& permit : row.permitsToEnd) {
        question += " The " + permit.passTitle() + " covers only this car, so it will be ended.";
    }
    if (!row.permitsToEnd.empty()) {
        question += " Time already paid for is not returned automatically: ask the Finance office about a refund.";
    }
    return question + " Tickets written for this car stay on your account.";
}

}  // namespace

std::string vehiclesPage(const std::vector<VehicleRow>& rows, int maxVehicles) {
    std::ostringstream html;
    html << pageHead("Vehicles", "Register each car you drive to campus. You can register up to " +
                                     std::to_string(maxVehicles) + " vehicles.")
         << "<div class=\"split\"><section class=\"panel\"><h2>Registered vehicles</h2>";
    if (rows.empty()) {
        html << emptyState("No vehicles yet. Add your first one with the form.");
    } else {
        html << "<div class=\"table-wrap\"><table><thead><tr><th>Plate</th><th>Model and "
                "colour</th><th>Status and place</th><th></th></tr></thead><tbody>";
        for (const VehicleRow& row : rows) {
            const Vehicle& vehicle = row.vehicle;
            html << "<tr><td>" << plateBadge(vehicle.plateNumber()) << "</td><td>"
                 << "<form method=\"post\" action=\"/member/vehicles/" << esc(vehicle.plateNumber())
                 << "/update\" class=\"inline-form\"><input type=\"text\" name=\"model\" value=\""
                 << esc(vehicle.model())
                 << "\" aria-label=\"Model\" required><input type=\"text\" name=\"color\" value=\""
                 << esc(vehicle.color())
                 << "\" aria-label=\"Colour\" required><button class=\"btn secondary "
                    "small\">Save</button></form></td><td>"
                 << (vehicle.isVerified() ? chip("Verified", "ok") : chip("Awaiting verification", "warn"))
                 << "<div class=\"whereabouts\">" << whereabouts(row) << "</div></td><td class=\"actions\">";
            if (row.session.has_value()) {
                // UC-01: a car that is inside is still being tracked, so it cannot be removed yet.
                html << "<button class=\"btn danger small\" disabled title=\"Drive this car out through a gate "
                        "first, then remove it.\">Remove</button>";
            } else {
                html << "<form method=\"post\" action=\"/member/vehicles/" << esc(vehicle.plateNumber())
                     << "/remove\" data-confirm=\"" << esc(removalQuestion(row))
                     << "\"><button class=\"btn danger small\">Remove</button></form>";
            }
            html << "</td></tr>";
        }
        html << "</tbody></table></div><p class=\"muted small\" style=\"margin-top:.6rem\">Removing a vehicle also "
                "ends a permit that covers only that car. A car that is inside the campus must leave through a "
                "gate before it can be removed.</p>";
    }
    html << "</section>";

    html << "<section class=\"panel\"><h2>Register a vehicle</h2>"
         << "<form method=\"post\" action=\"/member/vehicles\" enctype=\"multipart/form-data\" class=\"stack\">"
         << "<div class=\"field\"><label for=\"plate\">Licence plate</label><input type=\"text\" id=\"plate\" "
            "name=\"plate\" required placeholder=\"ABC 1234\">"
         << "<p class=\"hint\">2 or 3 letters followed by 3 or 4 digits.</p></div>"
         << "<div class=\"row\"><div class=\"field\"><label for=\"model\">Make and model</label><input type=\"text\" "
            "id=\"model\" name=\"model\" required placeholder=\"Toyota Corolla\"></div>"
         << "<div class=\"field\"><label for=\"color\">Colour</label><input type=\"text\" id=\"color\" name=\"color\" "
            "required placeholder=\"Blue\"></div></div>"
         << "<div class=\"field\"><label for=\"document\">Vehicle registration document</label><input type=\"file\" "
            "id=\"document\" name=\"document\" accept=\".pdf,.jpg,.jpeg,.png\">"
         << "<p class=\"hint\">PDF or photo of the registration licence.</p></div>"
         << "<div><button class=\"btn\">Register vehicle</button></div></form></section></div>";
    return html.str();
}

std::string findCarPage(const FindCarModel& model) {
    const VehicleRow& row = model.row;
    const Vehicle& vehicle = row.vehicle;
    std::ostringstream html;
    html << pageHead("Find my car", "Where the system last saw " + vehicle.plateNumber() + " (" + vehicle.model() +
                                        ", " + vehicle.color() + ").");

    html << "<section class=\"panel\"><h2>" << plateBadge(vehicle.plateNumber(), true)
         << "</h2><dl class=\"facts\" "
            "style=\"margin-top:.9rem\"><dt>On campus</dt><dd>";
    if (row.session.has_value()) {
        html << chip("Yes", "ok") << " Entered " << dateTime(row.session->entryTimestamp())
             << (row.gateName.empty() ? "" : " through " + esc(row.gateName));
    } else {
        html << chip("No", "muted") << " The gates have no open entry for this car.";
    }
    html << "</dd><dt>Bay</dt><dd>";
    if (row.bay.has_value() && model.lot.has_value()) {
        html << esc(row.bay->spotCode) << " in " << esc(model.lot->name());
    } else {
        html << "No bay is linked to this car";
    }
    html << "</dd></dl>";
    if (!row.bay.has_value() || !model.lot.has_value()) {
        html << "<p class=\"note\">A bay is linked to a car when the gate holds one for it on the way in, or when "
                "you hold one on the parking map. "
             << (row.session.has_value() ? "This car came in without a held bay, so look for it in the lot of the "
                                           "gate it entered through."
                                         : "Hold a bay on the parking map before you arrive and it will show here.")
             << "</p>";
    }
    html << "<div class=\"actions-row\"><a class=\"btn secondary\" href=\"/member/vehicles\">Back to vehicles</a>"
         << "<a class=\"btn secondary\" href=\"/parking\">Open the parking map</a></div></section>";

    if (row.bay.has_value() && model.lot.has_value()) {
        html << "<section class=\"panel\"><h2>The way to bay " << esc(row.bay->spotCode) << "</h2>"
             << bayGuide(*model.lot, row.bay->spotId, vehicle.plateNumber()) << "</section>";
    }
    return html.str();
}

// ---------------------------------------------------------------------------
// Permits (UC-02)
// ---------------------------------------------------------------------------

std::string permitsPage(const PermitsPageModel& model) {
    std::ostringstream html;
    html << pageHead("Permits", "A permit lets the gate of your zone open automatically for your registered vehicles.")
         << "<section class=\"panel\"><h2>My permits</h2>";
    if (model.permits.empty()) {
        html << emptyState("You have no permits yet.");
    } else {
        html << "<div class=\"table-wrap\"><table><thead><tr><th>Permit</th><th>Vehicles</th><th>Status</th><th>Valid "
                "until</th><th></th></tr></thead><tbody>";
        for (const DigitalPermit& permit : model.permits) {
            const bool running = permit.status() == PermitStatus::Active || permit.status() == PermitStatus::Suspended;
            html << "<tr><td><a href=\"/member/permits/" << permit.id() << "\">" << esc(permit.passTitle())
                 << "</a></td><td>" << platesOf(permit.vehiclePlates()) << "</td><td>" << statusChip(permit.status());
            if (!permit.statusNote().empty()) {
                html << "<br><span class=\"muted small\">" << esc(permit.statusNote()) << "</span>";
            }
            html << "</td><td>"
                 << (running || permit.status() == PermitStatus::Expired ? dateTime(permit.expiryDate()) : "")
                 << "</td><td class=\"actions\">";
            if (permit.amountDue().isPositive()) {
                html << "<a class=\"btn small\" href=\"/pay/permit/" << permit.id() << "\">Pay "
                     << esc(permit.amountDue().format()) << "</a>";
            } else {
                html << "<a class=\"btn secondary small\" href=\"/member/permits/" << permit.id() << "\">Open</a>";
            }
            html << "</td></tr>";
        }
        html << "</tbody></table></div>";
    }
    html << "</section>";

    html << "<div class=\"split\"><section class=\"panel\"><h2>Buy a permit</h2>";
    if (model.vehicles.empty()) {
        html << "<p class=\"note\">Register a vehicle first. <a href=\"/member/vehicles\">Go to Vehicles</a>.</p>";
    } else {
        html << "<form method=\"post\" action=\"/member/permits\" class=\"stack\"><fieldset><legend>Zone</legend>";
        bool first = true;
        for (const PermitOffer& offer : model.offers) {
            html << "<label class=\"choice\"><input type=\"radio\" name=\"zone\" value=\"" << toCode(offer.zone) << "\""
                 << (first ? " checked" : "") << (offer.remainingAllocation == 0 ? " disabled" : "")
                 << "><span><strong>" << esc(toLabel(offer.zone)) << " zone</strong> "
                 << (offer.remainingAllocation == 0
                         ? chip("No permits left", "bad")
                         : (offer.automaticApproval ? chip("Approved automatically", "ok")
                                                    : chip("Needs Parking Admin approval", "warn")))
                 << "</span></label>";
            first = false;
        }
        html << "</fieldset><div class=\"field\"><label for=\"plan\">Plan</label><select id=\"plan\" name=\"plan\">"
             << planNames() << "</select></div>" << "<fieldset><legend>Vehicles covered</legend>";
        for (const Vehicle& vehicle : model.vehicles) {
            html << "<label class=\"choice\"><input type=\"checkbox\" name=\"plate_" << esc(vehicle.plateNumber())
                 << "\" value=\"1\" checked><span>" << plateBadge(vehicle.plateNumber()) << " " << esc(vehicle.color())
                 << " " << esc(vehicle.model()) << "</span></label>";
        }
        html << "</fieldset><div><button class=\"btn\">Request permit</button></div></form>";
    }
    html << "</section><section class=\"panel quiet\"><h2>Prices</h2><div "
            "class=\"table-wrap\"><table><thead><tr><th>Zone</th>";
    for (const PermitPlan plan : allValues<PermitPlan>()) {
        html << "<th class=\"num\">" << esc(toLabel(plan)) << "</th>";
    }
    html << "</tr></thead><tbody>";
    for (const PermitOffer& offer : model.offers) {
        html << "<tr><td>" << esc(toLabel(offer.zone)) << "</td>";
        for (const auto& price : offer.prices) {
            html << "<td class=\"num\">" << esc(price.second.format()) << "</td>";
        }
        html << "</tr>";
    }
    html << "</tbody></table></div><p class=\"muted small\" style=\"margin-top:.75rem\">You are registered as "
         << esc(model.memberCategory)
         << ". A request for another zone goes to the Parking Admin for a decision before you pay.</p></section></div>";
    return html.str();
}

std::string permitDetailPage(const PermitDetailModel& model) {
    const DigitalPermit& permit = model.permit;
    const bool running = permit.status() == PermitStatus::Active || permit.status() == PermitStatus::Suspended;

    std::ostringstream html;
    html << pageHead(permit.passTitle()) << "<section class=\"panel\"><div class=\"pass\">";
    if (permit.status() == PermitStatus::Active) {
        html << qrPanel(permit.qrCodeData());
    } else {
        html << "<div class=\"qr\"><p class=\"muted small\" style=\"margin:0\">The backup QR code appears here once "
                "the permit is active.</p></div>";
    }
    html << "<div><dl class=\"facts\"><dt>Status</dt><dd>" << statusChip(permit.status()) << "</dd>";
    if (!permit.statusNote().empty()) {
        html << "<dt>Note</dt><dd>" << esc(permit.statusNote()) << "</dd>";
    }
    html << "<dt>Zone</dt><dd>" << esc(toLabel(permit.zone())) << "</dd><dt>Plan</dt><dd>"
         << esc(toLabel(permit.plan())) << "</dd>";
    if (running || permit.status() == PermitStatus::Expired) {
        html << "<dt>Valid from</dt><dd>" << dateTime(permit.issueDate()) << "</dd><dt>Valid until</dt><dd>"
             << dateTime(permit.expiryDate()) << "</dd>";
    }
    html << "<dt>Paid so far</dt><dd>" << esc(permit.feePaid().format()) << "</dd><dt>Vehicles</dt><dd>"
         << platesOf(permit.vehiclePlates()) << "</dd></dl>";
    if (permit.status() == PermitStatus::Active) {
        html << "<p class=\"note\">If rain or mud makes your plate unreadable, scan this QR code at the gate "
                "instead.</p>";
    }
    if (model.cashPending) {
        html << "<p class=\"note warn\">A cash payment of " << esc(permit.amountDue().format())
             << " is waiting at the finance office. The permit updates as soon as a Finance Officer confirms it.</p>";
    } else if (permit.amountDue().isPositive()) {
        html << "<div class=\"actions-row\"><a class=\"btn\" href=\"/pay/permit/" << permit.id() << "\">Pay "
             << esc(permit.amountDue().format()) << (permit.isRenewalPending() ? " to renew" : "") << "</a></div>";
    }
    html << "</div></div></section>";

    html << "<div class=\"columns\">";
    if (permit.status() == PermitStatus::Active || permit.status() == PermitStatus::Expired) {
        html << "<section class=\"panel\"><h2>Renew</h2><form method=\"post\" action=\"/member/permits/" << permit.id()
             << "/renew\" class=\"stack\"><div class=\"field\"><label for=\"plan\">Extend by</label><select "
                "id=\"plan\" name=\"plan\">"
             << planOptions(model.renewalPrices)
             << "</select></div><div><button class=\"btn secondary\">Request renewal</button></div></form></section>";
    }
    if (running || permit.status() == PermitStatus::PendingPayment) {
        html << "<section class=\"panel\"><h2>Vehicles on this permit</h2><div class=\"table-wrap\"><table><tbody>";
        for (const std::string& plate : permit.vehiclePlates()) {
            html << "<tr><td>" << plateBadge(plate) << "</td><td class=\"actions\">";
            if (permit.vehiclePlates().size() > 1) {
                html << "<form method=\"post\" action=\"/member/permits/" << permit.id() << "/vehicles/remove\">"
                     << hiddenField("plate", plate) << "<button class=\"btn danger small\">Unlink</button></form>";
            }
            html << "</td></tr>";
        }
        html << "</tbody></table></div>";
        std::vector<std::pair<std::string, std::string>> unlinked;
        for (const Vehicle& vehicle : model.ownerVehicles) {
            if (!permit.covers(vehicle.plateNumber())) {
                unlinked.emplace_back(vehicle.plateNumber(),
                                      vehicle.plateNumber() + " - " + vehicle.color() + " " + vehicle.model());
            }
        }
        if (unlinked.empty()) {
            html << "<p class=\"muted small\" style=\"margin-top:.75rem\">To add another car, <a "
                    "href=\"/member/vehicles\">register it</a> first.</p>";
        } else {
            html << "<form method=\"post\" action=\"/member/permits/" << permit.id()
                 << "/vehicles\" class=\"inline-form\" style=\"margin-top:.75rem\"><select name=\"plate\" "
                    "aria-label=\"Vehicle to link\">"
                 << selectOptions(unlinked) << "</select><button class=\"btn secondary\">Link vehicle</button></form>";
        }
        html << "</section>";
    }
    html << "</div><p><a href=\"/member/permits\">Back to permits</a></p>";
    return html.str();
}

// ---------------------------------------------------------------------------
// Tickets (UC-04)
// ---------------------------------------------------------------------------

std::string ticketsPage(const std::vector<Violation>& tickets) {
    std::ostringstream html;
    html << pageHead("Tickets", "View your parking tickets, pay a fine or dispute a ticket you believe is wrong.")
         << "<section class=\"panel\">";
    if (tickets.empty()) {
        html << emptyState("You have no tickets.");
    } else {
        html << "<div "
                "class=\"table-wrap\"><table><thead><tr><th>Ticket</th><th>Issued</th><th>Vehicle</th><th>Rule</th><th "
                "class=\"num\">Fine</th><th>Status</th><th></th></tr></thead><tbody>";
        for (const Violation& ticket : tickets) {
            html << "<tr><td>#" << ticket.id() << "</td><td>" << dateTime(ticket.issuedAt()) << "</td><td>"
                 << plateBadge(ticket.plateNumber()) << "</td><td>" << esc(ticket.ruleTitle())
                 << "</td><td class=\"num\">" << esc(ticket.fineAmount().format()) << "</td><td>"
                 << statusChip(ticket.status())
                 << "</td><td class=\"actions\"><a class=\"btn secondary small\" href=\"/member/tickets/" << ticket.id()
                 << "\">Open</a></td></tr>";
        }
        html << "</tbody></table></div>";
    }
    html << "</section>";
    return html.str();
}

std::string ticketDetailPage(const TicketDetailModel& model) {
    const Violation& ticket = model.ticket;
    std::ostringstream html;
    html << pageHead("Ticket #" + std::to_string(ticket.id())) << "<div class=\"split\"><section class=\"panel\"><h2>"
         << esc(ticket.ruleTitle()) << "</h2><dl class=\"facts\"><dt>Status</dt><dd>" << statusChip(ticket.status())
         << "</dd><dt>Vehicle</dt><dd>" << plateBadge(ticket.plateNumber()) << "</dd><dt>Where</dt><dd>"
         << esc(model.lotName) << "</dd><dt>Issued</dt><dd>" << dateTime(ticket.issuedAt()) << "</dd><dt>Fine</dt><dd>"
         << esc(ticket.fineAmount().format()) << "</dd>";
    if (ticket.status() == ViolationStatus::Unpaid) {
        html << "<dt>Due by</dt><dd>" << dateTime(ticket.dueDate()) << "</dd>";
    }
    if (ticket.paidAt().has_value()) {
        html << "<dt>Paid</dt><dd>" << dateTime(*ticket.paidAt()) << "</dd>";
    }
    html << "<dt>Officer's notes</dt><dd>" << esc(ticket.description()) << "</dd></dl>";
    if (!ticket.evidencePhotos().empty()) {
        html << "<h3 style=\"margin:1rem 0 .5rem\">Evidence photos</h3><div class=\"thumbs\">";
        for (const std::string& photo : ticket.evidencePhotos()) {
            html << "<a href=\"/uploads/" << esc(photo) << "\"><img src=\"/uploads/" << esc(photo)
                 << "\" alt=\"Evidence photo\"></a>";
        }
        html << "</div>";
    }
    html << "</section><div>";

    if (ticket.status() == ViolationStatus::Unpaid) {
        html << "<section class=\"panel\"><h2>Pay the fine</h2>";
        if (model.cashPending) {
            html << "<p class=\"note warn\">A cash payment is waiting at the finance office.</p>";
        } else {
            html << "<p>Paying settles the ticket and lifts any hold on your permits.</p><div class=\"actions-row\"><a "
                    "class=\"btn\" href=\"/pay/ticket/"
                 << ticket.id() << "\">Pay " << esc(ticket.fineAmount().format()) << "</a></div>";
        }
        html << "</section>";
        html << "<section class=\"panel\"><h2>Dispute this ticket</h2>";
        if (model.canAppeal) {
            html << "<form method=\"post\" action=\"/member/tickets/" << ticket.id()
                 << "/appeal\" enctype=\"multipart/form-data\" class=\"stack\"><div class=\"field\"><label "
                    "for=\"reason\">Why should it be cancelled?</label>"
                 << "<textarea id=\"reason\" name=\"reason\" required></textarea></div><div class=\"field\"><label "
                    "for=\"evidence\">Supporting evidence (optional)</label>"
                 << "<input type=\"file\" id=\"evidence\" name=\"evidence\" accept=\".pdf,.jpg,.jpeg,.png\"></div>"
                 << "<div><button class=\"btn secondary\">Submit appeal</button></div></form>"
                 << "<p class=\"muted small\" style=\"margin-top:.6rem\">The due date is paused while a Parking Admin "
                    "reviews your appeal.</p>";
        } else {
            html << "<p class=\"muted\">The " << model.appealWindowDays
                 << "-day appeal window for this ticket has closed.</p>";
        }
        html << "</section>";
    }
    if (model.appeal.has_value()) {
        const Appeal& appeal = *model.appeal;
        html << "<section class=\"panel\"><h2>Appeal</h2><dl class=\"facts\"><dt>Status</dt><dd>"
             << statusChip(appeal.status()) << "</dd><dt>Submitted</dt><dd>" << dateTime(appeal.submittedAt())
             << "</dd><dt>Your reason</dt><dd>" << esc(appeal.reason()) << "</dd>";
        if (!appeal.evidenceRef().empty()) {
            html << "<dt>Evidence</dt><dd><a href=\"/uploads/" << esc(appeal.evidenceRef()) << "\">Open file</a></dd>";
        }
        if (appeal.decidedAt().has_value()) {
            html << "<dt>Decided</dt><dd>" << dateTime(*appeal.decidedAt()) << "</dd><dt>Admin's note</dt><dd>"
                 << esc(appeal.decisionNote()) << "</dd>";
        }
        html << "</dl></section>";
    }
    html << "</div></div><p><a href=\"/member/tickets\">Back to tickets</a></p>";
    return html.str();
}

// ---------------------------------------------------------------------------
// Payments
// ---------------------------------------------------------------------------

std::string paymentPage(const PaymentPageModel& model) {
    const std::string action = "/pay/" + model.kind + "/" + std::to_string(model.itemId);
    std::ostringstream html;
    html << pageHead("Pay " + model.amount.format(), model.description)
         << "<div class=\"columns\"><section class=\"panel\"><h2>Pay online</h2>"
         << gatewayPanel(action, {{"method", "GATEWAY"}}, model.amount) << "</section>"
         << "<section class=\"panel\"><h2>Pay cash at the finance office</h2><p>Reserve the payment here, then hand "
         << esc(model.amount.format())
         << " to a Finance Officer. Your item updates when the officer confirms the cash was received.</p>"
         << "<form method=\"post\" action=\"" << esc(action) << "\">" << hiddenField("method", "CASH")
         << "<button class=\"btn secondary\">I will pay in cash</button></form></section></div><p><a href=\""
         << esc(model.backPath) << "\">Cancel and go back</a></p>";
    return html.str();
}

std::string paymentsPage(const std::vector<Payment>& payments) {
    std::ostringstream html;
    html << pageHead("Payments", "Every payment you have made, with its receipt.") << "<section class=\"panel\">";
    if (payments.empty()) {
        html << emptyState("No payments yet.");
    } else {
        html << "<div class=\"table-wrap\"><table><thead><tr><th>Date</th><th>For</th><th>Method</th><th "
                "class=\"num\">Amount</th><th>Status</th><th></th></tr></thead><tbody>";
        for (const Payment& payment : payments) {
            html << "<tr><td>" << dateTime(payment.createdAt()) << "</td><td>" << esc(payment.description())
                 << "</td><td>" << esc(toLabel(payment.method())) << "</td><td class=\"num\">"
                 << esc(payment.amount().format()) << "</td><td>" << statusChip(payment.status());
            if (payment.status() == PaymentStatus::Failed) {
                html << "<br><span class=\"muted small\">" << esc(payment.failureReason()) << "</span>";
            }
            html << "</td><td class=\"actions\">";
            if (payment.completedAt().has_value()) {
                html << "<a class=\"btn secondary small\" href=\"/member/payments/" << payment.id() << "\">Receipt</a>";
            }
            html << "</td></tr>";
        }
        html << "</tbody></table></div>";
    }
    html << "</section>";
    return html.str();
}

std::string receiptPage(const Payment& payment, const std::string& backPath) {
    std::ostringstream html;
    html << pageHead("Receipt PAY-" + std::to_string(payment.id()))
         << "<section class=\"panel\"><pre class=\"receipt\">" << esc(payment.generateReceipt())
         << "</pre><div class=\"actions-row\"><a class=\"btn secondary\" href=\"" << esc(backPath)
         << "\">Back</a></div></section>";
    return html.str();
}

std::string hostedVisitorsPage(const std::vector<VisitorPass>& passes, bool canSponsor) {
    std::ostringstream html;
    html << pageHead("My visitors", "Visitors who named you as their host when they requested a pass.")
         << "<section class=\"panel\">";
    if (passes.empty()) {
        html << emptyState(
            "No visitor has named you as host yet. Visitors enter your university e-mail on the visitor pass form.");
    } else {
        html << "<div "
                "class=\"table-wrap\"><table><thead><tr><th>Visitor</th><th>Vehicle</th><th>Visit</th><th>Status</"
                "th><th>Parking fee</th><th></th></tr></thead><tbody>";
        for (const VisitorPass& pass : passes) {
            const bool open = pass.status() == VisitorPassStatus::Issued || pass.status() == VisitorPassStatus::Inside;
            html << "<tr><td>" << esc(pass.visitorName()) << "</td><td>" << plateBadge(pass.visitorPlate())
                 << "</td><td>" << dateTime(pass.visitTime()) << "</td><td>" << statusChip(pass.status()) << "</td><td>"
                 << (pass.isHostSponsored() ? chip("Sponsored by you", "ok") : chip("Paid by visitor", "muted"))
                 << "</td><td class=\"actions\">";
            if (canSponsor && open && !pass.isHostSponsored()) {
                html << "<form method=\"post\" action=\"/member/visitors/" << pass.id()
                     << "/sponsor\"><button class=\"btn secondary small\">Sponsor parking</button></form>";
            }
            html << "</td></tr>";
        }
        html << "</tbody></table></div>";
    }
    if (!canSponsor) {
        html << "<p class=\"muted small\" style=\"margin-top:.75rem\">Only faculty and staff can sponsor a visitor's "
                "parking fee.</p>";
    }
    html << "</section>";
    return html.str();
}

}  // namespace scp::views
