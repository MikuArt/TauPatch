#pragma once
#include "core/settings.h"

#include <cstdint>

// Pure decisions of the fixes, kept apart from the hooks so they can be tested.
namespace tp::logic {
// FOV scale the game applies to its cameras: ours when the override is on, else the game's own
// (Window.FOVScale from system.txt).
float FovScaleFor(const Settings& s, float gameValue);

// Whether a movie the game is about to open should be skipped (name as the game passes it,
// e.g. "attract.vp6"). Case-insensitive. Null/empty: never.
bool ShouldSkipMovie(const char* name, const Settings& s);

// Startup company logos (EA, Visceral). They are a frontend state, not a movie: 14 bytes before
// `fldSite` the game sends iMsgUIStartCompanyLogos (call), and at `fldSite` it loads the 9 s
// state timer (fld [imm32]). Removes the send and loads 0 instead, so the state machine moves on
// at the next tick, as it does on its own when the logos were already shown.
// Checks both instructions first; leaves the code untouched and returns false if they differ.
bool PatchStartupLogos(uintptr_t fldSite);

// Frame rate TauPatch paces to (0 = no limit). FrameLimit 0 follows the monitor refresh rate,
// unless real V-Sync already holds the game there.
int TargetFps(const Settings& s, int monitorHz, bool vsyncActive);

// Frame pacing on a monotonic clock. `deadline` is when the current frame is due.
// Wait until `wait`; the following frame is due at `next`. A frame more than one period late
// restarts the cadence from `now` instead of rushing to catch up.
struct Pacing {
    int64_t wait;
    int64_t next;
};
Pacing NextDeadline(int64_t deadline, int64_t now, int64_t period);

// Device type the input device manager reports for the mouse (0x12; pads are lower).
bool IsMouseDevice(uint8_t deviceType);

// Mouse rate for the chase camera, which turns by rate x (frameTime x 30): the game's own mouse
// stick value (before its smoothing filter) divided by that factor, so the turn is linear in the
// mouse movement and the same at any frame rate. Returns false, leaving x and y alone, when the
// frame time is not positive.
bool RawMouseRate(float stickX, float stickY, float frameTime, float& x, float& y);

// Light mouse smoothing over a fixed time. A mouse reports at its own pace, so at 280 fps a frame
// holds 3 or 4 reports of a 1000 Hz mouse and an even turn comes in uneven steps. Each call takes
// one frame's movement and gives the movement of the average position over the last `window`
// seconds: half that time late, with nothing lost or added. Window 0 is off.
class MouseSmoother {
public:
    void Apply(float& x, float& y, float frameTime, float window);
    void Reset();

private:
    struct Frame {
        float x = 0, y = 0, time = 0;
    };
    static constexpr int kFrames = 64;
    Frame frames_[kFrames];  // ring, newest at next_ - 1
    int next_ = 0;
    float heldX_ = 0, heldY_ = 0;  // movement received and not given back yet
};

// Vertical turn speed of the chase camera with the mouse. The game turns 3x slower up and down
// (pitch 0.0436 x 1) than sideways (yaw 0.0611 x 2.15); with `equal` the pitch uses the yaw
// speed, yawBase x yawSensitivity x frameFactor. The game's speed is kept when off or when a
// value is not a plausible turn rate.
float MousePitchSpeed(bool equal, float gamePitch, float yawBase, float yawSensitivity, float frameFactor);

// Havok solver stiffness. The game steps physics once per frame, and the solver corrects
// penetration and joint error by tau x error / stepTime: at high frame rates that correction is
// far stronger than at the 30 fps the game was tuned for, and ragdolls are flung. Scaling tau by
// stepTime x 30 keeps the correction speed of a 30 fps step. Never above the game's own tau, and
// unchanged when the step time is not positive.
float SolverTauScale(float stepTime);

// Game frame time. The game measures each frame with timeGetTime, in whole milliseconds: at
// 280 fps a 3.57 ms frame counts as 3 or 4 ms (once 1 ms for 2.5 ms), so the world advances in
// uneven steps and looking around micro-stutters. With `precise` the game's own high-resolution
// measure of the same frame is used instead. The game's value is kept when it is 0 (paused) or
// when the precise one is not a plausible frame time (0 to 0.1 s, e.g. after a hitch).
float FrameTime(bool precise, float gameTime, float preciseTime);

// Solver values that hkpSolverInfo::setTauAndDamping derives from tau and damping.
struct SolverStiffness {
    float tau, frictionTau;
    float integrateVelocityFactor, invIntegrateVelocityFactor;
    float dampDivTau, tauDivDamp, dampDivFrictionTau, frictionTauDivDamp;
};
SolverStiffness ScaledStiffness(float tau, float frictionTau, float damping, float scale);

// Whether `solver` holds a consistent solver stiffness. Floats from the start of hkpSolverInfo:
// one, tau, damping, frictionTau at 0..3, integrateVelocityFactor x4 at 12, its inverse x4 at 16,
// then dampDivTau, tauDivDamp, dampDivFrictionTau, frictionTauDivDamp at 20..23.
bool IsSolverStiffness(const float* solver);

// Whether the "TauPatch version" corner text shows. The main menu screen updates every frame
// while it is on screen; `lastMainMenuTick` is the last of those updates (ms, 0 = never), `now`
// the current time. Shown until 250 ms after the last update.
// Forced anisotropic filtering. D3D filter values: 1 point, 2 linear, 3 anisotropic.
// `plainTexture` is false for render targets and depth textures (shadow maps, post effects),
// which keep the game's filter. `level` 0 = off.
uint32_t AnisotropicFilter(uint32_t requested, bool plainTexture, int level);
// The level to use: the setting, limited by the card's maximum; 0 if under 2.
int AnisotropyLevel(int setting, int deviceMax);

// Text scale for a new subtitle line: the game's own scale (sized for 720p, the same in pixels
// at every resolution), times screenHeight/720 when following the screen (never below 1;
// height 0 = unknown), times the size setting. Values outside (0, 10] are not a text scale
// and are kept as they are.
float SubtitleScale(const Settings& s, float gameScale, int screenHeight);

// Door buzz: near some doors the game starts this sound (hashed name) about 240 times a second.
constexpr uint32_t kDoorBuzzSound = 0xA22CA953;
// Whether to refuse to play `sound`, as the game does when it has no free slot.
bool RefuseSound(const Settings& s, uint32_t sound);

// Whether a key press opens or closes the menu: the menu key on its own. With Shift or Ctrl held
// it belongs to another program (Shift+F1 opens the EA app's overlay).
bool IsMenuKeyPress(int key, int menuKey, bool repeat, bool shift, bool ctrl);

// Whether the exe starts outside its game code (.text, given as RVA and size): the Steam / EA app
// exe starts in the store's protection, which unpacks the game code before running it.
bool StartsOutsideGameCode(uint32_t entryRva, uint32_t textRva, uint32_t textSize);

bool WatermarkVisible(const Settings& s, uint64_t lastMainMenuTick, uint64_t now);
}
