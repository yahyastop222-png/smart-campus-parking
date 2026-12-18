#include <sstream>
#include <string>

#include "views/Components.h"
#include "views/Layout.h"
#include "views/Views.h"

// The welcome page, shown at "/" to people who are not signed in.
//
// It is a View like every other page: the controller hands it figures that were
// read from the model (prices, limits, how full each lot is) and it only decides
// how they look. Nothing here is typed in by hand, so a price an admin changes
// shows on this page as well.

namespace scp::views {

namespace {

/// "250" for a whole number of pounds, "12.50" otherwise.
std::string pounds(Money amount) {
    const auto piastersPerPound = 100;
    return amount.piasters() % piastersPerPound == 0 ? std::to_string(amount.piasters() / piastersPerPound)
                                                     : amount.plain();
}

/// A figure that landing.js counts up to when it scrolls into view.
std::string counted(const std::string& number) {
    return "<b data-count=\"" + esc(number) + "\">" + esc(number) + "</b>";
}

std::string tile(const std::string& number, const std::string& unit, const std::string& caption,
                 const std::string& tone = "") {
    return "<div class=\"l-tile reveal " + tone + "\">" + counted(number) + "<span class=\"l-unit\">" + esc(unit) +
           "</span><p>" + esc(caption) + "</p></div>";
}

std::string step(int number, const std::string& title, const std::string& text) {
    return "<li class=\"l-step reveal\"><span class=\"l-step-sign\">" + std::to_string(number) + "</span><h3>" +
           esc(title) + "</h3><p>" + esc(text) + "</p></li>";
}

std::string roleCard(const std::string& title, const std::string& text, const std::string& link,
                     const std::string& linkText) {
    return "<article class=\"l-role reveal\" data-tilt><h3>" + esc(title) + "</h3><p>" + esc(text) + "</p><a href=\"" +
           link + "\">" + esc(linkText) + "</a></article>";
}

/// The looping drawing in the hero: a car reaches the gate, the camera reads
/// its plate, the barrier lifts and the car parks in the bay that was held.
/// Seen from above. landing.css runs every part on one shared 10-second clock.
std::string heroScene() {
    return "<div class=\"l-scene\" aria-hidden=\"true\"><svg viewBox=\"0 0 520 440\" "
           "xmlns=\"http://www.w3.org/2000/svg\">"
           // roads
           "<rect class=\"s-road\" x=\"84\" y=\"120\" width=\"72\" height=\"330\"/>"
           "<rect class=\"s-road\" x=\"84\" y=\"120\" width=\"420\" height=\"60\"/>"
           "<path class=\"s-dash\" d=\"M120 440V190M170 150H496\"/>"
           // two rows of bays
           "<g class=\"s-bays\"><path d=\"M200 120V44h54v76M254 44h54v76M308 44h54v76M362 44h54v76M416 44h54v76\"/>"
           "<path d=\"M200 180v76h54v-76M254 256h54v-76M308 256h54v-76M362 256h54v-76M416 256h54v-76\"/></g>"
           "<rect class=\"s-held\" x=\"311\" y=\"47\" width=\"48\" height=\"73\" rx=\"3\"/>"
           "<g class=\"s-parked\"><rect x=\"213\" y=\"54\" width=\"28\" height=\"52\" rx=\"7\"/>"
           "<rect x=\"429\" y=\"54\" width=\"28\" height=\"52\" rx=\"7\"/>"
           "<rect x=\"267\" y=\"194\" width=\"28\" height=\"52\" rx=\"7\"/>"
           "<rect x=\"375\" y=\"194\" width=\"28\" height=\"52\" rx=\"7\"/>"
           "<rect x=\"429\" y=\"194\" width=\"28\" height=\"52\" rx=\"7\"/></g>"
           "<g class=\"s-codes\"><text x=\"227\" y=\"36\">A-01</text><text x=\"281\" y=\"36\">A-02</text>"
           "<text class=\"s-mine\" x=\"335\" y=\"36\">A-03</text><text x=\"389\" y=\"36\">A-04</text>"
           "<text x=\"443\" y=\"36\">A-05</text></g>"
           // the free-bays sign
           "<g class=\"s-sign\"><rect x=\"12\" y=\"28\" width=\"58\" height=\"74\" rx=\"6\"/><text class=\"s-p\" "
           "x=\"41\" "
           "y=\"66\">P</text><text class=\"s-free s-before\" x=\"41\" y=\"92\">4 free</text>"
           "<text class=\"s-free s-after\" x=\"41\" y=\"92\">3 free</text></g>"
           // the gate: booth, camera beam, barrier arm
           "<path class=\"s-beam\" d=\"M176 356L98 318V392Z\"/>"
           "<rect class=\"s-pole\" x=\"170\" y=\"348\" width=\"14\" height=\"16\" rx=\"3\"/>"
           "<rect class=\"s-booth\" x=\"48\" y=\"284\" width=\"30\" height=\"36\" rx=\"4\"/>"
           "<circle class=\"s-lamp\" cx=\"63\" cy=\"294\" r=\"5\"/>"
           "<g class=\"s-arm\"><path d=\"M78 302H158\"/><path class=\"s-stripe\" d=\"M78 302H158\"/></g>"
           // the gate display
           "<g class=\"s-display\"><rect x=\"196\" y=\"288\" width=\"190\" height=\"82\" rx=\"7\"/>"
           "<text class=\"s-line s-reading\" x=\"212\" y=\"322\">Reading the plate</text>"
           "<text class=\"s-line s-granted\" x=\"212\" y=\"322\">Access granted</text>"
           "<g class=\"s-plate\"><rect x=\"212\" y=\"334\" width=\"96\" height=\"24\" rx=\"3\"/><rect class=\"s-band\" "
           "x=\"212\" y=\"334\" width=\"9\" height=\"24\" rx=\"2\"/><text x=\"264\" y=\"352\">ABC 1234</text></g>"
           "<text class=\"s-time\" x=\"320\" y=\"352\">0.4 s</text></g>"
           // the car that drives the story
           "<g class=\"s-car\"><rect x=\"-22\" y=\"-13\" width=\"44\" height=\"26\" rx=\"8\"/><rect class=\"s-glass\" "
           "x=\"4\" y=\"-10\" width=\"9\" height=\"20\" rx=\"3\"/><rect class=\"s-glass\" x=\"-15\" y=\"-9\" "
           "width=\"6\" "
           "height=\"18\" rx=\"2\"/><circle class=\"s-light\" cx=\"21\" cy=\"-8\" r=\"2.5\"/><circle class=\"s-light\" "
           "cx=\"21\" cy=\"8\" r=\"2.5\"/></g></svg></div>";
}

}  // namespace

std::string landingLotsFragment(const std::vector<LotAvailability>& lots) {
    std::ostringstream html;
    html << "<div class=\"l-lots\">";
    for (const LotAvailability& lot : lots) {
        const int taken = lot.totalCapacity - lot.available;
        const int percentTaken = lot.totalCapacity > 0 ? taken * 100 / lot.totalCapacity : 100;
        html << "<article class=\"l-lot" << (lot.available == 0 ? " full" : "") << "\"><header><h3>" << esc(lot.name)
             << "</h3><span>" << esc(toLabel(lot.zone)) << " zone</span></header><p class=\"l-lot-free\"><b>"
             << lot.available << "</b> <span>free of " << lot.totalCapacity << "</span></p>"
             << "<div class=\"l-meter\" role=\"img\" aria-label=\"" << percentTaken
             << " percent taken\"><i style=\"width:" << percentTaken << "%\"></i></div><p class=\"l-lot-meta\">"
             << lot.occupied << " parked, " << lot.reserved << " held</p></article>";
    }
    html << "</div>";
    return html.str();
}

std::string landingPage(const LandingModel& model) {
    std::ostringstream html;
    html << "<!DOCTYPE html><html lang=\"en\"><head><meta charset=\"utf-8\">"
         << "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">"
         << "<title>Smart Campus Parking</title><link rel=\"icon\" type=\"image/svg+xml\" href=\"/static/favicon.svg\">"
         << "<link rel=\"stylesheet\" href=\"/static/style.css\"><link rel=\"stylesheet\" href=\"/static/landing.css\">"
         << languageBootScript()
         // Motion that hides things until they are scrolled to only applies once scripts run.
         << "<script>document.documentElement.className+=' js'</script></head><body class=\"landing\">"
         << "<div class=\"l-progress\" aria-hidden=\"true\"></div>";

    // --- Top bar ----------------------------------------------------------------
    html << "<header class=\"l-top\"><a class=\"brand\" href=\"/\"><span class=\"brand-sign\" "
            "aria-hidden=\"true\">P</span>"
         << "<span class=\"brand-name\">Smart Campus<br>Parking</span></a><nav aria-label=\"On this page\">"
         << "<a href=\"#live\">Live lots</a><a href=\"#how\">How it works</a><a href=\"#numbers\">Prices and "
            "rules</a><a href=\"#roles\">Who it is for</a></nav><div class=\"l-top-actions\">"
         << languageToggle() << "<a class=\"btn paint\" href=\"/login\">Sign in</a></div></header>";

    // --- Hero ---------------------------------------------------------------------
    html << "<section class=\"l-hero\"><div class=\"l-hero-copy\"><p class=\"l-kicker\">Parking and permits for the "
            "whole campus</p><h1 data-words>The gate knows <em>your car</em> before you stop.</h1>"
         << "<p class=\"l-lede\">Register your car once. A camera reads the plate, the barrier lifts within "
         << (model.gateDecisionLimitMs / 1000) << " seconds, and a free bay is held for you for "
         << model.spotHoldMinutes
         << " minutes.</p><div class=\"l-cta\"><a class=\"btn paint big\" "
            "href=\"/login\">Sign in</a><a class=\"btn ghost big\" href=\"/visitor\">Get a visitor pass</a></div>"
         << "<p class=\"l-hero-note\">Just looking? <a href=\"/gate\">Open the simulated gate</a> and send a car "
            "through it. No account is needed.</p></div>"
         << heroScene() << "</section>";

    // --- Live lots ----------------------------------------------------------------
    html << "<section class=\"l-section\" id=\"live\"><header class=\"l-head reveal\"><h2>On campus right now</h2>"
         << "<p>These are the real lots of this system. The figures follow the bay cameras and refresh by "
            "themselves every 2 seconds.</p></header><div data-refresh-url=\"/welcome/lots\">"
         << landingLotsFragment(model.lots)
         << "</div><p class=\"l-after reveal\"><a class=\"btn secondary\" "
            "href=\"/parking\">Open the full parking map</a></p></section>";

    // --- How it works -------------------------------------------------------------
    html << "<section class=\"l-section l-how\" id=\"how\"><header class=\"l-head reveal\"><h2>Three steps, then you "
            "just drive in</h2><p>For students, faculty and staff.</p></header><ol class=\"l-steps\">"
         << step(1, "Register your car",
                 "Add the plate, the model and the colour. You can keep up to " + std::to_string(model.maxVehicles) +
                     " vehicles on one account.")
         << step(2, "Choose a permit",
                 "Weekly, monthly or annual, for the zone you belong to. Pay online or in cash at the Finance "
                 "office.")
         << step(3, "Drive in",
                 "The gate camera reads your plate and lifts the barrier. The display shows the bay that is held "
                 "for you and the way to it.")
         << "</ol><div class=\"l-visitor reveal\"><div><h3>Visiting for a day?</h3><p>Request a one-time QR pass in a "
            "minute. Scan it at the visitor gate when you arrive and again when you leave. The first "
         << model.visitorGraceMinutes << " minutes are free; after that you pay "
         << esc(model.visitorHourlyRate.format())
         << " per hour, counted by the minute.</p></div><a class=\"btn paint\" href=\"/visitor\">Request a visitor "
            "pass</a></div></section>";

    // --- Prices and rules ---------------------------------------------------------
    html << "<section class=\"l-section\" id=\"numbers\"><header class=\"l-head reveal\"><h2>Prices and rules, in "
            "numbers</h2><p>Read from the system as it is configured now.</p></header><div class=\"l-tiles\">";
    for (const auto& price : model.permitPrices) {
        html << tile(pounds(price.second), "EGP", toLabel(price.first) + " permit", "sign");
    }
    html << tile(pounds(model.visitorHourlyRate), "EGP per hour", "Visitor parking, counted by the minute", "sign")
         << tile(std::to_string(model.visitorGraceMinutes), "minutes", "Free at the start of every visit")
         << tile(std::to_string(model.spotHoldMinutes), "minutes", "A bay stays held for your car")
         << tile(std::to_string(model.gateDecisionLimitMs / 1000), "seconds", "The longest a gate may take to decide")
         << tile(std::to_string(model.occupancyUpdateLimitMs / 1000), "seconds",
                 "Until the map shows a car that has just parked")
         << tile(std::to_string(model.fineDueDays), "days", "To pay a fine before it is overdue")
         << tile(std::to_string(model.appealWindowDays), "days", "To appeal a ticket you disagree with") << "</div>";
    if (!model.fines.empty()) {
        html << "<div class=\"l-fines reveal\"><h3>What a ticket costs</h3><ul>";
        for (const ViolationRule& rule : model.fines) {
            html << "<li><span>" << esc(rule.title) << "</span><b>" << esc(rule.baseFine.format()) << "</b></li>";
        }
        html << "</ul><p>A fine that is paid on time has no extra cost. Repeated offences add a surcharge.</p></div>";
    }
    html << "</section>";

    // --- Roles --------------------------------------------------------------------
    html << "<section class=\"l-section\" id=\"roles\"><header class=\"l-head reveal\"><h2>One system, five kinds of "
            "user</h2><p>Each role signs in to its own pages.</p></header><div class=\"l-roles\">"
         << roleCard("Students, faculty and staff",
                     "Register vehicles, buy and renew permits, hold a bay on the live map, find your parked car, "
                     "pay or appeal a ticket.",
                     "/login", "Sign in as a member")
         << roleCard("Visitors",
                     "Get a QR pass without an account, pick a bay in the visitor lot and pay only for the minutes "
                     "you stayed.",
                     "/visitor", "Request a pass")
         << roleCard("Security officers",
                     "Check any parked car, write tickets with photos, receive gate alerts and open a gate by "
                     "hand when a device fails.",
                     "/login", "Sign in as an officer")
         << roleCard("Parking admins",
                     "Set prices and fines, change lot capacity, decide permit requests and appeals, read the "
                     "reports and the audit trail.",
                     "/login", "Sign in as an admin")
         << roleCard("Finance officers", "Confirm cash payments at the desk and refund a payment in full or in part.",
                     "/login", "Sign in as finance")
         << "</div></section>";

    // --- Closing call and footer --------------------------------------------------
    html << "<section class=\"l-final\"><div class=\"l-final-gate reveal\" aria-hidden=\"true\"><span "
            "class=\"post\"></span><span class=\"arm\"></span></div><div class=\"reveal\"><h2>The barrier is up.</h2>"
         << "<p>Sign in with one of the demo accounts and try every role.</p><div class=\"l-cta\"><a class=\"btn paint "
            "big\" href=\"/login\">Sign in</a><a class=\"btn ghost big\" href=\"/gate\">Try the gate</a></div></div>"
         << "</section><footer class=\"l-foot\"><p>Smart Campus Parking and Permit Management System. A university "
            "software engineering project.</p><p>Cameras, barriers and the payment provider on this site are "
            "simulated. <a href=\"/simulator\">See the simulated devices</a>.</p></footer>";

    html << pageScripts() << "<script src=\"/static/landing.js\"></script></body></html>";
    return html.str();
}

}  // namespace scp::views
