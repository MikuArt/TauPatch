#pragma once

namespace tp::render {
// Hooks the exe's d3d9.dll!Direct3DCreate9 import, then CreateDevice, Present, Reset
// and the device window procedure, to draw the TauPatch menu. Call once at startup.
void InstallD3D9Hook();
}
