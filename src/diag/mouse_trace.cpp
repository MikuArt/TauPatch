#include "diag/mouse_trace.h"

#include "core/game_module.h"
#include "core/log.h"

#include <windows.h>
#include <tlhelp32.h>

#include <safetyhook.hpp>

#include <atomic>

namespace tp::diag {
namespace {
// 00A94466, in the input manager: each device's pad state is merged into one combined pad
// state with `push [ebp-2C] (dst); push ecx (src); call merge`. The combined state is what
// gameplay reads; its right stick X (dst+8) carries the mouse X.
constexpr const char* kPattern = "8B 45 D4 50 51 E8 ?? ?? ?? ?? 83 C4 08 43 83 C7 44 83 FB 10";
constexpr uintptr_t kStoreOffset = 5;

safetyhook::MidHook g_hook;
std::atomic<uintptr_t> g_watched{0};
std::atomic<bool> g_armed{false};

constexpr int kMaxHits = 64;
std::atomic<uintptr_t> g_hitAddr[kMaxHits];
std::atomic<unsigned> g_hitCount[kMaxHits];
std::atomic<int> g_hitUsed{0};
int g_hitReported = 0;

LONG CALLBACK OnException(EXCEPTION_POINTERS* ep) {
    if (ep->ExceptionRecord->ExceptionCode != EXCEPTION_SINGLE_STEP) return EXCEPTION_CONTINUE_SEARCH;
    auto* c = ep->ContextRecord;
    if (!(c->Dr6 & 1)) return EXCEPTION_CONTINUE_SEARCH;
    c->Dr6 = 0;
    uintptr_t eip = c->Eip;  // instruction after the one that touched the value
    int used = g_hitUsed.load();
    for (int i = 0; i < used; ++i)
        if (g_hitAddr[i] == eip) {
            ++g_hitCount[i];
            return EXCEPTION_CONTINUE_EXECUTION;
        }
    int slot = g_hitUsed.fetch_add(1);
    if (slot < kMaxHits) {
        g_hitAddr[slot] = eip;
        g_hitCount[slot] = 1;
    } else {
        g_hitUsed = kMaxHits;
    }
    return EXCEPTION_CONTINUE_EXECUTION;
}

DWORD WINAPI ArmAllThreads(LPVOID) {
    uintptr_t addr = g_watched;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    THREADENTRY32 te{sizeof(te)};
    int armed = 0;
    for (BOOL ok = Thread32First(snap, &te); ok; ok = Thread32Next(snap, &te)) {
        if (te.th32OwnerProcessID != GetCurrentProcessId() || te.th32ThreadID == GetCurrentThreadId())
            continue;
        HANDLE t = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_SET_CONTEXT, FALSE,
                              te.th32ThreadID);
        if (!t) continue;
        if (SuspendThread(t) != static_cast<DWORD>(-1)) {
            CONTEXT c{};
            c.ContextFlags = CONTEXT_DEBUG_REGISTERS;
            if (GetThreadContext(t, &c)) {
                c.Dr0 = addr;
                c.Dr7 = (c.Dr7 & ~0xF0003ul) | 1ul | (3ul << 16) | (3ul << 18);  // L0, read/write, 4 bytes
                if (SetThreadContext(t, &c)) ++armed;
            }
            ResumeThread(t);
        }
        CloseHandle(t);
    }
    CloseHandle(snap);
    log::Info("diag: combined right stick X at %08X watched on %d threads", static_cast<unsigned>(addr), armed);
    return 0;
}

void OnMouseStore(safetyhook::Context& ctx) {
    if (g_armed.exchange(true)) return;
    g_watched = *reinterpret_cast<uintptr_t*>(ctx.esp + 4) + 8;
    if (HANDLE t = CreateThread(nullptr, 0, &ArmAllThreads, nullptr, 0, nullptr)) CloseHandle(t);
}
}

void InstallMouseTrace() {
    auto at = game::Find(kPattern);
    if (!at) {
        log::Warn("diag: mouse read code not found");
        return;
    }
    AddVectoredExceptionHandler(1, &OnException);
    if (auto h = safetyhook::MidHook::create(reinterpret_cast<void*>(*at + kStoreOffset), &OnMouseStore))
        g_hook = std::move(*h);
    log::Info("diag: mouse trace %s", g_hook ? "ready" : "NOT installed");
}

void ReportMouseTrace() {
    int used = std::min(g_hitUsed.load(), kMaxHits);
    for (int i = 0; i < used; ++i) {
        if (i < g_hitReported && g_hitCount[i] == 0) continue;
        log::Info("diag: mouse X touched before %08X (%u times)", static_cast<unsigned>(g_hitAddr[i].load()),
                  g_hitCount[i].exchange(0));
    }
    g_hitReported = used;
}
}
