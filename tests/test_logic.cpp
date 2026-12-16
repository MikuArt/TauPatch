#include "test.h"

#include "fixes/logic.h"

#include <cstdint>
#include <cstring>

using tp::Settings;
using tp::logic::FovScaleFor;
using tp::logic::ShouldSkipMovie;

TEST(Fov, DisabledKeepsGameValue) {
    Settings s;
    s.fovEnabled = false;
    s.fovScale = 1.5f;
    CHECK(FovScaleFor(s, 1.1f) == 1.1f);
}

TEST(Fov, EnabledUsesSetting) {
    Settings s;
    s.fovEnabled = true;
    s.fovScale = 1.3f;
    CHECK(FovScaleFor(s, 1.0f) == 1.3f);
}

TEST(Movies, AttractSkippedOnlyWhenEnabled) {
    Settings s;
    s.noAttractVideo = false;
    CHECK(!ShouldSkipMovie("attract.vp6", s));
    s.noAttractVideo = true;
    CHECK(ShouldSkipMovie("attract.vp6", s));
    CHECK(ShouldSkipMovie("attract_eu.vp6", s));
    CHECK(ShouldSkipMovie("ATTRACT.VP6", s));
}

TEST(Movies, PreviouslyNeverSkipped) {
    Settings s;
    s.noAttractVideo = true;
    s.skipIntro = true;
    CHECK(!ShouldSkipMovie("previously.vp6", s));
}

TEST(Movies, NullOrEmptyNeverSkipped) {
    Settings s;
    s.noAttractVideo = true;
    s.skipIntro = true;
    CHECK(!ShouldSkipMovie(nullptr, s));
    CHECK(!ShouldSkipMovie("", s));
}

// Bytes of deadspace3.exe 0x51F8FE..0x51F918: send iMsgUIStartCompanyLogos, release, arm 9 s timer.
static const uint8_t kLogoCode[] = {
    0xE8, 0x5D, 0xE5, 0x55, 0x00,                    // call  send company-logo message
    0x8D, 0x45, 0xF8, 0x50, 0xE8, 0xA4, 0xDB, 0x55, 0x00,  // lea/push/call release
    0xD9, 0x05, 0x08, 0x42, 0xD4, 0x00,              // fld   [9.0f]
    0x83, 0xC4, 0x14, 0xD9, 0x5F, 0x10};             // add esp,14; fstp [edi+10]

TEST(Logos, SendRemovedAndTimerZeroed) {
    uint8_t code[sizeof(kLogoCode)];
    memcpy(code, kLogoCode, sizeof(code));
    CHECK(tp::logic::PatchStartupLogos(reinterpret_cast<uintptr_t>(code + 14)));
    const uint8_t expectedCall[] = {0x90, 0x90, 0x90, 0x90, 0x90};
    const uint8_t expectedFld[] = {0xD9, 0xEE, 0x90, 0x90, 0x90, 0x90};  // fldz
    CHECK(memcmp(code, expectedCall, 5) == 0);
    CHECK(memcmp(code + 5, kLogoCode + 5, 9) == 0);
    CHECK(memcmp(code + 14, expectedFld, 6) == 0);
    CHECK(memcmp(code + 20, kLogoCode + 20, 6) == 0);
}

TEST(Logos, UnexpectedCodeLeftAlone) {
    uint8_t code[sizeof(kLogoCode)];
    memcpy(code, kLogoCode, sizeof(code));
    code[0] = 0x90;  // not a call any more
    CHECK(!tp::logic::PatchStartupLogos(reinterpret_cast<uintptr_t>(code + 14)));
    CHECK(memcmp(code + 1, kLogoCode + 1, sizeof(code) - 1) == 0);
}

using tp::logic::TargetFps;

TEST(FrameLimit, AutoFollowsMonitorWithoutVSync) {
    Settings s;
    s.frameLimit = 0;
    CHECK(TargetFps(s, 280, false) == 280);
    CHECK(TargetFps(s, 0, false) == 0);    // monitor rate unknown: no limit
    CHECK(TargetFps(s, 280, true) == 0);   // V-Sync already paces at the monitor rate
}

TEST(FrameLimit, CustomAndOff) {
    Settings s;
    s.frameLimit = 141;
    CHECK(TargetFps(s, 280, false) == 141);
    CHECK(TargetFps(s, 280, true) == 141);  // below the refresh rate: still applies
    s.frameLimit = -1;
    CHECK(TargetFps(s, 280, false) == 0);
}

using tp::logic::NextDeadline;

TEST(FrameLimit, DeadlinesKeepCadence) {
    // period 10: on time -> wait until the deadline, next one 10 later
    CHECK(NextDeadline(100, 95, 10).wait == 100);
    CHECK(NextDeadline(100, 95, 10).next == 110);
    // a little late: no wait, cadence kept
    CHECK(NextDeadline(100, 104, 10).wait == 100);
    CHECK(NextDeadline(100, 104, 10).next == 110);
    // more than one period late (loading, hitch): restart from now instead of rushing
    CHECK(NextDeadline(100, 125, 10).wait == 125);
    CHECK(NextDeadline(100, 125, 10).next == 135);
}

using tp::logic::IsMouseDevice;
using tp::logic::RawMouseRate;

TEST(RawMouse, RateCancelsTheCameraFrameScale) {
    // The camera turns by rate x (frameTime x 30): the result must be the stick value itself.
    float x = 9, y = 9;
    CHECK(RawMouseRate(0.064f, -0.032f, 0.004f, x, y));
    CHECK(x * 0.004f * 30 > 0.0639f && x * 0.004f * 30 < 0.0641f);
    CHECK(y * 0.004f * 30 < -0.0319f && y * 0.004f * 30 > -0.0321f);
}

TEST(RawMouse, StillMouseGivesZero) {
    float x = 1, y = 1;
    CHECK(RawMouseRate(0, 0, 0.004f, x, y));
    CHECK(x == 0 && y == 0);
}

TEST(RawMouse, NoFrameTimeKeepsGameValues) {
    float x = 0.5f, y = 0.25f;
    CHECK(!RawMouseRate(0.064f, 0.064f, 0.0f, x, y));
    CHECK(!RawMouseRate(0.064f, 0.064f, -1.0f, x, y));
    CHECK(x == 0.5f && y == 0.25f);
}

TEST(RawMouse, OnlyTheMouseDevice) {
    CHECK(IsMouseDevice(0x12));
    CHECK(!IsMouseDevice(0x10));
    CHECK(!IsMouseDevice(0));
}

TEST(RawMouse, OnByDefault) {
    CHECK(Settings{}.rawMouse);
}
