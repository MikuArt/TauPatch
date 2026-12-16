#include "core/game_module.h"
#include "core/log.h"
#include "core/paths.h"
#include "core/plugins.h"
#include "core/settings.h"
#include "fixes/fix.h"
#include "diag/mouse_trace.h"
#include "render/d3d9_hooks.h"
#include "version.h"

#include <safetyhook.hpp>
#include <windows.h>

namespace tp {
namespace {
safetyhook::InlineHook g_entryHook;

void Startup() {
    if (!log::Open(paths::Log())) log::Warn("cannot open %ls", paths::Log().c_str());
    log::Info("TauPatch %s", TAUPATCH_VERSION_STRING);
    const auto& m = game::Main();
    log::Info("exe: timeDateStamp=0x%08X sizeOfImage=0x%08X", m.timeDateStamp, m.sizeOfImage);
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
    diag::InstallMouseTrace();  // temporary: locating the mouse smoothing
    int plugins = plugins::LoadAll();
    log::Info("startup done (%d plugins)", plugins);
}

// Runs in place of the exe's entry point, after the loader lock is released.
DWORD WINAPI EntryHook(LPVOID param) {
    static bool started = false;
    if (!started) {
        started = true;
        Startup();
    }
    return g_entryHook.stdcall<DWORD>(param);
}
}
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(instance);
        auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
        auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
        auto nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
        auto entry = base + nt->OptionalHeader.AddressOfEntryPoint;
        tp::g_entryHook = safetyhook::create_inline(entry, &tp::EntryHook);
    }
    return TRUE;
}
