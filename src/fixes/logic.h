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
}
