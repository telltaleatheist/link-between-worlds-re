#include "lz_leaves.h"

namespace albw {

uint32_t lz_decompress(uint8_t* dst, const uint8_t* src) {   // 0x00115E38
    const uint32_t total = ((uint32_t)src[4] << 24) | ((uint32_t)src[5] << 16) | ((uint32_t)src[6] << 8) | src[7];
    const uint8_t* p = src + 0x10;
    int32_t left = (int32_t)total;
    uint32_t written = 0;
    uint32_t mask = 0, flags = 0;
    while (left > 0) {
        mask >>= 1;
        if (mask == 0) {          // lsrs: the mask ran out, so the next flag byte is read
            flags = *p++;
            mask = 0x80;
        }
        if (flags & mask) {       // a literal byte
            dst[written++] = *p++;
            left -= 1;
            continue;
        }
        const uint32_t pair = ((uint32_t)p[0] << 8) | p[1];
        p += 2;
        const uint32_t distance = (pair & 0xFFFu) + 1;
        uint32_t count = (pair >> 12) + 2;
        if ((pair >> 12) == 0) count = *p++ + 0x12u;
        left -= (int32_t)count;
        while (count--) {
            if (left < 0 && written >= total) break;   // FIX (A): stop at the stated size
            dst[written] = written >= distance ? dst[written - distance] : 0;   // FIX (A): before the start reads zero
            written++;
        }
    }
    return total;
}

void fill_words(uint32_t* first, uint32_t* last, uint32_t value) {   // 0x0010F8B8
    while (first < last) *first++ = value;
}

}  // namespace albw
