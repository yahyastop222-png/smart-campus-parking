#pragma once

#include <optional>
#include <string>

#include "common/Types.h"
#include "models/Enums.h"

namespace scp {

/// Plain data of an appeal, used by the repository.
struct AppealRecord {
    Id id = 0;
    Id violationId = 0;
    Id appellantId = 0;
    std::string reason;
    std::string evidenceRef;
    TimePoint submittedAt{};
    AppealStatus status = AppealStatus::Pending;
    std::optional<Id> reviewerId;
    std::string decisionNote;
    std::optional<TimePoint> decidedAt;
};

/// A member's dispute of a ticket, reviewed by a Parking Admin (UC-04 3a, SD-6).
///
/// In Phase 2 this was a single `appealReason : String` on Violation. An appeal
/// has its own data (evidence, reviewer, decision, dates) and its own life
/// cycle, so it is a class of its own in the refined design.
class Appeal {
public:
    static Appeal submit(Id violationId, Id appellantId, const std::string& reason, const std::string& evidenceRef,
                         TimePoint submittedAt);

    explicit Appeal(const AppealRecord& record) : data_(record) {}
    const AppealRecord& record() const { return data_; }

    Id id() const { return data_.id; }
    Id violationId() const { return data_.violationId; }
    Id appellantId() const { return data_.appellantId; }
    const std::string& reason() const { return data_.reason; }
    const std::string& evidenceRef() const { return data_.evidenceRef; }
    TimePoint submittedAt() const { return data_.submittedAt; }
    AppealStatus status() const { return data_.status; }
    std::optional<Id> reviewerId() const { return data_.reviewerId; }
    const std::string& decisionNote() const { return data_.decisionNote; }
    std::optional<TimePoint> decidedAt() const { return data_.decidedAt; }

    void assignId(Id id) { data_.id = id; }

    /// Pending -> Accepted or Rejected. A decision cannot be changed afterwards.
    void decide(bool accepted, Id reviewerId, const std::string& note, TimePoint decidedAt);

private:
    AppealRecord data_;
};

}  // namespace scp
