#pragma once

#include <string>

#include "config/AppConfig.h"
#include "repositories/sqlite/Database.h"
#include "repositories/sqlite/SqliteRepositories.h"
#include "services/AdminService.h"
#include "services/AuthService.h"
#include "services/GateAccessService.h"
#include "services/MaintenanceService.h"
#include "services/ParkingSpaceService.h"
#include "services/PaymentService.h"
#include "services/PermitService.h"
#include "services/Ports.h"
#include "services/ReportService.h"
#include "services/SupportServices.h"
#include "services/VehicleService.h"
#include "services/ViolationService.h"
#include "services/VisitorPassService.h"

namespace scp {

/// The systems outside the model layer that the application talks to.
/// main.cpp passes the simulated devices; the tests pass their fakes.
struct ExternalSystems {
    const Clock& clock;
    PaymentGateway& paymentGateway;
    const PlateRecognizer& plateRecognizer;
    Barrier& barrier;
    const PasswordHasher& passwordHasher;
};

/// The COMPOSITION ROOT: the one place where concrete classes are chosen and
/// wired together (Dependency Injection by constructor).
///
/// Every service receives the abstractions it needs through its constructor
/// and never creates a repository or device itself. Swapping SQLite for another
/// database, or the simulated gateway for a real one, means changing this
/// class and nothing else.
class Application {
public:
    /// `databasePath` is a file name, or ":memory:" for a throw-away database.
    Application(const std::string& databasePath, const ExternalSystems& external, const AppConfig& config = {});
    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;

    // --- Services (the model layer's public face, used by controllers and tests) ---
    AuthService& auth() { return auth_; }
    VehicleService& vehicles() { return vehicleService_; }
    PermitService& permits() { return permitService_; }
    PaymentService& payments() { return paymentService_; }
    VisitorPassService& visitorPasses() { return visitorPassService_; }
    ParkingSpaceService& parking() { return parkingService_; }
    GateAccessService& gate() { return gateService_; }
    ViolationService& violations() { return violationService_; }
    AdminService& admin() { return adminService_; }
    ReportService& reports() { return reportService_; }
    MaintenanceService& maintenance() { return maintenanceService_; }
    NotificationService& notifications() { return notificationService_; }
    AuditService& audit() { return auditService_; }
    AllowListService& allowLists() { return allowListService_; }

    // --- Repositories (used by the seeder and by tests that inspect stored data) ---
    UserRepository& userRepository() { return users_; }
    VehicleRepository& vehicleRepository() { return vehicles_; }
    PermitRepository& permitRepository() { return permits_; }
    ParkingLotRepository& lotRepository() { return lots_; }
    GateRepository& gateRepository() { return gates_; }
    AccessLogRepository& accessLogRepository() { return accessLogs_; }
    ViolationRepository& violationRepository() { return violations_; }
    TariffRepository& tariffRepository() { return tariffs_; }
    ViolationRuleRepository& ruleRepository() { return rules_; }
    SettingsRepository& settings() { return settings_; }

    Database& database() { return database_; }
    const AppConfig& config() const { return config_; }
    const Clock& clock() const { return external_.clock; }

private:
    AppConfig config_;
    ExternalSystems external_;

    // Storage (FR3 PID)
    Database database_;
    SqliteUserRepository users_;
    SqliteVehicleRepository vehicles_;
    SqlitePermitRepository permits_;
    SqliteVisitorPassRepository visitorPasses_;
    SqliteParkingLotRepository lots_;
    SqliteGateRepository gates_;
    SqliteAccessLogRepository accessLogs_;
    SqliteViolationRepository violations_;
    SqliteAppealRepository appeals_;
    SqlitePaymentRepository payments_;
    SqliteViolationRuleRepository rules_;
    SqliteTariffRepository tariffs_;
    SqliteNotificationRepository notifications_;
    SqliteAuditLogRepository auditLogs_;
    SqliteSettingsRepository settings_;

    // Services, declared in dependency order (members are constructed top to bottom)
    NotificationService notificationService_;
    AuditService auditService_;
    AllowListService allowListService_;
    AuthService auth_;
    ParkingSpaceService parkingService_;
    PaymentService paymentService_;
    PermitService permitService_;
    VehicleService vehicleService_;
    VisitorPassService visitorPassService_;
    ViolationService violationService_;
    GateAccessService gateService_;
    AdminService adminService_;
    ReportService reportService_;
    MaintenanceService maintenanceService_;
};

}  // namespace scp
