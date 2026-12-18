#pragma once

#include <memory>
#include <string>

#include "models/User.h"
#include "repositories/Repositories.h"
#include "services/Ports.h"

namespace scp {

/// Sign-in and profile management (the "user account operations" of the Phase 3 brief).
///
/// Phase 2 had login() and logout() on User. Verifying a password needs the
/// user store and a hasher, which a model object should not know about, so
/// that logic lives here (Single Responsibility). Phase 1 assumed the campus
/// single sign-on; the prototype keeps its own salted password hashes instead.
class AuthService {
public:
    AuthService(UserRepository& users, const PasswordHasher& hasher);

    /// Class diagram: User.login(email, password). Returns the signed-in user as
    /// the right subclass. Throws AuthenticationError with the same message for
    /// an unknown e-mail and a wrong password, so neither can be guessed.
    std::unique_ptr<User> login(const std::string& email, const std::string& password) const;

    /// The user for a session, or nullptr if the account no longer exists.
    std::unique_ptr<User> findUser(Id userId) const;

    /// Class diagram: User.updateProfile(phone, email).
    void updateProfile(Id userId, const std::string& phone, const std::string& email);

    void changePassword(Id userId, const std::string& currentPassword, const std::string& newPassword);

    /// Builds the common profile for a new account, with a fresh salt and the hashed password.
    UserProfile createProfile(const std::string& name, const std::string& email, const std::string& phone,
                              const std::string& password) const;

private:
    UserRepository& users_;
    const PasswordHasher& hasher_;
};

}  // namespace scp
