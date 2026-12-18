#pragma once

#include <string>

#include "services/Ports.h"

namespace scp {

/// Salted, repeated SHA-256.
///
/// The salt makes equal passwords produce different hashes; the repetition
/// makes guessing slower. A production system would use a dedicated password
/// algorithm (bcrypt or Argon2) behind the same PasswordHasher interface.
class Sha256PasswordHasher : public PasswordHasher {
public:
    std::string hash(const std::string& password, const std::string& salt) const override;
};

}  // namespace scp
