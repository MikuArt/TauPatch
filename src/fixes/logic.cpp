#include "fixes/logic.h"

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
    // Intro logo movie names are added here once identified from TauPatch.log.
    return false;
}
}
