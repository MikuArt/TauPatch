#include "test.h"

#include "fixes/logic.h"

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
