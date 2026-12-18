#include "services/MaintenanceService.h"

namespace scp {

MaintenanceService::MaintenanceService(AccessLogRepository& accessLogs, PermitService& permits,
                                       VisitorPassService& visitorPasses, ParkingSpaceService& parking,
                                       const Clock& clock, const AppConfig& config)
    : accessLogs_(accessLogs),
      permits_(permits),
      visitorPasses_(visitorPasses),
      parking_(parking),
      clock_(clock),
      config_(config) {}

MaintenanceSummary MaintenanceService::runAll() {
    MaintenanceSummary summary;
    summary.accessLogsPurged = purgeOldAccessLogs();
    summary.reservationsReleased = parking_.releaseExpiredReservations();  // STD-2 "Reserved Expiration"
    summary.permitOwnersUpdated = permits_.refreshAllStatuses();           // STD-1 expiry and suspension
    summary.visitorPassesExpired = visitorPasses_.expireUnusedPasses();
    return summary;
}

int MaintenanceService::purgeOldAccessLogs() {
    int purged = 0;
    const TimePoint now = clock_.now();
    for (const AccessLog& log : accessLogs_.findAll()) {
        // The rule itself lives on AccessLog; this loop only applies it.
        if (log.isEligibleForPurge(now, config_.accessLogRetentionDays)) {
            accessLogs_.remove(log.id());
            ++purged;
        }
    }
    return purged;
}

}  // namespace scp
