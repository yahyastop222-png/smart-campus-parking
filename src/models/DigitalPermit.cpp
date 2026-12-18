#include "models/DigitalPermit.h"

#include <algorithm>

#include "common/Errors.h"
#include "common/StringUtil.h"
#include "common/TimeUtil.h"

namespace scp {

namespace {
const int kWeekDays = 7;
const int kMonthDays = 30;
const int kYearDays = 365;
}  // namespace

Hours planDuration(PermitPlan plan) {
    switch (plan) {
        case PermitPlan::Weekly:
            return days(kWeekDays);
        case PermitPlan::Monthly:
            return days(kMonthDays);
        case PermitPlan::Annual:
            return days(kYearDays);
    }
    return days(kMonthDays);
}

DigitalPermit DigitalPermit::createRequest(Id ownerId, ZoneType zone, PermitPlan plan,
                                           const std::vector<std::string>& vehiclePlates, const std::string& qrCodeData,
                                           TimePoint requestedAt) {
    if (vehiclePlates.empty()) {
        throw ValidationError("Select at least one registered vehicle for the permit.");
    }
    DigitalPermitRecord record;
    record.qrCodeData = qrCodeData;
    record.issueDate = requestedAt;
    record.expiryDate = requestedAt;
    record.ownerId = ownerId;
    record.zone = zone;
    record.plan = plan;
    record.status = PermitStatus::PendingValidation;
    record.requestedAt = requestedAt;
    DigitalPermit permit(record);
    for (const std::string& plate : vehiclePlates) {
        permit.linkVehicle(plate);
    }
    return permit;
}

DigitalPermit::DigitalPermit(const DigitalPermitRecord& record)
    : ParkingPass(record.id, record.qrCodeData, record.issueDate, record.expiryDate),
      ownerId_(record.ownerId),
      zone_(record.zone),
      plan_(record.plan),
      status_(record.status),
      vehiclePlates_(record.vehiclePlates),
      amountDue_(record.amountDue),
      feePaid_(record.feePaid),
      pendingRenewalPlan_(record.pendingRenewalPlan),
      heldForReview_(record.heldForReview),
      statusNote_(record.statusNote),
      requestedAt_(record.requestedAt) {}

DigitalPermitRecord DigitalPermit::toRecord() const {
    DigitalPermitRecord record;
    record.id = id();
    record.qrCodeData = qrCodeData();
    record.issueDate = issueDate();
    record.expiryDate = expiryDate();
    record.ownerId = ownerId_;
    record.zone = zone_;
    record.plan = plan_;
    record.status = status_;
    record.vehiclePlates = vehiclePlates_;
    record.amountDue = amountDue_;
    record.feePaid = feePaid_;
    record.pendingRenewalPlan = pendingRenewalPlan_;
    record.heldForReview = heldForReview_;
    record.statusNote = statusNote_;
    record.requestedAt = requestedAt_;
    return record;
}

void DigitalPermit::requireStatus(PermitStatus expected, const std::string& action) const {
    if (status_ != expected) {
        throw InvalidStateTransitionError("Cannot " + action + " a permit that is " + toLabel(status_) +
                                          " (it must be " + toLabel(expected) + ").");
    }
}

void DigitalPermit::approve(Money price) {
    requireStatus(PermitStatus::PendingValidation, "approve");
    status_ = PermitStatus::PendingPayment;
    amountDue_ = price;
    heldForReview_ = false;
    statusNote_.clear();
}

void DigitalPermit::holdForReview(const std::string& note) {
    requireStatus(PermitStatus::PendingValidation, "hold for review");
    heldForReview_ = true;
    statusNote_ = note;
}

void DigitalPermit::reject(const std::string& reason) {
    requireStatus(PermitStatus::PendingValidation, "reject");
    status_ = PermitStatus::Rejected;
    heldForReview_ = false;
    statusNote_ = reason;
}

void DigitalPermit::activate(TimePoint now) {
    requireStatus(PermitStatus::PendingPayment, "activate");
    status_ = PermitStatus::Active;
    setValidity(now, now + planDuration(plan_));
    statusNote_.clear();
}

void DigitalPermit::suspend(const std::string& reason) {
    requireStatus(PermitStatus::Active, "suspend");
    status_ = PermitStatus::Suspended;
    statusNote_ = reason;
}

void DigitalPermit::reinstate() {
    requireStatus(PermitStatus::Suspended, "reinstate");
    status_ = PermitStatus::Active;
    statusNote_.clear();
}

void DigitalPermit::expire() {
    if (status_ != PermitStatus::Active && status_ != PermitStatus::Suspended) {
        throw InvalidStateTransitionError("Only an Active or Suspended permit can expire; this one is " +
                                          toLabel(status_) + ".");
    }
    status_ = PermitStatus::Expired;
    statusNote_.clear();
}

void DigitalPermit::requestRenewal(PermitPlan plan, Money price) {
    if (status_ != PermitStatus::Active && status_ != PermitStatus::Expired) {
        throw InvalidStateTransitionError("Only an Active or Expired permit can be renewed; this one is " +
                                          toLabel(status_) + ".");
    }
    pendingRenewalPlan_ = plan;
    amountDue_ = price;
}

void DigitalPermit::endEarly(const std::string& reason, TimePoint now) {
    switch (status_) {
        case PermitStatus::PendingValidation:
        case PermitStatus::PendingPayment:
            status_ = PermitStatus::Rejected;  // never became active
            break;
        case PermitStatus::Active:
        case PermitStatus::Suspended:
            status_ = PermitStatus::Expired;
            setValidity(issueDate(), now);  // "Valid until" shows the day it really ended
            break;
        case PermitStatus::Expired:
        case PermitStatus::Rejected:
            throw InvalidStateTransitionError("This permit is already " + toLabel(status_) +
                                              " and cannot be ended again.");
    }
    heldForReview_ = false;
    pendingRenewalPlan_.reset();
    amountDue_ = Money();
    statusNote_ = reason;
}

void DigitalPermit::applyRenewal(TimePoint now) {
    plan_ = *pendingRenewalPlan_;
    pendingRenewalPlan_.reset();
    if (status_ == PermitStatus::Expired || isExpired(now)) {
        // A lapsed permit starts a fresh period from today.
        status_ = PermitStatus::Active;
        setValidity(now, now + planDuration(plan_));
    } else {
        // A permit that is still running is extended from its current end date.
        setValidity(issueDate(), expiryDate() + planDuration(plan_));
    }
}

void DigitalPermit::linkVehicle(const std::string& plateNumber) {
    const std::string plate = normalizePlate(plateNumber);
    if (plate.empty()) {
        throw ValidationError("A plate number is required to link a vehicle.");
    }
    if (!covers(plate)) {
        vehiclePlates_.push_back(plate);
    }
}

void DigitalPermit::unlinkVehicle(const std::string& plateNumber) {
    const std::string plate = normalizePlate(plateNumber);
    if (vehiclePlates_.size() == 1 && covers(plate)) {
        throw ValidationError("A permit must keep at least one linked vehicle.");
    }
    vehiclePlates_.erase(std::remove(vehiclePlates_.begin(), vehiclePlates_.end(), plate), vehiclePlates_.end());
}

bool DigitalPermit::covers(const std::string& plateNumber) const {
    const std::string plate = normalizePlate(plateNumber);
    return std::find(vehiclePlates_.begin(), vehiclePlates_.end(), plate) != vehiclePlates_.end();
}

PassCheckResult DigitalPermit::validatePass(const PassCheckContext& context) const {
    switch (status_) {
        case PermitStatus::PendingValidation:
            return PassCheckResult::denied("Permit request is still being validated.");
        case PermitStatus::PendingPayment:
            return PassCheckResult::denied("Permit has not been paid for yet.");
        case PermitStatus::Rejected:
            return PassCheckResult::denied("Permit request was rejected.");
        case PermitStatus::Suspended:
            return PassCheckResult::denied("Permit is suspended: " + statusNote_);
        case PermitStatus::Expired:
            return PassCheckResult::denied("Permit expired on " + formatDate(expiryDate()) + ".");
        case PermitStatus::Active:
            break;
    }
    if (isExpired(context.now)) {
        return PassCheckResult::denied("Permit expired on " + formatDate(expiryDate()) + ".");
    }
    if (context.lotZone != zone_) {
        return PassCheckResult::denied("A " + toLabel(zone_) + "-zone permit is not valid in the " +
                                       toLabel(context.lotZone) + " zone.");
    }
    if (!context.plate.empty() && !covers(context.plate)) {
        return PassCheckResult::denied("Vehicle " + context.plate + " is not linked to this permit.");
    }
    return PassCheckResult::ok();
}

std::string DigitalPermit::passTitle() const {
    return toLabel(plan_) + " permit (" + toLabel(zone_) + " zone)";
}

std::string DigitalPermit::payableDescription() const {
    const PermitPlan plan = pendingRenewalPlan_.value_or(plan_);
    return std::string(isRenewalPending() ? "Renewal: " : "") + toLabel(plan) + " permit, " + toLabel(zone_) + " zone";
}

void DigitalPermit::markPaid(TimePoint paidAt) {
    if (status_ == PermitStatus::PendingPayment) {
        activate(paidAt);
    } else if (isRenewalPending()) {
        applyRenewal(paidAt);
    } else {
        throw InvalidStateTransitionError("This permit has nothing waiting to be paid.");
    }
    feePaid_ += amountDue_;
    amountDue_ = Money();
}

}  // namespace scp
