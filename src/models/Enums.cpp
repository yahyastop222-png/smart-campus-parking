#include "models/Enums.h"

namespace scp {

template <>
const std::vector<EnumEntry<UserRole>>& enumEntries<UserRole>() {
    static const std::vector<EnumEntry<UserRole>> entries = {
        {UserRole::CampusMember, "CAMPUS_MEMBER", "Campus member"},
        {UserRole::SecurityOfficer, "SECURITY_OFFICER", "Security officer"},
        {UserRole::ParkingAdmin, "PARKING_ADMIN", "Parking admin"},
        {UserRole::FinanceOfficer, "FINANCE_OFFICER", "Finance officer"},
    };
    return entries;
}

template <>
const std::vector<EnumEntry<MemberCategory>>& enumEntries<MemberCategory>() {
    static const std::vector<EnumEntry<MemberCategory>> entries = {
        {MemberCategory::Student, "STUDENT", "Student"},
        {MemberCategory::Faculty, "FACULTY", "Faculty"},
        {MemberCategory::Staff, "STAFF", "Admin staff"},
    };
    return entries;
}

template <>
const std::vector<EnumEntry<ZoneType>>& enumEntries<ZoneType>() {
    static const std::vector<EnumEntry<ZoneType>> entries = {
        {ZoneType::Student, "STUDENT", "Student"},
        {ZoneType::Staff, "STAFF", "Staff"},
        {ZoneType::Visitor, "VISITOR", "Visitor"},
        {ZoneType::Accessible, "ACCESSIBLE", "Accessible"},
    };
    return entries;
}

template <>
const std::vector<EnumEntry<PermitPlan>>& enumEntries<PermitPlan>() {
    static const std::vector<EnumEntry<PermitPlan>> entries = {
        {PermitPlan::Weekly, "WEEKLY", "Weekly"},
        {PermitPlan::Monthly, "MONTHLY", "Monthly"},
        {PermitPlan::Annual, "ANNUAL", "Annual"},
    };
    return entries;
}

template <>
const std::vector<EnumEntry<PermitStatus>>& enumEntries<PermitStatus>() {
    static const std::vector<EnumEntry<PermitStatus>> entries = {
        {PermitStatus::PendingValidation, "PENDING_VALIDATION", "Pending validation"},
        {PermitStatus::PendingPayment, "PENDING_PAYMENT", "Pending payment"},
        {PermitStatus::Rejected, "REJECTED", "Rejected"},
        {PermitStatus::Active, "ACTIVE", "Active"},
        {PermitStatus::Suspended, "SUSPENDED", "Suspended"},
        {PermitStatus::Expired, "EXPIRED", "Expired"},
    };
    return entries;
}

template <>
const std::vector<EnumEntry<SpotStatus>>& enumEntries<SpotStatus>() {
    static const std::vector<EnumEntry<SpotStatus>> entries = {
        {SpotStatus::Available, "AVAILABLE", "Available"},
        {SpotStatus::Reserved, "RESERVED", "Reserved"},
        {SpotStatus::Occupied, "OCCUPIED", "Occupied"},
        {SpotStatus::OutOfService, "OUT_OF_SERVICE", "Out of service"},
    };
    return entries;
}

template <>
const std::vector<EnumEntry<ViolationStatus>>& enumEntries<ViolationStatus>() {
    static const std::vector<EnumEntry<ViolationStatus>> entries = {
        {ViolationStatus::Detected, "DETECTED", "Detected"},
        {ViolationStatus::Dismissed, "DISMISSED", "Dismissed"},
        {ViolationStatus::Unpaid, "UNPAID", "Unpaid"},
        {ViolationStatus::UnderAppeal, "UNDER_APPEAL", "Under appeal"},
        {ViolationStatus::Paid, "PAID", "Paid"},
        {ViolationStatus::Waived, "WAIVED", "Waived"},
    };
    return entries;
}

template <>
const std::vector<EnumEntry<AppealStatus>>& enumEntries<AppealStatus>() {
    static const std::vector<EnumEntry<AppealStatus>> entries = {
        {AppealStatus::Pending, "PENDING", "Pending review"},
        {AppealStatus::Accepted, "ACCEPTED", "Accepted"},
        {AppealStatus::Rejected, "REJECTED", "Rejected"},
    };
    return entries;
}

template <>
const std::vector<EnumEntry<VisitorPassStatus>>& enumEntries<VisitorPassStatus>() {
    static const std::vector<EnumEntry<VisitorPassStatus>> entries = {
        {VisitorPassStatus::Issued, "ISSUED", "Issued"},
        {VisitorPassStatus::Inside, "INSIDE", "On campus"},
        {VisitorPassStatus::Closed, "CLOSED", "Used"},
        {VisitorPassStatus::Expired, "EXPIRED", "Expired"},
    };
    return entries;
}

template <>
const std::vector<EnumEntry<PaymentMethod>>& enumEntries<PaymentMethod>() {
    static const std::vector<EnumEntry<PaymentMethod>> entries = {
        {PaymentMethod::Gateway, "GATEWAY", "Payment gateway"},
        {PaymentMethod::Cash, "CASH", "Cash at finance office"},
    };
    return entries;
}

template <>
const std::vector<EnumEntry<PaymentStatus>>& enumEntries<PaymentStatus>() {
    static const std::vector<EnumEntry<PaymentStatus>> entries = {
        {PaymentStatus::Pending, "PENDING", "Pending"},
        {PaymentStatus::Completed, "COMPLETED", "Completed"},
        {PaymentStatus::Failed, "FAILED", "Failed"},
        {PaymentStatus::Refunded, "REFUNDED", "Refunded"},
        {PaymentStatus::PartiallyRefunded, "PARTIALLY_REFUNDED", "Partially refunded"},
    };
    return entries;
}

template <>
const std::vector<EnumEntry<PayableType>>& enumEntries<PayableType>() {
    static const std::vector<EnumEntry<PayableType>> entries = {
        {PayableType::Permit, "PERMIT", "Permit fee"},
        {PayableType::VisitorPass, "VISITOR_PASS", "Visitor parking fee"},
        {PayableType::Violation, "VIOLATION", "Violation fine"},
    };
    return entries;
}

template <>
const std::vector<EnumEntry<ValidationMethod>>& enumEntries<ValidationMethod>() {
    static const std::vector<EnumEntry<ValidationMethod>> entries = {
        {ValidationMethod::LicensePlate, "LICENSE_PLATE", "Licence plate (LPR)"},
        {ValidationMethod::QrCode, "QR_CODE", "QR code"},
        {ValidationMethod::OfflineAllowList, "OFFLINE_ALLOW_LIST", "Offline allow-list"},
        {ValidationMethod::ManualOverride, "MANUAL_OVERRIDE", "Manual override"},
    };
    return entries;
}

template <>
const std::vector<EnumEntry<GateDirection>>& enumEntries<GateDirection>() {
    static const std::vector<EnumEntry<GateDirection>> entries = {
        {GateDirection::Entry, "ENTRY", "Entry"},
        {GateDirection::Exit, "EXIT", "Exit"},
    };
    return entries;
}

template <>
const std::vector<EnumEntry<TariffKind>>& enumEntries<TariffKind>() {
    static const std::vector<EnumEntry<TariffKind>> entries = {
        {TariffKind::PermitPrice, "PERMIT_PRICE", "Permit price"},
        {TariffKind::VisitorHourly, "VISITOR_HOURLY", "Visitor hourly rate"},
    };
    return entries;
}

}  // namespace scp
