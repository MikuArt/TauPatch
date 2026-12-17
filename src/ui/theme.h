#pragma once
#include <imgui.h>

// Look of the TauPatch menu: dark glass and holographic blue, square corners and thin lines.
// Colours and shapes only: no game font, logo or image.
namespace tp::ui::theme {
inline constexpr ImVec4 kAccent{0.36f, 0.80f, 1.00f, 1.00f};      // holographic blue
inline constexpr ImVec4 kAccentDim{0.20f, 0.52f, 0.72f, 1.00f};
inline constexpr ImVec4 kText{0.88f, 0.94f, 0.97f, 1.00f};
inline constexpr ImVec4 kTextDim{0.52f, 0.62f, 0.69f, 1.00f};
inline constexpr ImVec4 kGood{0.45f, 0.95f, 0.78f, 1.00f};
inline constexpr ImVec4 kWarn{1.00f, 0.62f, 0.32f, 1.00f};

// Replaces ImGui's default style; `scale` as for ScaleAllSizes.
void Apply(float scale);
}
