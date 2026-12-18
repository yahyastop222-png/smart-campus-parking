#include "models/AccessLog.h"

#include "common/Errors.h"

namespace scp {

bool AccessLog::isOpenSession() const {
    return data_.granted && data_.direction == GateDirection::Entry && !data_.exitTimestamp.has_value();
}

void AccessLog::recordExit(TimePoint exitTime) {
    if (!isOpenSession()) {
        throw InvalidStateTransitionError("This access log has no open parking session to close.");
    }
    data_.exitTimestamp = exitTime;
}

bool AccessLog::isEligibleForPurge(TimePoint currentDate, int retentionDays) const {
    if (isLinkedToViolation()) {
        return false;  // evidence for a ticket is kept
    }
    // Age is measured from the last thing that happened in this record.
    const TimePoint lastActivity = data_.exitTimestamp.value_or(data_.entryTimestamp);
    return currentDate - lastActivity > days(retentionDays);
}

}  // namespace scp
