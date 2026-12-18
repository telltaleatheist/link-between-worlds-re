#include "mem_copy.h"

#include <cstring>

namespace albw {

void mem_clear(void* dst, uint32_t count) {   // 0x00110490
    uint8_t* d = static_cast<uint8_t*>(dst);
    uint32_t left = count;
    while (left >= 32) {   // each pass stores 32 bytes
        memset(d, 0, 32);
        d += 32;
        left -= 32;
    }
    if (left & 16) { memset(d, 0, 16); d += 16; }
    if (left & 8) { memset(d, 0, 8); d += 8; }
    if (left & 4) { memset(d, 0, 4); d += 4; }
    if (left & 2) { memset(d, 0, 2); d += 2; }
    if (left & 1) { *d = 0; }
}

void mem_copy(void* dst, const void* src, uint32_t count) {   // 0x00110D44
    uint8_t* d = static_cast<uint8_t*>(dst);
    const uint8_t* s = static_cast<const uint8_t*>(src);
    uint32_t left = count;
    while (left >= 32) {
        uint8_t block[32];
        memcpy(block, s, 32);
        memcpy(d, block, 32);
        s += 32;
        d += 32;
        left -= 32;
    }
    const uint32_t steps[5] = {16, 8, 4, 2, 1};
    for (uint32_t n : steps) {
        if (left & n) {
            uint8_t block[16];
            memcpy(block, s, n);
            memcpy(d, block, n);
            s += n;
            d += n;
        }
    }
}

// 0x001164F4
void mem_clr(void* dst, uint32_t count) {
    uint8_t* p = static_cast<uint8_t*>(dst);
    for (uint32_t i = 0; i < count; ++i)
        p[i] = 0;
}

}  // namespace albw
