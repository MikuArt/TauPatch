#include "test.h"

#include "core/fps_meter.h"

using tp::FpsMeter;

TEST(Fps, NoReportBeforeWindow) {
    FpsMeter m(10.0);
    FpsMeter::Report r;
    m.OnFrame(0.0);
    m.OnFrame(5.0);
    CHECK(!m.TakeReport(r));
}

TEST(Fps, SteadyFramesGiveExactRate) {
    FpsMeter m(1.0);
    FpsMeter::Report r;
    for (int i = 0; i <= 100; ++i) m.OnFrame(i * 0.01);  // 100 frames of 10 ms
    CHECK(m.TakeReport(r));
    CHECK(r.frames == 100);
    CHECK(r.avgFps > 99.0 && r.avgFps < 101.0);
    CHECK(r.worstMs > 9.9 && r.worstMs < 10.1);
}

TEST(Fps, WorstFrameTrackedAndWindowRestarts) {
    FpsMeter m(1.0);
    FpsMeter::Report r;
    double t = 0.0;
    m.OnFrame(t);
    for (int i = 0; i < 50; ++i) m.OnFrame(t += 0.01);
    m.OnFrame(t += 0.1);  // one 100 ms hitch
    while (!m.TakeReport(r)) m.OnFrame(t += 0.01);
    CHECK(r.worstMs > 99.0 && r.worstMs < 101.0);
    m.OnFrame(t += 0.01);
    FpsMeter::Report again;
    CHECK(!m.TakeReport(again));  // a new window starts after a report
}
