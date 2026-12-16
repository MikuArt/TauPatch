#include "core/mem.h"

#include <windows.h>

#include <cstring>

namespace tp::mem {
bool Write(uintptr_t at, const void* bytes, size_t size) {
    auto dst = reinterpret_cast<void*>(at);
    DWORD old;
    if (!VirtualProtect(dst, size, PAGE_EXECUTE_READWRITE, &old)) return false;
    std::memcpy(dst, bytes, size);
    VirtualProtect(dst, size, old, &old);
    FlushInstructionCache(GetCurrentProcess(), dst, size);
    return true;
}
}
