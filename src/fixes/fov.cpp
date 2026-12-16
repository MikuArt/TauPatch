// FOV override.
//
// The game multiplies every camera's FOV by Window.FOVScale (system.txt) in a small function
// that reads the value from the video-settings singleton into a local, compares it with 1.0
// and blends it in. We hook right after that local is stored and replace it with our scale,
// so the slider works live and system.txt is never touched. See docs/notes/re-notes.md.
#include "core/game_module.h"
#include "core/log.h"
#include "fixes/fix.h"
#include "fixes/logic.h"

#include <safetyhook.hpp>

#include <cstdio>

namespace tp::fixes {
namespace {
// 0072B0C0 in the tested build: push ebp; mov ebp,esp; push ecx; mov eax,[settings];
// test eax,eax; je; fld [eax+50]; fstp [ebp-4]; fld [ebp-4]; fld st0; fld1; fucompp ...
constexpr const char* kPattern =
    "55 8B EC 51 A1 ?? ?? ?? ?? 85 C0 74 ?? D9 40 ?? D9 5D FC D9 45 FC D9 C0 D9 E8 DA E9 DF E0 F6 C4 44";
constexpr uintptr_t kLocalLoadOffset = 0x13;  // "fld [ebp-4]": the local holds the game's scale

safetyhook::MidHook g_hook;

void OnFovScaleLoaded(safetyhook::Context& ctx) {
    auto local = reinterpret_cast<float*>(ctx.ebp - 4);
    *local = logic::FovScaleFor(CurrentSettings(), *local);
}

bool Install(std::string& detail) {
    auto at = game::Find(kPattern);
    if (!at) {
        detail = "camera FOV code not found";
        return false;
    }
    auto hook = safetyhook::MidHook::create(reinterpret_cast<void*>(*at + kLocalLoadOffset),
                                            &OnFovScaleLoaded);
    if (!hook) {
        detail = "cannot hook camera FOV code";
        return false;
    }
    g_hook = std::move(*hook);
    char buf[64];
    snprintf(buf, sizeof(buf), "at %08X (live)", static_cast<unsigned>(*at));
    detail = buf;
    return true;
}

bool AlwaysOn(const Settings&) { return true; }  // reads the setting live, so the menu toggles it

Registrar g_registrar({.name = "FOV", .enabled = &AlwaysOn, .install = &Install});
}
}
