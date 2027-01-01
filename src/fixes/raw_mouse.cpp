// Raw mouse input: no smoothing, no acceleration, no camera lag.
//
// Two things stand between the mouse and the camera (see docs/notes/re-notes.md):
// 1. The mouse rate filter (0040D820) reads the mouse as a virtual right stick, averages it over
//    a 1/30 s window, blends it with the previous window and clamps it. That is the smoothing
//    and the acceleration. We keep the game's stick value, the one read before the filter
//    (it already holds the player's in-game sensitivity), and hand it back as a rate the camera
//    turns linearly with: value / (frameTime x 30), the factor the camera multiplies it by.
// 2. The chase camera damps its rendered orientation towards the target one (0073EF10, three
//    callers: follow, aim direction, aim transition). Factors of 1 remove that lag.
// Optional smoothing (off by default) then spreads that movement over a few milliseconds.
// Both act only while the mouse is the active device, so a controller keeps the game's feel.
//
// Second fix in this file, "Mouse vertical speed": the chase camera turns 3x slower up and down
// than sideways (pitch 0.0436 x 1 against yaw 0.0611 x 2.15, read live). With the option on, the
// pitch speed it has just computed into [ebp-30] is replaced by the yaw one, mouse only.
//
// Method and the damping factors from DeadSpace3-RawInputMouseFix by slopkhayzo (MIT):
// https://github.com/slopkhayzo/DeadSpace3-RawInputMouseFix
#include "core/game_module.h"
#include "core/log.h"
#include "fixes/fix.h"
#include "fixes/logic.h"

#include <safetyhook.hpp>
#include <windows.h>

#include <cstdio>
#include <optional>

