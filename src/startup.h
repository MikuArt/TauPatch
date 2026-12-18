#pragma once

namespace tp {
// Runs TauPatch's startup once (log, settings, fixes, menu hooks). Normally done just before
// the game's code starts; `late` is the fallback when that could not be hooked.
void EnsureStarted(bool late);
}
