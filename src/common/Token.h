#pragma once

#include <cstddef>
#include <string>

namespace scp {

/// Random hexadecimal token of `byteCount` bytes (2 characters per byte).
/// Used for QR codes, password salts and browser session ids.
std::string randomToken(std::size_t byteCount);

/// Length of the random part of a permit or visitor-pass QR code (20 hexadecimal characters).
inline constexpr std::size_t kQrTokenBytes = 10;

}  // namespace scp
