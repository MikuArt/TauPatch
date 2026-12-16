#pragma once
#include "core/settings.h"

// Pure decisions of the fixes, kept apart from the hooks so they can be tested.
namespace tp::logic {
// FOV scale the game applies to its cameras: ours when the override is on, else the game's own
// (Window.FOVScale from system.txt).
float FovScaleFor(const Settings& s, float gameValue);

// Whether a movie the game is about to open should be skipped (name as the game passes it,
// e.g. "attract.vp6"). Case-insensitive. Null/empty: never.
bool ShouldSkipMovie(const char* name, const Settings& s);
}
