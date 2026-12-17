// Tells when the main menu is on screen, for the "TauPatch version" corner text.
//
// Every frontend screen derives from one menu class. One of its virtual methods (slot 18, a
// trivial base method that clears its out argument) is called every frame for the screen that
// is shown, and only for it: measured live, it runs ~280 times per second on the main menu and
// stops in Extras, in game and in the pause menu. We hook that method and note the time when it
// runs for the main menu object, recognised by its vtable. The vtable is found through the main
// menu's own label getter (it reads the main menu label table), which is slot 46 of it.
#include "fixes/main_menu.h"

#include "core/game_module.h"
#include "core/log.h"
#include "core/pattern.h"
#include "fixes/fix.h"

#include <safetyhook.hpp>
#include <windows.h>

#include <atomic>
#include <cstdio>
#include <cstring>

namespace tp::fixes {
namespace {
// Main menu label getter: push ebp; mov ebp,esp; mov eax,[ebp+10]; mov edx,[eax*4+table];
// push esi; mov esi,[ebp+8]; mov [esi+4],edx
constexpr const char* kLabelGetterPattern = "55 8B EC 8B 45 10 8B 14 85 ?? ?? ?? ?? 56 8B 75 08 89 56 04";
constexpr int kLabelSlot = 46;
constexpr int kUpdateSlot = 18;
// The update method: push ebp; mov ebp,esp; mov eax,[ebp+8]; mov dword [eax],0; xor eax,eax
constexpr uint8_t kUpdateBody[] = {0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x08, 0xC7, 0x00,
                                   0x00, 0x00, 0x00, 0x00, 0x33, 0xC0};

safetyhook::MidHook g_hook;
uintptr_t g_mainMenuVtable = 0;
std::atomic<uint64_t> g_lastTick = 0;

void OnUpdate(safetyhook::Context& ctx) {
    if (ctx.ecx && *reinterpret_cast<uintptr_t*>(ctx.ecx) == g_mainMenuVtable) g_lastTick = GetTickCount64();
}

// The vtable whose label slot holds `getter`, searched in the exe's read-only data.
uintptr_t FindVtable(uintptr_t getter) {
    const auto& m = game::Main();
    auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(m.base);
    auto nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(m.base + dos->e_lfanew);
    auto section = IMAGE_FIRST_SECTION(nt);
    pattern::Pattern p{std::vector<uint8_t>(4), std::vector<bool>(4, true)};
    std::memcpy(p.bytes.data(), &getter, 4);
    uintptr_t found = 0;
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++, section++) {
        auto c = section->Characteristics;
        if (!(c & IMAGE_SCN_CNT_INITIALIZED_DATA) || (c & (IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_MEM_WRITE))) continue;
        auto begin = reinterpret_cast<const uint8_t*>(m.base + section->VirtualAddress);
        for (auto at : pattern::FindAll(begin, section->Misc.VirtualSize, p)) {
            if (found) return 0;  // several: not sure which one
            found = at - kLabelSlot * 4;
        }
    }
    return found;
}

bool Install(std::string& detail) {
    auto getter = game::Find(kLabelGetterPattern);
    if (!getter) {
        detail = "main menu code not found";
        return false;
    }
    auto vtable = FindVtable(*getter);
    if (!vtable) {
        detail = "main menu class not found";
        return false;
    }
    auto update = reinterpret_cast<const uint8_t*>(reinterpret_cast<const uintptr_t*>(vtable)[kUpdateSlot]);
    const auto& m = game::Main();
    if (reinterpret_cast<uintptr_t>(update) < m.textBegin ||
        reinterpret_cast<uintptr_t>(update) >= m.textBegin + m.textSize ||
        std::memcmp(update, kUpdateBody, sizeof(kUpdateBody)) != 0) {
        detail = "main menu update code differs";
        return false;
    }
    auto hook = safetyhook::MidHook::create(const_cast<uint8_t*>(update), &OnUpdate);
    if (!hook) {
        detail = "cannot hook main menu update";
        return false;
    }
    g_mainMenuVtable = vtable;
    g_hook = std::move(*hook);

    char buf[80];
    snprintf(buf, sizeof(buf), "main menu %08X, update %08X", static_cast<unsigned>(vtable),
             static_cast<unsigned>(reinterpret_cast<uintptr_t>(update)));
    detail = buf;
    return true;
}

bool AlwaysOn(const Settings&) { return true; }  // the text reads the setting live

Registrar g_registrar({.name = "Main menu version text", .enabled = &AlwaysOn, .install = &Install});
}

uint64_t LastMainMenuTick() { return g_lastTick; }
}
