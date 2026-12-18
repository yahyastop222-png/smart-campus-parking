#include "adapters/Sha256PasswordHasher.h"

#include "common/Sha256.h"

namespace scp {

namespace {
const int kRounds = 2000;
}  // namespace

std::string Sha256PasswordHasher::hash(const std::string& password, const std::string& salt) const {
    std::string digest = sha256Hex(salt + password);
    for (int round = 0; round < kRounds; ++round) {
        digest = sha256Hex(digest + salt);
    }
    return digest;
}

}  // namespace scp
