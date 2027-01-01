#include "ui/menu.h"

#include "core/exe_patch.h"
#include "core/log.h"
#include "core/paths.h"
#include "core/settings.h"
#include "fixes/fix.h"
#include "render/anisotropy.h"
#include "render/d3d9_hooks.h"
#include "ui/theme.h"
#include "version.h"

#include <imgui.h>
#include <windows.h>

#include <atomic>
#include <cfloat>
#include <cstdarg>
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

// --- Building blocks --------------------------------------------------------------------------

float OptionIndent() { return ImGui::GetFrameHeight() + ImGui::GetStyle().ItemInnerSpacing.x; }

// Section title: accent capitals and a thin line under them.
void Header(const char* title) {
    ImGui::Dummy(ImVec2(0, ImGui::GetStyle().ItemSpacing.y));
    ImGui::TextColored(theme::kAccent, "%s", title);
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = ImGui::GetContentRegionAvail().x;
    ImVec4 line = theme::kAccent;
    line.w = 0.35f;
    ImGui::GetWindowDrawList()->AddLine(ImVec2(p.x, p.y - 2), ImVec2(p.x + w, p.y - 2), ImGui::GetColorU32(line));
    ImGui::Dummy(ImVec2(0, 2));
}

// Grey explanation under an option, lined up with the option's text.
void Describe(const char* fmt, ...) {
    char text[512];
    va_list args;
    va_start(args, fmt);
    vsnprintf(text, sizeof(text), fmt, args);
    va_end(args);
    ImGui::Indent(OptionIndent());
    ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDim);
    ImGui::TextWrapped("%s", text);
    ImGui::PopStyleColor();
    ImGui::Unindent(OptionIndent());
}

void Tip(const char* text) {
    if (!ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) return;
    ImGui::BeginTooltip();
    ImGui::PushTextWrapPos(ImGui::GetFontSize() * 26);
    ImGui::TextUnformatted(text);
    ImGui::PopTextWrapPos();
    ImGui::EndTooltip();
}

// Small "RESTART" tag after an option that applies at the next launch.
void RestartTag() {
    ImGui::SameLine();
    ImGui::TextColored(theme::kAccentDim, "RESTART");
    Tip("Applies at the next launch of the game.");
}

// Checkbox with its grey description and an optional tooltip with the details.
void Toggle(const char* label, bool* value, const char* description, const char* tip = nullptr,
            bool restart = false) {
    if (ImGui::Checkbox(label, value)) MarkChanged();
    if (tip) Tip(tip);
    if (restart) RestartTag();
    Describe("%s", description);
}

// Label lined up with option text, control on the right: sliders and lists share one column.
void ControlLabel(const char* label) {
    float indent = OptionIndent();
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + indent);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    ImGui::SameLine(ImGui::GetContentRegionMax().x * 0.45f);
    ImGui::SetNextItemWidth(-FLT_MIN);
}

// --- Pages ------------------------------------------------------------------------------------

// 4GB patch of the game exe: the one change TauPatch makes to a game file, only on request,
// after a confirmation, with the original kept as a backup.
void Section4GB() {
    static std::string result;
    static bool resultOk = false;
    if (exe::RunningLargeAddressAware()) {
        ImGui::TextColored(theme::kGood, "4GB patch active");
        Describe("The game can use 4 GB of memory.");
    } else {
        ImGui::TextUnformatted("4GB patch not active");
        Describe("The game is limited to 2 GB of memory, which can crash with texture mods.");
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + OptionIndent());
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
    if (!result.empty()) ImGui::TextColored(resultOk ? theme::kGood : theme::kWarn, "%s", result.c_str());
}

