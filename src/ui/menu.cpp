#include "ui/menu.h"

#include "core/exe_patch.h"
#include "core/log.h"
#include "core/paths.h"
#include "core/settings.h"
#include "fixes/fix.h"
#include "render/anisotropy.h"
#include "render/d3d9_hooks.h"
#include "version.h"

#include <imgui.h>
#include <windows.h>

#include <atomic>
#include <cstdio>
#include <string>

namespace tp::ui {
namespace {
std::atomic<bool> g_open = false;
bool g_dirty = false;
ULONGLONG g_lastChange = 0;

void MarkChanged() {
    fixes::NotifySettingsChanged();
    g_dirty = true;
    g_lastChange = GetTickCount64();
}

void FlushIfDue(bool force) {
    if (!g_dirty) return;
    if (!force && GetTickCount64() - g_lastChange < 500) return;
    g_dirty = false;
    if (!SaveSettings(paths::Ini(), CurrentSettings())) log::Warn("cannot save TauPatch.ini");
}

void KeyName(int vk, char* out, int size) {
    UINT scan = MapVirtualKeyW(static_cast<UINT>(vk), MAPVK_VK_TO_VSC);
    if (!scan || !GetKeyNameTextA(static_cast<LONG>(scan << 16), out, size))
        snprintf(out, static_cast<size_t>(size), "VK %d", vk);
}

// 4GB patch of the game exe: the one change TauPatch makes to a game file, only on request,
// after a confirmation, with the original kept as a backup.
void Section4GB() {
    static std::string result;
    static bool resultOk = false;
    if (exe::RunningLargeAddressAware()) {
        ImGui::TextColored(ImVec4(0.4f, 0.9f, 0.4f, 1), "4GB patch: active");
        ImGui::SameLine();
        ImGui::TextDisabled("(the game can use 4 GB of memory)");
    } else {
        ImGui::Text("4GB patch: not active (the game is limited to 2 GB of memory)");
        if (ImGui::Button("Apply 4GB patch...")) ImGui::OpenPopup("4GB patch");
    }
    if (ImGui::BeginPopupModal("4GB patch", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextUnformatted("This changes one flag in the game exe so it can use 4 GB of memory,\n"
                               "which avoids out-of-memory crashes, mostly with texture mods.\n\n"
                               "The original exe is kept next to it as a .bak file.\n"
                               "Steam or the EA app may restore the original when verifying files.\n"
                               "Takes effect at the next launch.");
        ImGui::Separator();
        if (ImGui::Button("Patch the exe")) {
            auto r = exe::Patch4GB(paths::Exe());
            resultOk = r.ok;
            result = r.message;
            (r.ok ? log::Info : log::Warn)("4GB patch: %s", r.message.c_str());
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    if (!result.empty())
        ImGui::TextColored(resultOk ? ImVec4(0.4f, 0.9f, 0.4f, 1) : ImVec4(1.0f, 0.5f, 0.3f, 1), "%s",
                           result.c_str());
}

void TabGeneral(Settings& s) {
    char key[64];
    KeyName(s.menuKey, key, sizeof(key));
    ImGui::Text("Menu key: %s (MenuKey = %d in TauPatch.ini)", key, s.menuKey);
    ImGui::Separator();
    if (ImGui::Checkbox("Skip intro logos", &s.skipIntro)) MarkChanged();
    ImGui::SameLine();
    ImGui::TextDisabled("(applies at next launch)");
    if (ImGui::Checkbox("No idle video in main menu", &s.noAttractVideo)) MarkChanged();
    if (ImGui::Checkbox("Show TauPatch version in main menu", &s.showVersion)) MarkChanged();
    ImGui::Separator();
    Section4GB();
}

void TabDisplay(Settings& s) {
    if (ImGui::Checkbox("FOV override", &s.fovEnabled)) MarkChanged();
    ImGui::BeginDisabled(!s.fovEnabled);
    if (ImGui::SliderFloat("FOV scale", &s.fovScale, kFovScaleMin, kFovScaleMax, "%.2f"))
        MarkChanged();
    ImGui::EndDisabled();
    ImGui::Separator();

    if (ImGui::Checkbox("Subtitles follow screen size", &s.subtitleFollowScreen)) MarkChanged();
    int height = render::CurrentScreenHeight();
    ImGui::TextWrapped("The game sizes subtitles for a 720p screen. With this on they grow with your "
                       "screen (%d pixels high: x%.2f).", height, height > 720 ? height / 720.0f : 1.0f);
    if (ImGui::SliderFloat("Subtitle size", &s.subtitleScale, kSubtitleScaleMin, kSubtitleScaleMax, "%.2fx"))
        MarkChanged();
    ImGui::TextWrapped("Applies to the next subtitle line. 1.00x keeps the size above.");
    ImGui::Separator();

    static const char* kLevels[] = {"Off", "2x", "4x", "8x", "16x"};
    int index = s.anisotropy >= 16 ? 4 : s.anisotropy >= 8 ? 3 : s.anisotropy >= 4 ? 2 : s.anisotropy >= 2 ? 1 : 0;
    if (ImGui::Combo("Anisotropic filtering", &index, kLevels, IM_ARRAYSIZE(kLevels))) {
        s.anisotropy = index ? 1 << index : 0;
        MarkChanged();
    }
    ImGui::TextWrapped("Sharper textures on floors and walls seen at an angle. Little cost on a modern card.");
    if (s.anisotropy && !render::anisotropy::ActiveLevel())
        ImGui::TextDisabled("Not active: the graphics card does not report anisotropic filtering.");
    ImGui::Separator();

    if (ImGui::Checkbox("Disable camera shake", &s.noCameraShake)) MarkChanged();
    ImGui::TextWrapped("No screen shake from stomps, hits taken or blasts. Changes how the game feels, "
                       "so it is off by default.");
}

void TabMouse(Settings& s) {
    if (ImGui::Checkbox("Raw mouse input", &s.rawMouse)) MarkChanged();
    ImGui::TextWrapped("Mouse turns the camera 1:1: no smoothing, no acceleration, no camera lag. "
                       "Uses the in-game mouse sensitivity. A controller is not affected.");
    if (ImGui::Checkbox("Same speed up/down as sideways", &s.mouseEqualAxes)) MarkChanged();
    ImGui::TextWrapped("The game turns the camera 3x slower up and down than sideways with the mouse. "
                       "A controller is not affected.");
}

void TabFrameRate(Settings& s) {
    int hz = render::CurrentMonitorHz();
    if (ImGui::Checkbox("Fix V-Sync (no 30 fps cap)", &s.fixVSync)) MarkChanged();
    ImGui::SameLine();
    ImGui::TextDisabled("(applies at next launch)");
    ImGui::TextWrapped("With the game's V-Sync option on, TauPatch syncs to the monitor refresh rate "
                       "(%d Hz) instead of the game's own V-Sync, which holds it at 30 fps.", hz);
    ImGui::Separator();

    int mode = s.frameLimit == 0 ? 0 : s.frameLimit < 0 ? 1 : 2;
    char autoLabel[64];
    snprintf(autoLabel, sizeof(autoLabel), "Monitor refresh rate (%d)", hz);
    const char* modes[] = {autoLabel, "No limit", "Custom"};
    if (ImGui::Combo("Frame limit", &mode, modes, 3)) {
        s.frameLimit = mode == 0 ? 0 : mode == 1 ? -1 : (hz >= kFrameLimitMin ? hz : 60);
        MarkChanged();
    }
    if (mode == 2) {
        if (ImGui::SliderInt("Max fps", &s.frameLimit, kFrameLimitMin, kFrameLimitMax)) MarkChanged();
    }
    ImGui::Separator();
    if (ImGui::Checkbox("Fix physics at high frame rates", &s.fixPhysics)) MarkChanged();
    ImGui::TextWrapped("Ragdolls and loose bodies behave as at 30 fps instead of being flung.");
    ImGui::TextDisabled("High frame rates may show game bugs (physics, animations): report them.");
}

void TabStatus() {
    float fps = render::CurrentFps();
    if (fps > 0) ImGui::Text("Frame rate: %.0f fps (average of the last 10 s)", fps);
    else ImGui::TextDisabled("Frame rate: measuring...");
    ImGui::Separator();
    if (fixes::All().empty()) {
        ImGui::TextDisabled("No fixes registered.");
        return;
    }
    if (ImGui::BeginTable("fixes", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_Borders)) {
        ImGui::TableSetupColumn("Fix");
        ImGui::TableSetupColumn("State");
        ImGui::TableSetupColumn("Detail");
        ImGui::TableHeadersRow();
        for (const auto& f : fixes::All()) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(f.name);
            ImGui::TableNextColumn();
            ImVec4 color = f.state == fixes::State::Active     ? ImVec4(0.4f, 0.9f, 0.4f, 1)
                           : f.state == fixes::State::Disabled ? ImVec4(0.7f, 0.7f, 0.7f, 1)
                                                               : ImVec4(1.0f, 0.5f, 0.3f, 1);
            ImGui::TextColored(color, "%s", fixes::StateName(f.state));
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(f.detail.c_str());
        }
        ImGui::EndTable();
    }
    ImGui::TextDisabled("A fix enabled in the menu after launch becomes active at next launch.");
}

void TabAbout() {
    ImGui::Text("TauPatch %s - community patch for Dead Space 3", TAUPATCH_VERSION_STRING);
    ImGui::Text("License: GPL-2.0");
    ImGui::Separator();
    ImGui::TextWrapped("Credits: MarkerPatch by Wemino (Dead Space 2), BrethrenPatch by RichardHafer (intro logo skip), DeadSpace3-RawInputMouseFix by slopkhayzo (raw mouse), safetyhook, Dear ImGui, mINI.");
}
}

bool IsMenuOpen() { return g_open; }

void SetMenuOpen(bool open) { g_open = open; }

void Tick() { FlushIfDue(!g_open); }

void DrawWatermark() {
    char key[64], hint[96];
    KeyName(CurrentSettings().menuKey, key, sizeof(key));
    snprintf(hint, sizeof(hint), "Press %s for options", key);
    const char* lines[] = {"TauPatch " TAUPATCH_VERSION_STRING, hint};

    auto* draw = ImGui::GetForegroundDrawList();
    ImVec2 screen = ImGui::GetIO().DisplaySize;
    float margin = ImGui::GetFontSize() * 1.2f, y = screen.y - margin;
    for (int i = 1; i >= 0; i--) {
        ImVec2 size = ImGui::CalcTextSize(lines[i]);
        y -= size.y;
        ImVec2 at(screen.x - margin - size.x, y);
        draw->AddText(ImVec2(at.x + 1, at.y + 1), IM_COL32(0, 0, 0, 160), lines[i]);
        draw->AddText(at, i == 0 ? IM_COL32(255, 255, 255, 200) : IM_COL32(200, 200, 200, 150), lines[i]);
    }
}

void Draw() {
    auto& s = CurrentSettings();
    ImGui::SetNextWindowSize(ImVec2(560, 360), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos(ImVec2(80, 80), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("TauPatch " TAUPATCH_VERSION_STRING, nullptr, ImGuiWindowFlags_NoCollapse)) {
        if (ImGui::BeginTabBar("tabs")) {
            if (ImGui::BeginTabItem("General")) { TabGeneral(s); ImGui::EndTabItem(); }
            if (ImGui::BeginTabItem("Display")) { TabDisplay(s); ImGui::EndTabItem(); }
            if (ImGui::BeginTabItem("Mouse")) { TabMouse(s); ImGui::EndTabItem(); }
            if (ImGui::BeginTabItem("Frame rate")) { TabFrameRate(s); ImGui::EndTabItem(); }
            if (ImGui::BeginTabItem("Status")) { TabStatus(); ImGui::EndTabItem(); }
            if (ImGui::BeginTabItem("About")) { TabAbout(); ImGui::EndTabItem(); }
            ImGui::EndTabBar();
        }
    }
    ImGui::End();
}
}
