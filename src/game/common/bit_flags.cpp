#include "bit_flags.h"

#include <cstring>

#include "../../crt/arm_arith.h"
#include "../globals/globals.h"

namespace albw {

static uint32_t word_at(const uint8_t* p, uint32_t offset) {
    uint32_t v;
    memcpy(&v, p + offset, sizeof v);
    return v;
}

static void put_word(uint8_t* p, uint32_t offset, uint32_t v) { memcpy(p + offset, &v, sizeof v); }

void set_flag_of_96(uint8_t* self, int32_t bit) {   // 0x00259CC4
    if (bit == -1) {
        put_word(self, 0x58, 0xFFFFFFFFu);
        put_word(self, 0x5C, 0xFFFFFFFFu);
        put_word(self, 0x60, 0xFFFFFFFFu);
        return;
    }
    if ((uint32_t)bit >= 0x40) return;
    // From here bit is 0-63, so the source's branch for 64 and up (the blt at 0x00259CD8 is always taken) never runs.
    uint32_t n = (uint32_t)bit;
    if (n >= 0x20) {
        put_word(self, 0x58, word_at(self, 0x5C));   // the word written is still +0x58's
        n -= 0x20;
    }
    put_word(self, 0x58, word_at(self, 0x58) | albw_lsl(1u, n));
}

static bool flag_on(const uint8_t* words, uint32_t i) {
    return (word_at(words, 4 * (i >> 5)) & albw_lsl(1u, i & 31)) != 0;
}

bool flag_on_at_11c(const uint8_t* self, uint32_t i) { return flag_on(self + 0x11C, i); }   // 0x0052A05C
bool flag_on_at_13c(const uint8_t* self, uint32_t i) { return flag_on(self + 0x13C, i); }   // 0x0052A1B4
bool flag_on_at_48(const uint8_t* self, uint32_t i) { return flag_on(self + 0x48, i); }     // 0x00584A80

bool mask_bit_clear(const uint8_t* self, const uint8_t* item) {   // 0x0054D758
    uint16_t index;
    memcpy(&index, item + 0x20, sizeof index);
    return (word_at(self, 8) & albw_lsl(1u, index & 0x1Fu)) == 0;
}

uint32_t* clear_flag_0071612C(uint32_t* n) {   // 0x003CD95C
    const uint32_t bit = *n;
    if (bit < 16 && (albw_lsr(g_0071612C, bit) & 1) != 0)          // lsr ip, r3, r1
        g_0071612C = (uint16_t)(g_0071612C & ~albw_lsl(1u, bit));     // bic r1, r3, ip, lsl r1
    return n;
}

}  // namespace albw
