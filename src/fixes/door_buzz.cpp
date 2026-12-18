// Door buzz fix (on by default).
//
// Near some doors the game re-creates one sound (hashed name 0xA22CA953) about 240 times a
// second instead of letting it loop. About 30 times a second that starts a short voice, always
// from the same source, and together those voices are a continuous, stuttering buzz. It is in the
// base game at any frame rate.
//
// Two hooks, both on the calls to the audio engine's debug log (an empty function in this build,
// so its arguments are still pushed):
//  - ASoundManager::AddInstance(instanceID, guid): tells when a buzz instance is created;
//  - Voice_Start[index]: vel, rate, rvb, with the voice in ecx and its source as the 5th argument.
// logic::DoorBuzzFilter learns the source of the voices the buzz instances start, and those voices
// get velocity 0 (voice+0x1C), so they play silent. Every other voice is left alone.
// Confirmed live: the buzz is gone at every door that had it, and no other sound is missing.
// See docs/notes/re-notes.md.
#include "core/game_module.h"
#include "core/settings.h"
#include "fixes/fix.h"
#include "fixes/logic.h"

#include <safetyhook.hpp>
#include <windows.h>

#include <cstdio>
#include <cstring>
#include <mutex>

namespace tp::fixes {
namespace {
// 00B3E5BE in the tested build: mov eax,<"..."> ; pop edi ; jmp ; mov eax,<"..."> ;
// push eax ; mov eax,[ebp+10] ; push eax ; push ebx ; push <format> ; push 1 ; call <log>
constexpr const char* kAddPattern =
    "B8 ?? ?? ?? ?? 5F EB 05 B8 ?? ?? ?? ?? 50 8B 45 10 50 53 68 ?? ?? ?? ?? 6A 01 E8";
constexpr uintptr_t kAddFormat = 20;  // imm32 of push <format>
constexpr uintptr_t kAddCall = 26;
constexpr const char* kAddText = "ASoundManager::AddInstance(";

// 00B35AD1: push eax ; movzx eax,word [ecx+8] ; push edx ; mov [ecx+14],edx ; movzx edx,bl ;
// push edx ; push eax ; push <format> ; push 100 ; mov [ecx+1C],bl ; mov byte [ecx+1D],0 ;
// mov [ecx+20],esi ; call <log>
constexpr const char* kVoicePattern =
    "50 0F B7 41 08 52 89 51 14 0F B6 D3 52 50 68 ?? ?? ?? ?? 68 00 01 00 00 88 59 1C C6 41 1D 00 "
    "89 71 20 E8";
constexpr uintptr_t kVoiceFormat = 15;
constexpr uintptr_t kVoiceCall = 34;
constexpr const char* kVoiceText = "Voice_Start[";
constexpr uintptr_t kVoiceVelocity = 0x1C;

safetyhook::MidHook g_addHook;
safetyhook::MidHook g_voiceHook;
std::mutex g_lock;
logic::DoorBuzzFilter g_filter;

uint64_t NowMicroseconds() {
    static const uint64_t frequency = [] {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        return static_cast<uint64_t>(f.QuadPart);
    }();
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return static_cast<uint64_t>(t.QuadPart) / frequency * 1'000'000 +
           static_cast<uint64_t>(t.QuadPart) % frequency * 1'000'000 / frequency;
}

uint32_t StackArg(const safetyhook::Context& ctx, int index) {  // log(level, format, args...)
    return *reinterpret_cast<const uint32_t*>(ctx.esp + 8 + 4 * index);
}

void OnAddInstance(safetyhook::Context& ctx) {
    if (!CurrentSettings().fixDoorBuzz) return;
    uint32_t sound = StackArg(ctx, 1);
    if (sound != logic::DoorBuzzFilter::kSound) return;
    std::lock_guard lock(g_lock);
    g_filter.OnInstanceAdded(sound, NowMicroseconds());
}

void OnVoiceStart(safetyhook::Context& ctx) {
    if (!CurrentSettings().fixDoorBuzz) return;
    std::lock_guard lock(g_lock);
    if (g_filter.OnVoiceStart(StackArg(ctx, 4), NowMicroseconds()))
        *reinterpret_cast<uint8_t*>(ctx.ecx + kVoiceVelocity) = 0;
}

// The call to hook, after checking the pushed format string is the expected log message.
std::optional<uintptr_t> LogCall(const char* pattern, uintptr_t formatAt, uintptr_t callAt, const char* text) {
    auto at = game::Find(pattern);
    if (!at) return std::nullopt;
    auto format = *reinterpret_cast<const char* const*>(*at + formatAt);
    if (IsBadReadPtr(format, std::strlen(text)) || std::strncmp(format, text, std::strlen(text)) != 0)
        return std::nullopt;
    return *at + callAt;
}

bool Install(std::string& detail) {
    auto add = LogCall(kAddPattern, kAddFormat, kAddCall, kAddText);
    auto voice = LogCall(kVoicePattern, kVoiceFormat, kVoiceCall, kVoiceText);
    if (!add || !voice) {
        detail = !add ? "sound instance code not found" : "voice start code not found";
        return false;
    }
    auto addHook = safetyhook::MidHook::create(reinterpret_cast<void*>(*add), &OnAddInstance);
    auto voiceHook = safetyhook::MidHook::create(reinterpret_cast<void*>(*voice), &OnVoiceStart);
    if (!addHook || !voiceHook) {
        detail = "cannot hook the audio code";
        return false;
    }
    g_addHook = std::move(*addHook);
    g_voiceHook = std::move(*voiceHook);
    char buf[64];
    snprintf(buf, sizeof(buf), "at %08X, %08X (live)", static_cast<unsigned>(*add), static_cast<unsigned>(*voice));
    detail = buf;
    return true;
}

bool AlwaysOn(const Settings&) { return true; }  // reads the setting live, so the menu toggles it

Registrar g_registrar({.name = "Door buzz", .enabled = &AlwaysOn, .install = &Install});
}
}
