#pragma once
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

namespace tptest {
struct TestCase {
    const char* group;
    const char* name;
    void (*fn)();
};
std::vector<TestCase>& Registry();
extern int g_failures;
struct Registrar {
    Registrar(const char* g, const char* n, void (*f)()) { Registry().push_back({g, n, f}); }
};
}

#define TEST(group, name)                                                            \
    static void test_##group##_##name();                                             \
    static tptest::Registrar reg_##group##_##name(#group, #name, &test_##group##_##name); \
    static void test_##group##_##name()

#define CHECK(expr)                                                                  \
    do {                                                                             \
        if (!(expr)) {                                                               \
            ++tptest::g_failures;                                                    \
            std::printf("  CHECK failed: %s (%s:%d)\n", #expr, __FILE__, __LINE__);  \
        }                                                                            \
    } while (0)

// Fresh path in the temp folder (any previous file removed).
std::filesystem::path TempFile(const char* name);
std::string ReadAll(const std::filesystem::path& p);
