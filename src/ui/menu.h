#pragma once

namespace tp::ui {
bool IsMenuOpen();
void SetMenuOpen(bool open);  // any thread
// Render thread, every frame: saves pending settings (500 ms after the last change, or at once when closed).
void Tick();
// Builds the ImGui window. Render thread, between ImGui::NewFrame and ImGui::Render, only when open.
void Draw();
// "TauPatch x.y.z" and the menu key, bottom right. Render thread, inside an ImGui frame.
void DrawWatermark();
}
