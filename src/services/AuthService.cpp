#include "services/AuthService.h"

#include <cstddef>

#include "common/Errors.h"
#include "common/StringUtil.h"
#include "common/Token.h"

namespace scp {

namespace {
const std::size_t kMinPasswordLength = 8;
const std::size_t kSaltBytes = 16;
const char* const kLoginFailed = "Incorrect e-mail or password.";
}  // namespace

AuthService::AuthService(UserRepository& users, const PasswordHasher& hasher) : users_(users), hasher_(hasher) {}

std::unique_ptr<User> AuthService::login(const std::string& email, const std::string& password) const {
    std::unique_ptr<User> user = users_.findByEmail(toLower(trim(email)));
    if (user == nullptr) {
        throw AuthenticationError(kLoginFailed);
    }
    if (hasher_.hash(password, user->passwordSalt()) != user->passwordHash()) {
        throw AuthenticationError(kLoginFailed);
    }
    return user;
}

std::unique_ptr<User> AuthService::findUser(Id userId) const {
    return users_.findById(userId);
}

void AuthService::updateProfile(Id userId, const std::string& phone, const std::string& email) {
    std::unique_ptr<User> user = users_.findById(userId);
    if (user == nullptr) {
        throw NotFoundError("Account not found.");
    }
    const std::unique_ptr<User> sameEmail = users_.findByEmail(toLower(trim(email)));
    if (sameEmail != nullptr && sameEmail->id() != userId) {
        throw ValidationError("Another account already uses that e-mail address.");
    }
    user->updateProfile(phone, email);  // validates the format
    users_.updateProfile(*user);
}

void AuthService::changePassword(Id userId, const std::string& currentPassword, const std::string& newPassword) {
    std::unique_ptr<User> user = users_.findById(userId);
    if (user == nullptr) {
        throw NotFoundError("Account not found.");
    }
    if (hasher_.hash(currentPassword, user->passwordSalt()) != user->passwordHash()) {
        throw AuthenticationError("Current password is not correct.");
    }
    if (newPassword.size() < kMinPasswordLength) {
        throw ValidationError("New password must have at least " + std::to_string(kMinPasswordLength) + " characters.");
    }
    const std::string salt = randomToken(kSaltBytes);
    user->setPassword(hasher_.hash(newPassword, salt), salt);
    users_.updateProfile(*user);
}

UserProfile AuthService::createProfile(const std::string& name, const std::string& email, const std::string& phone,
                                       const std::string& password) const {
    UserProfile profile;
    profile.name = name;
    profile.email = toLower(trim(email));
    profile.phoneNumber = phone;
    profile.passwordSalt = randomToken(kSaltBytes);
    profile.passwordHash = hasher_.hash(password, profile.passwordSalt);
    return profile;
}

}  // namespace scp
