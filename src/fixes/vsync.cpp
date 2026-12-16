#include "fixes/vsync.h"

#include "core/game_module.h"
#include "core/log.h"
#include "fixes/fix.h"

#include <safetyhook.hpp>

#include <atomic>
#include <cstdio>
#include <cstring>

namespace tp::fixes::vsync {
namespace {
// 005C3BA0 (applies system.txt video settings): mov eax,[ebp-10]; push eax; call SetVSync;
// add esp,10; cmp byte [ebp-10],0; jz ...; cmp byte [ebp-14],0
constexpr const char* kCallerPattern =
    "8B 45 F0 50 E8 ?? ?? ?? ?? 83 C4 10 80 7D F0 00 0F 84 ?? ?? ?? ?? 80 7D EC 00";
constexpr uintptr_t kCallOffset = 4;
// SetVSync itself: push ebp; mov ebp,esp; mov al,[ebp+8]; mov [flag],al; pop ebp; ret
constexpr uint8_t kSetterStart[] = {0x55, 0x8B, 0xEC, 0x8A, 0x45, 0x08, 0xA2};

safetyhook::InlineHook g_hook;
std::atomic<bool> g_installed{false};
std::atomic<bool> g_wanted{false};

void __cdecl SetVSync(int on) {
    bool want = (on & 0xFF) != 0;
    if (want != g_wanted.exchange(want)) log::Info("vsync: game asks %s", want ? "on" : "off");
    g_hook.call<void>(0);  // the game's own V-Sync stays off
}

bool Install(std::string& detail) {
    auto at = game::Find(kCallerPattern);
    if (!at) {
        detail = "video settings code not found";
        return false;
    }
    uintptr_t call = *at + kCallOffset;
    uintptr_t setter = call + 5 + *reinterpret_cast<const int32_t*>(call + 1);
    if (std::memcmp(reinterpret_cast<const void*>(setter), kSetterStart, sizeof(kSetterStart)) != 0) {
        detail = "V-Sync setter differs, left alone";
        return false;
    }
    auto flag = *reinterpret_cast<uint8_t* const*>(setter + sizeof(kSetterStart));
    auto hook = safetyhook::InlineHook::create(reinterpret_cast<void*>(setter), &SetVSync);
    if (!hook) {
        detail = "cannot hook V-Sync setter";
        return false;
    }
    g_hook = std::move(*hook);
    g_wanted = *flag != 0;  // in case the game already set it
    *flag = 0;
    g_installed = true;
    char buf[48];
    snprintf(buf, sizeof(buf), "at %08X", static_cast<unsigned>(setter));
    detail = buf;
    return true;
}

bool Enabled(const Settings& s) { return s.fixVSync; }

Registrar g_registrar({.name = "Fix V-Sync (30 fps cap)", .enabled = &Enabled, .install = &Install});
}

bool Active() { return g_installed && g_wanted; }

void AdjustPresentParams(D3DPRESENT_PARAMETERS* params) {
    if (!params || !g_installed) return;
    params->PresentationInterval = g_wanted ? D3DPRESENT_INTERVAL_ONE : D3DPRESENT_INTERVAL_IMMEDIATE;
}
}
