#include "core/game_module.h"
#include "core/log.h"
#include "core/paths.h"
#include "core/plugins.h"
#include "core/settings.h"
#include "fixes/fix.h"
#include "render/d3d9_hooks.h"
#include "startup.h"
#include "version.h"

#include <safetyhook.hpp>
#include <windows.h>

#include <atomic>

namespace tp {
namespace {
// Start of the game's own code (the C runtime's start, which runs the game). Found by
// signature because the Steam / EA app exe starts in the store's protection instead, which
// unpacks the game code and then calls it: the exe's entry point is not the game's there.
constexpr const char* kGameStartPattern =
    "6A 58 68 ?? ?? ?? ?? E8 ?? ?? ?? ?? 8D 45 98 50 FF 15 ?? ?? ?? ?? 33 F6 39 35 ?? ?? ?? ?? "
    "75 0B 56 56 6A 01 56 FF 15";

safetyhook::InlineHook g_startHook;
std::atomic<bool> g_started = false;

void Startup() {
    const auto& m = game::Main();
    if (!game::IsKnownBuild(m)) log::Warn("untested game build: some fixes may be disabled");

    auto& s = CurrentSettings();
    if (!LoadSettings(paths::Ini(), s)) {
        log::Info("TauPatch.ini missing: writing defaults");
        if (!SaveSettings(paths::Ini(), s)) log::Warn("cannot write %ls", paths::Ini().c_str());
    }
    log::Info("settings: MenuKey=%d SkipIntro=%d NoAttractVideo=%d FOVEnabled=%d FOVScale=%.2f "
              "FixVSync=%d FrameLimit=%d",
              s.menuKey, s.skipIntro, s.noAttractVideo, s.fovEnabled, s.fovScale, s.fixVSync,
              s.frameLimit);

    fixes::InstallAll();
    render::InstallD3D9Hook();
    int plugins = plugins::LoadAll();
    log::Info("startup done (%d plugins)", plugins);
}

// In place of the exe's entry point (tested exe), after the loader lock is released.
DWORD WINAPI EntryHook(LPVOID param) {
    EnsureStarted(false);
    return g_startHook.stdcall<DWORD>(param);
}

// In place of the game's C runtime start (store exe).
int __cdecl GameStartHook() {
    EnsureStarted(false);
    return g_startHook.ccall<int>();
}

// Under the loader lock: only hooks and the log, the rest waits for the game's code.
void Attach() {
    if (!log::Open(paths::Log())) log::Warn("cannot open %ls", paths::Log().c_str());
    log::Info("TauPatch %s", TAUPATCH_VERSION_STRING);
    const auto& m = game::Main();
    bool store = game::IsStoreWrapped(m);
    log::Info("exe: timeDateStamp=0x%08X sizeOfImage=0x%08X entry=0x%08X (%s)", m.timeDateStamp,
              m.sizeOfImage, m.entryRva, store ? "store exe: starts in its protection" : "game code");
    if (!store) {
        g_startHook = safetyhook::create_inline(m.base + m.entryRva, &EntryHook);
        log::Info("start: at the exe's entry point%s", g_startHook ? "" : " - HOOK FAILED");
        return;
    }
    if (auto start = game::Find(kGameStartPattern)) {
        g_startHook = safetyhook::create_inline(*start, &GameStartHook);
        if (g_startHook) {
            log::Info("start: at the game's code start %08X", static_cast<unsigned>(*start));
            return;
        }
    }
    log::Warn("start: the game's code start was not found; starting at its first input setup "
              "(the menu and the intro skip may not work)");
}
}

void EnsureStarted(bool late) {
    if (g_started.exchange(true)) return;
    if (late) log::Warn("start: late, at the game's first input setup");
    Startup();
}
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(instance);
        tp::Attach();
    }
    return TRUE;
}
