#pragma once

namespace tp {
// Measures frame rate over fixed windows of wall time. Not thread-safe: call from one thread.
class FpsMeter {
public:
    struct Report {
        int frames = 0;
        double avgFps = 0;
        double worstMs = 0;  // longest frame of the window
    };

    explicit FpsMeter(double windowSeconds) : window_(windowSeconds) {}
    // Call once per presented frame with a monotonic time in seconds.
    void OnFrame(double nowSeconds);
    // True once per finished window, filling `out`.
    bool TakeReport(Report& out);
    // Frame rate of the last finished window (0 before the first).
    double LastFps() const { return last_.avgFps; }

private:
    double window_;
    bool started_ = false;
    double windowStart_ = 0, previous_ = 0, worst_ = 0;
    int frames_ = 0;
    bool ready_ = false;
    Report last_;
};
}
