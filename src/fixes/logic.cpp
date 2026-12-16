#include "fixes/logic.h"

#include "core/mem.h"

#include <cstring>

namespace tp::logic {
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
}