void PageDisplay(Settings& s) {
    Header("CAMERA");
    Toggle("Field of view", &s.fovEnabled, "Wider or narrower view than the game's.");
    ImGui::BeginDisabled(!s.fovEnabled);
    ControlLabel("Scale");
    if (ImGui::SliderFloat("##fov", &s.fovScale, kFovScaleMin, kFovScaleMax, "%.2fx")) MarkChanged();
    ImGui::EndDisabled();
    Toggle("Disable camera shake", &s.noCameraShake, "No screen shake from stomps, hits taken or blasts.",
           "Changes how the game feels, so it is off by default.");

    Header("SUBTITLES");
    int height = render::CurrentScreenHeight();
    char follow[96];
    snprintf(follow, sizeof(follow), "Grow with the screen: %d pixels high, x%.2f.", height,
             height > 720 ? height / 720.0f : 1.0f);
    Toggle("Follow screen size", &s.subtitleFollowScreen, follow,
           "The game sizes subtitles for a 720p screen, so they are small at higher resolutions.");
    ControlLabel("Size");
    if (ImGui::SliderFloat("##subs", &s.subtitleScale, kSubtitleScaleMin, kSubtitleScaleMax, "%.2fx"))
        MarkChanged();
    Tip("On top of the size above. Applies from the next subtitle line.");

    Header("TEXTURES");
    static const char* kLevels[] = {"Off", "2x", "4x", "8x", "16x"};
    int index = s.anisotropy >= 16 ? 4 : s.anisotropy >= 8 ? 3 : s.anisotropy >= 4 ? 2 : s.anisotropy >= 2 ? 1 : 0;
    ControlLabel("Anisotropic filtering");
    if (ImGui::Combo("##aniso", &index, kLevels, IM_ARRAYSIZE(kLevels))) {
        s.anisotropy = index ? 1 << index : 0;
        MarkChanged();
    }
    Tip("Off leaves the game's own setting.");
    Describe("Sharper floors and walls seen at an angle. Little cost on a modern card.");
    if (s.anisotropy && !render::anisotropy::ActiveLevel())
        ImGui::TextColored(theme::kWarn, "Not active: the graphics card does not report it.");
}

void PageControls(Settings& s) {
    Header("MOUSE");
    Toggle("Raw mouse input", &s.rawMouse, "The camera follows the mouse 1:1, at any frame rate.",
           "No smoothing, no acceleration, no camera lag. Uses the in-game mouse sensitivity. "
           "A controller is not affected.");
    ImGui::BeginDisabled(!s.rawMouse);
    ControlLabel("Smoothing");
    if (ImGui::SliderInt("##smoothing", &s.mouseSmoothing, 0, kMouseSmoothingMax,
                         s.mouseSmoothing ? "%d ms" : "Off", ImGuiSliderFlags_AlwaysClamp))
        MarkChanged();
    Tip("About 4 ms evens out the small steps when turning at high frame rates. 20 ms and more also "
        "softens the stop. The camera is late by half this time (2 ms at 4 ms).");
    Describe("Steadier turns, for a slight delay. Higher also stops more softly.");
    ImGui::EndDisabled();
    Toggle("Same speed up/down as sideways", &s.mouseEqualAxes,
           "The game turns the camera 3x slower up and down with the mouse.", "A controller is not affected.");
}

