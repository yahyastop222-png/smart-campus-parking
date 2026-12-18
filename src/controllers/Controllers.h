#pragma once

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "controllers/BaseController.h"
#include "models/Payable.h"
#include "services/MaintenanceService.h"

namespace scp {

// One controller per area of the system. Each .cpp file in this folder
// implements one of these classes. The URL table of every controller is at the
// top of its registerRoutes() function.

/// Sign-in and sign-out, profile, notifications and uploaded files.
class AuthController : public BaseController {
public:
    explicit AuthController(WebContext& web) : BaseController(web) {}
    void registerRoutes(http::Router& router) override;

private:
    http::Response home(http::RequestContext& context);
    http::Response welcomeLots(http::RequestContext& context);
    http::Response showLogin(http::RequestContext& context);
    http::Response login(http::RequestContext& context);
    http::Response logout(http::RequestContext& context);
    http::Response showProfile(http::RequestContext& context);
    http::Response updateProfile(http::RequestContext& context);
    http::Response changePassword(http::RequestContext& context);
    http::Response showNotifications(http::RequestContext& context);
    http::Response markNotificationRead(http::RequestContext& context);
    http::Response serveUpload(http::RequestContext& context);
};

/// A campus member's overview page and hosted visitors.
class MemberController : public BaseController {
public:
    explicit MemberController(WebContext& web) : BaseController(web) {}
    void registerRoutes(http::Router& router) override;

private:
    http::Response overview(http::RequestContext& context);
    http::Response visitors(http::RequestContext& context);
    http::Response sponsorVisitor(http::RequestContext& context);
};

/// UC-01 Register Vehicles.
class VehicleController : public BaseController {
public:
    explicit VehicleController(WebContext& web) : BaseController(web) {}
    void registerRoutes(http::Router& router) override;

private:
    http::Response list(http::RequestContext& context);
    http::Response find(http::RequestContext& context);
    http::Response registerVehicle(http::RequestContext& context);
    http::Response update(http::RequestContext& context);
    http::Response remove(http::RequestContext& context);
};

/// UC-02 Purchase / Renew Digital Permit.
class PermitController : public BaseController {
public:
    explicit PermitController(WebContext& web) : BaseController(web) {}
    void registerRoutes(http::Router& router) override;

private:
    http::Response list(http::RequestContext& context);
    http::Response request(http::RequestContext& context);
    http::Response detail(http::RequestContext& context);
    http::Response renew(http::RequestContext& context);
    http::Response linkVehicle(http::RequestContext& context);
    http::Response unlinkVehicle(http::RequestContext& context);
};

/// <<include>> Process payment for permits and fines, and the member's receipts.
class PaymentController : public BaseController {
public:
    explicit PaymentController(WebContext& web) : BaseController(web) {}
    void registerRoutes(http::Router& router) override;

private:
    http::Response showPayment(http::RequestContext& context);
    http::Response pay(http::RequestContext& context);
    http::Response history(http::RequestContext& context);
    http::Response receipt(http::RequestContext& context);

    /// The permit or ticket named in the URL, behind the Payable interface.
    std::unique_ptr<Payable> loadPayable(const std::string& kind, Id itemId, Id memberId);
    static std::string backPathFor(const std::string& kind, Id itemId);
};

/// UC-04 View Violation / Fine (member side) and UC-07 File Violation Tickets (officer side).
class ViolationController : public BaseController {
public:
    explicit ViolationController(WebContext& web) : BaseController(web) {}
    void registerRoutes(http::Router& router) override;

private:
    // Member
    http::Response myTickets(http::RequestContext& context);
    http::Response ticketDetail(http::RequestContext& context);
    http::Response appeal(http::RequestContext& context);
    // Security officer
    http::Response patrol(http::RequestContext& context);
    http::Response checkVehicle(http::RequestContext& context);
    http::Response issueTicket(http::RequestContext& context);
    http::Response issuedTickets(http::RequestContext& context);
    http::Response overrideGate(http::RequestContext& context);
    http::Response alerts(http::RequestContext& context);

    http::Response renderPatrol(http::RequestContext& context, const std::optional<VehicleCheck>& check, Id lotId);
};

/// The live parking map (US-03, SD-4).
class ParkingController : public BaseController {
public:
    explicit ParkingController(WebContext& web) : BaseController(web) {}
    void registerRoutes(http::Router& router) override;

private:
    http::Response map(http::RequestContext& context);
    http::Response live(http::RequestContext& context);
    http::Response navigate(http::RequestContext& context);

