#include "test.h"

#include "fixes/logic.h"

#include <cstdint>
#include <cstring>

using tp::Settings;
using tp::logic::FovScaleFor;
using tp::logic::ShouldSkipMovie;
using tp::logic::DoorBuzzFilter;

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

using tp::logic::MousePitchSpeed;

// Values read live from the chase camera: yaw 0.0611 x 2.15, pitch 0.0436 x 1, frame factor 0.12.
TEST(MousePitch, SameSpeedAsYaw) {
    float speed = MousePitchSpeed(true, 0.0436f * 0.12f, 0.0611f, 2.15f, 0.12f);
    float yaw = 0.0611f * 0.12f * 2.15f;
    CHECK(speed > yaw * 0.9999f && speed < yaw * 1.0001f);
}

TEST(MousePitch, OffKeepsTheGameSpeed) {
    CHECK(MousePitchSpeed(false, 0.0052f, 0.0611f, 2.15f, 0.12f) == 0.0052f);
}

TEST(MousePitch, BadValuesKeepTheGameSpeed) {
    CHECK(MousePitchSpeed(true, 0.0052f, 0.0f, 2.15f, 0.12f) == 0.0052f);
    CHECK(MousePitchSpeed(true, 0.0052f, 0.0611f, -1.0f, 0.12f) == 0.0052f);
    CHECK(MousePitchSpeed(true, 0.0052f, 0.0611f, 2.15f, 0.0f) == 0.0052f);
    CHECK(MousePitchSpeed(true, 0.0052f, 5.0f, 2.15f, 0.12f) == 0.0052f);  // not a turn rate
}

TEST(MousePitch, OnByDefault) {
    CHECK(Settings{}.mouseEqualAxes);
}

using tp::logic::IsSolverStiffness;
using tp::logic::ScaledStiffness;
using tp::logic::SolverTauScale;

namespace {
bool Near(float a, float b) { return a > b - 1e-4f && a < b + 1e-4f; }
// The game's solver info as read live: one, tau 0.6, damping 1, friction tau 0.3, then the
// derived values setTauAndDamping keeps (offsets in floats from the start of hkpSolverInfo).
void GameSolver(float (&s)[24]) {
    std::memset(s, 0, sizeof(s));
    s[0] = 1; s[1] = 0.6f; s[2] = 1; s[3] = 0.3f;
    for (int i = 0; i < 4; i++) { s[12 + i] = 0.6f; s[16 + i] = 1 / 0.6f; }
    s[20] = 1 / 0.6f; s[21] = 0.6f; s[22] = 1 / 0.3f; s[23] = 0.3f;
}
}

TEST(Physics, ThirtyFpsStepKeepsTheGameStiffness) {
    CHECK(Near(SolverTauScale(1 / 30.0f), 1));
}

TEST(Physics, HighFpsStepCorrectsAtTheThirtyFpsSpeed) {
    CHECK(Near(SolverTauScale(1 / 280.0f), 30 / 280.0f));
}

TEST(Physics, LowFpsStepIsNeverStiffer) {
    CHECK(SolverTauScale(1 / 15.0f) == 1);
}

TEST(Physics, NoStepTimeKeepsTheGameStiffness) {
    CHECK(SolverTauScale(0) == 1);
    CHECK(SolverTauScale(-0.01f) == 1);
}

TEST(Physics, UnscaledMatchesTheGameSolver) {
    float s[24];
    GameSolver(s);
    auto k = ScaledStiffness(0.6f, 0.3f, 1, 1);
    CHECK(k.tau == s[1] && k.frictionTau == s[3]);
    CHECK(Near(k.integrateVelocityFactor, s[12]) && Near(k.invIntegrateVelocityFactor, s[16]));
    CHECK(Near(k.dampDivTau, s[20]) && Near(k.tauDivDamp, s[21]));
    CHECK(Near(k.dampDivFrictionTau, s[22]) && Near(k.frictionTauDivDamp, s[23]));
}