void PagePerformance(Settings& s) {
    int hz = render::CurrentMonitorHz();
    Header("SYNC");
    char vsync[160];
    snprintf(vsync, sizeof(vsync), "With the game's V-Sync on, syncs to your monitor (%d Hz) instead of 30 fps.", hz);
    Toggle("Fix V-Sync", &s.fixVSync, vsync, "The game's own V-Sync holds it at 30 fps.", true);

    int mode = s.frameLimit == 0 ? 0 : s.frameLimit < 0 ? 1 : 2;
    char autoLabel[64];
    snprintf(autoLabel, sizeof(autoLabel), "Monitor refresh rate (%d)", hz);
    const char* modes[] = {autoLabel, "No limit", "Custom"};
    ControlLabel("Frame limit");
    if (ImGui::Combo("##limit", &mode, modes, 3)) {
        s.frameLimit = mode == 0 ? 0 : mode == 1 ? -1 : (hz >= kFrameLimitMin ? hz : 60);
        MarkChanged();
    }
    if (mode == 2) {
        ControlLabel("Max fps");
        if (ImGui::SliderInt("##maxfps", &s.frameLimit, kFrameLimitMin, kFrameLimitMax)) MarkChanged();
    }

    Header("HIGH FRAME RATES");
    Toggle("Precise frame time", &s.preciseFrameTime, "Removes small stutters when looking around.",
           "The game counts frame time in whole milliseconds, so at high frame rates the world moves "
           "in uneven steps. This uses a precise timer instead.");
    Toggle("Fix physics", &s.fixPhysics, "Ragdolls and loose bodies behave as at 30 fps instead of being flung.");
    ImGui::Dummy(ImVec2(0, 4));
    ImGui::TextColored(theme::kTextDim, "High frame rates may show other game bugs: please report them.");
}

void PageGame(Settings& s) {
    Header("STARTUP");
    Toggle("Skip intro logos", &s.skipIntro, "Straight to the main menu.", nullptr, true);
    Toggle("No idle video in main menu", &s.noAttractVideo, "The menu stays put when left alone.");
    Toggle("Show TauPatch version in main menu", &s.showVersion, "Bottom right of the main menu.");

    Header("AUDIO");
    Toggle("Fix door buzz", &s.fixDoorBuzz, "Silences the buzz some doors make.",
           "The game restarts one sound many times a second near those doors. Only that sound is "
           "blocked.");

    Header("MENU KEY");
    char key[64];
    KeyName(s.menuKey, key, sizeof(key));
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + OptionIndent());
    ImGui::TextUnformatted(key);
    Describe("Opens and closes this menu. Change it with MenuKey = %d in TauPatch.ini.", s.menuKey);

    Header("MEMORY");
    Section4GB();
}

void PageStatus() {
    Header("FIXES");
    if (fixes::All().empty()) {
        ImGui::TextDisabled("No fixes registered.");
        return;
    }
    if (ImGui::BeginTable("fixes", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH)) {
        ImGui::TableSetupColumn("Fix", ImGuiTableColumnFlags_WidthStretch, 1.2f);
        ImGui::TableSetupColumn("State", ImGuiTableColumnFlags_WidthStretch, 0.6f);
        ImGui::TableSetupColumn("Detail", ImGuiTableColumnFlags_WidthStretch, 1.6f);
        ImGui::TableHeadersRow();
        for (const auto& f : fixes::All()) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(f.name);
            ImGui::TableNextColumn();
            ImVec4 color = f.state == fixes::State::Active     ? theme::kGood
                           : f.state == fixes::State::Disabled ? theme::kTextDim
                                                               : theme::kWarn;
            ImGui::TextColored(color, "%s", fixes::StateName(f.state));
            ImGui::TableNextColumn();
            ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDim);
            ImGui::TextWrapped("%s", f.detail.c_str());
            ImGui::PopStyleColor();
        }
        ImGui::EndTable();
    }
    ImGui::TextColored(theme::kTextDim, "A fix enabled after launch becomes active at the next launch.");
}

void PageAbout() {
    Header("TAUPATCH");
    ImGui::Text("Version %s", TAUPATCH_VERSION_STRING);
    ImGui::TextColored(theme::kTextDim, "Community patch for Dead Space 3. License: GPL-2.0.");
    Header("CREDITS");
    ImGui::PushStyleColor(ImGuiCol_Text, theme::kTextDim);
    ImGui::TextWrapped("MarkerPatch by Wemino (Dead Space 2)");
    ImGui::TextWrapped("BrethrenPatch by RichardHafer (intro logo skip)");
    ImGui::TextWrapped("DeadSpace3-RawInputMouseFix by slopkhayzo (raw mouse)");
    ImGui::TextWrapped("safetyhook, Dear ImGui, mINI");
    ImGui::PopStyleColor();
}

