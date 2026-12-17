#include "test.h"

#include "core/exe_patch.h"

#include <windows.h>
#include <imagehlp.h>

#include <cstdint>
#include <cstring>
#include <fstream>

using tp::exe::LaaState;
using tp::exe::LargeAddressAware;
using tp::exe::Patch4GB;
using tp::exe::PeChecksum;
using tp::exe::SetLargeAddressAware;

namespace {
constexpr size_t kPe = 0x80;                    // e_lfanew
constexpr size_t kCharacteristics = kPe + 22;   // FileHeader.Characteristics
constexpr size_t kChecksum = kPe + 24 + 64;     // OptionalHeader.CheckSum

// Smallest image the patch reads: DOS header, PE signature, i386 file header, PE32 optional
// header, some body bytes.
std::vector<uint8_t> FakeExe(uint32_t checksum = 0x1234) {
    std::vector<uint8_t> b(0x400, 0);
    b[0] = 'M'; b[1] = 'Z';
    std::memcpy(&b[0x3C], &kPe, 4);
    std::memcpy(&b[kPe], "PE\0\0", 4);
    uint16_t machine = 0x14C, optSize = 0xE0, ch = 0x0102, magic = 0x10B;
    std::memcpy(&b[kPe + 4], &machine, 2);
    std::memcpy(&b[kPe + 20], &optSize, 2);
    std::memcpy(&b[kCharacteristics], &ch, 2);
    std::memcpy(&b[kPe + 24], &magic, 2);
    std::memcpy(&b[kChecksum], &checksum, 4);
    for (size_t i = 0x200; i < b.size(); i++) b[i] = static_cast<uint8_t>(i * 7);
    return b;
}

uint16_t Characteristics(const std::vector<uint8_t>& b) {
    uint16_t v;
    std::memcpy(&v, &b[kCharacteristics], 2);
    return v;
}

uint32_t Checksum(const std::vector<uint8_t>& b) {
    uint32_t v;
    std::memcpy(&v, &b[kChecksum], 4);
    return v;
}

void WriteBytes(const std::filesystem::path& p, const std::vector<uint8_t>& b) {
    std::ofstream(p, std::ios::binary).write(reinterpret_cast<const char*>(b.data()), b.size());
}

std::vector<uint8_t> ReadBytes(const std::filesystem::path& p) {
    auto s = ReadAll(p);
    return {s.begin(), s.end()};
}

std::filesystem::path FreshDir(const char* name) {
    auto dir = TempFile(name);
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    return dir;
}
}

TEST(Exe4GB, ReadsTheFlag) {
    auto b = FakeExe();
    CHECK(LargeAddressAware(b) == LaaState::Off);
    b[kCharacteristics] |= 0x20;
    CHECK(LargeAddressAware(b) == LaaState::On);
}

TEST(Exe4GB, RejectsWhatIsNotA32BitExe) {
    auto b = FakeExe();
    b[0] = 'X';
    CHECK(LargeAddressAware(b) == LaaState::NotPe);
    b = FakeExe();
    b[kPe + 4] = 0x64;  // machine 0x8664 (x64)
    b[kPe + 5] = 0x86;
    CHECK(LargeAddressAware(b) == LaaState::NotPe);
    std::vector<uint8_t> tiny(16, 0);
    CHECK(LargeAddressAware(tiny) == LaaState::NotPe);
    CHECK(!SetLargeAddressAware(tiny));
}

TEST(Exe4GB, SetsOnlyTheFlag) {
    auto b = FakeExe(0);
    auto before = b;
    CHECK(SetLargeAddressAware(b));
    CHECK(Characteristics(b) == (0x0102 | 0x20));
    b[kCharacteristics] = before[kCharacteristics];
    CHECK(b == before);  // nothing else changed (no checksum to update)
}

TEST(Exe4GB, ChecksumMatchesWindows) {
    auto b = FakeExe();
    DWORD header = 0, sum = 0;
    CHECK(CheckSumMappedFile(b.data(), static_cast<DWORD>(b.size()), &header, &sum));
    CHECK(PeChecksum(b) == sum);
}

TEST(Exe4GB, UpdatesAChecksumTheExeHas) {
    auto b = FakeExe();
    CHECK(SetLargeAddressAware(b));
    CHECK(Checksum(b) == PeChecksum(b));
}

TEST(Exe4GB, BacksUpThenPatches) {
    auto dir = FreshDir("exe4gb_patch");
    auto exe = dir / "game.exe";
    auto original = FakeExe();
    WriteBytes(exe, original);
    auto r = Patch4GB(exe.wstring());
    CHECK(r.ok);
    CHECK(ReadBytes(dir / "game.exe.bak") == original);
    CHECK(LargeAddressAware(ReadBytes(exe)) == LaaState::On);
}

TEST(Exe4GB, AlreadyPatchedChangesNothing) {
    auto dir = FreshDir("exe4gb_already");
    auto exe = dir / "game.exe";
    auto b = FakeExe();
    SetLargeAddressAware(b);
    WriteBytes(exe, b);
    auto r = Patch4GB(exe.wstring());
    CHECK(r.ok);
    CHECK(!std::filesystem::exists(dir / "game.exe.bak"));
    CHECK(ReadBytes(exe) == b);
}

TEST(Exe4GB, KeepsAnEarlierBackup) {
    auto dir = FreshDir("exe4gb_backup");
    auto exe = dir / "game.exe";
    WriteBytes(dir / "game.exe.bak", {1, 2, 3});
    auto original = FakeExe();
    WriteBytes(exe, original);
    CHECK(Patch4GB(exe.wstring()).ok);
    CHECK(ReadBytes(dir / "game.exe.bak") == std::vector<uint8_t>({1, 2, 3}));
    CHECK(ReadBytes(dir / "game.exe.bak1") == original);
}

TEST(Exe4GB, NotAnExeIsLeftAlone) {
    auto dir = FreshDir("exe4gb_bad");
    auto exe = dir / "game.exe";
    WriteBytes(exe, {1, 2, 3, 4});
    CHECK(!Patch4GB(exe.wstring()).ok);
    CHECK(ReadBytes(exe) == std::vector<uint8_t>({1, 2, 3, 4}));
    CHECK(!std::filesystem::exists(dir / "game.exe.bak"));
}

TEST(Exe4GB, MissingExeFails) {
    auto dir = FreshDir("exe4gb_missing");
    CHECK(!Patch4GB((dir / "game.exe").wstring()).ok);
}
