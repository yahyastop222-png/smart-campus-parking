#include "models/VisitorPass.h"

#include "common/Errors.h"
#include "common/StringUtil.h"
#include "common/TimeUtil.h"

namespace scp {

VisitorPass VisitorPass::createRequest(const std::string& visitorName, const std::string& contact,
                                       const std::string& visitorPlate, TimePoint visitTime, TimePoint issuedAt,
                                       Hours validity, Minutes lateAllowance, const std::string& qrCodeData) {
    // UC-05 3a: required fields must be present and well formed.
    const std::string name = trim(visitorName);
    const std::string cleanContact = trim(contact);
    const std::string plate = normalizePlate(visitorPlate);
    if (name.empty()) {
        throw ValidationError("Visitor name is required.");
    }
    if (!isValidEmail(cleanContact) && !isValidPhone(cleanContact)) {
        throw ValidationError("Enter a valid phone number or e-mail address so the pass can be sent to you.");
    }
    if (!isValidPlateFormat(plate)) {
        throw ValidationError(kPlateFormatMessage);
    }
    // A pass is for a visit that has not happened yet. `lateAllowance` only covers
    // the minutes spent filling in the form with "now" as the visit time.
    if (visitTime + lateAllowance < issuedAt) {
        throw ValidationError("The visit time is in the past. Choose the time you expect to arrive.");
    }

    VisitorPassRecord record;
    record.qrCodeData = qrCodeData;
    record.issueDate = issuedAt;
    record.expiryDate = visitTime + validity;
    record.visitorName = name;
    record.visitorPlate = plate;
    record.contact = cleanContact;
    record.visitTime = visitTime;
    record.status = VisitorPassStatus::Issued;
    return VisitorPass(record);
}

VisitorPass::VisitorPass(const VisitorPassRecord& record)
    : ParkingPass(record.id, record.qrCodeData, record.issueDate, record.expiryDate),
      visitorName_(record.visitorName),
      visitorPlate_(record.visitorPlate),
      contact_(record.contact),
      visitTime_(record.visitTime),
      status_(record.status),
      entryTime_(record.entryTime),
      exitTime_(record.exitTime),
      hourlyRate_(record.hourlyRate),
      calculatedFee_(record.calculatedFee),
      hostMemberId_(record.hostMemberId),
      hostSponsored_(record.hostSponsored),
      lotId_(record.lotId) {}

VisitorPassRecord VisitorPass::toRecord() const {
    VisitorPassRecord record;
    record.id = id();
    record.qrCodeData = qrCodeData();
    record.issueDate = issueDate();
    record.expiryDate = expiryDate();
    record.visitorName = visitorName_;
    record.visitorPlate = visitorPlate_;
    record.contact = contact_;
    record.visitTime = visitTime_;
    record.status = status_;
    record.entryTime = entryTime_;
    record.exitTime = exitTime_;
    record.hourlyRate = hourlyRate_;
    record.calculatedFee = calculatedFee_;
    record.hostMemberId = hostMemberId_;
    record.hostSponsored = hostSponsored_;
    record.lotId = lotId_;
    return record;
}

void VisitorPass::attachHost(Id hostMemberId) {
    hostMemberId_ = hostMemberId;
}

void VisitorPass::sponsorBy(Id hostMemberId) {
    if (!hostMemberId_.has_value() || *hostMemberId_ != hostMemberId) {
        throw AuthorizationError("Only the host named on the pass can sponsor it.");
    }
    if (status_ != VisitorPassStatus::Issued && status_ != VisitorPassStatus::Inside) {
        throw InvalidStateTransitionError("A pass that is " + toLabel(status_) + " can no longer be sponsored.");
    }
    hostSponsored_ = true;
}

void VisitorPass::recordEntry(TimePoint time, Money hourlyRate, Id lotId) {
    if (status_ != VisitorPassStatus::Issued) {
        throw InvalidStateTransitionError("This visitor pass has already been used for entry.");
    }
    status_ = VisitorPassStatus::Inside;
    entryTime_ = time;
    hourlyRate_ = hourlyRate;
    lotId_ = lotId;
}

void VisitorPass::recordExit(TimePoint time, Money fee) {
    if (status_ != VisitorPassStatus::Inside) {
        throw InvalidStateTransitionError("This visitor pass is not currently on campus.");
    }
    exitTime_ = time;
    calculatedFee_ = fee;
}

bool VisitorPass::canHoldSpot(TimePoint now) const {
    return status_ == VisitorPassStatus::Inside || (status_ == VisitorPassStatus::Issued && !isExpired(now));
}

void VisitorPass::close() {
    if (status_ != VisitorPassStatus::Inside || !exitTime_.has_value()) {
        throw InvalidStateTransitionError("A visitor pass can only be closed after its exit has been recorded.");
    }
    status_ = VisitorPassStatus::Closed;
}

void VisitorPass::markExpired() {
    if (status_ != VisitorPassStatus::Issued) {
        throw InvalidStateTransitionError("Only an unused visitor pass can expire.");
    }
    status_ = VisitorPassStatus::Expired;
}

PassCheckResult VisitorPass::validatePass(const PassCheckContext& context) const {
    if (context.lotZone != ZoneType::Visitor) {
        return PassCheckResult::denied("Visitor passes are only valid at visitor parking.");
    }
    if (context.purpose == PassCheckPurpose::GateEntry) {
        switch (status_) {
            case VisitorPassStatus::Inside:
                return PassCheckResult::denied("This pass has already been used to enter.");
            case VisitorPassStatus::Closed:
                return PassCheckResult::denied("This one-time pass has already been used.");
            case VisitorPassStatus::Expired:
                return PassCheckResult::denied("This pass has expired.");
            case VisitorPassStatus::Issued:
                break;
        }
        if (isExpired(context.now)) {
            return PassCheckResult::denied("This pass expired on " + formatDateTime(expiryDate()) + ".");
        }
        return PassCheckResult::ok();
    }
    // Leaving, or being checked while parked: the pass must be recorded as on campus.
    if (status_ != VisitorPassStatus::Inside) {
        return PassCheckResult::denied("This pass is not recorded as being on campus.");
    }
    return PassCheckResult::ok();
}

std::string VisitorPass::passTitle() const {
    return "Visitor pass for " + visitorName_ + " (" + visitorPlate_ + ")";
}

Money VisitorPass::amountDue() const {
    const bool awaitingPayment = status_ == VisitorPassStatus::Inside && exitTime_.has_value();
    return awaitingPayment ? calculatedFee_ : Money();
}

std::string VisitorPass::payableDescription() const {
    return "Visitor parking, plate " + visitorPlate_;
}

void VisitorPass::markPaid(TimePoint /*paidAt*/) {
    close();
}

}  // namespace scp
