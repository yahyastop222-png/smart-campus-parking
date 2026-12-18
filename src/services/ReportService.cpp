#include "services/ReportService.h"

#include <cstddef>

#include "common/Errors.h"
#include "common/TimeUtil.h"

namespace scp {

namespace {

bool isWithin(TimePoint time, TimePoint from, TimePoint to) {
    return time >= from && time < to;
}

}  // namespace

ReportService::ReportService(AccessLogRepository& accessLogs, PaymentRepository& payments,
                             ViolationRepository& violations, PermitRepository& permits, ParkingSpaceService& parking)
    : accessLogs_(accessLogs), payments_(payments), violations_(violations), permits_(permits), parking_(parking) {}

SystemReport ReportService::generate(TimePoint from, TimePoint to) const {
    if (to <= from) {
        throw ValidationError("The report end date must be after the start date.");
    }
    SystemReport report;
    report.from = from;
    report.to = to;

    // Busy parking times: gate entries per hour of the day.
    for (const AccessLog& log : accessLogs_.findAll()) {
        if (log.direction() != GateDirection::Entry || !isWithin(log.entryTimestamp(), from, to)) {
            continue;
        }
        if (log.wasGranted()) {
            ++report.entriesGranted;
            ++report.entriesByHour[static_cast<std::size_t>(localHourOf(log.entryTimestamp()))];
        } else {
            ++report.entriesDenied;
        }
    }
    int busiestCount = 0;
    for (std::size_t hour = 0; hour < report.entriesByHour.size(); ++hour) {
        if (report.entriesByHour[hour] > busiestCount) {
            busiestCount = report.entriesByHour[hour];
            report.busiestHour = static_cast<int>(hour);
        }
    }

    // Revenue: completed payments in the period, by what they paid for.
    for (const Payment& payment : payments_.findAll()) {
        if (!payment.completedAt().has_value() || !isWithin(*payment.completedAt(), from, to)) {
            continue;
        }
        switch (payment.payableType()) {
            case PayableType::Permit:
                report.permitRevenue += payment.amount();
                break;
            case PayableType::VisitorPass:
                report.visitorRevenue += payment.amount();
                break;
            case PayableType::Violation:
                report.fineRevenue += payment.amount();
                break;
        }
    }
    for (const Refund& refund : payments_.findRefunds()) {
        if (isWithin(refund.createdAt, from, to)) {
            report.refunded += refund.amount;
        }
    }
    report.netRevenue = report.permitRevenue + report.visitorRevenue + report.fineRevenue - report.refunded;

    // Enforcement: tickets issued in the period, by their current status.
    for (const Violation& violation : violations_.findAll()) {
        if (!isWithin(violation.issuedAt(), from, to)) {
            continue;
        }
        ++report.ticketsIssued;
        switch (violation.status()) {
            case ViolationStatus::Paid:
                ++report.ticketsPaid;
                break;
            case ViolationStatus::Unpaid:
                ++report.ticketsUnpaid;
                break;
            case ViolationStatus::UnderAppeal:
                ++report.ticketsUnderAppeal;
                break;
            case ViolationStatus::Waived:
                ++report.ticketsWaived;
                break;
            case ViolationStatus::Detected:
            case ViolationStatus::Dismissed:
                break;
        }
    }

    for (const DigitalPermit& permit : permits_.findAll()) {
        if (permit.status() == PermitStatus::Active) {
            ++report.activePermits;
        }
    }
    report.occupancyNow = parking_.availability();
    return report;
}

std::string ReportService::toCsv(const SystemReport& report) const {
    std::string csv;
    csv += "Smart Campus Parking report\n";
    csv += "Period," + formatDateTime(report.from) + "," + formatDateTime(report.to) + "\n\n";

    csv += "Section,Metric,Value\n";
    csv += "Gate,Entries granted," + std::to_string(report.entriesGranted) + "\n";
    csv += "Gate,Entries denied," + std::to_string(report.entriesDenied) + "\n";
    csv += "Gate,Busiest hour," +
           (report.busiestHour < 0 ? std::string("n/a") : std::to_string(report.busiestHour) + ":00") + "\n";
    csv += "Revenue,Permits (EGP)," + report.permitRevenue.plain() + "\n";
    csv += "Revenue,Visitor parking (EGP)," + report.visitorRevenue.plain() + "\n";
    csv += "Revenue,Fines (EGP)," + report.fineRevenue.plain() + "\n";
    csv += "Revenue,Refunded (EGP)," + report.refunded.plain() + "\n";
    csv += "Revenue,Net (EGP)," + report.netRevenue.plain() + "\n";
    csv += "Tickets,Issued," + std::to_string(report.ticketsIssued) + "\n";
    csv += "Tickets,Paid," + std::to_string(report.ticketsPaid) + "\n";
    csv += "Tickets,Unpaid," + std::to_string(report.ticketsUnpaid) + "\n";
    csv += "Tickets,Under appeal," + std::to_string(report.ticketsUnderAppeal) + "\n";
    csv += "Tickets,Waived," + std::to_string(report.ticketsWaived) + "\n";
    csv += "Permits,Active now," + std::to_string(report.activePermits) + "\n\n";

    csv += "Hour of day,Entries\n";
    for (std::size_t hour = 0; hour < report.entriesByHour.size(); ++hour) {
        csv += std::to_string(hour) + ":00," + std::to_string(report.entriesByHour[hour]) + "\n";
    }

    csv += "\nLot,Zone,Capacity,Occupied,Reserved,Available\n";
    for (const LotAvailability& lot : report.occupancyNow) {
        csv += lot.name + "," + toLabel(lot.zone) + "," + std::to_string(lot.totalCapacity) + "," +
               std::to_string(lot.occupied) + "," + std::to_string(lot.reserved) + "," + std::to_string(lot.available) +
               "\n";
    }
    return csv;
}

}  // namespace scp
