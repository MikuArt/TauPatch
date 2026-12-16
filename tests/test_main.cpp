#include "test.h"

#include "core/log.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace tptest {
std::vector<TestCase>& Registry() {
    static std::vector<TestCase> tests;
    return tests;
}
int g_failures = 0;
}

std::filesystem::path TempFile(const char* name) {
    auto p = std::filesystem::temp_directory_path() / "taupatch_tests";
    std::filesystem::create_directories(p);
    p /= name;
    std::error_code ec;
    std::filesystem::remove(p, ec);
    return p;
}

std::string ReadAll(const std::filesystem::path& p) {
    std::ifstream f(p, std::ios::binary);
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

TEST(Log, OpenWritesLine) {
    auto path = TempFile("log_test.log");
    CHECK(tp::log::Open(path.wstring()));
    tp::log::Info("hello %d", 42);
    tp::log::Close();
    CHECK(ReadAll(path).find("[INFO] hello 42") != std::string::npos);
}

#include <windows.h>

int main() {
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);  // crash = exit, no dialog
    int failedTests = 0;
    for (auto& t : tptest::Registry()) {
        int before = tptest::g_failures;
        t.fn();
        bool ok = tptest::g_failures == before;
        if (!ok) ++failedTests;
        std::printf("%s %s.%s\n", ok ? "PASS" : "FAIL", t.group, t.name);
    }
    std::printf("%zu tests, %d failed\n", tptest::Registry().size(), failedTests);
    return failedTests == 0 ? 0 : 1;
}
