#pragma once

#include <string>

namespace scp {

/// SHA-256 digest of `data` as 64 lower-case hexadecimal characters (FIPS 180-4).
/// Implemented locally so the prototype needs no cryptography library.
std::string sha256Hex(const std::string& data);

}  // namespace scp
