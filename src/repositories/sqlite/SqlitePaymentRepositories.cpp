#include "repositories/sqlite/SqliteRepositories.h"

namespace scp {

// ===========================================================================
// Payments and refunds
// ===========================================================================

namespace {

const char* const kPaymentColumns =
    "id, payer_id, payable_type, payable_id, description, amount, method, status, gateway_ref, created_at, "
    "completed_at, refunded_amount, confirmed_by, failure_reason";

void bindPayment(Statement& statement, const PaymentRecord& record) {
    statement.bindOptionalInt(record.payerId)
        .bindText(toCode(record.payableType))
        .bindInt(record.payableId)
        .bindText(record.description)
        .bindMoney(record.amount)
        .bindText(toCode(record.method))
        .bindText(toCode(record.status))
        .bindText(record.gatewayRefId)
        .bindTime(record.createdAt)
        .bindOptionalTime(record.completedAt)
        .bindMoney(record.refundedAmount)
        .bindOptionalInt(record.confirmedBy)
        .bindText(record.failureReason);
}

Payment readPayment(const Statement& row) {
    PaymentRecord record;
    record.id = row.int64(0);
    record.payerId = row.optionalInt(1);
    record.payableType = fromCode<PayableType>(row.text(2));
    record.payableId = row.int64(3);
    record.description = row.text(4);
    record.amount = row.money(5);
    record.method = fromCode<PaymentMethod>(row.text(6));
    record.status = fromCode<PaymentStatus>(row.text(7));
    record.gatewayRefId = row.text(8);
    record.createdAt = row.time(9);
    record.completedAt = row.optionalTime(10);
    record.refundedAmount = row.money(11);
    record.confirmedBy = row.optionalInt(12);
    record.failureReason = row.text(13);
    return Payment(record);
}

}  // namespace

void SqlitePaymentRepository::add(Payment& payment) {
    Statement statement = db_.prepare(
        "INSERT INTO payments (payer_id, payable_type, payable_id, description, amount, method, status, "
        "gateway_ref, created_at, completed_at, refunded_amount, confirmed_by, failure_reason) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)");
    bindPayment(statement, payment.record());
    statement.execute();
    payment.assignId(db_.lastInsertId());
}

void SqlitePaymentRepository::update(const Payment& payment) {
    Statement statement = db_.prepare(
        "UPDATE payments SET payer_id = ?, payable_type = ?, payable_id = ?, description = ?, amount = ?, "
        "method = ?, status = ?, gateway_ref = ?, created_at = ?, completed_at = ?, refunded_amount = ?, "
        "confirmed_by = ?, failure_reason = ? WHERE id = ?");
    bindPayment(statement, payment.record());
    statement.bindInt(payment.id());
    statement.execute();
}

std::optional<Payment> SqlitePaymentRepository::findById(Id id) const {
    Statement statement = db_.prepare(std::string("SELECT ") + kPaymentColumns + " FROM payments WHERE id = ?");
    statement.bindInt(id);
    if (!statement.step()) {
        return std::nullopt;
    }
    return readPayment(statement);
}

std::vector<Payment> SqlitePaymentRepository::findByPayer(Id payerId) const {
    Statement statement = db_.prepare(std::string("SELECT ") + kPaymentColumns +
                                      " FROM payments WHERE payer_id = ? ORDER BY created_at DESC, id DESC");
    statement.bindInt(payerId);
    std::vector<Payment> payments;
    while (statement.step()) {
        payments.push_back(readPayment(statement));
    }
    return payments;
}

std::vector<Payment> SqlitePaymentRepository::findAll() const {
    Statement statement =
        db_.prepare(std::string("SELECT ") + kPaymentColumns + " FROM payments ORDER BY created_at DESC, id DESC");
    std::vector<Payment> payments;
    while (statement.step()) {
        payments.push_back(readPayment(statement));
    }
    return payments;
}

void SqlitePaymentRepository::addRefund(Refund& refund) {
    Statement statement = db_.prepare(
        "INSERT INTO refunds (payment_id, amount, reason, officer_id, reference, created_at) "
        "VALUES (?, ?, ?, ?, ?, ?)");
    statement.bindInt(refund.paymentId)
        .bindMoney(refund.amount)
        .bindText(refund.reason)
        .bindInt(refund.officerId)
        .bindText(refund.reference)
        .bindTime(refund.createdAt);
    statement.execute();
    refund.id = db_.lastInsertId();
}

std::vector<Refund> SqlitePaymentRepository::findRefunds() const {
    Statement statement = db_.prepare(
        "SELECT id, payment_id, amount, reason, officer_id, reference, created_at FROM refunds "
        "ORDER BY created_at DESC, id DESC");
    std::vector<Refund> refunds;
    while (statement.step()) {
        Refund refund;
        refund.id = statement.int64(0);
        refund.paymentId = statement.int64(1);
        refund.amount = statement.money(2);
        refund.reason = statement.text(3);
        refund.officerId = statement.int64(4);
        refund.reference = statement.text(5);
        refund.createdAt = statement.time(6);
        refunds.push_back(refund);
    }
    return refunds;
}

// ===========================================================================
// Tariffs
// ===========================================================================

void SqliteTariffRepository::add(Tariff& tariff) {
    Statement statement = db_.prepare(
        "INSERT INTO tariffs (kind, zone, plan, amount, effective_from, effective_to, label) "
        "VALUES (?, ?, ?, ?, ?, ?, ?)");
    statement.bindText(toCode(tariff.kind)).bindText(toCode(tariff.zone));
    if (tariff.plan.has_value()) {
        statement.bindText(toCode(*tariff.plan));
    } else {
        statement.bindNull();
    }
    statement.bindMoney(tariff.amount)
        .bindTime(tariff.effectiveFrom)
        .bindOptionalTime(tariff.effectiveTo)
        .bindText(tariff.label);
    statement.execute();
    tariff.id = db_.lastInsertId();
}

std::vector<Tariff> SqliteTariffRepository::findAll() const {
    Statement statement = db_.prepare(
        "SELECT id, kind, zone, plan, amount, effective_from, effective_to, label FROM tariffs "
        "ORDER BY effective_from DESC, id DESC");
    std::vector<Tariff> tariffs;
    while (statement.step()) {
        Tariff tariff;
        tariff.id = statement.int64(0);
        tariff.kind = fromCode<TariffKind>(statement.text(1));
        tariff.zone = fromCode<ZoneType>(statement.text(2));
        if (!statement.isNull(3)) {
            tariff.plan = fromCode<PermitPlan>(statement.text(3));
        }
        tariff.amount = statement.money(4);
        tariff.effectiveFrom = statement.time(5);
        tariff.effectiveTo = statement.optionalTime(6);
        tariff.label = statement.text(7);
        tariffs.push_back(tariff);
    }
    return tariffs;
}

}  // namespace scp
