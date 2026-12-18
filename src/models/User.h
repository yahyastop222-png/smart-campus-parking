#pragma once

#include <string>
#include <utility>
#include <vector>

#include "common/Types.h"
#include "models/Enums.h"

namespace scp {

/// The attributes every user shares (class diagram: User).
struct UserProfile {
    Id id = 0;
    std::string name;
    std::string email;
    std::string phoneNumber;
    std::string passwordHash;
    std::string passwordSalt;
};

/// Abstract base class of every account in the system (class diagram: <<abstract>> User).
///
/// ABSTRACTION: User cannot be instantiated; it only states what every user can
/// do. INHERITANCE: CampusMember, SecurityOfficer, ParkingAdmin and
/// FinanceOfficer extend it. POLYMORPHISM: after login the controller calls
/// user->homePath() without knowing which subclass it holds.
///
/// Phase 2 put login() and logout() here. They moved to AuthService (Single
/// Responsibility): a User holds profile data, it does not manage sessions.
class User {
public:
    virtual ~User() = default;

    /// Which role this account has. Implemented by each subclass.
    virtual UserRole role() const = 0;
    /// Title shown in the page header, for example "Student" or "Security officer".
    virtual std::string roleTitle() const = 0;
    /// The page this kind of user lands on after signing in.
    virtual std::string homePath() const = 0;
    /// The attributes that only this kind of user has, as label/value pairs for
    /// the profile page. Each subclass lists its own, so the page needs no
    /// "if student ... else if officer ..." logic.
    virtual std::vector<std::pair<std::string, std::string>> profileFacts() const = 0;

    Id id() const { return profile_.id; }
    const std::string& name() const { return profile_.name; }
    const std::string& email() const { return profile_.email; }
    const std::string& phoneNumber() const { return profile_.phoneNumber; }

    /// Only AuthService (to verify) and the repository (to store) read these two.
    /// They are never passed to a view.
    const std::string& passwordHash() const { return profile_.passwordHash; }
    const std::string& passwordSalt() const { return profile_.passwordSalt; }

    /// Called once by the repository after the first INSERT.
    void assignId(Id id) { profile_.id = id; }

    /// Class diagram: updateProfile(phone, email). Throws ValidationError for a bad value.
    void updateProfile(const std::string& phone, const std::string& email);

    void setPassword(const std::string& passwordHash, const std::string& passwordSalt);

protected:
    explicit User(UserProfile profile);
    User(const User&) = default;
    User& operator=(const User&) = default;

private:
    UserProfile profile_;  // ENCAPSULATION: changed only through the methods above
};

}  // namespace scp
