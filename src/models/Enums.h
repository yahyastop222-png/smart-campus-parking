#pragma once

#include <stdexcept>
#include <string>
#include <vector>

namespace scp {

// Every fixed set of values that Phase 2 modelled as a String is an enum here,
// so the compiler rejects values that do not exist.

enum class UserRole { CampusMember, SecurityOfficer, ParkingAdmin, FinanceOfficer };
enum class MemberCategory { Student, Faculty, Staff };
enum class ZoneType { Student, Staff, Visitor, Accessible };
enum class PermitPlan { Weekly, Monthly, Annual };

/// STD-1 Parking Permit.
enum class PermitStatus { PendingValidation, PendingPayment, Rejected, Active, Suspended, Expired };

/// STD-2 Parking Spot.
enum class SpotStatus { Available, Reserved, Occupied, OutOfService };

/// STD-3 Violation Ticket, extended with UnderAppeal and Waived (UC-04, SD-6).
enum class ViolationStatus { Detected, Dismissed, Unpaid, UnderAppeal, Paid, Waived };

enum class AppealStatus { Pending, Accepted, Rejected };
enum class VisitorPassStatus { Issued, Inside, Closed, Expired };
enum class PaymentMethod { Gateway, Cash };
enum class PaymentStatus { Pending, Completed, Failed, Refunded, PartiallyRefunded };

/// What a payment pays for (the three "settles" associations of the class diagram).
enum class PayableType { Permit, VisitorPass, Violation };

enum class ValidationMethod { LicensePlate, QrCode, OfflineAllowList, ManualOverride };
enum class GateDirection { Entry, Exit };
enum class TariffKind { PermitPrice, VisitorHourly };

// ---------------------------------------------------------------------------
// Conversion helpers. `code` is the value stored in the database, `label` is
// the text shown to users.
// ---------------------------------------------------------------------------

template <typename E>
struct EnumEntry {
    E value;
    const char* code;
    const char* label;
};

/// One table per enum, defined in Enums.cpp.
template <typename E>
const std::vector<EnumEntry<E>>& enumEntries();

template <>
const std::vector<EnumEntry<UserRole>>& enumEntries<UserRole>();
template <>
const std::vector<EnumEntry<MemberCategory>>& enumEntries<MemberCategory>();
template <>
const std::vector<EnumEntry<ZoneType>>& enumEntries<ZoneType>();
template <>
const std::vector<EnumEntry<PermitPlan>>& enumEntries<PermitPlan>();
template <>
const std::vector<EnumEntry<PermitStatus>>& enumEntries<PermitStatus>();
template <>
const std::vector<EnumEntry<SpotStatus>>& enumEntries<SpotStatus>();
template <>
const std::vector<EnumEntry<ViolationStatus>>& enumEntries<ViolationStatus>();
template <>
const std::vector<EnumEntry<AppealStatus>>& enumEntries<AppealStatus>();
template <>
const std::vector<EnumEntry<VisitorPassStatus>>& enumEntries<VisitorPassStatus>();
template <>
const std::vector<EnumEntry<PaymentMethod>>& enumEntries<PaymentMethod>();
template <>
const std::vector<EnumEntry<PaymentStatus>>& enumEntries<PaymentStatus>();
template <>
const std::vector<EnumEntry<PayableType>>& enumEntries<PayableType>();
template <>
const std::vector<EnumEntry<ValidationMethod>>& enumEntries<ValidationMethod>();
template <>
const std::vector<EnumEntry<GateDirection>>& enumEntries<GateDirection>();
template <>
const std::vector<EnumEntry<TariffKind>>& enumEntries<TariffKind>();

/// Database code of an enum value, for example PermitStatus::Active -> "ACTIVE".
template <typename E>
std::string toCode(E value) {
    for (const EnumEntry<E>& entry : enumEntries<E>()) {
        if (entry.value == value) {
            return entry.code;
        }
    }
    return "UNKNOWN";
}

/// Human-readable label of an enum value, for example PermitStatus::PendingPayment -> "Pending payment".
template <typename E>
std::string toLabel(E value) {
    for (const EnumEntry<E>& entry : enumEntries<E>()) {
        if (entry.value == value) {
            return entry.label;
        }
    }
    return "Unknown";
}

/// Parses a database code back into the enum. Throws std::invalid_argument for unknown codes.
template <typename E>
E fromCode(const std::string& code) {
    for (const EnumEntry<E>& entry : enumEntries<E>()) {
        if (code == entry.code) {
            return entry.value;
        }
    }
    throw std::invalid_argument("Unknown enum code: " + code);
}

template <typename E>
std::vector<E> allValues() {
    std::vector<E> values;
    for (const EnumEntry<E>& entry : enumEntries<E>()) {
        values.push_back(entry.value);
    }
    return values;
}

}  // namespace scp
