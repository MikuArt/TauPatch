#include "core/pattern.h"

#include <cstring>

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

namespace {
// Calls onMatch(address) for each match until it returns false. Jumps between occurrences of
// the first fixed byte with memchr: a plain byte-by-byte loop took ~1.3 s per signature on the
// game's 9 MB .text in Debug builds.
template <typename F>
void ForEachMatch(const uint8_t* begin, size_t size, const Pattern& p, F onMatch) {
    if (p.bytes.empty() || p.bytes.size() > size) return;
    size_t anchor = 0;
    while (anchor < p.mask.size() && !p.mask[anchor]) ++anchor;
    size_t last = size - p.bytes.size();  // last valid start offset
    if (anchor == p.mask.size()) {        // all wildcards: every offset matches
        for (size_t i = 0; i <= last; ++i)
            if (!onMatch(reinterpret_cast<uintptr_t>(begin + i))) return;
        return;
    }
    const uint8_t* scan = begin + anchor;
    const uint8_t* scanEnd = begin + last + anchor + 1;
    while (scan < scanEnd) {
        auto hit = static_cast<const uint8_t*>(memchr(scan, p.bytes[anchor], scanEnd - scan));
        if (!hit) return;
        const uint8_t* start = hit - anchor;
        if (MatchesAt(start, p) && !onMatch(reinterpret_cast<uintptr_t>(start))) return;
        scan = hit + 1;
    }
}
}

std::vector<uintptr_t> FindAll(const uint8_t* begin, size_t size, const Pattern& p) {
    std::vector<uintptr_t> out;
    ForEachMatch(begin, size, p, [&](uintptr_t a) { out.push_back(a); return true; });
    return out;
}

std::optional<uintptr_t> FindUnique(const uint8_t* begin, size_t size, const Pattern& p) {
    std::optional<uintptr_t> found;
    bool duplicate = false;
    ForEachMatch(begin, size, p, [&](uintptr_t a) {
        if (found) { duplicate = true; return false; }
        found = a;
        return true;
    });
    if (duplicate) return std::nullopt;
    return found;
}
}
