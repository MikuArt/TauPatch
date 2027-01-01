#include "test.h"

#include "core/settings.h"

#include <cmath>
#include <fstream>

using tp::LoadSettings;
using tp::SaveSettings;
using tp::Settings;

static void WriteFile(const std::filesystem::path& p, const char* text) {
    std::ofstream(p, std::ios::binary) << text;
}

static bool SameAsDefaults(const Settings& s) {
    Settings d;
    return s.menuKey == d.menuKey && s.skipIntro == d.skipIntro &&
           s.noAttractVideo == d.noAttractVideo && s.fovEnabled == d.fovEnabled &&
           s.fovScale == d.fovScale;
}

TEST(Settings, MissingFileKeepsDefaults) {
    auto path = TempFile("missing.ini");
    Settings s;
    CHECK(!LoadSettings(path.wstring(), s));
    CHECK(SameAsDefaults(s));
}

TEST(Settings, RoundTrip) {
    auto path = TempFile("roundtrip.ini");
    Settings in;
    in.menuKey = 113;
    in.skipIntro = false;
    in.noAttractVideo = true;
    in.fovEnabled = true;
    in.fovScale = 1.25f;
    CHECK(SaveSettings(path.wstring(), in));
    Settings out;
    CHECK(LoadSettings(path.wstring(), out));
    CHECK(out.menuKey == 113);
    CHECK(out.skipIntro == false);
    CHECK(out.noAttractVideo == true);
    CHECK(out.fovEnabled == true);
    CHECK(std::fabs(out.fovScale - 1.25f) < 0.001f);
}

TEST(Settings, BadValuesFallBack) {
    auto path = TempFile("bad.ini");
    WriteFile(path, "[Display]\nFOVScale = abc\nFOVEnabled = maybe\n");
    Settings s;
    CHECK(LoadSettings(path.wstring(), s));
    CHECK(s.fovScale == 1.0f);
    CHECK(s.fovEnabled == false);
}

TEST(Settings, OutOfRangeClamped) {
    auto path = TempFile("range.ini");
    WriteFile(path, "[Display]\nFOVScale = 9\n");
    Settings s;
    LoadSettings(path.wstring(), s);
    CHECK(s.fovScale == 2.0f);
    WriteFile(path, "[Display]\nFOVScale = 0.1\n");
    Settings t;
    LoadSettings(path.wstring(), t);
    CHECK(t.fovScale == 0.5f);
}

TEST(Settings, BoolsAcceptWordsAnyCase) {
    auto path = TempFile("bools.ini");
    WriteFile(path, "[General]\nSkipIntro = FALSE\nNoAttractVideo = True\n");
    Settings s;
    LoadSettings(path.wstring(), s);
    CHECK(s.skipIntro == false);
    CHECK(s.noAttractVideo == true);
}

TEST(Settings, UnknownKeysPreserved) {
    auto path = TempFile("unknown.ini");
    WriteFile(path, "[Custom]\nFoo = bar\n");
    Settings s;
    LoadSettings(path.wstring(), s);
    CHECK(SaveSettings(path.wstring(), s));
    auto text = ReadAll(path);
    CHECK(text.find("Foo = bar") != std::string::npos);
    CHECK(text.find("FOVScale") != std::string::npos);
}

TEST(Settings, SaveToUnwritablePathReturnsFalse) {
    Settings s;
    CHECK(!SaveSettings(L"Z:\\does\\not\\exist\\TauPatch.ini", s));
}

TEST(Settings, FrameRateDefaultsAndRoundTrip) {
    Settings d;
    CHECK(d.fixVSync);
    CHECK(d.frameLimit == 0);  // auto: monitor refresh rate
    auto path = TempFile("framerate.ini");
    Settings in;
    in.fixVSync = false;
    in.frameLimit = 144;
    CHECK(SaveSettings(path.wstring(), in));
    Settings out;
    CHECK(LoadSettings(path.wstring(), out));
    CHECK(!out.fixVSync);
    CHECK(out.frameLimit == 144);
}

