#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

// Byte signatures: "8B 0D ?? ?? ?? ?? 85 C9 74 ?" — hex bytes separated by single
// spaces, '?' or '??' for a wildcard byte.
namespace tp::pattern {
struct Pattern {
    std::vector<uint8_t> bytes;
    std::vector<bool> mask;  // true = byte must match
};

std::optional<Pattern> Parse(std::string_view text);
// Only a single match counts: zero or several matches give nullopt.
std::optional<uintptr_t> FindUnique(const uint8_t* begin, size_t size, const Pattern& p);
std::vector<uintptr_t> FindAll(const uint8_t* begin, size_t size, const Pattern& p);
}
