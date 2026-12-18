#include "services/AdminService.h"

#include <cctype>

#include "common/Errors.h"
#include "common/StringUtil.h"
#include "common/TimeUtil.h"

namespace scp {

namespace {

/// Parses a whole, non-negative number. Throws ValidationError for anything else (UC-08 5a).
int parseWholeNumber(const std::string& text, const std::string& fieldName) {
    const std::string cleaned = trim(text);
    if (cleaned.empty() || cleaned.size() > 6) {
        throw ValidationError(fieldName + " must be a whole number.");
    }
    for (const char c : cleaned) {
        if (std::isdigit(static_cast<unsigned char>(c)) == 0) {
            throw ValidationError(fieldName + " must be a whole, non-negative number.");
        }
    }
    return std::stoi(cleaned);
}

}  // namespace

AdminService::AdminService(TariffRepository& tariffs, ViolationRuleRepository& rules, ParkingLotRepository& lots,
                           ParkingSpaceService& parking, AuditService& audit, const Clock& clock)
    : tariffs_(tariffs), rules_(rules), lots_(lots), parking_(parking), audit_(audit), clock_(clock) {}

void AdminService::requireAdmin(const User& user) {
    if (user.role() != UserRole::ParkingAdmin) {
        throw AuthorizationError("Only a Parking Admin can change fees and capacities.");
    }
}

std::vector<Tariff> AdminService::tariffs() const {
    return tariffs_.findAll();
}

FeeSchedule AdminService::feeSchedule() const {
    return FeeSchedule(tariffs_.findAll());
}

Tariff AdminService::addTariff(const User& admin, const TariffInput& input) {
    requireAdmin(admin);

    Tariff tariff;
    tariff.kind = input.kind;
    tariff.amount = Money::parse(input.amountText);  // 5a: rejects negative and non-numeric amounts
    tariff.effectiveFrom = input.effectiveFrom.value_or(clock_.now());
    tariff.effectiveTo = input.effectiveTo;
    tariff.label = trim(input.label).empty() ? "Standard rate" : trim(input.label);

    if (input.kind == TariffKind::VisitorHourly) {
        tariff.zone = ZoneType::Visitor;
        tariff.plan = std::nullopt;
    } else {
        if (!input.plan.has_value() || input.zone == ZoneType::Visitor) {
            throw ValidationError("A permit price needs a permit zone and a plan.");
        }
        tariff.zone = input.zone;
        tariff.plan = input.plan;
    }
    if (tariff.effectiveTo.has_value() && *tariff.effectiveTo <= tariff.effectiveFrom) {
        throw ValidationError("The end of the period must be after its start.");  // 5a: invalid date window
    }

    // Step 6: commit, audit, and the new rate is used by the next fee calculation.
    tariffs_.add(tariff);
    const std::string what = tariff.kind == TariffKind::VisitorHourly
                                 ? "Visitor hourly rate"
                                 : toLabel(*tariff.plan) + " permit, " + toLabel(tariff.zone) + " zone";
    audit_.record(admin, "Updated parking fee",
                  what + " set to " + tariff.amount.format() + " from " + formatDateTime(tariff.effectiveFrom) +
                      (tariff.effectiveTo.has_value() ? " until " + formatDateTime(*tariff.effectiveTo) : "") + " (" +
                      tariff.label + ")");
    return tariff;
}

CapacityChange AdminService::updateLotCapacity(const User& admin, Id lotId, const std::string& capacityText) {
    requireAdmin(admin);
    const int newCapacity = parseWholeNumber(capacityText, "Capacity");

    ParkingLot lot = parking_.getLot(lotId);
    const int oldCapacity = lot.totalCapacity();
    lot.changeCapacity(newCapacity, clock_.now());
    lots_.save(lot);

    audit_.record(admin, "Updated lot capacity",
                  lot.name() + ": " + std::to_string(oldCapacity) + " -> " + std::to_string(newCapacity));

    CapacityChange change{lot, ""};
    const int carsInside = lot.occupiedCount() + lot.reservedCount();
    if (newCapacity < carsInside) {
        // 5b: reduced below live occupancy
        change.warning = "The new capacity (" + std::to_string(newCapacity) + ") is below the " +
                         std::to_string(carsInside) + " vehicle(s) currently in " + lot.name() +
                         ". No new entries are allowed until occupancy drops below the new capacity.";
    }
    return change;
}

ViolationRule AdminService::updateFineRule(const User& admin, const std::string& ruleCode,
                                           const std::string& amountText) {
    requireAdmin(admin);
    std::optional<ViolationRule> rule = rules_.findByCode(ruleCode);
    if (!rule.has_value()) {
        throw NotFoundError("Rule " + ruleCode + " is not in the rulebook.");
    }
    const Money oldFine = rule->baseFine;
    rule->baseFine = Money::parse(amountText);
    rules_.save(*rule);
    audit_.record(admin, "Updated fine amount",
                  rule->title + ": " + oldFine.format() + " -> " + rule->baseFine.format());
    return *rule;
}

void AdminService::setSpotOutOfService(const User& admin, Id lotId, Id spotId, bool outOfService) {
    requireAdmin(admin);
    parking_.setOutOfService(lotId, spotId, outOfService);
    audit_.record(admin, outOfService ? "Took spot out of service" : "Returned spot to service",
                  "Spot #" + std::to_string(spotId) + " in lot #" + std::to_string(lotId));
}

}  // namespace scp
