#pragma once
#include <cstdint>

namespace tp::fixes {
// GetTickCount64 of the main menu screen's last per-frame update, 0 if never seen.
// Any thread.
uint64_t LastMainMenuTick();
}