    http::Response renderMap(http::RequestContext& context, const std::optional<SpotAssignment>& route,
                             const std::string& routePlate);
    std::vector<ZoneType> activePermitZones(const http::RequestContext& context);
    /// The lots in the given zones: their free bays can be clicked to hold them.
    static std::vector<Id> choosableLots(const std::vector<ParkingLot>& lots, const std::vector<ZoneType>& zones);
};

/// UC-05 Request Visitor Pass (public: no sign-in).
class VisitorPassController : public BaseController {
public:
    explicit VisitorPassController(WebContext& web) : BaseController(web) {}
    void registerRoutes(http::Router& router) override;

private:
    http::Response portal(http::RequestContext& context);
    http::Response requestPass(http::RequestContext& context);
    http::Response showPass(http::RequestContext& context);
    http::Response holdSpot(http::RequestContext& context);
    http::Response liveMap(http::RequestContext& context);

    VisitorPass passFromPath(const http::RequestContext& context);
};

/// UC-03 and UC-06: the simulated gate hardware talking to GIVIAS.
/// (The Phase 2 class called GateController is the model class `Gate`.)
class GateAccessController : public BaseController {
public:
    explicit GateAccessController(WebContext& web) : BaseController(web) {}
    void registerRoutes(http::Router& router) override;

private:
    http::Response show(http::RequestContext& context);
    http::Response vehicleArrives(http::RequestContext& context);
    http::Response qrScanned(http::RequestContext& context);
};

/// Controls for the simulated cameras, clock, network and devices.
class SimulatorController : public BaseController {
public:
    explicit SimulatorController(WebContext& web) : BaseController(web) {}
    void registerRoutes(http::Router& router) override;

private:
    http::Response show(http::RequestContext& context);
    http::Response moveClock(http::RequestContext& context);
    http::Response cameraEvent(http::RequestContext& context);
    http::Response setGateLink(http::RequestContext& context);
    http::Response setBarrierFault(http::RequestContext& context);
    http::Response setGatewayRefunds(http::RequestContext& context);
    http::Response runMaintenance(http::RequestContext& context);

    std::optional<MaintenanceSummary> lastMaintenance_;
};

/// UC-08 Update Parking Fees / Lot Capacity, permit and appeal reviews, reports (US-12).
class AdminController : public BaseController {
public:
    explicit AdminController(WebContext& web) : BaseController(web) {}
    void registerRoutes(http::Router& router) override;

private:
    http::Response overview(http::RequestContext& context);
    http::Response fees(http::RequestContext& context);
    http::Response addTariff(http::RequestContext& context);
    http::Response updateRule(http::RequestContext& context);
    http::Response lots(http::RequestContext& context);
    http::Response updateCapacity(http::RequestContext& context);
    http::Response setSpotService(http::RequestContext& context);
    http::Response permitRequests(http::RequestContext& context);
    http::Response decidePermit(http::RequestContext& context);
    http::Response appeals(http::RequestContext& context);
    http::Response decideAppeal(http::RequestContext& context);
    http::Response reports(http::RequestContext& context);
    http::Response reportsCsv(http::RequestContext& context);
    http::Response audit(http::RequestContext& context);
    http::Response accessLogs(http::RequestContext& context);

    /// Reads the report period from the query string (default: the last 30 days).
    struct Period {
        TimePoint from;
        TimePoint to;
        std::string fromValue;
        std::string toValue;
    };
    Period readPeriod(const http::Request& request) const;
};

/// Cash confirmations and UC-09 Process Refunds.
class FinanceController : public BaseController {
public:
    explicit FinanceController(WebContext& web) : BaseController(web) {}
    void registerRoutes(http::Router& router) override;

private:
    http::Response cashDesk(http::RequestContext& context);
    http::Response decideCash(http::RequestContext& context);
    http::Response payments(http::RequestContext& context);
    http::Response refund(http::RequestContext& context);

    /// Names of the people who made these payments, by user id.
    std::map<Id, std::string> payerNames(const std::vector<Payment>& payments) const;
};

}  // namespace scp