TEST(Physics, ScaledKeepsTheDerivedValuesConsistent) {
    auto k = ScaledStiffness(0.6f, 0.3f, 1, 0.1f);
    CHECK(Near(k.tau, 0.06f) && Near(k.frictionTau, 0.03f));
    CHECK(Near(k.integrateVelocityFactor, 0.06f) && Near(k.invIntegrateVelocityFactor, 1 / 0.06f));
    CHECK(Near(k.dampDivTau, 1 / 0.06f) && Near(k.tauDivDamp, 0.06f));
    CHECK(Near(k.dampDivFrictionTau, 1 / 0.03f) && Near(k.frictionTauDivDamp, 0.03f));
}

TEST(Physics, RecognisesTheGameSolver) {
    float s[24];
    GameSolver(s);
    CHECK(IsSolverStiffness(s));
}

TEST(Physics, RejectsOtherData) {
    float s[24];
    GameSolver(s);
    s[16] = 2;  // inverse factor no longer matches tau
    CHECK(!IsSolverStiffness(s));
    GameSolver(s);
    s[1] = 0;
    CHECK(!IsSolverStiffness(s));
    float zero[24] = {};
    CHECK(!IsSolverStiffness(zero));
}

TEST(Physics, OnByDefault) {
    CHECK(Settings{}.fixPhysics);
}

using tp::logic::FrameTime;

// Values read live at ~280 fps: the game had 1 ms where the frame took 2.5 ms.
TEST(FrameTime, PreciseTimeReplacesWholeMilliseconds) {
    CHECK(FrameTime(true, 0.001f, 0.0025f) == 0.0025f);
    CHECK(FrameTime(true, 0.004f, 0.00357f) == 0.00357f);
}

TEST(FrameTime, OffKeepsTheGameTime) {
    CHECK(FrameTime(false, 0.004f, 0.00357f) == 0.004f);
}

TEST(FrameTime, PausedOrOddValuesKeepTheGameTime) {
    CHECK(FrameTime(true, 0.0f, 0.00357f) == 0.0f);    // game paused this frame
    CHECK(FrameTime(true, 0.004f, 0.0f) == 0.004f);
    CHECK(FrameTime(true, 0.004f, -0.001f) == 0.004f);
    CHECK(FrameTime(true, 0.1f, 0.5f) == 0.1f);        // hitch: the game's own clamp stays
}

TEST(FrameTime, OnByDefault) {
    CHECK(Settings{}.preciseFrameTime);
}

using tp::logic::WatermarkVisible;

TEST(Watermark, ShownWhileTheMainMenuRuns) {
    Settings s;
    CHECK(WatermarkVisible(s, 1000, 1100));
}

TEST(Watermark, GoneShortlyAfterTheMainMenuStops) {
    Settings s;
    CHECK(!WatermarkVisible(s, 1000, 1300));
}

TEST(Watermark, NeverBeforeTheMainMenuRan) {
    Settings s;
    CHECK(!WatermarkVisible(s, 0, 100));
}

TEST(Watermark, OffWhenDisabled) {
    Settings s;
    s.showVersion = false;
    CHECK(!WatermarkVisible(s, 1000, 1100));
}

TEST(Watermark, OnByDefault) {
    CHECK(Settings{}.showVersion);
}

using tp::logic::AnisotropicFilter;
using tp::logic::AnisotropyLevel;

TEST(Anisotropy, LinearBecomesAnisotropicOnPlainTextures) {
    CHECK(AnisotropicFilter(2, true, 16) == 3);
}

TEST(Anisotropy, PointFilterLeftAlone) {
    CHECK(AnisotropicFilter(1, true, 16) == 1);
}

TEST(Anisotropy, RenderTargetsAndDepthLeftAlone) {
    CHECK(AnisotropicFilter(2, false, 16) == 2);
}

TEST(Anisotropy, OffLeavesTheGameFilter) {
    CHECK(AnisotropicFilter(2, true, 0) == 2);
}

TEST(Anisotropy, LevelLimitedByTheCard) {
    CHECK(AnisotropyLevel(16, 8) == 8);
    CHECK(AnisotropyLevel(16, 16) == 16);
    CHECK(AnisotropyLevel(8, 16) == 8);
}

TEST(Anisotropy, LevelOffWhenTheCardCannot) {
    CHECK(AnisotropyLevel(16, 1) == 0);
    CHECK(AnisotropyLevel(0, 16) == 0);
}

