#pragma once
#include <string>

// TauPatch.log: one line per event, flushed immediately, thread-safe.
// Before Open() succeeds (or if it fails) lines go to OutputDebugStringA.
namespace tp::log {
bool Open(const std::wstring& path);
void Info(const char* fmt, ...);
void Warn(const char* fmt, ...);
void Error(const char* fmt, ...);
void Close();
}
