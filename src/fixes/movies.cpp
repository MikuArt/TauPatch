// No idle video (NoAttractVideo): the main-menu attract video never starts.
//
// Every frontend movie (attract.vp6, attract_eu.vp6, previously.vp6) is started by one dispatcher
// (0x50B190 in the tested build, thiscall, (name, a, b), ret 0xC). For a skipped movie we return
// before it runs, which is exactly what BrethrenPatch (MIT, github.com/RichardHafer/BrethrenPatch)
// does by replacing the two attract call sites: the menu then sees no movie running and carries
// on. Hooking the dispatcher instead keeps the setting live. Intro logos are not movies, see
// intro_logos.cpp. Every movie name is logged.
#include "core/game_module.h"
#include "core/log.h"
#include "fixes/fix.h"
#include "fixes/logic.h"

#include <safetyhook.hpp>

#include <cstdio>

namespace tp::fixes {
namespace {
// push ebp; mov ebp,esp; sub esp,900; push ebx; mov ebx,ecx; mov ecx,[ebx+2C]; mov eax,[ecx];
// mov edx,[eax+14]; push esi; call edx; mov esi,FFFFFFBF
constexpr const char* kPattern =
    "55 8B EC 81 EC 00 09 00 00 53 8B D9 8B 4B 2C 8B 01 8B 50 14 56 FF D2 BE BF FF FF FF";

safetyhook::InlineHook g_hook;

uintptr_t __fastcall PlayMovie(void* self, void* /*edx*/, const char* name, int a, int b) {
    bool skip = logic::ShouldSkipMovie(name, CurrentSettings());
    if (name && *name) log::Info("movie: %s%s", name, skip ? " -> skipped" : "");
    if (skip) return 0;  // callers ignore the result
    return g_hook.thiscall<uintptr_t>(self, name, a, b);
}

bool Install(std::string& detail) {
    auto at = game::Find(kPattern);
    if (!at) {
        detail = "movie code not found";
        return false;
    }
    auto hook = safetyhook::InlineHook::create(reinterpret_cast<void*>(*at), &PlayMovie);
    if (!hook) {
        detail = "cannot hook movie code";
        return false;
    }
    g_hook = std::move(*hook);
    char buf[48];
    snprintf(buf, sizeof(buf), "at %08X (live)", static_cast<unsigned>(*at));
    detail = buf;
    return true;
}

bool AlwaysOn(const Settings&) { return true; }  // reads the setting live

Registrar g_registrar({.name = "No idle video", .enabled = &AlwaysOn, .install = &Install});
}
}
