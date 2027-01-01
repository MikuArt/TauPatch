#include "fixes/logic.h"

#include "core/mem.h"

#include <algorithm>
#include <cstring>

namespace tp::logic {
uint32_t AnisotropicFilter(uint32_t requested, bool plainTexture, int level) {
    return level >= 2 && plainTexture && requested == 2 ? 3 : requested;
}

int AnisotropyLevel(int setting, int deviceMax) {
    int level = std::min(setting, deviceMax);
    return level >= 2 ? level : 0;
}

float SubtitleScale(const Settings& s, float gameScale, int screenHeight) {
    if (!(gameScale > 0.0f && gameScale <= 10.0f)) return gameScale;
    float screen = s.subtitleFollowScreen ? std::max(1.0f, screenHeight / 720.0f) : 1.0f;
    return gameScale * screen * s.subtitleScale;
}

bool WatermarkVisible(const Settings& s, uint64_t lastMainMenuTick, uint64_t now) {
    return s.showVersion && lastMainMenuTick != 0 && now - lastMainMenuTick < 250;
}

float SolverTauScale(float stepTime) {
    if (!(stepTime > 0)) return 1;
    return std::min(1.0f, stepTime * 30.0f);
}

SolverStiffness ScaledStiffness(float tau, float frictionTau, float damping, float scale) {
    float t = tau * scale, f = frictionTau * scale;
    return {t, f, t / damping, damping / t, damping / t, t / damping, damping / f, f / damping};
}

bool IsSolverStiffness(const float* s) {
    auto near = [](float a, float b) { return a > b * 0.999f && a < b * 1.001f; };
    float tau = s[1], damping = s[2], friction = s[3];
    if (s[0] != 1 || !(tau > 0 && tau <= 2) || !(damping > 0 && damping <= 10) || !(friction > 0))
        return false;
    for (int i = 0; i < 4; i++)
        if (!near(s[12 + i], tau / damping) || !near(s[16 + i], damping / tau)) return false;
    return near(s[20], damping / tau) && near(s[21], tau / damping) && near(s[22], damping / friction) &&
           near(s[23], friction / damping);
}

float FovScaleFor(const Settings& s, float gameValue) {
    return s.fovEnabled ? s.fovScale : gameValue;
}

namespace {
bool Is(const char* name, const char* expected) { return _stricmp(name, expected) == 0; }
}

bool ShouldSkipMovie(const char* name, const Settings& s) {
    if (!name || !*name) return false;
    if (s.noAttractVideo && (Is(name, "attract.vp6") || Is(name, "attract_eu.vp6"))) return true;
    return false;
}

int TargetFps(const Settings& s, int monitorHz, bool vsyncActive) {
    if (s.frameLimit < 0) return 0;
    if (s.frameLimit > 0) return s.frameLimit;
    return vsyncActive ? 0 : (monitorHz > 0 ? monitorHz : 0);
}

bool IsMouseDevice(uint8_t deviceType) { return deviceType == 0x12; }

bool RawMouseRate(float stickX, float stickY, float frameTime, float& x, float& y) {
    if (!(frameTime > 0)) return false;
    float k = 1.0f / (frameTime * 30.0f);
    x = stickX * k;
    y = stickY * k;
    return true;
}

float MousePitchSpeed(bool equal, float gamePitch, float yawBase, float yawSensitivity, float frameFactor) {
    if (!equal) return gamePitch;
    if (!(yawBase > 0 && yawBase < 1) || !(yawSensitivity > 0 && yawSensitivity < 100) || !(frameFactor > 0))
        return gamePitch;
    return yawBase * frameFactor * yawSensitivity;
}

float FrameTime(bool precise, float gameTime, float preciseTime) {
    if (!precise || !(gameTime > 0) || !(preciseTime > 0 && preciseTime < 0.1f)) return gameTime;
    return preciseTime;
}

Pacing NextDeadline(int64_t deadline, int64_t now, int64_t period) {
    if (now - deadline > period) deadline = now;
    return {deadline, deadline + period};
}

bool PatchStartupLogos(uintptr_t fldSite) {
    auto code = reinterpret_cast<const uint8_t*>(fldSite);
    const uintptr_t sendSite = fldSite - 14;
    if (*reinterpret_cast<const uint8_t*>(sendSite) != 0xE8) return false;  // call rel32
    if (code[0] != 0xD9 || code[1] != 0x05) return false;                   // fld dword [imm32]
    // The send is cdecl and the caller pops its arguments afterwards (add esp,14), so it can go.
    const uint8_t nops[] = {0x90, 0x90, 0x90, 0x90, 0x90};
    const uint8_t fldz[] = {0xD9, 0xEE, 0x90, 0x90, 0x90, 0x90};
    return mem::Write(sendSite, nops, sizeof(nops)) && mem::Write(fldSite, fldz, sizeof(fldz));
}

void MouseSmoother::Reset() { *this = MouseSmoother{}; }

void MouseSmoother::Apply(float& x, float& y, float frameTime, float window) {
    if (!(frameTime > 0)) return;
    if (!(window > 0)) {
        x += heldX_;
        y += heldY_;
        Reset();
        return;
    }
    frames_[next_] = {x, y, frameTime};
    next_ = (next_ + 1) % kFrames;

    // What the average position is behind by: each frame's movement, taken as even over the frame,
    // weighted from 1 now to 0 at the start of the window.
    float heldX = 0, heldY = 0, end = 0;  // end: age of the frame's end, in seconds
    for (int i = 1; i <= kFrames && end < window; i++) {
        const Frame& f = frames_[(next_ - i + kFrames) % kFrames];
        if (!(f.time > 0)) break;
        float inside = f.time < window - end ? f.time : window - end;
        float share = inside / f.time * (1 - (end + inside / 2) / window);
        heldX += f.x * share;
        heldY += f.y * share;
        end += f.time;
    }
    x += heldX_ - heldX;
    y += heldY_ - heldY;
    heldX_ = heldX;
    heldY_ = heldY;
}

bool RefuseSound(const Settings& s, uint32_t sound) {
    return s.fixDoorBuzz && sound == kDoorBuzzSound;
}

bool IsMenuKeyPress(int key, int menuKey, bool repeat, bool shift, bool ctrl) {
    constexpr int kShift = 0x10, kCtrl = 0x11;  // VK_SHIFT, VK_CONTROL
    if (key != menuKey || repeat) return false;
    return (!shift || menuKey == kShift) && (!ctrl || menuKey == kCtrl);
}

bool StartsOutsideGameCode(uint32_t entryRva, uint32_t textRva, uint32_t textSize) {
    return entryRva < textRva || entryRva - textRva >= textSize;
}
}