TEST(Settings, FrameLimitRange) {
    auto path = TempFile("framelimit.ini");
    Settings s;
    WriteFile(path, "[FrameRate]\nFrameLimit = 5\n");
    CHECK(LoadSettings(path.wstring(), s));
    CHECK(s.frameLimit == tp::kFrameLimitMin);
    WriteFile(path, "[FrameRate]\nFrameLimit = 99999\n");
    CHECK(LoadSettings(path.wstring(), s));
    CHECK(s.frameLimit == tp::kFrameLimitMax);
    WriteFile(path, "[FrameRate]\nFrameLimit = -7\n");
    CHECK(LoadSettings(path.wstring(), s));
    CHECK(s.frameLimit == -1);  // any negative: no limit
}

TEST(Settings, AnisotropyRoundedToAValidLevel) {
    auto path = TempFile("aniso.ini");
    WriteFile(path, "[Display]\nAnisotropy=99\n");
    Settings s;
    CHECK(LoadSettings(path.wstring(), s));
    CHECK(s.anisotropy == 16);
    WriteFile(path, "[Display]\nAnisotropy=5\n");
    CHECK(LoadSettings(path.wstring(), s));
    CHECK(s.anisotropy == 4);
    WriteFile(path, "[Display]\nAnisotropy=1\n");
    CHECK(LoadSettings(path.wstring(), s));
    CHECK(s.anisotropy == 0);
}

TEST(Settings, SubtitleScaleClamped) {
    auto path = TempFile("subs.ini");
    WriteFile(path, "[Display]\nSubtitleScale=9\n");
    Settings s;
    CHECK(LoadSettings(path.wstring(), s));
    CHECK(s.subtitleScale == tp::kSubtitleScaleMax);
    WriteFile(path, "[Display]\nSubtitleScale=0.1\n");
    CHECK(LoadSettings(path.wstring(), s));
    CHECK(s.subtitleScale == tp::kSubtitleScaleMin);
}

TEST(Settings, CameraShakeKeptByDefaultAndSaved) {
    CHECK(Settings{}.noCameraShake == false);  // changes how the game feels: off by default
    auto path = TempFile("shake.ini");
    Settings in;
    in.noCameraShake = true;
    CHECK(SaveSettings(path.wstring(), in));
    Settings out;
    CHECK(LoadSettings(path.wstring(), out));
    CHECK(out.noCameraShake == true);
}

TEST(Settings, DoorBuzzFixOnByDefaultAndSaved) {
    CHECK(Settings{}.fixDoorBuzz == true);  // a bug fix: on by default
    auto path = TempFile("buzz.ini");
    Settings in;
    in.fixDoorBuzz = false;
    CHECK(SaveSettings(path.wstring(), in));
    Settings out;
    CHECK(LoadSettings(path.wstring(), out));
    CHECK(out.fixDoorBuzz == false);
}

TEST(Settings, MouseSmoothingOffByDefaultClampedAndSaved) {
    CHECK(Settings{}.mouseSmoothing == 0);
    auto path = TempFile("smoothing.ini");
    Settings s;
    s.mouseSmoothing = 4;
    CHECK(SaveSettings(path.wstring(), s));
    Settings loaded;
    CHECK(LoadSettings(path.wstring(), loaded));
    CHECK(loaded.mouseSmoothing == 4);
    WriteFile(path, "[Mouse]\nSmoothing=500\n");
    CHECK(LoadSettings(path.wstring(), loaded));
    CHECK(loaded.mouseSmoothing == tp::kMouseSmoothingMax);
    WriteFile(path, "[Mouse]\nSmoothing=-3\n");
    CHECK(LoadSettings(path.wstring(), loaded));
    CHECK(loaded.mouseSmoothing == 0);
}
