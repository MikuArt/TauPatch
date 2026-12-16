#include "test.h"

#include "core/input_block.h"

#include <cstdint>
#include <cstring>

TEST(Input, BlockedStateIsZeroed) {
    uint8_t keys[256];
    std::memset(keys, 0x80, sizeof(keys));
    tp::input::BlockState(keys, sizeof(keys));
    bool allZero = true;
    for (auto k : keys) allZero = allZero && k == 0;
    CHECK(allZero);
}

TEST(Input, BlockedDataCountIsZero) {
    unsigned long n = 5;
    tp::input::BlockData(&n);
    CHECK(n == 0);
    tp::input::BlockData(nullptr);  // must not crash
}
