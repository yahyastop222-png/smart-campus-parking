#include "models/User.h"

#include <utility>

#include "common/Errors.h"
#include "common/StringUtil.h"

namespace scp {

User::User(UserProfile profile) : profile_(std::move(profile)) {
    profile_.email = toLower(trim(profile_.email));
}

void User::updateProfile(const std::string& phone, const std::string& email) {
    const std::string cleanPhone = trim(phone);
    const std::string cleanEmail = toLower(trim(email));
    if (!isValidPhone(cleanPhone)) {
        throw ValidationError("Phone number must contain 7 to 15 digits.");
    }
    if (!isValidEmail(cleanEmail)) {
        throw ValidationError("'" + cleanEmail + "' is not a valid e-mail address.");
    }
    profile_.phoneNumber = cleanPhone;
    profile_.email = cleanEmail;
}

void User::setPassword(const std::string& passwordHash, const std::string& passwordSalt) {
    profile_.passwordHash = passwordHash;
    profile_.passwordSalt = passwordSalt;
}

}  // namespace scp
