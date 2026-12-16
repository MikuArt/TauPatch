#pragma once

// Temporary diagnostic: finds where the game waits (Sleep / SleepEx / WaitForSingleObject), to
// locate its 30 fps frame cap. Grouped by the game code address that called the wait.
namespace tp::diag {
void InstallWaitProbe();
// Logs the callers that waited longest since the previous call, then resets. Any thread.
void ReportWaits();
}
