#pragma once

#include <array>
#include <string>
#include <vector>

#include "config/AppConfig.h"
#include "models/Money.h"
#include "repositories/Repositories.h"
#include "services/ParkingSpaceService.h"

namespace scp {

/// The figures university management asked for (US-12, stakeholder "University management").
struct SystemReport {
    TimePoint from{};
    TimePoint to{};

    // Busy parking times
    int entriesGranted = 0;
    int entriesDenied = 0;
    std::array<int, 24> entriesByHour{};  // index = hour of day
    int busiestHour = -1;                 // -1 when there were no entries

    // Revenue ("ticket sales")
    Money permitRevenue;
    Money visitorRevenue;
    Money fineRevenue;
    Money refunded;
    Money netRevenue;

    // Enforcement
    int ticketsIssued = 0;
    int ticketsPaid = 0;
    int ticketsUnpaid = 0;
    int ticketsUnderAppeal = 0;
    int ticketsWaived = 0;

    // Snapshot of right now
    int activePermits = 0;
    std::vector<LotAvailability> occupancyNow;
};

/// Class diagram: ParkingAdmin.generateSystemReport(startDate, endDate).
class ReportService {
public:
    ReportService(AccessLogRepository& accessLogs, PaymentRepository& payments, ViolationRepository& violations,
                  PermitRepository& permits, ParkingSpaceService& parking);

    SystemReport generate(TimePoint from, TimePoint to) const;
    /// The same report as CSV text, for download.
    std::string toCsv(const SystemReport& report) const;

private:
    AccessLogRepository& accessLogs_;
    PaymentRepository& payments_;
    ViolationRepository& violations_;
    PermitRepository& permits_;
    ParkingSpaceService& parking_;
};

}  // namespace scp
