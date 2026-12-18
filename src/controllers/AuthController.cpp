#include "adapters/LocalFileStorage.h"
#include "app/DemoDataSeeder.h"
#include "controllers/Controllers.h"
#include "views/Views.h"

namespace scp {

void AuthController::registerRoutes(http::Router& router) {
    router.get("/", [this](http::RequestContext& c) { return home(c); });
    router.get("/welcome/lots", [this](http::RequestContext& c) { return welcomeLots(c); });
    router.get("/login", [this](http::RequestContext& c) { return showLogin(c); });
    router.post("/login", [this](http::RequestContext& c) { return login(c); });
    router.post("/logout", [this](http::RequestContext& c) { return logout(c); });
    router.get("/profile", [this](http::RequestContext& c) { return showProfile(c); });
    router.post("/profile", [this](http::RequestContext& c) { return updateProfile(c); });
    router.post("/profile/password", [this](http::RequestContext& c) { return changePassword(c); });
    router.get("/notifications", [this](http::RequestContext& c) { return showNotifications(c); });
    router.post(R"(/notifications/(\d+)/read)", [this](http::RequestContext& c) { return markNotificationRead(c); });
    router.get(R"(/uploads/([A-Za-z0-9.]+))", [this](http::RequestContext& c) { return serveUpload(c); });
}

http::Response AuthController::home(http::RequestContext& context) {
    if (context.user != nullptr) {
        // POLYMORPHISM: each kind of user knows its own start page.
        return http::Response::redirect(context.user->homePath());
    }
    // Nobody is signed in: the welcome page. Every figure on it is read from
    // the model, so it always shows the prices and limits that are in force.
    const TimePoint now = app_.clock().now();
    const FeeSchedule fees = app_.admin().feeSchedule();
    views::LandingModel model;
    model.lots = app_.parking().availability();
    for (const PermitPlan plan : {PermitPlan::Weekly, PermitPlan::Monthly, PermitPlan::Annual}) {
        model.permitPrices.emplace_back(plan, fees.permitPrice(ZoneType::Student, plan, now));
    }
    model.visitorHourlyRate = fees.visitorHourlyRate(now);
    model.fines = app_.violations().rules();
    model.visitorGraceMinutes = app_.config().visitorGraceMinutes;
    model.spotHoldMinutes = app_.config().spotReservationMinutes;
    model.maxVehicles = app_.config().maxVehiclesPerAccount;
    model.fineDueDays = app_.config().fineDueDays;
    model.appealWindowDays = app_.config().appealWindowDays;
    model.gateDecisionLimitMs = app_.config().gateDecisionLimitMs;
    model.occupancyUpdateLimitMs = app_.config().occupancyUpdateLimitMs;
    return http::Response::html(views::landingPage(model));
}

http::Response AuthController::welcomeLots(http::RequestContext&) {
    // Polled by the welcome page, like the parking map (NFR1).
    return http::Response::html(views::landingLotsFragment(app_.parking().availability()));
}

http::Response AuthController::showLogin(http::RequestContext& context) {
    if (context.user != nullptr) {
        return http::Response::redirect(context.user->homePath());
    }
    const std::vector<views::DemoAccount> demoAccounts = {
        {"Student with a car and an active permit", "student@campus.edu"},
        {"Student with nothing registered yet", "sara@campus.edu"},
        {"Faculty member with a car, no permit", "faculty@campus.edu"},
        {"Security officer", "officer@campus.edu"},
        {"Parking admin", "admin@campus.edu"},
        {"Finance officer", "finance@campus.edu"},
    };
    return page(context, "Sign in", "/login",
                views::loginPage(context.request.param("email"), demoAccounts, DemoDataSeeder::kDemoPassword));
}

http::Response AuthController::login(http::RequestContext& context) {
    return attempt(context, "/login", [&] {
        const std::unique_ptr<User> user =
            app_.auth().login(context.request.param("email"), context.request.param("password"));
        context.session.userId = user->id();
        return http::Response::redirect(user->homePath());
    });
}

http::Response AuthController::logout(http::RequestContext& context) {
    context.session.userId = 0;
    return done(context, "/login", "You are signed out.");
}

http::Response AuthController::showProfile(http::RequestContext& context) {
    const User& user = requireUser(context);
    return page(context, "My profile", "/profile", views::profilePage(user));
}

http::Response AuthController::updateProfile(http::RequestContext& context) {
    const User& user = requireUser(context);
    return attempt(context, "/profile", [&] {
        app_.auth().updateProfile(user.id(), context.request.param("phone"), context.request.param("email"));
        return done(context, "/profile", "Contact details saved.");
    });
}

http::Response AuthController::changePassword(http::RequestContext& context) {
    const User& user = requireUser(context);
    return attempt(context, "/profile", [&] {
        app_.auth().changePassword(user.id(), context.request.param("current"), context.request.param("next"));
        return done(context, "/profile", "Password changed.");
    });
}

http::Response AuthController::showNotifications(http::RequestContext& context) {
    const User& user = requireUser(context);
    return page(context, "Notifications", "/notifications",
                views::notificationsPage(app_.notifications().inboxOf(user)));
}

http::Response AuthController::markNotificationRead(http::RequestContext& context) {
    requireUser(context);
    app_.notifications().markRead(context.request.idArg(0));
    return http::Response::redirect("/notifications");
}

http::Response AuthController::serveUpload(http::RequestContext& context) {
    requireUser(context);  // documents and evidence are not public
    const std::string& storedName = context.request.pathArgs.at(0);
    const std::optional<std::string> content = web_.files.load(storedName);
    if (!content.has_value()) {
        throw NotFoundError("That file does not exist.");
    }
    return http::Response::text(*content, LocalFileStorage::contentTypeOf(storedName));
}

}  // namespace scp
