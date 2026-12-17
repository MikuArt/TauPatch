#include "ui/theme.h"

namespace tp::ui::theme {
namespace {
ImVec4 Alpha(ImVec4 c, float a) { return ImVec4(c.x, c.y, c.z, a); }
}

void Apply(float scale) {
    ImGuiStyle& s = ImGui::GetStyle();
    s = ImGuiStyle();

    s.WindowRounding = s.ChildRounding = s.FrameRounding = s.PopupRounding = 0;
    s.ScrollbarRounding = s.GrabRounding = s.TabRounding = 0;
    s.WindowBorderSize = s.PopupBorderSize = s.FrameBorderSize = 1;
    s.ChildBorderSize = 0;
    s.WindowPadding = ImVec2(14, 12);
    s.FramePadding = ImVec2(8, 4);
    s.ItemSpacing = ImVec2(10, 7);
    s.ItemInnerSpacing = ImVec2(8, 4);
    s.IndentSpacing = 26;
    s.ScrollbarSize = 10;
    s.GrabMinSize = 10;
    s.WindowTitleAlign = ImVec2(0.0f, 0.5f);
    s.SelectableTextAlign = ImVec2(0.0f, 0.5f);

    const ImVec4 bg{0.02f, 0.05f, 0.08f, 0.94f};
    const ImVec4 panel{0.05f, 0.10f, 0.14f, 1.00f};
    ImVec4* c = s.Colors;
    c[ImGuiCol_Text] = kText;
    c[ImGuiCol_TextDisabled] = kTextDim;
    c[ImGuiCol_WindowBg] = bg;
    c[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_PopupBg] = ImVec4(0.03f, 0.07f, 0.10f, 0.97f);
    c[ImGuiCol_Border] = Alpha(kAccent, 0.35f);
    c[ImGuiCol_BorderShadow] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_FrameBg] = panel;
    c[ImGuiCol_FrameBgHovered] = ImVec4(0.08f, 0.17f, 0.23f, 1.00f);
    c[ImGuiCol_FrameBgActive] = ImVec4(0.10f, 0.22f, 0.30f, 1.00f);
    c[ImGuiCol_TitleBg] = ImVec4(0.03f, 0.08f, 0.12f, 1.00f);
    c[ImGuiCol_TitleBgActive] = ImVec4(0.04f, 0.12f, 0.18f, 1.00f);
    c[ImGuiCol_TitleBgCollapsed] = c[ImGuiCol_TitleBg];
    c[ImGuiCol_MenuBarBg] = panel;
    c[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ScrollbarGrab] = Alpha(kAccentDim, 0.6f);
    c[ImGuiCol_ScrollbarGrabHovered] = kAccentDim;
    c[ImGuiCol_ScrollbarGrabActive] = kAccent;
    c[ImGuiCol_CheckMark] = kAccent;
    c[ImGuiCol_SliderGrab] = kAccentDim;
    c[ImGuiCol_SliderGrabActive] = kAccent;
    c[ImGuiCol_Button] = ImVec4(0.06f, 0.16f, 0.22f, 1.00f);
    c[ImGuiCol_ButtonHovered] = ImVec4(0.10f, 0.26f, 0.36f, 1.00f);
    c[ImGuiCol_ButtonActive] = Alpha(kAccentDim, 1.0f);
    c[ImGuiCol_Header] = Alpha(kAccent, 0.16f);
    c[ImGuiCol_HeaderHovered] = Alpha(kAccent, 0.10f);
    c[ImGuiCol_HeaderActive] = Alpha(kAccent, 0.22f);
    c[ImGuiCol_Separator] = Alpha(kAccent, 0.22f);
    c[ImGuiCol_SeparatorHovered] = Alpha(kAccent, 0.5f);
    c[ImGuiCol_SeparatorActive] = kAccent;
    c[ImGuiCol_ResizeGrip] = Alpha(kAccent, 0.15f);
    c[ImGuiCol_ResizeGripHovered] = Alpha(kAccent, 0.5f);
    c[ImGuiCol_ResizeGripActive] = kAccent;
    c[ImGuiCol_TableHeaderBg] = panel;
    c[ImGuiCol_TableBorderStrong] = Alpha(kAccent, 0.30f);
    c[ImGuiCol_TableBorderLight] = Alpha(kAccent, 0.12f);
    c[ImGuiCol_TableRowBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_TableRowBgAlt] = Alpha(kAccent, 0.04f);
    c[ImGuiCol_TextSelectedBg] = Alpha(kAccent, 0.30f);
    c[ImGuiCol_NavCursor] = kAccent;
    c[ImGuiCol_ModalWindowDimBg] = ImVec4(0, 0.02f, 0.04f, 0.60f);

    s.ScaleAllSizes(scale);
    s.FontScaleMain = scale;
}
}
