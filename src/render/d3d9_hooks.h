#pragma once

namespace tp::render {
// Hooks the exe's d3d9.dll!Direct3DCreate9 import, then CreateDevice, Present, Reset
// and the device window procedure, to draw the TauPatch menu. Call once at startup.
void InstallD3D9Hook();
// Average frame rate over the last finished 10 s window (0 until the first).
float CurrentFps();
// Refresh rate of the monitor showing the game (0 until the device exists).
int CurrentMonitorHz();
// Height in pixels of the game's back buffer (0 until the device exists). Any thread.
int CurrentScreenHeight();
}
