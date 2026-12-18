#include "views/Layout.h"

#include <sstream>
#include <vector>

#include "models/CampusMember.h"
#include "views/Components.h"

namespace scp::views {

namespace {

struct NavItem {
    std::string path;
    std::string label;
};

/// The navigation entries each role sees.
std::vector<NavItem> navigationFor(const User* user) {
    if (user == nullptr) {
        return {{"/", "Welcome"}, {"/login", "Sign in"}};
    }
    switch (user->role()) {
        case UserRole::CampusMember:
            return {{"/member", "Overview"},
                    {"/member/vehicles", "Vehicles"},
                    {"/member/permits", "Permits"},
                    {"/parking", "Parking map"},
                    {"/member/tickets", "Tickets"},
                    {"/member/payments", "Payments"},
                    {"/member/visitors", "My visitors"}};
        case UserRole::SecurityOfficer:
            return {{"/security", "Patrol"}, {"/security/tickets", "Tickets issued"}, {"/parking", "Parking map"}};
        case UserRole::ParkingAdmin:
            return {{"/admin", "Overview"},
                    {"/admin/fees", "Fees and fines"},
                    {"/admin/lots", "Lots and capacity"},
                    {"/admin/permits", "Permit requests"},
                    {"/admin/appeals", "Appeals"},
                    {"/admin/reports", "Reports"},
                    {"/admin/logs", "Access logs"},
                    {"/admin/audit", "Audit trail"},
                    {"/parking", "Parking map"}};
        case UserRole::FinanceOfficer:
            return {{"/finance", "Cash desk"}, {"/finance/payments", "Payments and refunds"}};
    }
    return {};
}

std::string navLink(const NavItem& item, const std::string& activePath, const std::string& extra = "") {
    return "<li><a href=\"" + item.path + "\"" +
           (item.path == activePath ? " class=\"current\" aria-current=\"page\"" : "") + "><span>" + esc(item.label) +
           "</span>" + extra + "</a></li>";
}

}  // namespace

std::string languageBootScript() {
    return "<script>try{if(localStorage.getItem('scp-lang')==='ar'){var d=document.documentElement;d.lang='ar';"
           "d.dir='rtl';d.className+=' i18n-wait';setTimeout(function(){d.classList.remove('i18n-wait')},1500)}}"
           "catch(e){}</script>";
}

std::string pageScripts() {
    // Order matters: the Arabic dictionary, then the translator, then the page behaviour.
    return "<script src=\"/static/i18n-ar.js\"></script><script src=\"/static/i18n.js\"></script>"
           "<script src=\"/static/app.js\"></script>";
}

std::string languageToggle() {
    // The label is the name of the other language, written in that language.
    // &#...; is "al-arabiya" in Arabic letters, kept as entities so this file stays ASCII.
    return "<button type=\"button\" class=\"lang-toggle\" data-lang-toggle aria-label=\"Switch language\" "
           "data-no-i18n><span aria-hidden=\"true\"></span><b lang=\"ar\">&#1575;&#1604;&#1593;&#1585;&#1576;&#1610;"
           "&#1577;</b></button>";
}

std::string renderPage(const PageChrome& chrome, const std::string& body) {
    std::ostringstream html;
    html << "<!DOCTYPE html><html lang=\"en\"><head><meta charset=\"utf-8\">"
         << "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">" << "<title>" << esc(chrome.title)
         << " - Smart Campus Parking</title>"
         << "<link rel=\"icon\" type=\"image/svg+xml\" href=\"/static/favicon.svg\">"
         << "<link rel=\"stylesheet\" href=\"/static/style.css\">" << languageBootScript()
         << "</head><body><div class=\"frame\">";

    // --- Side strip ---------------------------------------------------------
    html << "<aside class=\"side\"><a class=\"brand\" href=\"/\"><span class=\"brand-sign\" "
            "aria-hidden=\"true\">P</span>"
         << "<span class=\"brand-name\">Smart Campus<br>Parking</span></a>";
    if (chrome.user != nullptr) {
        html << "<div class=\"who\"><strong>" << esc(chrome.user->name()) << "</strong><span>"
             << esc(chrome.user->roleTitle()) << "</span></div>";
    }
    html << "<nav aria-label=\"Main\"><ul class=\"nav\">";
    for (const NavItem& item : navigationFor(chrome.user)) {
        html << navLink(item, chrome.activePath);
    }
    if (chrome.user != nullptr) {
        const std::string badge =
            chrome.unreadNotifications > 0
                ? "<span class=\"count\">" + std::to_string(chrome.unreadNotifications) + "</span>"
                : "";
        html << navLink({"/notifications", "Notifications"}, chrome.activePath, badge)
             << navLink({"/profile", "My profile"}, chrome.activePath);
    }
    html << "</ul><p class=\"nav-group\">Open to everyone</p><ul class=\"nav\">"
         << navLink({"/visitor", "Visitor pass"}, chrome.activePath)
         << "</ul><p class=\"nav-group\">Simulated hardware</p><ul class=\"nav\">"
         << navLink({"/gate", "Gate"}, chrome.activePath)
         << navLink({"/simulator", "Cameras, clock and devices"}, chrome.activePath) << "</ul></nav>"
         << "<div class=\"side-foot\">" << languageToggle();
    if (chrome.user != nullptr) {
        html << "<form method=\"post\" action=\"/logout\"><button class=\"btn secondary\">Sign out</button></form>";
    }
    html << "</div></aside>";

    // --- Content --------------------------------------------------------------
    html << "<main class=\"main\">";
    if (!chrome.clockNote.empty()) {
        html << "<div class=\"clock-note\">" << esc(chrome.clockNote) << "</div>";
    }
    if (!chrome.flashMessage.empty()) {
        html << "<div class=\"flash " << esc(chrome.flashKind) << "\" role=\"status\">" << esc(chrome.flashMessage)
             << "</div>";
    }
    html << body << "</main></div>" << pageScripts() << "</body></html>";
    return html.str();
}

}  // namespace scp::views
