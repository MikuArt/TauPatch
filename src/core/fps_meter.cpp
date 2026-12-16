#include "core/fps_meter.h"

namespace tp {
void FpsMeter::OnFrame(double now) {
    if (!started_) {
        started_ = true;
        windowStart_ = previous_ = now;
        return;
    }
    double dt = now - previous_;
    previous_ = now;
    if (dt > worst_) worst_ = dt;
    ++frames_;
    double elapsed = now - windowStart_;
    if (elapsed + 1e-9 < window_) return;
    last_ = {frames_, frames_ / elapsed, worst_ * 1000.0};
    ready_ = true;
    windowStart_ = now;
    frames_ = 0;
    worst_ = 0;
}

bool FpsMeter::TakeReport(Report& out) {
    if (!ready_) return false;
    ready_ = false;
    out = last_;
    return true;
}
}
