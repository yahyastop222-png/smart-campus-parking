#pragma once

#include "config/AppConfig.h"
#include "repositories/Repositories.h"
#include "services/ParkingSpaceService.h"
#include "services/PermitService.h"
#include "services/Ports.h"
#include "services/VisitorPassService.h"

namespace scp {

/// What one housekeeping run changed.
struct MaintenanceSummary {
    int accessLogsPurged = 0;
    int reservationsReleased = 0;
    int permitOwnersUpdated = 0;
    int visitorPassesExpired = 0;
};

/// Time-driven housekeeping. In production this would run on a schedule; the
/// prototype runs it at start-up, about once a minute while serving pages, and
/// on demand from the simulator page.
class MaintenanceService {
public:
    MaintenanceService(AccessLogRepository& accessLogs, PermitService& permits, VisitorPassService& visitorPasses,
                       ParkingSpaceService& parking, const Clock& clock, const AppConfig& config);

    MaintenanceSummary runAll();

    /// Phase 1 constraint: "unless vehicle access logs are correlated to
    /// violations, all records must be purged within 30 days". Returns how many were deleted.
    int purgeOldAccessLogs();

private:
    AccessLogRepository& accessLogs_;
    PermitService& permits_;
    VisitorPassService& visitorPasses_;
    ParkingSpaceService& parking_;
    const Clock& clock_;
    const AppConfig& config_;
};

}  // namespace scp
