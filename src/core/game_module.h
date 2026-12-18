#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace tp::game {
struct ModuleInfo {
    uintptr_t base = 0;
    uintptr_t textBegin = 0;
    size_t textSize = 0;
    uint32_t timeDateStamp = 0;
    uint32_t sizeOfImage = 0;
    uint32_t entryRva = 0;
};

// The main exe (deadspace3.exe), read from its in-memory PE headers.
const ModuleInfo& Main();
// True for the builds TauPatch was tested on (timestamp + image size).
bool IsKnownBuild(const ModuleInfo& m);
// True when the exe starts outside .text: a store exe (Steam / EA app), whose protection unpacks
// .text after the exe has started. Its game code can only be read once that is done.
bool IsStoreWrapped(const ModuleInfo& m);
// Parse + scan .text of the main exe; a value only on a unique match.
// Misses are logged with the pattern text and match count.
std::optional<uintptr_t> Find(std::string_view pattern);
}
