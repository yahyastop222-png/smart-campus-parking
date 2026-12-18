#pragma once

#include <string>
#include <vector>

namespace scp {

std::string trim(const std::string& text);
std::string toUpper(const std::string& text);
std::string toLower(const std::string& text);
std::vector<std::string> split(const std::string& text, char separator);
std::string join(const std::vector<std::string>& parts, const std::string& separator);
bool startsWith(const std::string& text, const std::string& prefix);
bool containsIgnoreCase(const std::string& text, const std::string& fragment);

/// Canonical form of a licence plate: upper case, no spaces or dashes ("abc-1234" -> "ABC1234").
std::string normalizePlate(const std::string& rawPlate);

/// Prototype plate rule: 2 or 3 letters followed by 3 or 4 digits, after normalisation.
bool isValidPlateFormat(const std::string& normalizedPlate);

/// The sentence shown wherever a plate fails isValidPlateFormat(): vehicle
/// registration, visitor passes and tickets all explain the rule the same way.
extern const char* const kPlateFormatMessage;

bool isValidEmail(const std::string& email);
bool isValidPhone(const std::string& phone);

}  // namespace scp
