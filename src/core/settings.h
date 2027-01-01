#pragma once
#include <string>

namespace tp {
struct Settings {
    // [General]
    int menuKey = 112;            // VK_F1
    bool skipIntro = true;        // safe: on by default
    bool noAttractVideo = false;  // player preference, off by default
    bool showVersion = true;      // "TauPatch x.y.z" in the main menu corner
    // [Display]
    bool fovEnabled = false;
    float fovScale = 1.0f;        // clamped to [0.5, 2.0]
    bool subtitleFollowScreen = true;  // subtitles grow with the screen height (game size = 720p)
    float subtitleScale = 1.0f;   // subtitle text size on top of that; clamped to [0.5, 3.0]
    int anisotropy = 16;          // forced anisotropic filtering: 0 (off), 2, 4, 8 or 16
    bool noCameraShake = false;   // player preference: no screen shake from hits, stomps, blasts
    // [Mouse]
    bool rawMouse = true;         // no smoothing, acceleration or camera lag with the mouse
    bool mouseEqualAxes = true;   // mouse turns as fast up and down as sideways (game: 3x slower)
    int mouseSmoothing = 0;       // ms the raw mouse movement is spread over; 0 = off
    // [FrameRate]
    bool fixVSync = true;         // game V-Sync caps at 30 fps: replaced by real V-Sync
    int frameLimit = 0;           // 0 = monitor refresh rate, -1 = none, else fps in range
    bool fixPhysics = true;       // physics solver tuned to the frame rate (ragdolls flung)
    bool preciseFrameTime = true; // frame time in microseconds, not whole ms (micro-stutter)
    // [Audio]
    bool fixDoorBuzz = true;      // silences the buzz some doors make (a sound restarted 30x/s)
};

inline constexpr float kFovScaleMin = 0.5f;
inline constexpr float kFovScaleMax = 2.0f;
inline constexpr float kSubtitleScaleMin = 0.5f;
inline constexpr float kSubtitleScaleMax = 3.0f;
inline constexpr int kMouseSmoothingMax = 50;
inline constexpr int kFrameLimitMin = 30;
inline constexpr int kFrameLimitMax = 1000;

// false if the file is missing/unreadable; `out` keeps its value for bad or missing keys.
bool LoadSettings(const std::wstring& path, Settings& out);
// false on write failure; keys and sections already in the file are preserved.
bool SaveSettings(const std::wstring& path, const Settings& s);
// Process-wide instance used by the patch and the menu.
Settings& CurrentSettings();
}
