#pragma once
#include <cstddef>
#include <cstdint>

namespace tp::mem {
// Copies bytes over code or data at `at`, lifting page protection for the write. False on failure.
bool Write(uintptr_t at, const void* bytes, size_t size);
}
