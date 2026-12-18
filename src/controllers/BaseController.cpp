#include "controllers/BaseController.h"

#include <cctype>

#include "common/StringUtil.h"
#include "common/TimeUtil.h"
#include "views/Layout.h"

namespace scp {

const User& BaseController::requireUser(http::RequestContext& context) const {
    if (context.user == nullptr) {
        throw http::LoginRequiredError();
    }
    return *context.user;
}

const User& BaseController::requireRole(http::RequestContext& context, UserRole role) const {
    const User& user = requireUser(context);
    if (user.role() != role) {
        throw AuthorizationError("This page is for the role '" + toLabel(role) + "'. You are signed in as " +
                                 user.roleTitle() + ".");
    }
    return user;
}

http::Response BaseController::page(http::RequestContext& context, const std::string& title,
                                    const std::string& activePath, const std::string& body) const {
    views::PageChrome chrome;
    chrome.title = title;
    chrome.activePath = activePath;
    chrome.user = context.user.get();
    if (context.user != nullptr) {
        chrome.unreadNotifications = app_.notifications().unreadCount(*context.user);
    }
    // A flash message is shown once, then forgotten.
    chrome.flashKind = context.session.flashKind;
    chrome.flashMessage = context.session.flashMessage;
    context.session.flashKind.clear();
    context.session.flashMessage.clear();

    if (web_.clock.offset().count() != 0) {
        chrome.clockNote = "Simulated time: " + formatDateTime(web_.clock.now()) + " (" +
                           formatDuration(std::chrono::duration_cast<Minutes>(web_.clock.offset())) +
                           " ahead of real time). Change it under Cameras, clock and devices.";
    }
    return http::Response::html(views::renderPage(chrome, body));
}

http::Response BaseController::attempt(http::RequestContext& context, const std::string& backPath,
                                       const std::function<http::Response()>& action) const {
    try {
        return action();
    } catch (const AuthorizationError&) {
        throw;  // a wrong role is not a form mistake: let the server show the 403 page
    } catch (const DomainError& error) {
        context.session.flash("error", error.what());
        return http::Response::redirect(backPath);
    }
}

http::Response BaseController::done(http::RequestContext& context, const std::string& path,
                                    const std::string& message) {
    context.session.flash("success", message);
    return http::Response::redirect(path);
}

std::string BaseController::storeUpload(const http::Request& request, const std::string& field) const {
    if (!request.hasFile(field)) {
        return "";
    }
    const http::UploadedFile& file = request.files.at(field);
    return web_.files.save(file.filename, file.content);
}

Id BaseController::formId(const http::Request& request, const std::string& field) {
    const std::string value = trim(request.param(field));
    if (value.empty() || value.size() > 15) {
        throw ValidationError("'" + field + "' is required.");
    }
    for (const char c : value) {
        if (std::isdigit(static_cast<unsigned char>(c)) == 0) {
            throw ValidationError("'" + field + "' is not valid.");
        }
    }
    return std::stoll(value);
}

std::string BaseController::userName(Id userId) const {
    const std::unique_ptr<User> user = app_.auth().findUser(userId);
    return user != nullptr ? user->name() : "Unknown user";
}

}  // namespace scp
