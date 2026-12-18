#include "common/Token.h"

#include <mutex>
#include <random>

namespace scp {

std::string randomToken(std::size_t byteCount) {
    static std::mutex guard;
    static std::mt19937_64 generator{std::random_device{}()};
    static const char* const kHexDigits = "0123456789abcdef";

    const std::lock_guard<std::mutex> lock(guard);
    std::uniform_int_distribution<int> nibble(0, 15);
    std::string token;
    token.reserve(byteCount * 2);
    for (std::size_t i = 0; i < byteCount * 2; ++i) {
        token.push_back(kHexDigits[nibble(generator)]);
    }
    return token;
}

}  // namespace scp
