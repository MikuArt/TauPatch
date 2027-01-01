// Door buzz fix (on by default).
//
// Near some doors the game starts one sound (hashed name 0xA22CA953) about 240 times a second,
// which is heard as a continuous, stuttering buzz. It is in the base game at any frame rate.
//
// ASoundManager's play function takes the sound (its name hash is the first field) and returns a
// handle, or 0 when it has no free slot. The fix returns 0 for that one sound. Its caller also
// returns 0 by itself when a sound is restarted too soon, so the game handles that answer.
//
// 0.1.1 muted voices instead, found by timing and by a register value that is not part of the
// sound: it depended on the machine and could miss the buzz. See docs/notes/re-notes.md.
#include "core/game_module.h"
#include "core/log.h"
#include "core/settings.h"
#include "fixes/fix.h"
#include "fixes/logic.h"

#include <safetyhook.hpp>

#include <atomic>
#include <cstdio>

namespace tp::fixes {
namespace {
// 00B46850: push ebp ; mov ebp,esp ; mov edx,[ebp+8] ; push ebx ; mov ebx,[edx] (name hash) ;
// push edi ; mov edi,ecx ; xor eax,eax ; lea ecx,[edi+38] ; then a loop over 0x200 slots.
constexpr const char* kPlayPattern =
    "55 8B EC 8B 55 08 53 8B 1A 57 8B F9 33 C0 8D 4F 38 83 39 00 74 13 40 83 C1 50 3D 00 02 00 00";

safetyhook::InlineHook g_playHook;
std::atomic<bool> g_logged = false;

// __thiscall with three stack arguments; edx is unused.
uint32_t __fastcall HookPlay(void* self, void*, const uint32_t* sound, void* a, void* b) {
    if (logic::RefuseSound(CurrentSettings(), *sound)) {
        if (!g_logged.exchange(true)) log::Info("door buzz: blocked (logged once)");
        return 0;
    }
    return g_playHook.thiscall<uint32_t>(self, sound, a, b);
}

bool Install(std::string& detail) {
    auto at = game::Find(kPlayPattern);
    if (!at) {
        detail = "sound play code not found";
        return false;
    }
    auto hook = safetyhook::InlineHook::create(reinterpret_cast<void*>(*at), &HookPlay);
    if (!hook) {
        detail = "cannot hook the sound play code";
        return false;
    }
    g_playHook = std::move(*hook);
    char buf[32];
    snprintf(buf, sizeof(buf), "at %08X (live)", static_cast<unsigned>(*at));
    detail = buf;
    return true;
}

bool AlwaysOn(const Settings&) { return true; }  // reads the setting live, so the menu toggles it

Registrar g_registrar({.name = "Door buzz", .enabled = &AlwaysOn, .install = &Install});
}
}
