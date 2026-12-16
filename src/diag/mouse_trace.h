#pragma once

// Temporary diagnostic: finds the game code that reads the mouse movement, with a hardware data
// breakpoint on the mouse X value the game stores after GetDeviceState.
namespace tp::diag {
void InstallMouseTrace();
// Logs code addresses that touched the watched value since the last call. Any thread.
void ReportMouseTrace();
}
