#pragma once

#include <stdexcept>
#include <string>

namespace scp {

/// Base class for every error caused by a business rule (not a programming bug).
/// Controllers catch DomainError and show the message to the user.
class DomainError : public std::runtime_error {
public:
    explicit DomainError(const std::string& message) : std::runtime_error(message) {}
};

/// Input that is missing or badly formatted (UC-01 4a, UC-05 3a, UC-08 5a).
class ValidationError : public DomainError {
public:
    using DomainError::DomainError;
};

/// A record that was asked for does not exist.
class NotFoundError : public DomainError {
public:
    using DomainError::DomainError;
};

/// Wrong e-mail or password.
class AuthenticationError : public DomainError {
public:
    using DomainError::DomainError;
};

/// The signed-in user is not allowed to do this.
class AuthorizationError : public DomainError {
public:
    using DomainError::DomainError;
};

/// A state diagram transition that is not allowed (STD-1, STD-2, STD-3).
class InvalidStateTransitionError : public DomainError {
public:
    using DomainError::DomainError;
};

/// UC-01 4a: plate already registered.
class DuplicatePlateError : public DomainError {
public:
    using DomainError::DomainError;
};

/// UC-01 4b: account already has the maximum number of vehicles.
class VehicleLimitExceededError : public DomainError {
public:
    using DomainError::DomainError;
};

/// UC-02 4b: unpaid fines block permit purchase and renewal.
class UnpaidViolationHoldError : public DomainError {
public:
    using DomainError::DomainError;
};

/// UC-02 4a / UC-05 3b: zone or lot has no room left.
class CapacityError : public DomainError {
public:
    using DomainError::DomainError;
};

/// UC-02 5a, UC-04 5a, UC-06 6a: the payment gateway declined the charge.
class PaymentDeclinedError : public DomainError {
public:
    using DomainError::DomainError;
};

/// UC-09 3a: refund larger than the refundable amount, or already refunded.
class RefundError : public DomainError {
public:
    using DomainError::DomainError;
};

}  // namespace scp
