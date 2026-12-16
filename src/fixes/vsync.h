#pragma once
#include <d3d9.h>

// Fix V-Sync (FixVSync): the game's own V-Sync waits in a loop that holds it at 30 fps on high
// refresh monitors. TauPatch keeps that flag off and gives D3D9 real V-Sync instead, so the game
// runs at the monitor refresh rate.
namespace tp::fixes::vsync {
// True when the player turned V-Sync on in the game and TauPatch provides it.
bool Active();
// Called by the D3D9 hooks before CreateDevice / Reset.
void AdjustPresentParams(D3DPRESENT_PARAMETERS* params);
}
