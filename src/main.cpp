// Smart Campus Parking & Permit Management System - Phase 3 prototype.
//
// This file is the program's entry point. It chooses the concrete devices
// (all simulated in the prototype), builds the Application (model layer),
// creates the controllers and views' web server, and starts serving pages.
//
// Usage:  smart_campus_parking [--port 8080] [--reset | --full-demo] [--lan]
//   --port N      listen on another port (default 8080)
//   --reset       delete all stored data and load the clean demo data again
//   --full-demo   delete all stored data and load the demo data plus two weeks of campus activity
//   --lan         also accept phones and laptops on the same Wi-Fi (default: this computer only)

#include <chrono>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#include "adapters/Clocks.h"
#include "adapters/LocalFileStorage.h"
#include "adapters/Sha256PasswordHasher.h"
#include "adapters/SimulatedDevices.h"
#include "app/Application.h"
#include "app/DemoDataSeeder.h"
#include "app/ShowcaseDataSeeder.h"
#include "controllers/Controllers.h"
#include "http/HttpServer.h"
#include "views/Layout.h"
#include "views/Views.h"

#ifndef SCP_SOURCE_DIR
#define SCP_SOURCE_DIR "."
#endif

namespace fs = std::filesystem;
using namespace scp;

namespace {

const int kDefaultPort = 8080;
const std::chrono::seconds kHousekeepingInterval{60};

struct Options {
    int port = kDefaultPort;
    bool reset = false;
    bool fullDemo = false;
    // No HTTPS in the prototype (README, known limits), so other devices are let in only when asked for.
    bool lan = false;
};

Options parseOptions(int argc, char** argv) {
    Options options;
    for (int i = 1; i < argc; ++i) {
        const std::string argument = argv[i];
        if (argument == "--reset") {
            options.reset = true;
        } else if (argument == "--full-demo") {
            options.fullDemo = true;
        } else if (argument == "--lan") {
            options.lan = true;
        } else if (argument == "--port" && i + 1 < argc) {
            options.port = std::atoi(argv[++i]);
        } else {
            std::cout << "Usage: smart_campus_parking [--port 8080] [--reset | --full-demo] [--lan]\n";
            std::exit(argument == "--help" ? 0 : 1);
        }
    }
    if (options.port < 1 || options.port > 65535) {
        std::cerr << "The port must be a number between 1 and 65535.\n";
        std::exit(1);
    }
    return options;
}

/// Finds the project folder (the one that contains web/static), wherever the
/// program was started from: the project root, a build folder or Visual Studio.
fs::path findProjectRoot(const char* programPath) {
    std::vector<fs::path> startingPoints = {fs::current_path()};
    std::error_code ignored;
    const fs::path program = fs::absolute(programPath, ignored);
    if (!ignored) {
        startingPoints.push_back(program.parent_path());
    }
    for (fs::path folder : startingPoints) {
        for (int depth = 0; depth < 6 && !folder.empty(); ++depth) {
            if (fs::exists(folder / "web" / "static" / "style.css")) {
                return folder;
            }
            if (folder == folder.parent_path()) {
                break;
            }
            folder = folder.parent_path();
        }
    }
    return fs::path(SCP_SOURCE_DIR);  // where the project was when it was built
}

}  // namespace

