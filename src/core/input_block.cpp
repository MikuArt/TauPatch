#include "core/input_block.h"

#include <cstring>

namespace tp::input {
void BlockState(void* data, unsigned long size) {
    if (data && size) std::memset(data, 0, size);
}
void BlockData(unsigned long* inOut) {
    if (inOut) *inOut = 0;
}
}
