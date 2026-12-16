#pragma once
#include <string>

namespace tp {
struct Settings {
    // [General]
    int menuKey = 112;            // VK_F1
    bool skipIntro = true;        // safe: on by default
    bool noAttractVideo = false;  // player preference, off by default
    // [Display]
    bool fovEnabled = false;
    float fovScale = 1.0f;        // clamped to [0.5, 2.0]
};

inline constexpr float kFovScaleMin = 0.5f;
inline constexpr float kFovScaleMax = 2.0f;

// false if the file is missing/unreadable; `out` keeps its value for bad or missing keys.
bool LoadSettings(const std::wstring& path, Settings& out);
// false on write failure; keys and sections already in the file are preserved.
bool SaveSettings(const std::wstring& path, const Settings& s);
// Process-wide instance used by the patch and the menu.
Settings& CurrentSettings();
}
