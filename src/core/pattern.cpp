#include "core/pattern.h"

namespace tp::pattern {
namespace {
int HexDigit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

bool MatchesAt(const uint8_t* at, const Pattern& p) {
    for (size_t i = 0; i < p.bytes.size(); ++i)
        if (p.mask[i] && at[i] != p.bytes[i]) return false;
    return true;
}
}

std::optional<Pattern> Parse(std::string_view text) {
    Pattern p;
    size_t i = 0;
    while (i < text.size()) {
        auto end = text.find(' ', i);
        if (end == std::string_view::npos) end = text.size();
        auto token = text.substr(i, end - i);
        if (token == "?" || token == "??") {
            p.bytes.push_back(0);
            p.mask.push_back(false);
        } else if (token.size() == 2 && HexDigit(token[0]) >= 0 && HexDigit(token[1]) >= 0) {
            p.bytes.push_back(static_cast<uint8_t>(HexDigit(token[0]) * 16 + HexDigit(token[1])));
            p.mask.push_back(true);
        } else {
            return std::nullopt;  // includes empty tokens from double spaces
        }
        i = end + 1;
        if (end + 1 == text.size()) return std::nullopt;  // trailing space
    }
    if (p.bytes.empty()) return std::nullopt;
    return p;
}

std::vector<uintptr_t> FindAll(const uint8_t* begin, size_t size, const Pattern& p) {
    std::vector<uintptr_t> out;
    if (p.bytes.empty() || p.bytes.size() > size) return out;
    for (size_t i = 0; i + p.bytes.size() <= size; ++i)
        if (MatchesAt(begin + i, p)) out.push_back(reinterpret_cast<uintptr_t>(begin + i));
    return out;
}

std::optional<uintptr_t> FindUnique(const uint8_t* begin, size_t size, const Pattern& p) {
    if (p.bytes.empty() || p.bytes.size() > size) return std::nullopt;
    std::optional<uintptr_t> found;
    for (size_t i = 0; i + p.bytes.size() <= size; ++i) {
        if (!MatchesAt(begin + i, p)) continue;
        if (found) return std::nullopt;
        found = reinterpret_cast<uintptr_t>(begin + i);
    }
    return found;
}
}
