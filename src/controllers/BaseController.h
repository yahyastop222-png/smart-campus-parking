#pragma once

#include <functional>
#include <string>

#include "adapters/Clocks.h"
#include "adapters/SimulatedDevices.h"
#include "app/Application.h"
#include "common/Errors.h"
#include "http/Http.h"

namespace scp {

/// What every controller is given: the model layer (through Application) and
/// the handful of prototype devices that some screens control directly.
struct WebContext {
    Application& app;
    FileStorage& files;
    AdjustableClock& clock;
    SimulatedBarrier& barrier;
    SimulatedPaymentGateway& gateway;
};

/// THE CONTROLLER LAYER OF MVC.
///
/// A controller action does three things and nothing else:
///   1. reads the request (form fields, the signed-in user),
///   2. calls one or more services of the model layer,
///   3. chooses the view to show, or redirects.
/// It contains no business rule: every rule is enforced by a service or an
/// entity, which is why the tests can exercise all of them without a browser.
///
/// BaseController holds the helpers that all controllers share (inheritance
/// used for code reuse among the controllers themselves).
class BaseController {
public:
    virtual ~BaseController() = default;

    /// Each controller adds its URLs to the routing table.
    virtual void registerRoutes(http::Router& router) = 0;

protected:
    explicit BaseController(WebContext& web) : web_(web), app_(web.app) {}

    /// The signed-in user, or LoginRequiredError (the server then redirects to /login).
    const User& requireUser(http::RequestContext& context) const;
    /// The signed-in user if they have this role, otherwise AuthorizationError (a 403 page).
    const User& requireRole(http::RequestContext& context, UserRole role) const;

    /// Wraps a view's HTML in the common page frame.
    http::Response page(http::RequestContext& context, const std::string& title, const std::string& activePath,
                        const std::string& body) const;

    /// Runs a form action. If a business rule refuses it (any DomainError), the
    /// rule's message is shown on `backPath` instead of an error page.
    http::Response attempt(http::RequestContext& context, const std::string& backPath,
                           const std::function<http::Response()>& action) const;

    /// Flashes a success message and redirects (Post/Redirect/Get).
    static http::Response done(http::RequestContext& context, const std::string& path, const std::string& message);

    /// Saves an uploaded file and returns its stored name; "" if the field has no file.
    std::string storeUpload(const http::Request& request, const std::string& field) const;

    /// A numeric form field as an id; ValidationError if it is missing or not a number.
    static Id formId(const http::Request& request, const std::string& field);

    /// Parses an enum code from a form field; ValidationError instead of a crash for bad input.
    template <typename E>
    static E formEnum(const http::Request& request, const std::string& field) {
        try {
            return fromCode<E>(request.param(field));
        } catch (const std::invalid_argument&) {
            throw ValidationError("Choose a valid value for '" + field + "'.");
        }
    }

    std::string userName(Id userId) const;

    WebContext& web_;
    Application& app_;
};

}  // namespace scp
