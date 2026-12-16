#pragma once

// What the DirectInput hooks do to the game's input while the TauPatch menu is open.
namespace tp::input {
// GetDeviceState result: zero the whole buffer (no key/button down, no motion).
void BlockState(void* data, unsigned long size);
// GetDeviceData result: report zero buffered events. Null is ignored.
void BlockData(unsigned long* inOut);
}
