// Movie filter: skip intro logos (SkipIntro) and the main-menu idle video (NoAttractVideo).
//
// Every movie goes through a small path builder (0x481530 in the tested build) that turns a
// name like "attract.vp6" into "movies/<lang>/attract.vp6". It already handles an empty name
// (early exit), so a skipped movie gets an empty name and fails to open, like MarkerPatch does
// in Dead Space 2. Every name is logged so the logo movies can be identified.
#include "core/game_module.h"
#include "core/log.h"
#include "fixes/fix.h"
#include "fixes/logic.h"

#include <safetyhook.hpp>

#include <cstdio>

namespace tp::fixes {
namespace {
// Body after the SEH prologue: mov esi,[ebp+0C]; xor ebx,ebx; cmp esi,ebx; je; cmp [esi],bl; je; ...
constexpr const char* kPattern =
    "8B 75 0C 33 DB 3B F3 0F 84 ?? ?? ?? ?? 38 1E 0F 84 ?? ?? ?? ?? 57 89 5D E4 89 5D E8 89 5D EC "
    "89 5D F0 8B 0D ?? ?? ?? ?? 6A FF 89 5D FC E8 ?? ?? ?? ?? 8B F8 38 5D 10 74 05 BF";
constexpr uintptr_t kFunctionStartBack = 0x1D;

safetyhook::InlineHook g_hook;

uintptr_t __cdecl BuildMoviePath(char* out, const char* name, int localized) {
    bool skip = logic::ShouldSkipMovie(name, CurrentSettings());
    if (name && *name) log::Info("movie: %s%s", name, skip ? " -> skipped" : "");
    return g_hook.call<uintptr_t>(out, skip ? "" : name, localized);
}

bool Install(std::string& detail) {
    auto at = game::Find(kPattern);
    if (!at) {
        detail = "movie code not found";
        return false;
    }
    uintptr_t fn = *at - kFunctionStartBack;
    auto hook = safetyhook::InlineHook::create(reinterpret_cast<void*>(fn), &BuildMoviePath);
    if (!hook) {
        detail = "cannot hook movie code";
        return false;
    }
    g_hook = std::move(*hook);
    char buf[64];
    snprintf(buf, sizeof(buf), "at %08X", static_cast<unsigned>(fn));
    detail = buf;
    return true;
}

bool AlwaysOn(const Settings&) { return true; }  // reads both settings live

Registrar g_registrar({.name = "Movies (skip intro / idle video)", .enabled = &AlwaysOn,
                       .install = &Install});
}
}
