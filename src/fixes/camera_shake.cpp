// Disable camera shake (player preference, off by default).
//
// Every camera shake (stomp, hits taken, blasts) runs through one update method of the shake
// camera modifier (vtable 0xDA22E0, slot 2). It scales a random camera offset by the shake's
// current intensity at this+0x80, which fades out over the shake's duration. Setting that
// intensity to 0 on entry makes the offset 0, so the camera stays still; the game's own shake
// requests are left alone, and turning the option off brings shakes back at the next one.
// Confirmed live: with the intensity held at 0 a stomp and melee hits no longer shake the
// screen. See docs/notes/re-notes.md.
#include "core/game_module.h"
#include "core/settings.h"
#include "fixes/fix.h"

#include <safetyhook.hpp>

#include <cstdio>

namespace tp::fixes {
namespace {
// 0072E330 in the tested build: aligned-stack prologue (push ebx; mov ebx,esp; and esp,-16 ...),
// fld [const]; sub esp,88; push esi; mov esi,ecx; fcomp [esi+48]; push edi; fnstsw; test ah,5
constexpr const char* kPattern =
    "53 8B DC 83 EC 08 83 E4 F0 83 C4 04 55 8B 6B 04 89 6C 24 04 8B EC D9 05 ?? ?? ?? ?? "
    "81 EC 88 00 00 00 56 8B F1 D8 5E 48 57 DF E0 F6 C4 05 7A ??";
constexpr uintptr_t kIntensityOffset = 0x80;

safetyhook::MidHook g_hook;

void OnShakeUpdate(safetyhook::Context& ctx) {
    if (!CurrentSettings().noCameraShake) return;
    *reinterpret_cast<float*>(ctx.ecx + kIntensityOffset) = 0.0f;
}

bool Install(std::string& detail) {
    auto at = game::Find(kPattern);
    if (!at) {
        detail = "camera shake code not found";
        return false;
    }
    auto hook = safetyhook::MidHook::create(reinterpret_cast<void*>(*at), &OnShakeUpdate);
    if (!hook) {
        detail = "cannot hook camera shake code";
        return false;
    }
    g_hook = std::move(*hook);
    char buf[64];
    snprintf(buf, sizeof(buf), "at %08X (live)", static_cast<unsigned>(*at));
    detail = buf;
    return true;
}

bool AlwaysOn(const Settings&) { return true; }  // reads the setting live, so the menu toggles it

Registrar g_registrar({.name = "Camera shake", .enabled = &AlwaysOn, .install = &Install});
}
}
