#pragma once

// Import-address-table patching on the main exe.
namespace tp::iat {
// Replace the exe's import `dll!function` with `replacement`. Returns the previous
// pointer (the function the exe was calling), or nullptr if the import is not found.
void* Patch(const char* dll, const char* function, void* replacement);
}
