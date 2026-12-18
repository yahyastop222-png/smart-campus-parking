#include <sstream>

#include "views/Components.h"
#include "views/Views.h"

namespace scp::views {

std::string nameOf(const NameMap& names, Id id) {
    const auto found = names.find(id);
    return found == names.end() ? "#" + std::to_string(id) : found->second;
}

std::string nameOf(const NameMap& names, const std::optional<Id>& id, const std::string& whenEmpty) {
    return id.has_value() ? nameOf(names, *id) : whenEmpty;
}

std::string loginPage(const std::string& email, const std::vector<DemoAccount>& demoAccounts,
                      const std::string& demoPassword) {
    std::ostringstream html;
    html << pageHead("Sign in",
                     "Students, faculty, staff, security officers, parking admins and finance officers sign in here.")
         << "<div class=\"signin\"><section class=\"panel\"><form method=\"post\" action=\"/login\" class=\"stack\">"
         << "<div class=\"field\"><label for=\"email\">University e-mail</label>"
         << "<input type=\"email\" id=\"email\" name=\"email\" value=\"" << esc(email)
         << "\" required autofocus autocomplete=\"username\"></div>"
         << "<div class=\"field\"><label for=\"password\">Password</label>"
         << "<input type=\"password\" id=\"password\" name=\"password\" required "
            "autocomplete=\"current-password\"></div>"
         << "<div><button class=\"btn\">Sign in</button></div></form></section>";

    html
        << "<section class=\"panel quiet demo-accounts\"><h2>Demo accounts</h2>"
        << "<p class=\"muted\">Choose an account to fill in the form. Every demo account uses the password <strong>"
        << esc(demoPassword)
        << "</strong>.</p><div class=\"table-wrap\"><table><thead><tr><th>Role</th><th>E-mail</th></tr></thead><tbody>";
    for (const DemoAccount& account : demoAccounts) {
        html << "<tr><td>" << esc(account.role) << "</td><td><button type=\"button\" data-fill-email=\""
             << esc(account.email) << "\" data-fill-password=\"" << esc(demoPassword) << "\">" << esc(account.email)
             << "</button></td></tr>";
    }
    html << "</tbody></table></div><p class=\"note\">Visitors do not need an account. "
         << "<a href=\"/visitor\">Request a visitor pass</a>.</p></section></div>";
    return html.str();
}

std::string profilePage(const User& user) {
    std::ostringstream html;
    html << pageHead("My profile")
         << "<div class=\"columns\"><section class=\"panel\"><h2>Account</h2><dl class=\"facts\">"
         << "<dt>Name</dt><dd>" << esc(user.name()) << "</dd><dt>Role</dt><dd>" << esc(user.roleTitle()) << "</dd>";
    // POLYMORPHISM: each kind of user supplies its own extra facts.
    for (const auto& fact : user.profileFacts()) {
        html << "<dt>" << esc(fact.first) << "</dt><dd>" << esc(fact.second) << "</dd>";
    }
    html << "</dl></section>";

    html
        << "<section class=\"panel\"><h2>Contact details</h2><form method=\"post\" action=\"/profile\" class=\"stack\">"
        << "<div class=\"field\"><label for=\"email\">E-mail</label><input type=\"email\" id=\"email\" name=\"email\" "
           "value=\""
        << esc(user.email()) << "\" required></div>"
        << "<div class=\"field\"><label for=\"phone\">Phone number</label><input type=\"text\" id=\"phone\" "
           "name=\"phone\" value=\""
        << esc(user.phoneNumber()) << "\" required></div>"
        << "<div><button class=\"btn\">Save contact details</button></div></form></section>";

    html << "<section class=\"panel\"><h2>Password</h2><form method=\"post\" action=\"/profile/password\" "
            "class=\"stack\">"
         << "<div class=\"field\"><label for=\"current\">Current password</label><input type=\"password\" "
            "id=\"current\" name=\"current\" required></div>"
         << "<div class=\"field\"><label for=\"next\">New password</label><input type=\"password\" id=\"next\" "
            "name=\"next\" required>"
         << "<p class=\"hint\">At least 8 characters.</p></div>"
         << "<div><button class=\"btn\">Change password</button></div></form></section></div>";
    return html.str();
}

std::string notificationsPage(const std::vector<Notification>& inbox) {
    std::ostringstream html;
    html << pageHead("Notifications") << "<section class=\"panel\">";
    if (inbox.empty()) {
        html << emptyState("No messages yet. Ticket, permit and payment updates appear here.");
    } else {
        html
            << "<div class=\"table-wrap\"><table><thead><tr><th>When</th><th>Message</th><th></th></tr></thead><tbody>";
        for (const Notification& notification : inbox) {
            html << "<tr><td>" << dateTime(notification.createdAt) << "</td><td>"
                 << (notification.read ? "" : chip("New", "info") + " ") << "<strong>" << esc(notification.title)
                 << "</strong><br>" << esc(notification.body) << "</td><td class=\"actions\">";
            if (!notification.link.empty()) {
                html << "<a class=\"btn secondary small\" href=\"" << esc(notification.link) << "\">Open</a> ";
            }
            if (!notification.read) {
                html << "<form method=\"post\" action=\"/notifications/" << notification.id
                     << "/read\"><button class=\"btn secondary small\">Mark as read</button></form>";
            }
            html << "</td></tr>";
        }
        html << "</tbody></table></div>";
    }
    html << "</section>";
    return html.str();
}

std::string errorPage(int status, const std::string& title, const std::string& message, const std::string& homePath) {
    std::ostringstream html;
    html << pageHead(title) << "<section class=\"panel\"><p>" << esc(message) << "</p><p class=\"muted small\">Error "
         << status << "</p><div class=\"actions-row\"><a class=\"btn\" href=\"" << esc(homePath)
         << "\">Go to the start page</a></div></section>";
    return html.str();
}

}  // namespace scp::views
