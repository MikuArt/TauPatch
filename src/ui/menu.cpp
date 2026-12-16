#include "ui/menu.h"

#include "core/log.h"
#include "core/paths.h"
#include "core/settings.h"
#include "fixes/fix.h"
#include "render/d3d9_hooks.h"
#include "version.h"

#include <imgui.h>
#include <windows.h>

#include <atomic>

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

void TabGeneral(Settings& s) {
    char key[64];
    KeyName(s.menuKey, key, sizeof(key));
    ImGui::Text("Menu key: %s (MenuKey = %d in TauPatch.ini)", key, s.menuKey);
    ImGui::Separator();
    if (ImGui::Checkbox("Skip intro logos", &s.skipIntro)) MarkChanged();
    ImGui::SameLine();
    ImGui::TextDisabled("(applies at next launch)");
    if (ImGui::Checkbox("No idle video in main menu", &s.noAttractVideo)) MarkChanged();
}

void TabDisplay(Settings& s) {
    if (ImGui::Checkbox("FOV override", &s.fovEnabled)) MarkChanged();
    ImGui::BeginDisabled(!s.fovEnabled);
    if (ImGui::SliderFloat("FOV scale", &s.fovScale, kFovScaleMin, kFovScaleMax, "%.2f"))
        MarkChanged();
    ImGui::EndDisabled();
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
    ImGui::TextWrapped("Credits: MarkerPatch by Wemino (Dead Space 2), BrethrenPatch by RichardHafer (intro logo skip), safetyhook, Dear ImGui, mINI.");
}
}

bool IsMenuOpen() { return g_open; }

void SetMenuOpen(bool open) { g_open = open; }

void Tick() { FlushIfDue(!g_open); }

void Draw() {
    auto& s = CurrentSettings();
    ImGui::SetNextWindowSize(ImVec2(560, 360), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos(ImVec2(80, 80), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("TauPatch " TAUPATCH_VERSION_STRING, nullptr, ImGuiWindowFlags_NoCollapse)) {
        if (ImGui::BeginTabBar("tabs")) {
            if (ImGui::BeginTabItem("General")) { TabGeneral(s); ImGui::EndTabItem(); }
            if (ImGui::BeginTabItem("Display")) { TabDisplay(s); ImGui::EndTabItem(); }
            if (ImGui::BeginTabItem("Status")) { TabStatus(); ImGui::EndTabItem(); }
            if (ImGui::BeginTabItem("About")) { TabAbout(); ImGui::EndTabItem(); }
            ImGui::EndTabBar();
        }
    }
    ImGui::End();
}
}
