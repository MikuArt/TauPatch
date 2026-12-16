#include "diag/waits.h"

#include "core/iat.h"
#include "core/log.h"

#include <windows.h>
#include <intrin.h>

#include <algorithm>
#include <mutex>
#include <unordered_map>
#include <vector>

namespace tp::diag {
namespace {
struct Stat {
    unsigned calls = 0;
    double ms = 0;
    DWORD requestedMs = 0;  // last requested timeout
    DWORD thread = 0;
};

std::mutex g_mutex;
std::unordered_map<uintptr_t, Stat> g_stats;
double g_msPerTick = 0;

using SleepFn = void(WINAPI*)(DWORD);
using SleepExFn = DWORD(WINAPI*)(DWORD, BOOL);
using WaitFn = DWORD(WINAPI*)(HANDLE, DWORD);
SleepFn g_sleep = nullptr;
SleepExFn g_sleepEx = nullptr;
WaitFn g_wait = nullptr;

double NowMs() {
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return t.QuadPart * g_msPerTick;
}

void Record(uintptr_t caller, DWORD requested, double ms) {
    std::lock_guard lock(g_mutex);
    auto& s = g_stats[caller];
    ++s.calls;
    s.ms += ms;
    s.requestedMs = requested;
    s.thread = GetCurrentThreadId();
}

void WINAPI HookSleep(DWORD ms) {
    auto caller = reinterpret_cast<uintptr_t>(_ReturnAddress());
    double t = NowMs();
    g_sleep(ms);
    Record(caller, ms, NowMs() - t);
}

DWORD WINAPI HookSleepEx(DWORD ms, BOOL alertable) {
    auto caller = reinterpret_cast<uintptr_t>(_ReturnAddress());
    double t = NowMs();
    DWORD r = g_sleepEx(ms, alertable);
    Record(caller, ms, NowMs() - t);
    return r;
}

DWORD WINAPI HookWait(HANDLE h, DWORD ms) {
    auto caller = reinterpret_cast<uintptr_t>(_ReturnAddress());
    double t = NowMs();
    DWORD r = g_wait(h, ms);
    Record(caller, ms, NowMs() - t);
    return r;
}
}

void InstallWaitProbe() {
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    g_msPerTick = 1000.0 / static_cast<double>(f.QuadPart);
    g_sleep = reinterpret_cast<SleepFn>(iat::Patch("KERNEL32.dll", "Sleep", reinterpret_cast<void*>(&HookSleep)));
    g_sleepEx = reinterpret_cast<SleepExFn>(iat::Patch("KERNEL32.dll", "SleepEx", reinterpret_cast<void*>(&HookSleepEx)));
    g_wait = reinterpret_cast<WaitFn>(iat::Patch("KERNEL32.dll", "WaitForSingleObject", reinterpret_cast<void*>(&HookWait)));
    log::Info("diag: wait probe %s", g_sleep && g_sleepEx && g_wait ? "installed" : "PARTIAL");
}

void ReportWaits() {
    std::vector<std::pair<uintptr_t, Stat>> top;
    {
        std::lock_guard lock(g_mutex);
        top.assign(g_stats.begin(), g_stats.end());
        g_stats.clear();
    }
    std::sort(top.begin(), top.end(), [](auto& a, auto& b) { return a.second.ms > b.second.ms; });
    if (top.size() > 8) top.resize(8);
    for (auto& [caller, s] : top)
        log::Info("diag: wait from %08X thread %lu: %u calls, %.0f ms total, timeout %lu",
                  static_cast<unsigned>(caller), s.thread, s.calls, s.ms, s.requestedMs);
}
}
