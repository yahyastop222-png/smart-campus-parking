#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "repositories/Repositories.h"
#include "repositories/sqlite/Database.h"

namespace scp {

// SQLite implementations of the repository interfaces. Each class only
// translates between objects and table rows; it contains no business rules.
// All of them share one Database connection owned by Application.

class SqliteUserRepository : public UserRepository {
public:
    explicit SqliteUserRepository(Database& database) : db_(database) {}
    Id add(const CampusMember& member) override;
    Id add(const SecurityOfficer& officer) override;
    Id add(const ParkingAdmin& admin) override;
    Id add(const FinanceOfficer& officer) override;
    std::unique_ptr<User> findById(Id id) const override;
    std::unique_ptr<User> findByEmail(const std::string& email) const override;
    std::optional<CampusMember> findMemberById(Id id) const override;
    std::optional<CampusMember> findMemberByEmail(const std::string& email) const override;
    void updateProfile(const User& user) override;
    int count() const override;

private:
    Database& db_;
};

class SqliteVehicleRepository : public VehicleRepository {
public:
    explicit SqliteVehicleRepository(Database& database) : db_(database) {}
    void add(const Vehicle& vehicle) override;
    void update(const Vehicle& vehicle) override;
    void remove(const std::string& plateNumber) override;
    std::optional<Vehicle> findByPlate(const std::string& plateNumber) const override;
    std::vector<Vehicle> findByOwner(Id ownerId) const override;

private:
    Database& db_;
};

class SqlitePermitRepository : public PermitRepository {
public:
    explicit SqlitePermitRepository(Database& database) : db_(database) {}
    void add(DigitalPermit& permit) override;
    void update(const DigitalPermit& permit) override;
    std::optional<DigitalPermit> findById(Id id) const override;
    std::optional<DigitalPermit> findByQrCode(const std::string& qrCodeData) const override;
    std::vector<DigitalPermit> findByOwner(Id ownerId) const override;
    std::vector<DigitalPermit> findByPlate(const std::string& plateNumber) const override;
    std::vector<DigitalPermit> findAll() const override;

private:
    void replaceVehicles(Id permitId, const std::vector<std::string>& plates);
    std::vector<DigitalPermit> query(const std::string& whereClause, const std::string& textParam,
                                     std::optional<Id> idParam) const;
    Database& db_;
};

class SqliteVisitorPassRepository : public VisitorPassRepository {
public:
    explicit SqliteVisitorPassRepository(Database& database) : db_(database) {}
    void add(VisitorPass& pass) override;
    void update(const VisitorPass& pass) override;
    std::optional<VisitorPass> findById(Id id) const override;
    std::optional<VisitorPass> findByQrCode(const std::string& qrCodeData) const override;
    std::vector<VisitorPass> findByPlate(const std::string& plateNumber) const override;
    std::vector<VisitorPass> findByHost(Id hostMemberId) const override;
    std::vector<VisitorPass> findAll() const override;

private:
    std::vector<VisitorPass> query(const std::string& whereClause, const std::string& textParam,
                                   std::optional<Id> idParam) const;
    Database& db_;
};

class SqliteParkingLotRepository : public ParkingLotRepository {
public:
    explicit SqliteParkingLotRepository(Database& database) : db_(database) {}
    void add(ParkingLot& lot) override;
    void save(ParkingLot& lot) override;
    std::optional<ParkingLot> findById(Id id) const override;
    std::vector<ParkingLot> findAll() const override;

private:
    void saveSpots(ParkingLot& lot);
    std::vector<ParkingSpot> loadSpots(Id lotId) const;
    Database& db_;
};

class SqliteGateRepository : public GateRepository {
public:
    explicit SqliteGateRepository(Database& database) : db_(database) {}
    void add(Gate& gate) override;
    void save(const Gate& gate) override;
    std::optional<Gate> findById(Id id) const override;
    std::vector<Gate> findAll() const override;

private:
    void replaceAllowList(const Gate& gate);
    std::vector<std::string> loadAllowList(Id gateId) const;
    Database& db_;
};

class SqliteAccessLogRepository : public AccessLogRepository {
public:
    explicit SqliteAccessLogRepository(Database& database) : db_(database) {}
    void add(AccessLog& log) override;
    void update(const AccessLog& log) override;
    void remove(Id id) override;
    std::optional<AccessLog> findOpenSession(const std::string& plateNumber) const override;
    std::optional<AccessLog> findLatestForPlate(const std::string& plateNumber) const override;
    std::vector<AccessLog> findAll() const override;

private:
    Database& db_;
};

class SqliteViolationRepository : public ViolationRepository {
public:
    explicit SqliteViolationRepository(Database& database) : db_(database) {}
    void add(Violation& violation) override;
    void update(const Violation& violation) override;
    std::optional<Violation> findById(Id id) const override;
    std::vector<Violation> findByOwner(Id ownerId) const override;
    std::vector<Violation> findByPlate(const std::string& plateNumber) const override;
    std::vector<Violation> findAll() const override;

private:
    void replacePhotos(const Violation& violation);
    std::vector<Violation> query(const std::string& whereClause, const std::string& textParam,
                                 std::optional<Id> idParam) const;
    Database& db_;
};

class SqliteAppealRepository : public AppealRepository {
public:
    explicit SqliteAppealRepository(Database& database) : db_(database) {}
    void add(Appeal& appeal) override;
    void update(const Appeal& appeal) override;
    std::optional<Appeal> findById(Id id) const override;
    std::optional<Appeal> findLatestForViolation(Id violationId) const override;
    std::vector<Appeal> findAll() const override;

private:
    Database& db_;
};

class SqlitePaymentRepository : public PaymentRepository {
public:
    explicit SqlitePaymentRepository(Database& database) : db_(database) {}
    void add(Payment& payment) override;
    void update(const Payment& payment) override;
    std::optional<Payment> findById(Id id) const override;
    std::vector<Payment> findByPayer(Id payerId) const override;
    std::vector<Payment> findAll() const override;
    void addRefund(Refund& refund) override;
    std::vector<Refund> findRefunds() const override;

private:
    Database& db_;
};

class SqliteViolationRuleRepository : public ViolationRuleRepository {
public:
    explicit SqliteViolationRuleRepository(Database& database) : db_(database) {}
    void save(const ViolationRule& rule) override;
    std::optional<ViolationRule> findByCode(const std::string& code) const override;
    std::vector<ViolationRule> findAll() const override;

private:
    Database& db_;
};

class SqliteTariffRepository : public TariffRepository {
public:
    explicit SqliteTariffRepository(Database& database) : db_(database) {}
    void add(Tariff& tariff) override;
    std::vector<Tariff> findAll() const override;

private:
    Database& db_;
};

class SqliteNotificationRepository : public NotificationRepository {
public:
    explicit SqliteNotificationRepository(Database& database) : db_(database) {}
    void add(Notification& notification) override;
    std::vector<Notification> findFor(Id userId, UserRole role) const override;
    void markRead(Id notificationId) override;

private:
    Database& db_;
};

class SqliteAuditLogRepository : public AuditLogRepository {
public:
    explicit SqliteAuditLogRepository(Database& database) : db_(database) {}
    void add(AuditLog& entry) override;
    std::vector<AuditLog> findAll() const override;

private:
    Database& db_;
};

class SqliteSettingsRepository : public SettingsRepository {
public:
    explicit SqliteSettingsRepository(Database& database) : db_(database) {}
    std::optional<std::string> get(const std::string& key) const override;
    void set(const std::string& key, const std::string& value) override;

private:
    Database& db_;
};

}  // namespace scp
