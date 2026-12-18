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

}  // namespace scp::views