TEST(Anisotropy, SixteenByDefault) {
    CHECK(Settings{}.anisotropy == 16);
}


using tp::logic::SubtitleScale;

TEST(Subtitles, ScaledBySetting) {
    Settings s;
    s.subtitleFollowScreen = false;
    s.subtitleScale = 1.5f;
    CHECK(SubtitleScale(s, 0.64f, 1440) == 0.64f * 1.5f);
}

TEST(Subtitles, FollowScreenByDefault) {
    CHECK(Settings{}.subtitleScale == 1.0f);
    CHECK(Settings{}.subtitleFollowScreen);
}

TEST(Subtitles, FollowScreenScalesFrom720p) {
    Settings s;
    CHECK(SubtitleScale(s, 0.64f, 720) == 0.64f);
    CHECK(SubtitleScale(s, 0.64f, 1440) == 0.64f * 2.0f);
    CHECK(SubtitleScale(s, 0.64f, 1080) == 0.64f * 1.5f);
}

TEST(Subtitles, FollowScreenNeverShrinks) {
    Settings s;
    CHECK(SubtitleScale(s, 0.64f, 600) == 0.64f);
    CHECK(SubtitleScale(s, 0.64f, 0) == 0.64f);  // size unknown
}

TEST(Subtitles, FollowScreenAndSettingCombine) {
    Settings s;
    s.subtitleScale = 0.75f;
    CHECK(SubtitleScale(s, 0.64f, 1440) == 0.64f * 2.0f * 0.75f);
}

TEST(Subtitles, BadGameValueLeftAlone) {
    Settings s;
    s.subtitleScale = 2.0f;
    CHECK(SubtitleScale(s, 0.0f, 1440) == 0.0f);
    CHECK(SubtitleScale(s, -1.0f, 1440) == -1.0f);
    CHECK(SubtitleScale(s, 50.0f, 1440) == 50.0f);
}

// Door buzz: the sound 0xA22CA953 is re-created about 240 times a second and starts a voice
// about 30 times a second, always from the same source; those voices are the buzz.
namespace {
constexpr uint32_t kBuzz = 0xA22CA953;
constexpr uint32_t kBuzzSource = 0x100E045C;

// Feeds `count` buzz cycles 1 ms apart in time: instance added, then its voice 100 us later.
uint64_t FeedBuzz(DoorBuzzFilter& f, uint64_t now, int count) {
    for (int i = 0; i < count; i++, now += 1000) {
        f.OnInstanceAdded(kBuzz, now);
        f.OnVoiceStart(kBuzzSource, now + 100);
    }
    return now;
}
}

TEST(DoorBuzz, LearnsTheBuzzSourceThenMutesIt) {
    DoorBuzzFilter f;
    uint64_t now = 1'000'000;
    f.OnInstanceAdded(kBuzz, now);
    CHECK(f.OnVoiceStart(kBuzzSource, now + 100));   // not learnt yet, but right after a buzz add
    CHECK(!f.OnVoiceStart(kBuzzSource, now + 200));  // not learnt, no add just before: kept
    now = FeedBuzz(f, now + 1000, 2);                 // 3 in a row: learnt
    CHECK(f.OnVoiceStart(kBuzzSource, now));          // muted even with no add just before
}

TEST(DoorBuzz, SilentFromTheFirstVoice) {
    DoorBuzzFilter f;
    uint64_t now = 1'000'000;
    for (int i = 0; i < 5; i++, now += 1000) {        // loading a save next to a buzzing door
        f.OnInstanceAdded(kBuzz, now);
        CHECK(f.OnVoiceStart(kBuzzSource, now + 100));
    }
}

TEST(DoorBuzz, OtherSoundsAreNeverMuted) {
    DoorBuzzFilter f;
    uint64_t now = FeedBuzz(f, 1'000'000, 20);
    CHECK(!f.OnVoiceStart(0x12345678, now));          // another source
    f.OnInstanceAdded(kBuzz, now);
    CHECK(!f.OnVoiceStart(0x12345678, now + 100));    // once right after a buzz add: not enough
    for (int i = 0; i < 20; i++) {                    // a sound that is not the buzz
        f.OnInstanceAdded(0x11111111, now + i * 1000);
        CHECK(!f.OnVoiceStart(0x22222222, now + i * 1000 + 100));
    }
}

