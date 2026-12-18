#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "common/Types.h"
#include "models/AccessLog.h"
#include "models/Appeal.h"
#include "models/CampusMember.h"
#include "models/DigitalPermit.h"
#include "models/FeeSchedule.h"
#include "models/FinanceOfficer.h"
#include "models/Gate.h"
#include "models/ParkingAdmin.h"
#include "models/ParkingLot.h"
#include "models/Payment.h"
#include "models/Records.h"
#include "models/SecurityOfficer.h"
#include "models/Vehicle.h"
#include "models/Violation.h"
#include "models/VisitorPass.h"

namespace scp {

// The repository interfaces together are the "PID" (Profile Information
// Database, FR3) of Phase 1. Services depend on these abstract classes only
// (Dependency Inversion); the SQLite implementations live in
// repositories/sqlite and are chosen in app/Application.cpp.
//
// There is one small interface per entity instead of one large "Database"
// interface (Interface Segregation): a service asks only for the repositories
// it really uses.

class UserRepository {
public:
    virtual ~UserRepository() = default;
    virtual Id add(const CampusMember& member) = 0;
    virtual Id add(const SecurityOfficer& officer) = 0;
    virtual Id add(const ParkingAdmin& admin) = 0;
    virtual Id add(const FinanceOfficer& officer) = 0;
    /// Returns the right subclass behind a User pointer, or nullptr if not found.
    virtual std::unique_ptr<User> findById(Id id) const = 0;
    virtual std::unique_ptr<User> findByEmail(const std::string& email) const = 0;
    virtual std::optional<CampusMember> findMemberById(Id id) const = 0;
    virtual std::optional<CampusMember> findMemberByEmail(const std::string& email) const = 0;
    /// Stores name, e-mail, phone and password of an existing user.
    virtual void updateProfile(const User& user) = 0;
    virtual int count() const = 0;
};

class VehicleRepository {
public:
    virtual ~VehicleRepository() = default;
    virtual void add(const Vehicle& vehicle) = 0;
    virtual void update(const Vehicle& vehicle) = 0;
    virtual void remove(const std::string& plateNumber) = 0;
    virtual std::optional<Vehicle> findByPlate(const std::string& plateNumber) const = 0;
    virtual std::vector<Vehicle> findByOwner(Id ownerId) const = 0;
};

class PermitRepository {
public:
    virtual ~PermitRepository() = default;
    virtual void add(DigitalPermit& permit) = 0;
    virtual void update(const DigitalPermit& permit) = 0;
    virtual std::optional<DigitalPermit> findById(Id id) const = 0;
    virtual std::optional<DigitalPermit> findByQrCode(const std::string& qrCodeData) const = 0;
    virtual std::vector<DigitalPermit> findByOwner(Id ownerId) const = 0;
    /// Every permit that has this plate linked, whatever its status.
    virtual std::vector<DigitalPermit> findByPlate(const std::string& plateNumber) const = 0;
    virtual std::vector<DigitalPermit> findAll() const = 0;
};

class VisitorPassRepository {
public:
    virtual ~VisitorPassRepository() = default;
    virtual void add(VisitorPass& pass) = 0;
    virtual void update(const VisitorPass& pass) = 0;
    virtual std::optional<VisitorPass> findById(Id id) const = 0;
    virtual std::optional<VisitorPass> findByQrCode(const std::string& qrCodeData) const = 0;
    virtual std::vector<VisitorPass> findByPlate(const std::string& plateNumber) const = 0;
    virtual std::vector<VisitorPass> findByHost(Id hostMemberId) const = 0;
    virtual std::vector<VisitorPass> findAll() const = 0;
};

class ParkingLotRepository {
public:
    virtual ~ParkingLotRepository() = default;
    /// Stores a new lot together with its spots (composition) and assigns their ids.
    virtual void add(ParkingLot& lot) = 0;
    /// Stores the lot and every spot in it. Spots added since the last save are inserted.
    virtual void save(ParkingLot& lot) = 0;
    virtual std::optional<ParkingLot> findById(Id id) const = 0;
    virtual std::vector<ParkingLot> findAll() const = 0;
};

class GateRepository {
public:
    virtual ~GateRepository() = default;
    virtual void add(Gate& gate) = 0;
    virtual void save(const Gate& gate) = 0;
    virtual std::optional<Gate> findById(Id id) const = 0;
    virtual std::vector<Gate> findAll() const = 0;
};

class AccessLogRepository {
public:
    virtual ~AccessLogRepository() = default;
    virtual void add(AccessLog& log) = 0;
    virtual void update(const AccessLog& log) = 0;
    virtual void remove(Id id) = 0;
    /// The granted entry for this plate that has no exit yet, if the car is on campus.
    virtual std::optional<AccessLog> findOpenSession(const std::string& plateNumber) const = 0;
    virtual std::optional<AccessLog> findLatestForPlate(const std::string& plateNumber) const = 0;
    /// Newest first.
    virtual std::vector<AccessLog> findAll() const = 0;
};

class ViolationRepository {
public:
    virtual ~ViolationRepository() = default;
    virtual void add(Violation& violation) = 0;
    virtual void update(const Violation& violation) = 0;
    virtual std::optional<Violation> findById(Id id) const = 0;
    virtual std::vector<Violation> findByOwner(Id ownerId) const = 0;
    virtual std::vector<Violation> findByPlate(const std::string& plateNumber) const = 0;
    virtual std::vector<Violation> findAll() const = 0;
};

class AppealRepository {
public:
    virtual ~AppealRepository() = default;
    virtual void add(Appeal& appeal) = 0;
    virtual void update(const Appeal& appeal) = 0;
    virtual std::optional<Appeal> findById(Id id) const = 0;
    /// The most recent appeal for a ticket, if any.
    virtual std::optional<Appeal> findLatestForViolation(Id violationId) const = 0;
    virtual std::vector<Appeal> findAll() const = 0;
};

class PaymentRepository {
public:
    virtual ~PaymentRepository() = default;
    virtual void add(Payment& payment) = 0;
    virtual void update(const Payment& payment) = 0;
    virtual std::optional<Payment> findById(Id id) const = 0;
    virtual std::vector<Payment> findByPayer(Id payerId) const = 0;
    /// Newest first.
    virtual std::vector<Payment> findAll() const = 0;
    virtual void addRefund(Refund& refund) = 0;
    virtual std::vector<Refund> findRefunds() const = 0;
};

class ViolationRuleRepository {
public:
    virtual ~ViolationRuleRepository() = default;
    /// Inserts the rule or replaces the one with the same code.
    virtual void save(const ViolationRule& rule) = 0;
    virtual std::optional<ViolationRule> findByCode(const std::string& code) const = 0;
    virtual std::vector<ViolationRule> findAll() const = 0;
};

class TariffRepository {
public:
    virtual ~TariffRepository() = default;
    virtual void add(Tariff& tariff) = 0;
    virtual std::vector<Tariff> findAll() const = 0;
};

class NotificationRepository {
public:
    virtual ~NotificationRepository() = default;
    virtual void add(Notification& notification) = 0;
    /// Messages addressed to this user directly or to everyone with this role. Newest first.
    virtual std::vector<Notification> findFor(Id userId, UserRole role) const = 0;
    virtual void markRead(Id notificationId) = 0;
};

class AuditLogRepository {
public:
    virtual ~AuditLogRepository() = default;
    virtual void add(AuditLog& entry) = 0;
    /// Newest first.
    virtual std::vector<AuditLog> findAll() const = 0;
};

/// Small key/value store for run-time settings (for example the simulated clock offset).
class SettingsRepository {
public:
    virtual ~SettingsRepository() = default;
    virtual std::optional<std::string> get(const std::string& key) const = 0;
    virtual void set(const std::string& key, const std::string& value) = 0;
};

}  // namespace scp
