#include "core/game_module.h"

#include "core/log.h"
#include "core/pattern.h"
#include "fixes/logic.h"

#include <windows.h>

#include <cstring>
#include <string>

namespace tp::game {
const ModuleInfo& Main() {
    static const ModuleInfo info = [] {
        ModuleInfo m;
        m.base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
        auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(m.base);
        auto nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(m.base + dos->e_lfanew);
        m.timeDateStamp = nt->FileHeader.TimeDateStamp;
        m.sizeOfImage = nt->OptionalHeader.SizeOfImage;
        m.entryRva = nt->OptionalHeader.AddressOfEntryPoint;
        auto section = IMAGE_FIRST_SECTION(nt);
        for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section) {
            if (std::memcmp(section->Name, ".text", 5) == 0) {
                m.textBegin = m.base + section->VirtualAddress;
                m.textSize = section->Misc.VirtualSize;
                break;
            }
        }
        return m;
    }();
    return info;
}

bool IsKnownBuild(const ModuleInfo& m) {
    // The February 2013 build: as tested (SHA-256 b06504c2...), and as Steam / EA app ship it
    // (one more section: the store's protection).
    return m.timeDateStamp == 0x511E9327 &&
           (m.sizeOfImage == 0x012D4000 || m.sizeOfImage == 0x012D6000);
}

bool IsStoreWrapped(const ModuleInfo& m) {
    return logic::StartsOutsideGameCode(m.entryRva, static_cast<uint32_t>(m.textBegin - m.base),
                                        static_cast<uint32_t>(m.textSize));
}

std::optional<uintptr_t> Find(std::string_view text) {
    auto p = pattern::Parse(text);
    if (!p) {
        log::Error("invalid pattern: %.*s", static_cast<int>(text.size()), text.data());
        return std::nullopt;
    }
    const auto& m = Main();
    auto begin = reinterpret_cast<const uint8_t*>(m.textBegin);
    auto all = pattern::FindAll(begin, m.textSize, *p);
    if (all.size() != 1) {
        log::Warn("pattern matched %zu times (need 1): %.*s", all.size(),
                  static_cast<int>(text.size()), text.data());
        return std::nullopt;
    }
    return all.front();
}
}