TEST(DoorBuzz, OnlyTheFirstVoiceAfterAnAddCounts) {
    DoorBuzzFilter f;
    uint64_t now = 1'000'000;
    for (int i = 0; i < 20; i++, now += 1000) {
        f.OnInstanceAdded(kBuzz, now);
        f.OnVoiceStart(kBuzzSource, now + 100);
        f.OnVoiceStart(0x33333333, now + 200);        // second voice after the same add
    }
    CHECK(f.OnVoiceStart(kBuzzSource, now));
    CHECK(!f.OnVoiceStart(0x33333333, now));
}

TEST(DoorBuzz, LateVoicesDoNotCount) {
    DoorBuzzFilter f;
    uint64_t now = 1'000'000;
    for (int i = 0; i < 20; i++, now += 10'000) {
        f.OnInstanceAdded(kBuzz, now);
        f.OnVoiceStart(0x44444444, now + 8000);       // 8 ms after: not caused by the add
    }
    CHECK(!f.OnVoiceStart(0x44444444, now));
}

TEST(DoorBuzz, KeepsTheSourceThroughAPause) {
    DoorBuzzFilter f;
    uint64_t now = FeedBuzz(f, 1'000'000, 20);
    now += 20'000'000;                                 // 20 s in the pause menu: no buzz add
    f.OnInstanceAdded(kBuzz, now);
    CHECK(f.OnVoiceStart(kBuzzSource, now + 100));    // muted from the first voice after it
}

TEST(DoorBuzz, FollowsANewSource) {
    DoorBuzzFilter f;
    uint64_t now = FeedBuzz(f, 1'000'000, 20);
    for (int i = 0; i < 3; i++, now += 1000) {        // the buzz now comes from elsewhere
        f.OnInstanceAdded(kBuzz, now);
        f.OnVoiceStart(0x55555555, now + 100);
    }
    CHECK(f.OnVoiceStart(0x55555555, now));
    CHECK(!f.OnVoiceStart(kBuzzSource, now));
}

TEST(DoorBuzz, OneOffVoicesBetweenBuzzVoicesAreNotLearnt) {
    DoorBuzzFilter f;
    uint64_t now = FeedBuzz(f, 1'000'000, 20);
    for (int i = 0; i < 30; i++, now += 3000) {       // now and then another voice wins the race
        f.OnInstanceAdded(kBuzz, now);
        f.OnVoiceStart(i % 3 == 0 ? 0x66666666 : kBuzzSource, now + 100);
    }
    CHECK(f.OnVoiceStart(kBuzzSource, now));
    CHECK(!f.OnVoiceStart(0x66666666, now));
}

TEST(DoorBuzz, ForgetsWhenTheBuzzStops) {
    DoorBuzzFilter f;
    uint64_t now = FeedBuzz(f, 1'000'000, 20);
    CHECK(f.OnVoiceStart(kBuzzSource, now));
    now += 61'000'000;                                 // a minute with no buzz add: area changed
    CHECK(!f.OnVoiceStart(kBuzzSource, now));         // the address may now be another sound
}

// Where the exe starts. The Steam / EA app exe starts in a small section added after the game
// (the store's protection), which unpacks .text before running the game; the tested exe starts
// in .text. RVAs from the two files.
TEST(ExeStart, InTheGameCodeForTheTestedExe) {
    CHECK(!tp::logic::StartsOutsideGameCode(0x782FF6, 0x1000, 0x91B000));
}

TEST(ExeStart, OutsideTheGameCodeForTheStoreExe) {
    CHECK(tp::logic::StartsOutsideGameCode(0x12D4830, 0x1000, 0x91A0B5));
    CHECK(tp::logic::StartsOutsideGameCode(0x1000, 0x1000, 0));  // no .text found
    CHECK(tp::logic::StartsOutsideGameCode(0x91C000, 0x1000, 0x91B000));  // just past the end
}
