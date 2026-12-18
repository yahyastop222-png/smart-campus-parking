#include "common/StringUtil.h"

#include <algorithm>
#include <cctype>
#include <cstddef>

namespace scp {

namespace {

bool isSpace(char c) {
    return std::isspace(static_cast<unsigned char>(c)) != 0;
}

bool isLetter(char c) {
    return std::isalpha(static_cast<unsigned char>(c)) != 0;
}

bool isDigit(char c) {
    return std::isdigit(static_cast<unsigned char>(c)) != 0;
}

}  // namespace

std::string trim(const std::string& text) {
    std::size_t begin = 0;
    std::size_t end = text.size();
    while (begin < end && isSpace(text[begin])) {
        ++begin;
    }
    while (end > begin && isSpace(text[end - 1])) {
        --end;
    }
    return text.substr(begin, end - begin);
}

std::string toUpper(const std::string& text) {
    std::string result = text;
    std::transform(result.begin(), result.end(), result.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return result;
}

std::string toLower(const std::string& text) {
    std::string result = text;
    std::transform(result.begin(), result.end(), result.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return result;
}

std::vector<std::string> split(const std::string& text, char separator) {
    std::vector<std::string> parts;
    std::string current;
    for (const char c : text) {
        if (c == separator) {
            parts.push_back(current);
            current.clear();
        } else {
            current.push_back(c);
        }
    }
    parts.push_back(current);
    return parts;
}

std::string join(const std::vector<std::string>& parts, const std::string& separator) {
    std::string result;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (i > 0) {
            result += separator;
        }
        result += parts[i];
    }
    return result;
}

bool startsWith(const std::string& text, const std::string& prefix) {
    return text.size() >= prefix.size() && text.compare(0, prefix.size(), prefix) == 0;
}

bool containsIgnoreCase(const std::string& text, const std::string& fragment) {
    return toLower(text).find(toLower(fragment)) != std::string::npos;
}

std::string normalizePlate(const std::string& rawPlate) {
    std::string result;
    for (const char c : rawPlate) {
        if (isLetter(c) || isDigit(c)) {
            result.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
        }
    }
    return result;
}

const char* const kPlateFormatMessage =
    "Licence plate must be 2-3 letters followed by 3-4 digits, for example ABC1234.";

bool isValidPlateFormat(const std::string& normalizedPlate) {
    std::size_t letters = 0;
    while (letters < normalizedPlate.size() && isLetter(normalizedPlate[letters])) {
        ++letters;
    }
    const std::size_t digits = normalizedPlate.size() - letters;
    if (letters < 2 || letters > 3 || digits < 3 || digits > 4) {
        return false;
    }
    return std::all_of(normalizedPlate.begin() + static_cast<std::ptrdiff_t>(letters), normalizedPlate.end(), isDigit);
}

bool isValidEmail(const std::string& email) {
    const std::size_t at = email.find('@');
    if (at == std::string::npos || at == 0 || email.find('@', at + 1) != std::string::npos) {
        return false;
    }
    const std::size_t dot = email.find('.', at + 2);
    if (dot == std::string::npos || dot + 1 >= email.size()) {
        return false;
    }
    return std::none_of(email.begin(), email.end(), isSpace);
}

bool isValidPhone(const std::string& phone) {
    std::size_t digitCount = 0;
    for (const char c : phone) {
        if (isDigit(c)) {
            ++digitCount;
        } else if (c != '+' && c != ' ' && c != '-') {
            return false;
        }
    }
    return digitCount >= 7 && digitCount <= 15;
}

}  // namespace scp
