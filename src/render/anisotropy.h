#pragma once
#include <d3d9.h>

// Forced anisotropic filtering: where the game samples an ordinary texture with linear
// filtering, TauPatch asks for anisotropic filtering instead, at the level set in the menu.
// Render targets and depth textures (shadow maps, post effects) keep the game's filter.
namespace tp::render::anisotropy {
// Hooks SetTexture and SetSamplerState of the device's class. Render thread, once.
void Install(IDirect3DDevice9* device);
// Render thread, every frame: follows the menu setting (changes show as the game resets
// its samplers, within a frame or so).
void OnFrame();
// After a successful device Reset: the device is back to its default sampler state.
void OnReset();
// The level in use (0 = off), for the menu.
int ActiveLevel();
}
