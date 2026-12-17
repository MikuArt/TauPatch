#pragma once
#include <cstdint>
#include <string>
#include <vector>

// The 4GB patch: the Large Address Aware flag in the game exe's PE header, so the 32-bit game
// can use 4 GB of memory instead of 2 on a 64-bit Windows.
namespace tp::exe {
enum class LaaState { NotPe, Off, On };

// Flag state of a 32-bit (i386, PE32) exe image; NotPe for anything else.
LaaState LargeAddressAware(const std::vector<uint8_t>& image);

// Sets the flag, and the PE checksum when the exe has one (non-zero). false, image untouched,
// if it is not a 32-bit exe.
bool SetLargeAddressAware(std::vector<uint8_t>& image);

// PE checksum as Windows computes it (CheckSumMappedFile). Image must be a PE (see above).
uint32_t PeChecksum(const std::vector<uint8_t>& image);

// Patches the exe on disk. The original is first moved to the first free name of exe.bak,
// exe.bak1, exe.bak2... (a running exe can be renamed, not written), then the patched copy is
// written in its place. Already patched: nothing changes. On any failure the original is put
// back. `message` is for the player.
struct Result {
    bool ok;
    std::string message;
};
Result Patch4GB(const std::wstring& exePath);

// Whether the running game was started with the flag.
bool RunningLargeAddressAware();
}