// --- Window -----------------------------------------------------------------------------------

enum class Page { Display, Controls, Performance, Game, Status, About };

struct PageEntry {
    const char* name;
    Page page;
};
constexpr PageEntry kPages[] = {{"Display", Page::Display},         {"Controls", Page::Controls},
                                {"Performance", Page::Performance}, {"Game", Page::Game},
                                {"Status", Page::Status},           {"About", Page::About}};

Page g_page = Page::Display;

void Sidebar() {
    float h = ImGui::GetFrameHeight() * 1.2f;
    for (const auto& e : kPages) {
        bool selected = g_page == e.page;
        ImVec2 at = ImGui::GetCursorScreenPos();
        ImGui::PushStyleColor(ImGuiCol_Text, selected ? theme::kText : theme::kTextDim);
        if (ImGui::Selectable(e.name, selected, 0, ImVec2(0, h))) g_page = e.page;
        ImGui::PopStyleColor();
        if (selected)  // accent bar on the left of the selected page
            ImGui::GetWindowDrawList()->AddRectFilled(at, ImVec2(at.x + 3, at.y + h), ImGui::GetColorU32(theme::kAccent));
    }
}

void Footer() {
    int active = 0;
    for (const auto& f : fixes::All())
        if (f.state == fixes::State::Active) active++;
    float fps = render::CurrentFps();
    const char* saved = g_dirty ? "saving..." : "settings saved";
    char line[160];
    if (fps > 0) snprintf(line, sizeof(line), "%d fixes active   |   %.0f fps   |   %s", active, fps, saved);
    else snprintf(line, sizeof(line), "%d fixes active   |   %s", active, saved);

    char key[64], close[96];
    KeyName(CurrentSettings().menuKey, key, sizeof(key));
    snprintf(close, sizeof(close), "%s: close", key);

    ImGui::Separator();
    ImGui::TextColored(theme::kTextDim, "%s", line);
    ImGui::SameLine(ImGui::GetContentRegionMax().x - ImGui::CalcTextSize(close).x);
    ImGui::TextColored(theme::kTextDim, "%s", close);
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
    float em = ImGui::GetFontSize();
    ImGui::SetNextWindowSize(ImVec2(em * 46, em * 30), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos(ImVec2(em * 5, em * 5), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSizeConstraints(ImVec2(em * 36, em * 22), ImVec2(FLT_MAX, FLT_MAX));
    if (ImGui::Begin("TAUPATCH  " TAUPATCH_VERSION_STRING, nullptr, ImGuiWindowFlags_NoCollapse)) {
        float footer = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y;
        if (ImGui::BeginChild("nav", ImVec2(em * 9, -footer))) Sidebar();
        ImGui::EndChild();
        ImGui::SameLine();
        {  // thin vertical line between the list and the page
            ImVec2 p = ImGui::GetCursorScreenPos();
            float h = ImGui::GetContentRegionAvail().y - footer;
            ImGui::GetWindowDrawList()->AddLine(p, ImVec2(p.x, p.y + h), ImGui::GetColorU32(ImGuiCol_Separator));
            ImGui::Dummy(ImVec2(1, 0));
            ImGui::SameLine();
        }
        if (ImGui::BeginChild("page", ImVec2(0, -footer), ImGuiChildFlags_AlwaysUseWindowPadding)) {
            switch (g_page) {
                case Page::Display: PageDisplay(s); break;
                case Page::Controls: PageControls(s); break;
                case Page::Performance: PagePerformance(s); break;
                case Page::Game: PageGame(s); break;
                case Page::Status: PageStatus(); break;
                case Page::About: PageAbout(); break;
            }
        }
        ImGui::EndChild();
        Footer();
    }
    ImGui::End();
}
}