int main(int argc, char** argv) {
    try {
        const Options options = parseOptions(argc, argv);
        const fs::path root = findProjectRoot(argv[0]);
        const fs::path dataFolder = root / "data";
        fs::create_directories(dataFolder);

        // --- The outside world: every device is simulated in the prototype -------
        AdjustableClock clock;
        SimulatedPaymentGateway paymentGateway;
        SimulatedPlateRecognizer plateRecognizer;
        SimulatedBarrier barrier;
        Sha256PasswordHasher passwordHasher;
        LocalFileStorage files((dataFolder / "uploads").string());

        // --- Model layer ---------------------------------------------------------
        Application app((dataFolder / "parking.db").string(),
                        ExternalSystems{clock, paymentGateway, plateRecognizer, barrier, passwordHasher});

        if (options.reset || options.fullDemo) {
            clearAllData(app.database());
            std::cout << "All stored data was deleted.\n";
        }
        const std::optional<std::string> savedOffset = app.settings().get(kClockOffsetSetting);
        if (savedOffset.has_value()) {
            clock.setOffset(std::chrono::seconds(std::atoll(savedOffset->c_str())));
        }
        if (options.fullDemo) {
            // The seeder lives two weeks of campus activity by moving this clock, then comes back to now.
            ShowcaseDataSeeder(app, [&clock](TimePoint time) {
                const auto offset = time - std::chrono::system_clock::now();
                clock.setOffset(std::chrono::duration_cast<std::chrono::seconds>(offset));
            }).seed();
            clock.reset();
            std::cout << "The full demo data was loaded: demo accounts plus two weeks of campus activity.\n";
        } else if (DemoDataSeeder(app).seedIfEmpty()) {
            std::cout << "The database was empty, so the demo data was loaded.\n";
        }
        app.allowLists().syncAllowLists();
        app.maintenance().runAll();

        // --- Controllers -----------------------------------------------------------
        WebContext web{app, files, clock, barrier, paymentGateway};
        std::vector<std::unique_ptr<BaseController>> controllers;
        controllers.push_back(std::make_unique<AuthController>(web));
        controllers.push_back(std::make_unique<MemberController>(web));
        controllers.push_back(std::make_unique<VehicleController>(web));
        controllers.push_back(std::make_unique<PermitController>(web));
        controllers.push_back(std::make_unique<PaymentController>(web));
        controllers.push_back(std::make_unique<ViolationController>(web));
        controllers.push_back(std::make_unique<ParkingController>(web));
        controllers.push_back(std::make_unique<VisitorPassController>(web));
        controllers.push_back(std::make_unique<GateAccessController>(web));
        controllers.push_back(std::make_unique<SimulatorController>(web));
        controllers.push_back(std::make_unique<AdminController>(web));
        controllers.push_back(std::make_unique<FinanceController>(web));

        http::Router router;
        for (const std::unique_ptr<BaseController>& controller : controllers) {
            controller->registerRoutes(router);  // polymorphic: each controller adds its own URLs
        }

        // --- Web server ---------------------------------------------------------------
        http::ServerHooks hooks;
        hooks.loadUser = [&app](Id userId) { return std::shared_ptr<User>(app.auth().findUser(userId)); };
        hooks.renderError = [](http::RequestContext& context, int status, const std::string& title,
                               const std::string& message) {
            views::PageChrome chrome;
            chrome.title = title;
            chrome.user = context.user.get();
            const std::string home = context.user != nullptr ? context.user->homePath() : "/login";
            return views::renderPage(chrome, views::errorPage(status, title, message, home));
        };
        auto lastHousekeeping = std::chrono::steady_clock::now();
        hooks.beforeRequest = [&app, &lastHousekeeping] {
            const auto now = std::chrono::steady_clock::now();
            if (now - lastHousekeeping >= kHousekeepingInterval) {
                lastHousekeeping = now;
                app.maintenance().runAll();
            }
        };

        http::HttpServer server(router, hooks, (root / "web" / "static").string());

        std::cout << "\nSmart Campus Parking is running.\n"
                  << "  Open this address in your browser:  http://localhost:" << options.port << "\n"
                  << "  Data is stored in:                  " << (dataFolder / "parking.db").string() << "\n"
                  << "  Demo password for every account:    " << DemoDataSeeder::kDemoPassword << "\n";
        if (options.lan) {
            std::cout << "  Phones on the same Wi-Fi:            http://<this computer's IPv4 address>:" << options.port
                      << "  (run ipconfig to see it; allow the program if Windows Firewall asks)\n";
        }
        std::cout << "  Press Ctrl+C in this window to stop.\n" << std::endl;

        if (!server.listen(options.lan ? "0.0.0.0" : "127.0.0.1", options.port)) {
            std::cerr << "Could not open port " << options.port
                      << ". Another program may be using it; try:  smart_campus_parking --port 8081\n";
            return 1;
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "The program stopped because of an error: " << error.what() << "\n";
        return 1;
    }
}
