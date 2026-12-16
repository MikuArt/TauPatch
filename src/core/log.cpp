#include "core/log.h"

#include <windows.h>

#include <cstdarg>
#include <cstdio>
#include <mutex>

namespace tp::log {
namespace {
std::mutex g_mutex;
FILE* g_file = nullptr;

void Write(const char* level, const char* fmt, va_list args) {
    char text[2048];
    vsnprintf(text, sizeof(text), fmt, args);

    SYSTEMTIME t;
    GetLocalTime(&t);
    char line[2200];
    snprintf(line, sizeof(line), "[%02u:%02u:%02u.%03u] [%s] %s\n", t.wHour, t.wMinute,
             t.wSecond, t.wMilliseconds, level, text);

    std::lock_guard lock(g_mutex);
    if (g_file) {
        fputs(line, g_file);
        fflush(g_file);
    } else {
        OutputDebugStringA("TauPatch: ");
        OutputDebugStringA(line);
    }
}
}

bool Open(const std::wstring& path) {
    std::lock_guard lock(g_mutex);
    if (g_file) fclose(g_file);
    g_file = _wfsopen(path.c_str(), L"w", _SH_DENYWR);
    return g_file != nullptr;
}

void Close() {
    std::lock_guard lock(g_mutex);
    if (g_file) fclose(g_file);
    g_file = nullptr;
}

#define TP_LOG_FN(name, level)          \
    void name(const char* fmt, ...) {   \
        va_list args;                   \
        va_start(args, fmt);            \
        Write(level, fmt, args);        \
        va_end(args);                   \
    }
TP_LOG_FN(Info, "INFO")
TP_LOG_FN(Warn, "WARN")
TP_LOG_FN(Error, "ERROR")
}
