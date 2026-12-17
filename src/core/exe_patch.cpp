#include "core/exe_patch.h"

#include <windows.h>

#include <cstring>
#include <filesystem>
#include <fstream>

namespace tp::exe {
namespace {
constexpr uint16_t kLargeAddressAware = 0x20;  // IMAGE_FILE_LARGE_ADDRESS_AWARE

template <class T>
T Get(const std::vector<uint8_t>& b, size_t at) {
    T v;
    std::memcpy(&v, &b[at], sizeof(T));
    return v;
}

// Offset of the PE signature of a 32-bit exe, or 0.
size_t PeOffset(const std::vector<uint8_t>& b) {
    if (b.size() < 0x40 || b[0] != 'M' || b[1] != 'Z') return 0;
    size_t pe = Get<uint32_t>(b, 0x3C);
    if (pe < 0x40 || pe > b.size() || b.size() - pe < 24 + 68) return 0;
    if (std::memcmp(&b[pe], "PE\0\0", 4) != 0) return 0;
    if (Get<uint16_t>(b, pe + 4) != 0x14C || Get<uint16_t>(b, pe + 24) != 0x10B) return 0;  // i386, PE32
    return pe;
}

size_t CharacteristicsAt(size_t pe) { return pe + 22; }
size_t ChecksumAt(size_t pe) { return pe + 24 + 64; }

// File name as UTF-8, for messages (never throws on names outside the ANSI code page).
std::string FileName(const std::wstring& path) {
    auto u8 = std::filesystem::path(path).filename().u8string();
    return std::string(u8.begin(), u8.end());
}

std::string ErrorText(DWORD error) {
    if (error == ERROR_ACCESS_DENIED)
        return "access denied (game folder write-protected? start the game as administrator once)";
    return "Windows error " + std::to_string(error);
}

bool ReadFileBytes(const std::wstring& path, std::vector<uint8_t>& out) {
    std::ifstream f(std::filesystem::path(path), std::ios::binary);
    if (!f) return false;
    out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    return !f.bad();
}

bool WriteNewFile(const std::wstring& path, const std::vector<uint8_t>& bytes) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    bool ok = WriteFile(h, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr) &&
              written == bytes.size() && FlushFileBuffers(h);
    CloseHandle(h);
    if (!ok) DeleteFileW(path.c_str());
    return ok;
}
}

LaaState LargeAddressAware(const std::vector<uint8_t>& image) {
    size_t pe = PeOffset(image);
    if (!pe) return LaaState::NotPe;
    return Get<uint16_t>(image, CharacteristicsAt(pe)) & kLargeAddressAware ? LaaState::On : LaaState::Off;
}

uint32_t PeChecksum(const std::vector<uint8_t>& image) {
    size_t skip = ChecksumAt(PeOffset(image));
    uint64_t sum = 0;
    for (size_t i = 0; i + 1 < image.size(); i += 2) {
        if (i == skip || i == skip + 2) continue;
        sum += Get<uint16_t>(image, i);
        sum = (sum & 0xFFFF) + (sum >> 16);
    }
    if (image.size() & 1) {
        sum += image.back();
        sum = (sum & 0xFFFF) + (sum >> 16);
    }
    sum = (sum & 0xFFFF) + (sum >> 16);
    return static_cast<uint32_t>(sum + image.size());
}

bool SetLargeAddressAware(std::vector<uint8_t>& image) {
    size_t pe = PeOffset(image);
    if (!pe) return false;
    image[CharacteristicsAt(pe)] |= kLargeAddressAware;
    if (Get<uint32_t>(image, ChecksumAt(pe)) != 0) {
        uint32_t sum = PeChecksum(image);
        std::memcpy(&image[ChecksumAt(pe)], &sum, 4);
    }
    return true;
}

Result Patch4GB(const std::wstring& exePath) {
    std::string name = FileName(exePath);
    std::vector<uint8_t> bytes;
    if (!ReadFileBytes(exePath, bytes)) return {false, "Cannot read " + name + "."};
    switch (LargeAddressAware(bytes)) {
    case LaaState::NotPe: return {false, name + " is not a 32-bit exe: left unchanged."};
    case LaaState::On: return {true, name + " already has the 4GB patch."};
    case LaaState::Off: break;
    }
    SetLargeAddressAware(bytes);

    std::wstring backup = exePath + L".bak";
    for (int i = 1; std::filesystem::exists(std::filesystem::path(backup)); i++)
        backup = exePath + L".bak" + std::to_wstring(i);
    std::string backupName = FileName(backup);

    if (!MoveFileExW(exePath.c_str(), backup.c_str(), 0))
        return {false, "Cannot back up " + name + ": " + ErrorText(GetLastError()) + ". Left unchanged."};
    if (!WriteNewFile(exePath, bytes)) {
        DWORD error = GetLastError();
        MoveFileExW(backup.c_str(), exePath.c_str(), 0);
        return {false, "Cannot write the patched " + name + ": " + ErrorText(error) + ". Original restored."};
    }
    return {true, "4GB patch applied. Original saved as " + backupName + ". Restart the game to use it."};
}

bool RunningLargeAddressAware() {
    auto base = reinterpret_cast<const uint8_t*>(GetModuleHandleW(nullptr));
    auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    auto nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(base + dos->e_lfanew);
    return (nt->FileHeader.Characteristics & IMAGE_FILE_LARGE_ADDRESS_AWARE) != 0;
}
}