namespace tp::fixes {
namespace {
// Filter prologue; the imm32 at +14 is the input device manager pointer (0x11D1914).
constexpr const char* kFilterPattern =
    "55 8B EC 83 EC 14 D9 EE 53 56 8B F1 8B 0D ?? ?? ?? ?? 8A 81 74 05 00 00 33 DB 88 45 FC 3C 10 73 23";
constexpr uintptr_t kManagerPtrOffset = 14;
constexpr uintptr_t kStickReadMarker = 0xAE;  // mov byte [esi+30],1; mov ecx,[pad]; push eax; call
constexpr uintptr_t kAfterStickRead = 0xBE;   // after the call: stick X at [ebp-4], Y at [ebp-8]
constexpr uintptr_t kManagerDeviceOffset = 0x578;

constexpr const char* kDampPattern =
    "53 8B DC 83 EC 08 83 E4 F0 83 C4 04 55 8B 6B 04 89 6C 24 04 8B EC D9 43 0C 81 EC 1C 02 00 00 D9";

// Chase camera state 0073F310, at 0073F7E1: fld [esi+158]; fmul [esi+70]; fmul [ebp-0C];
// fstp [ebp-30] (pitch speed); je; ... fld [esi+150]; fmul [esi+70]; fmul [ebp-44] (yaw speed).
constexpr const char* kPitchPattern =
    "D9 86 58 01 00 00 D8 4E 70 D8 4D F4 D9 5D D0 0F 84 ?? ?? ?? ?? D9 85 D4 FE FF FF D9 C0 "
    "D9 86 50 01 00 00 D8 4E 70 D8 4D BC";
constexpr uintptr_t kAfterPitchStore = 0xF;  // the je: [ebp-30] holds the pitch speed

using FilterFn = uintptr_t(__thiscall*)(void*, float, float*, float*);

safetyhook::InlineHook g_filterHook;
safetyhook::MidHook g_stickHook;
safetyhook::MidHook g_dampHook;
safetyhook::MidHook g_pitchHook;
uintptr_t* g_manager = nullptr;  // address of the game's input device manager pointer

bool g_stickRead = false;  // the filter read the mouse stick this call
float g_stickX = 0, g_stickY = 0;

// One smoother per filter object: the game has several (camera states), each fed on its own.
struct Smoothing {
    void* filter = nullptr;
    ULONGLONG lastUse = 0;
    logic::MouseSmoother smoother;
};
Smoothing g_smoothing[8];
constexpr ULONGLONG kStaleMs = 100;  // not used for that long (paused, other camera): start afresh

logic::MouseSmoother& SmootherFor(void* filter) {
    auto now = GetTickCount64();
    Smoothing* slot = &g_smoothing[0];
    for (auto& s : g_smoothing) {
        if (s.filter == filter) {
            slot = &s;
            break;
        }
        if (s.lastUse < slot->lastUse) slot = &s;  // else take the one unused the longest
    }
    if (slot->filter != filter || now - slot->lastUse > kStaleMs) slot->smoother.Reset();
    slot->filter = filter;
    slot->lastUse = now;
    return slot->smoother;
}

bool MouseInUse() {
    auto manager = g_manager ? *g_manager : 0;
    return manager && logic::IsMouseDevice(*reinterpret_cast<const uint8_t*>(manager + kManagerDeviceOffset));
}

bool Active() { return CurrentSettings().rawMouse && MouseInUse(); }

// Mouse filter address, searched once: the raw mouse hook rewrites the filter's first bytes, so a
// later search would no longer match. Also reads the input device manager pointer from it, which
// both fixes here need.
std::optional<uintptr_t> FilterAddress() {
    static const std::optional<uintptr_t> filter = [] {
        auto at = game::Find(kFilterPattern);
        if (at) g_manager = *reinterpret_cast<uintptr_t**>(*at + kManagerPtrOffset);
        return at;
    }();
    return filter;
}

void OnStickRead(safetyhook::Context& ctx) {
    g_stickX = *reinterpret_cast<float*>(ctx.ebp - 4);
    g_stickY = *reinterpret_cast<float*>(ctx.ebp - 8);
    g_stickRead = true;
}

uintptr_t __fastcall OnFilter(void* self, void*, float dt, float* x, float* y) {
    g_stickRead = false;
    auto accepted = g_filterHook.thiscall<uintptr_t>(self, dt, x, y);
    if (g_stickRead && Active()) {
        float moveX = g_stickX, moveY = g_stickY;
        SmootherFor(self).Apply(moveX, moveY, dt, CurrentSettings().mouseSmoothing / 1000.0f);
        logic::RawMouseRate(moveX, moveY, dt, *x, *y);
    }
    return accepted;
}

void OnPitchSpeed(safetyhook::Context& ctx) {
    if (!CurrentSettings().mouseEqualAxes || !MouseInUse()) return;
    auto esi = ctx.esi;
    auto pitch = reinterpret_cast<float*>(ctx.ebp - 0x30);
    *pitch = logic::MousePitchSpeed(true, *pitch, *reinterpret_cast<float*>(esi + 0x150),
                                    *reinterpret_cast<float*>(ctx.ebp - 0x44),
                                    *reinterpret_cast<float*>(esi + 0x70));
}

void OnDamp(safetyhook::Context& ctx) {
    if (!Active()) return;
    auto args = reinterpret_cast<float*>(ctx.esp + 8);  // [esp] ret, [esp+4] out, then two factors
    args[0] = 1.0f;
    args[1] = 1.0f;
}

bool Install(std::string& detail) {
    auto filter = FilterAddress();
    auto damp = game::Find(kDampPattern);
    if (!filter || !damp) {
        detail = filter ? "camera damping code not found" : "mouse filter code not found";
        return false;
    }
    auto marker = reinterpret_cast<const uint8_t*>(*filter + kStickReadMarker);
    if (marker[0] != 0xC6 || marker[1] != 0x46 || marker[2] != 0x30 || marker[11] != 0xE8) {
        detail = "mouse filter code differs";
        return false;
    }

    auto stick = safetyhook::MidHook::create(reinterpret_cast<void*>(*filter + kAfterStickRead), &OnStickRead);
    auto dampHook = safetyhook::MidHook::create(reinterpret_cast<void*>(*damp), &OnDamp);
    if (!stick || !dampHook) {
        detail = "cannot hook mouse code";
        return false;
    }
    auto filterHook = safetyhook::InlineHook::create(reinterpret_cast<void*>(*filter),
                                                     reinterpret_cast<void*>(&OnFilter));
    if (!filterHook) {
        detail = "cannot hook mouse filter";
        return false;
    }
    g_stickHook = std::move(*stick);
    g_dampHook = std::move(*dampHook);
    g_filterHook = std::move(*filterHook);

    char buf[96];
    snprintf(buf, sizeof(buf), "filter %08X, damping %08X (live)", static_cast<unsigned>(*filter),
             static_cast<unsigned>(*damp));
    detail = buf;
    return true;
}

bool AlwaysOn(const Settings&) { return true; }  // reads the setting live, so the menu toggles it

Registrar g_registrar({.name = "Raw mouse input", .enabled = &AlwaysOn, .install = &Install});

bool InstallPitch(std::string& detail) {
    auto at = game::Find(kPitchPattern);
    if (!at || !FilterAddress()) {
        detail = at ? "mouse filter code not found" : "camera pitch code not found";
        return false;
    }
    auto hook = safetyhook::MidHook::create(reinterpret_cast<void*>(*at + kAfterPitchStore), &OnPitchSpeed);
    if (!hook) {
        detail = "cannot hook camera pitch code";
        return false;
    }
    g_pitchHook = std::move(*hook);
    char buf[64];
    snprintf(buf, sizeof(buf), "at %08X (live)", static_cast<unsigned>(*at));
    detail = buf;
    return true;
}

Registrar g_pitchRegistrar({.name = "Mouse vertical speed", .enabled = &AlwaysOn, .install = &InstallPitch});
}
}
