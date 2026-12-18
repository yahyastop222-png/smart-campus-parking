#include "models/Appeal.h"

#include "common/Errors.h"
#include "common/StringUtil.h"

namespace scp {

Appeal Appeal::submit(Id violationId, Id appellantId, const std::string& reason, const std::string& evidenceRef,
                      TimePoint submittedAt) {
    if (trim(reason).empty()) {
        throw ValidationError("Explain why the ticket should be cancelled.");
    }
    AppealRecord record;
    record.violationId = violationId;
    record.appellantId = appellantId;
    record.reason = trim(reason);
    record.evidenceRef = trim(evidenceRef);
    record.submittedAt = submittedAt;
    record.status = AppealStatus::Pending;
    return Appeal(record);
}

void Appeal::decide(bool accepted, Id reviewerId, const std::string& note, TimePoint decidedAt) {
    if (data_.status != AppealStatus::Pending) {
        throw InvalidStateTransitionError("This appeal has already been decided.");
    }
    data_.status = accepted ? AppealStatus::Accepted : AppealStatus::Rejected;
    data_.reviewerId = reviewerId;
    data_.decisionNote = trim(note);
    data_.decidedAt = decidedAt;
}

}  // namespace scp
