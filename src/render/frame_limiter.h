#pragma once

namespace tp::render {
// Holds the frame rate at `fps` (0 = no limit). Call once per frame, after Present, from the
// render thread. Sleeps on a high-resolution timer, then spins the last fraction of a millisecond.
void LimitFrameRate(int fps);
}
