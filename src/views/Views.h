#pragma once

#include <map>
#include <optional>
#include <string>
#include <vector>

#include "models/Appeal.h"
#include "models/CampusMember.h"
#include "models/DigitalPermit.h"
#include "models/FeeSchedule.h"
#include "models/Gate.h"
#include "models/ParkingLot.h"
#include "models/Payment.h"
#include "models/Records.h"
#include "models/Vehicle.h"
#include "models/Violation.h"
#include "models/VisitorPass.h"
#include "services/GateAccessService.h"
#include "services/MaintenanceService.h"
#include "services/ParkingSpaceService.h"
#include "services/PermitService.h"
#include "services/ReportService.h"
#include "services/ViolationService.h"
#include "services/VisitorPassService.h"

namespace scp::views {

// THE VIEW LAYER OF MVC.
//
// Every function here receives data that a controller has already fetched and
// returns the HTML body of one page. Views contain no business rules and call
// no service: they could be replaced by a mobile app or a desktop window
// without changing the model layer.
//
// Where a page needs several things at once, the controller fills a small
// "page model" struct (declared next to the page that uses it).

/// Display names for ids (users, lots, gates) that a page needs to show.
using NameMap = std::map<Id, std::string>;
std::string nameOf(const NameMap& names, Id id);
std::string nameOf(const NameMap& names, const std::optional<Id>& id, const std::string& whenEmpty);

// ---------------------------------------------------------------------------
// Sign-in, profile, notifications, errors                      (AuthViews.cpp)
// ---------------------------------------------------------------------------
struct DemoAccount {
    std::string role;
    std::string email;
};
std::string loginPage(const std::string& email, const std::vector<DemoAccount>& demoAccounts,
                      const std::string& demoPassword);
std::string profilePage(const User& user);
std::string notificationsPage(const std::vector<Notification>& inbox);
std::string errorPage(int status, const std::string& title, const std::string& message, const std::string& homePath);

// ---------------------------------------------------------------------------
// Welcome page for people who are not signed in               (LandingViews.cpp)
// ---------------------------------------------------------------------------
struct LandingModel {
    std::vector<LotAvailability> lots;  // live numbers
    std::vector<std::pair<PermitPlan, Money>> permitPrices;
    Money visitorHourlyRate;
    std::vector<ViolationRule> fines;
    int visitorGraceMinutes = 0;
    int spotHoldMinutes = 0;
    int maxVehicles = 0;
    int fineDueDays = 0;
    int appealWindowDays = 0;
    int gateDecisionLimitMs = 0;
    int occupancyUpdateLimitMs = 0;
};
/// The whole document: this page has its own frame, without the side navigation.
std::string landingPage(const LandingModel& model);
/// The live lot figures on the welcome page, refetched every 2 seconds.
std::string landingLotsFragment(const std::vector<LotAvailability>& lots);

// ---------------------------------------------------------------------------
// Campus member                                                (MemberViews.cpp)
// ---------------------------------------------------------------------------
struct MemberOverviewModel {
    std::string firstName;
    std::vector<Vehicle> vehicles;
    std::vector<DigitalPermit> permits;
    std::vector<Violation> tickets;
    std::vector<Notification> notifications;
    std::vector<LotAvailability> availability;
};
std::string memberOverviewPage(const MemberOverviewModel& model);

/// One registered vehicle with where it is now and what removing it would end.
struct VehicleRow {
    Vehicle vehicle;
    std::optional<AccessLog> session;         // the open entry record, when the car is inside
    std::string gateName;                     // the gate it entered through
    std::optional<SpotAssignment> bay;        // the bay held for it or parked in
    std::vector<DigitalPermit> permitsToEnd;  // permits that cover only this car
};
std::string vehiclesPage(const std::vector<VehicleRow>& rows, int maxVehicles);

/// "Find my car": where one vehicle is, with the drawing of the way to its bay.
struct FindCarModel {
    VehicleRow row;
    std::optional<ParkingLot> lot;  // the lot of row.bay
};
std::string findCarPage(const FindCarModel& model);

struct PermitsPageModel {
    std::vector<DigitalPermit> permits;
    std::vector<PermitOffer> offers;
    std::vector<Vehicle> vehicles;
    std::string memberCategory;
};
std::string permitsPage(const PermitsPageModel& model);

struct PermitDetailModel {
    DigitalPermit permit;
    std::vector<Vehicle> ownerVehicles;
    std::vector<std::pair<PermitPlan, Money>> renewalPrices;
    bool cashPending = false;
};
std::string permitDetailPage(const PermitDetailModel& model);

std::string ticketsPage(const std::vector<Violation>& tickets);

struct TicketDetailModel {
    Violation ticket;
    std::string lotName;
    std::optional<Appeal> appeal;
    bool canAppeal = false;
    int appealWindowDays = 0;
    bool cashPending = false;
};
std::string ticketDetailPage(const TicketDetailModel& model);

/// The item on the "choose how to pay" page.
struct PaymentPageModel {
    std::string kind;  // "permit" or "ticket": part of the form's URL
    Id itemId = 0;
    std::string description;
    Money amount;
    std::string backPath;
};
std::string paymentPage(const PaymentPageModel& model);
std::string paymentsPage(const std::vector<Payment>& payments);
std::string receiptPage(const Payment& payment, const std::string& backPath);
std::string hostedVisitorsPage(const std::vector<VisitorPass>& passes, bool canSponsor);

// ---------------------------------------------------------------------------
// Parking map                                                 (ParkingViews.cpp)
// ---------------------------------------------------------------------------
/// What a click on a bay does.
struct MapControls {
    /// Simulator: every bay is a button that simulates the parking camera seeing a car arrive or leave.
    bool cameraControls = false;
    /// Lots in which a free bay is a button that holds it for the driver. The
    /// buttons send "spot=<lot id>-<spot id>" to the form the map is placed in.
    std::vector<Id> choosableLots;
};
/// The lots drawn as painted bays.
std::string lotsFragment(const std::vector<ParkingLot>& lots, const std::string& highlightPlate,
                         const MapControls& controls);
/// A drawing of one lot with the way from its entrance to one bay, and the same
/// way in words. Empty when the spot is not in the lot.
std::string bayGuide(const ParkingLot& lot, Id spotId, const std::string& plate);
/// The key under the map: what each colour and pattern of bay means.
std::string mapLegend(bool withChoosable);
struct ParkingPageModel {
    std::vector<ParkingLot> lots;
    std::vector<Vehicle> myVehicles;      // empty unless a member is signed in
    std::vector<ZoneType> permitZones;    // zones the member has an active permit for (SD-4 getPermitZone)
    std::vector<Id> choosableLots;        // lots in those zones: their free bays can be clicked
    std::optional<SpotAssignment> route;  // set after "Find me a spot"
    std::string routePlate;
    int holdMinutes = 0;
};
std::string parkingPage(const ParkingPageModel& model);

// ---------------------------------------------------------------------------
// Visitor portal, gate and simulator                             (GateViews.cpp)
// ---------------------------------------------------------------------------
struct VisitorPortalModel {
    std::string name, contact, plate, visitTime, hostEmail;  // what was typed, to refill after an error
    Money hourlyRate;
    int graceMinutes = 0;
    int spacesAvailable = 0;
};
std::string visitorPortalPage(const VisitorPortalModel& model);
/// The visitor's own spot picker on the pass page. No lots when the pass can no longer be used.
struct VisitorSpotPicker {
    std::vector<ParkingLot> lots;  // the Visitor-zone lots
    int holdMinutes = 0;
};
std::string visitorPassPage(const VisitorPass& pass, const std::optional<ExitQuote>& quote,
                            const VisitorSpotPicker& picker);

struct GatePageModel {
    std::vector<Gate> gates;
    NameMap lotNames;  // by lot id
    Id selectedGateId = 0;
    std::string direction = "ENTRY";
    std::string plate, color, model, qrToken;  // what was typed
    bool plateReadable = true;
    std::optional<GateDecision> decision;
    std::optional<ParkingLot> guideLot;  // the lot of decision->spot, for "Guide me to my bay"
    std::vector<AccessLog> recentLogs;
    NameMap gateNames;
};
std::string gatePage(const GatePageModel& model);

struct SimulatorPageModel {
    std::string currentTime;
    std::string offsetDescription;  // "Real time" or "+2 h 00 min ahead of real time"
    std::vector<ParkingLot> lots;
    std::vector<Gate> gates;
    std::map<Id, bool> barrierFaults;  // by gate id
    bool refundsAvailable = true;
    std::optional<MaintenanceSummary> lastMaintenance;
};
std::string simulatorPage(const SimulatorPageModel& model);

// ---------------------------------------------------------------------------
// Security officer                                             (StaffViews.cpp)
// ---------------------------------------------------------------------------
std::string securityAlertsFragment(const std::vector<Notification>& alerts);
struct SecurityPageModel {
    std::vector<ParkingLot> lots;
    std::vector<Gate> gates;
    std::vector<ViolationRule> rules;
    std::vector<Notification> alerts;
    std::optional<VehicleCheck> check;
    Id checkedLotId = 0;
};
std::string securityPage(const SecurityPageModel& model);
std::string officerTicketsPage(const std::vector<Violation>& tickets, const NameMap& lotNames);

// ---------------------------------------------------------------------------
// Parking admin                                                (StaffViews.cpp)
// ---------------------------------------------------------------------------
struct AdminOverviewModel {
    std::vector<LotAvailability> availability;
    int heldRequests = 0;
    int pendingAppeals = 0;
    int activePermits = 0;
    int openTickets = 0;
    std::vector<AuditLog> recentAudit;
};
std::string adminOverviewPage(const AdminOverviewModel& model);

struct FeesPageModel {
    std::vector<Tariff> tariffs;
    std::vector<ViolationRule> rules;
    Money visitorRateNow;
    std::vector<PermitOffer> permitPricesNow;
    TimePoint now{};
};
std::string feesPage(const FeesPageModel& model);
std::string lotsAdminPage(const std::vector<ParkingLot>& lots);
std::string permitRequestsPage(const std::vector<DigitalPermit>& held, const NameMap& ownerNames);

struct AppealRow {
    Appeal appeal;
    Violation ticket;
    std::string appellantName;
};
std::string appealsPage(const std::vector<AppealRow>& rows);
std::string reportsPage(const SystemReport& report, const std::string& fromValue, const std::string& toValue);
std::string auditPage(const std::vector<AuditLog>& entries);
std::string accessLogsPage(const std::vector<AccessLog>& logs, const NameMap& gateNames, int retentionDays);

// ---------------------------------------------------------------------------
// Finance officer                                              (StaffViews.cpp)
// ---------------------------------------------------------------------------
std::string cashDeskPage(const std::vector<Payment>& pendingCash, const NameMap& payerNames);
std::string financePaymentsPage(const std::vector<Payment>& payments, const std::vector<Refund>& refunds,
                                const NameMap& payerNames);

}  // namespace scp::views
