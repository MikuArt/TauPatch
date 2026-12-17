// Subtitle size. Each subtitle line is a new text element that the game copies from a
// template (scale 0.64 in the shipped data, the same at every resolution, so the text looks
// small on large screens). The same code also makes the on-screen "titles" lines, so the scale
// changes only for lines added to the channel named "subtitles":
//  - the subtitle manager adds a line to "titles" then to "subtitles" through one function;
//    at its entry the second argument is the channel name;
//  - that function calls a helper that copies the template; right after the copy, esi is the
//    new element and +0x20 its text scale.
// New lines use the setting; lines already on screen keep their size.
#include "core/game_module.h"
#include "core/log.h"
#include "core/settings.h"
#include "fixes/fix.h"
#include "fixes/logic.h"
#include "render/d3d9_hooks.h"

#include <safetyhook.hpp>

#include <cstdio>
#include <cstring>

namespace tp::fixes {
namespace {
// Caller adding the line to "subtitles": push 0; push esi; push <name>; push edi;
// lea ecx,[ebx+2C]; call <add line>
constexpr const char* kAddCallPattern = "6A 00 56 68 ?? ?? ?? ?? 57 8D 4B 2C E8";
constexpr size_t kNameOffset = 4, kCallOffset = 12;
// In the add function, after the template copy: mov ecx,[ebp+14]; mov eax,[ecx+C]; push eax;
// mov ecx,esi; call <copy>; then mov edx,[ebp+10]; mov [esi+34],edi; mov [esi+38],edx
constexpr const char* kCopyPattern = "8B 4D 14 8B 41 0C 50 8B CE E8 ?? ?? ?? ?? 8B 55 10 89 7E 34 89 56 38";
constexpr size_t kAfterCopyOffset = 14;
constexpr size_t kScaleOffset = 0x20;

safetyhook::MidHook g_entryHook;
safetyhook::MidHook g_copyHook;
const char* g_subtitlesName = nullptr;  // the game's own "subtitles" string
thread_local bool g_addingSubtitle = false;

void OnAddLine(safetyhook::Context& ctx) {
    auto name = *reinterpret_cast<const char* const*>(ctx.esp + 8);  // after the return address, arg 2
    g_addingSubtitle = name == g_subtitlesName;
}

void OnCopied(safetyhook::Context& ctx) {
    if (!g_addingSubtitle || !ctx.esi) return;
    auto scale = reinterpret_cast<float*>(ctx.esi + kScaleOffset);
    *scale = logic::SubtitleScale(CurrentSettings(), *scale, render::CurrentScreenHeight());
}

bool Install(std::string& detail) {
    auto call = game::Find(kAddCallPattern);
    auto copy = game::Find(kCopyPattern);
    if (!call || !copy) {
        detail = "subtitle code not found";
        return false;
    }
    auto name = *reinterpret_cast<const char* const*>(*call + kNameOffset);
    if (std::strcmp(name, "subtitles") != 0) {
        detail = "subtitle channel not found";
        return false;
    }
    uintptr_t next = *call + kCallOffset + 5;
    uintptr_t addLine = next + *reinterpret_cast<const int32_t*>(*call + kCallOffset + 1);
    uintptr_t afterCopy = *copy + kAfterCopyOffset;
    const auto& m = game::Main();
    // The copy is in a helper the add function calls: both are near each other in .text.
    auto inText = [&](uintptr_t a) { return a >= m.textBegin && a < m.textBegin + m.textSize; };
    if (!inText(addLine) || !inText(afterCopy) ||
        (addLine > afterCopy ? addLine - afterCopy : afterCopy - addLine) > 0x4000) {
        detail = "subtitle code differs";
        return false;
    }
    auto entry = safetyhook::MidHook::create(reinterpret_cast<void*>(addLine), &OnAddLine);
    auto copied = safetyhook::MidHook::create(reinterpret_cast<void*>(afterCopy), &OnCopied);
    if (!entry || !copied) {
        detail = "cannot hook subtitle code";
        return false;
    }
    g_subtitlesName = name;
    g_entryHook = std::move(*entry);
    g_copyHook = std::move(*copied);

    char buf[80];
    snprintf(buf, sizeof(buf), "add line %08X, copy %08X", static_cast<unsigned>(addLine),
             static_cast<unsigned>(afterCopy));
    detail = buf;
    return true;
}

bool AlwaysOn(const Settings&) { return true; }  // reads the setting for each new line

Registrar g_registrar({.name = "Subtitle size", .enabled = &AlwaysOn, .install = &Install});
}
}
