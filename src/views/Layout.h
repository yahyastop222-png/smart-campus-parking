#pragma once

#include <string>

#include "models/User.h"

namespace scp::views {

/// What the page frame (side navigation, messages, header note) needs to know.
struct PageChrome {
    std::string title;
    std::string activePath;      // the navigation entry to highlight
    const User* user = nullptr;  // nullptr when nobody is signed in
    int unreadNotifications = 0;
    std::string flashKind;
    std::string flashMessage;
    std::string clockNote;  // shown when the simulated clock has been moved
};

/// Wraps a page body in the common frame. Every page of the application goes through here.
std::string renderPage(const PageChrome& chrome, const std::string& body);

// Arabic mode. The server always writes English; web/static/i18n.js rewrites the
// page in the browser when the reader has chosen Arabic. That keeps the model
// and the views free of a second language (and the C++ sources ASCII).

/// A tiny script for <head>: switches the document to right-to-left before the
/// first paint when Arabic was chosen, so the page does not flash in English.
std::string languageBootScript();
/// The button that switches between English and Arabic.
std::string languageToggle();
/// The script tags every page ends with.
std::string pageScripts();

}  // namespace scp::views
