#include "record_leaves.h"

#include <cstring>

#include "field_access.h"

namespace albw {

using namespace field;

void read_entry_words(const uint8_t* self, uint8_t* out) {   // 0x0056B678
    const uint8_t* e = self + (int32_t)u32(self, 4);
    if (u32(e, 0) == 0) put_u32(out, 0, 0xFFFFFFFFu); else put_u32(out, 0, u32(e, 4));
    if (u32(e, 0) > 1) put_u32(out, 4, u32(e, 8)); else put_u32(out, 4, 0xFFFFFFFFu);
    if (u32(e, 0) > 2) put_u32(out, 8, u32(e, 12)); else put_u32(out, 8, 0xFFFFFFFFu);
    if (u32(e, 0) > 3) put_u32(out, 12, u32(e, 16)); else put_u32(out, 12, 0xFFFFFFFFu);
}

void clear_entry_arrays(uint8_t* self) {   // 0x0040D0F0
    if (self[0x10E] == 0) return;
    self[0x10E] = 0;
    uint32_t entries = self[0x10D];
    if (entries == 0) return;
    // the loop reads the count again after each entry; the store at +0x64 + 8 * 21 covers +0x10C..+0x10F and zeroes it
    const uint32_t run = entries < 22 ? entries : 22;
    for (uint32_t i = 0; i < run; i++) {
        put_u32(self, 0x44 + 4 * i, 0);
        put_u32(self, 0x54 + 4 * i, 0);
        put_u32(self, 0x64 + 8 * i, 0);
        put_u32(self, 0x68 + 8 * i, 0);
        put_u32(self, 0x84 + 4 * i, 0);
    }
}

uint32_t string_hash_mod(const int8_t* s, uint32_t mod) {   // 0x0011F198
    uint32_t hash = 0;
    for (uint32_t i = 0; s[i] != 0; i++) hash = hash * 1170u + (uint32_t)(int32_t)s[i];
    return mod == 0 ? hash : hash % mod;
}

}  // namespace albw
