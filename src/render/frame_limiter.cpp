// Pacing approach (high-resolution waitable timer, then a short spin that adapts to how late the
// timer wakes) after MarkerPatch's FixFrameLimiter (GPL-2.0, Wemino).
#include "render/frame_limiter.h"

#include "fixes/logic.h"

#include <windows.h>

#include <algorithm>

namespace tp::render {
namespace {
LARGE_INTEGER g_freq{};
HANDLE g_timer = nullptr;
int64_t g_deadline = 0;
int g_fps = 0;
double g_spinMs = 1.0;

int64_t Now() {
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return t.QuadPart;
}

void Init() {
    QueryPerformanceFrequency(&g_freq);
    g_timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                     TIMER_ALL_ACCESS);
}
}

void LimitFrameRate(int fps) {
    if (fps <= 0) {
        g_fps = 0;
        return;
    }
    if (!g_freq.QuadPart) Init();
    int64_t period = g_freq.QuadPart / fps;
    int64_t now = Now();
    if (fps != g_fps) {  // new target: start a fresh cadence
        g_fps = fps;
        g_deadline = now;
    }
    auto pacing = logic::NextDeadline(g_deadline, now, period);
    g_deadline = pacing.next;

    int64_t wake = pacing.wait - static_cast<int64_t>(g_spinMs * g_freq.QuadPart / 1000.0);
    if (g_timer && wake > now) {
        LARGE_INTEGER due;
        due.QuadPart = -(wake - now) * 10000000 / g_freq.QuadPart;  // 100 ns units, relative
        if (SetWaitableTimer(g_timer, &due, 0, nullptr, nullptr, FALSE)) {
            WaitForSingleObject(g_timer, INFINITE);
            now = Now();
            double lateMs = (now - wake) * 1000.0 / g_freq.QuadPart;
            g_spinMs = lateMs + 0.1 > g_spinMs ? std::min(lateMs + 0.1, 2.0)
                                               : std::max(g_spinMs - 0.002, 0.25);
        }
    }
    while (Now() < pacing.wait) YieldProcessor();
}
}
