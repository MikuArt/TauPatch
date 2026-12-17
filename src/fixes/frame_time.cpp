// Precise frame time: no micro-stutter at high frame rates.
//
// The game's frame tick (00A99920, thiscall, one argument) measures the frame twice: once with
// QueryPerformanceCounter into a float in seconds, and once with timeGetTime in whole
// milliseconds. The game runs on the millisecond one ([012A9B08], copied to [012A9AA8]): at 280 fps
// a 3.57 ms frame counts as 3 or 4 ms, so the world moves in uneven steps while frames are shown
// at an even rate, a small stutter that shows when looking around. After each tick we hand the
// game the precise measure of the same frame. Measured live (whole ms against 2.2 to 5.1 ms
// real) and confirmed in game ("plus fluide"). See docs/notes/re-notes.md.
#include "core/game_module.h"
#include "core/settings.h"
#include "fixes/fix.h"
#include "fixes/logic.h"

#include <safetyhook.hpp>

#include <cstdio>
#include <cstring>

namespace tp::fixes {
namespace {
// push ebp; mov ebp,esp; sub esp,18; push ebx/esi/edi; lea eax,[ebp-18]; push eax; mov esi,ecx;
// call [QueryPerformanceCounter]; ... sub edi,[last lo]; mov eax,edx; sbb eax,[last hi]
constexpr const char* kTickPattern =
    "55 8B EC 83 EC 18 53 56 57 8D 45 E8 50 8B F1 FF 15 ?? ?? ?? ?? 8B 4D E8 8B 55 EC 8B F9 "
    "2B 3D ?? ?? ?? ?? 8B C2 1B 05 ?? ?? ?? ??";

// Stores of the three frame-time globals inside the tick, each checked before use:
// +065 fstp [precise]; +3C8 inc [frames]; fstp [frameTime]; +48D fxch; fstp [frameTime copy].
constexpr uintptr_t kPreciseStore = 0x65;
constexpr uintptr_t kFrameTimeStore = 0x3CE;
constexpr uintptr_t kFrameTimeCopyStore = 0x48F;

using TickFn = void(__thiscall*)(void*, void*);

safetyhook::InlineHook g_hook;
float* g_precise = nullptr;
float* g_frameTime = nullptr;
float* g_frameTimeCopy = nullptr;

void __fastcall OnTick(void* self, void*, void* arg) {
    g_hook.thiscall<void>(self, arg);
    float t = logic::FrameTime(CurrentSettings().preciseFrameTime, *g_frameTime, *g_precise);
    if (t != *g_frameTime) {
        *g_frameTime = t;
        *g_frameTimeCopy = t;
    }
}

// fstp dword ptr [imm32] at `at`: returns the global it stores to, or null.
float* StoreTarget(uintptr_t at) {
    auto p = reinterpret_cast<const uint8_t*>(at);
    if (p[0] != 0xD9 || p[1] != 0x1D) return nullptr;
    uint32_t target;
    std::memcpy(&target, p + 2, sizeof(target));
    return reinterpret_cast<float*>(static_cast<uintptr_t>(target));
}

bool Install(std::string& detail) {
    auto at = game::Find(kTickPattern);
    if (!at) {
        detail = "frame timer code not found";
        return false;
    }
    auto frames = reinterpret_cast<const uint8_t*>(*at + kFrameTimeStore - 6);
    auto fxch = reinterpret_cast<const uint8_t*>(*at + kFrameTimeCopyStore - 2);
    g_precise = StoreTarget(*at + kPreciseStore);
    g_frameTime = StoreTarget(*at + kFrameTimeStore);
    g_frameTimeCopy = StoreTarget(*at + kFrameTimeCopyStore);
    if (!g_precise || !g_frameTime || !g_frameTimeCopy || frames[0] != 0xFF || frames[1] != 0x05 ||
        fxch[0] != 0xD9 || fxch[1] != 0xCA) {
        detail = "frame timer code differs";
        return false;
    }
    auto hook = safetyhook::InlineHook::create(reinterpret_cast<void*>(*at), reinterpret_cast<void*>(&OnTick));
    if (!hook) {
        detail = "cannot hook frame timer";
        return false;
    }
    g_hook = std::move(*hook);
    char buf[64];
    snprintf(buf, sizeof(buf), "at %08X (live)", static_cast<unsigned>(*at));
    detail = buf;
    return true;
}

bool AlwaysOn(const Settings&) { return true; }  // reads the setting live, so the menu toggles it

Registrar g_registrar({.name = "Precise frame time", .enabled = &AlwaysOn, .install = &Install});
}
}
