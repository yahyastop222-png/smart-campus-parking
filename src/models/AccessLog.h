#pragma once

#include <optional>
#include <string>

#include "common/Types.h"
#include "models/Enums.h"

namespace scp {

/// Plain data of an access log entry, used by the repository.
struct AccessLogRecord {
    Id id = 0;
    std::string plateNumber;
    Id gateId = 0;
    Id lotId = 0;
    GateDirection direction = GateDirection::Entry;
    TimePoint entryTimestamp{};
    std::optional<TimePoint> exitTimestamp;
    ValidationMethod validationMethod = ValidationMethod::LicensePlate;
    bool granted = false;
    std::string note;
    std::optional<Id> violationId;
};

/// One gate event: a granted entry (later completed with its exit time) or a
/// denied attempt (class diagram: AccessLog).
///
/// Phase 2 stored `linkedToViolation : boolean` next to the association to
/// Violation. The boolean is now derived from the association, so the two can
/// never disagree.
class AccessLog {
public:
    explicit AccessLog(const AccessLogRecord& record) : data_(record) {}
    const AccessLogRecord& record() const { return data_; }

    Id id() const { return data_.id; }
    const std::string& plateNumber() const { return data_.plateNumber; }
    Id gateId() const { return data_.gateId; }
    Id lotId() const { return data_.lotId; }
    GateDirection direction() const { return data_.direction; }
    TimePoint entryTimestamp() const { return data_.entryTimestamp; }
    std::optional<TimePoint> exitTimestamp() const { return data_.exitTimestamp; }
    ValidationMethod validationMethod() const { return data_.validationMethod; }
    bool wasGranted() const { return data_.granted; }
    const std::string& note() const { return data_.note; }
    std::optional<Id> violationId() const { return data_.violationId; }

    void assignId(Id id) { data_.id = id; }

    /// A granted entry whose exit has not been recorded yet: the car is on campus.
    bool isOpenSession() const;

    /// Class diagram: recordExit(exitTime).
    void recordExit(TimePoint exitTime);

    /// Class diagram association "correlates with": ties this log to a violation.
    void linkToViolation(Id violationId) { data_.violationId = violationId; }
    bool isLinkedToViolation() const { return data_.violationId.has_value(); }

    /// Class diagram: isEligibleFor30DayPurge(currentDate). Phase 1: "unless
    /// vehicle access logs are correlated to violations, all records must be
    /// purged within 30 days". The retention period comes from AppConfig.
    bool isEligibleForPurge(TimePoint currentDate, int retentionDays) const;

private:
    AccessLogRecord data_;
};

}  // namespace scp
