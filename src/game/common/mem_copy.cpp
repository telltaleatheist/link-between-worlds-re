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

namespace {

// The original's loads and stores, little-endian, at any address.
uint32_t ld32(const uint8_t* p) {
    uint32_t v;
    memcpy(&v, p, 4);
    return v;
}
uint16_t ld16(const uint8_t* p) {
    uint16_t v;
    memcpy(&v, p, 2);
    return v;
}
void st32(uint8_t* p, uint32_t v) { memcpy(p, &v, 4); }
void st16(uint8_t* p, uint16_t v) { memcpy(p, &v, 2); }

// A word at `p` of which only the bytes from `low` on are ours to touch (FIX (A), mem_cpy).
uint32_t ld32From(const uint8_t* p, const uint8_t* low) {
    if (p >= low)
        return ld32(p);
    uint32_t v = 0;
    for (uint32_t k = 0; k < 4; ++k)
        if (p + k >= low)
            v |= uint32_t(p[k]) << (8 * k);
    return v;
}
void st32From(uint8_t* p, uint32_t v, const uint8_t* low) {
    if (p >= low) {
        st32(p, v);
        return;
    }
    for (uint32_t k = 0; k < 4; ++k)
        if (p + k >= low)
            p[k] = uint8_t(v >> (8 * k));
}

}  // namespace

// 0x0010E3C4
void mem_cpy(void* dst, const void* src, uint32_t count) {
    uint8_t* d = static_cast<uint8_t*>(dst);
    const uint8_t* const low = d;
    const uint8_t* s = static_cast<const uint8_t*>(src);
    int32_t n = int32_t(count);
    if (count <= 8) {
        switch (count) {
        case 0:
            return;
        case 1:
            d[0] = s[0];
            return;
        case 2:
            st16(d, ld16(s));
            return;
        case 3: {
            const uint16_t h = ld16(s);
            const uint8_t b = s[2];
            st16(d, h);
            d[2] = b;
            return;
        }
        case 4:
            st32(d, ld32(s));
            return;
        case 5: {
            const uint32_t w = ld32(s);
            const uint8_t b = s[4];
            st32(d, w);
            d[4] = b;
            return;
        }
        case 6: {
            const uint32_t w = ld32(s);
            const uint16_t h = ld16(s + 4);
            st32(d, w);
            st16(d + 4, h);
            return;
        }
        case 7: {
            const uint32_t w = ld32(s);
            const uint16_t h = ld16(s + 4);
            st32(d, w);
            const uint8_t b = s[6];
            st16(d + 4, h);
            d[6] = b;
            return;
        }
        default: {
            const uint32_t w0 = ld32(s), w1 = ld32(s + 4);
            st32(d, w0);
            st32(d + 4, w1);
            return;
        }
        }
    }
    // 0x0010E48C: the source brought to a word boundary.
    if (uintptr_t(s) & 1) {
        --n;
        *d++ = *s++;
    }
    if (uintptr_t(s) & 2) {
        n -= 2;
        const uint8_t a = s[0], b = s[1];
        s += 2;
        d[0] = a;
        d[1] = b;
        d += 2;
    }
    const uint32_t shift = uint32_t(uintptr_t(d) & 3);
    if (shift == 0) {
        n -= 32;
        while (n >= 0) {   // 0x0010E4C8
            uint32_t w[8];
            for (int i = 0; i < 8; ++i)
                w[i] = ld32(s + 4 * i);
            s += 32;
            n -= 32;
            for (int i = 0; i < 8; ++i)
                st32(d + 4 * i, w[i]);
            d += 32;
        }
        if (n & 16) {
            uint32_t w[4];
            for (int i = 0; i < 4; ++i)
                w[i] = ld32(s + 4 * i);
            s += 16;
            for (int i = 0; i < 4; ++i)
                st32(d + 4 * i, w[i]);
            d += 16;
        }
        if (n & 8) {
            const uint32_t w0 = ld32(s), w1 = ld32(s + 4);
            s += 8;
            st32(d, w0);
            st32(d + 4, w1);
            d += 8;
        }
        if (n & 4) {
            st32(d, ld32(s));
            s += 4;
            d += 4;
        }
        if (n & 2) {
            const uint16_t h = (n & 2) ? ld16(s) : 0;
            const uint8_t b = (n & 1) ? s[2] : 0;
            st16(d, h);
            if (n & 1)
                d[2] = b;
        } else if (n & 1) {
            d[0] = s[0];
        }
        return;
    }
    // 0x0010E524, 0x0010E5D0, 0x0010E66C: whole words from the boundary below `dst`, each source word shifted in after
    // the bytes still held from the one before (at first, the bytes of `dst`'s own word before it).
    // FIX (A): the original reads and writes back the bytes of that first word that come before `dst` (unchanged: the
    // value it read); ours leaves them alone, since they may be outside the block (docs/fixes.md).
    d -= shift;
    const uint32_t keep = 8 * shift;          // bits held over
    const uint32_t take = 32 - keep;          // bits of each source word that fit in this destination word
    uint32_t held = ld32From(d, low) & ((1u << keep) - 1u);
    n -= 32;
    while (n >= 0) {
        uint32_t w[8];
        for (int i = 0; i < 8; ++i)
            w[i] = ld32(s + 4 * i);
        s += 32;
        for (int i = 0; i < 8; ++i) {
            const uint32_t next = w[i] >> take;
            w[i] = held | (w[i] << keep);
            held = next;
        }
        for (int i = 0; i < 8; ++i)
            st32From(d + 4 * i, w[i], low);
        d += 32;
        n -= 32;
    }
    n += 32;
    n -= 4;
    while (n >= 0) {   // 0x0010E5A8
        const uint32_t w = ld32(s);
        s += 4;
        st32From(d, held | (w << keep), low);
        d += 4;
        held = w >> take;
        n -= 4;
    }
    n += 4;
    // The held bytes are copied again from the source, with the rest, a byte at a time (0x0010E704).
    s -= shift;
    n += int32_t(shift);
    if (n & 4) {
        const uint8_t a = s[0], b = s[1];
        d[0] = a;
        d[1] = b;
        const uint8_t c = s[2], e = s[3];
        d[2] = c;
        d[3] = e;
        s += 4;
        d += 4;
    }
    if (n & 2) {
        const uint8_t a = s[0], b = s[1];
        d[0] = a;
        d[1] = b;
        s += 2;
        d += 2;
    }
    if (n & 1)
        d[0] = s[0];
}

// 0x001164F4
void mem_clr(void* dst, uint32_t count) {
    uint8_t* p = static_cast<uint8_t*>(dst);
    for (uint32_t i = 0; i < count; ++i)
        p[i] = 0;
}

// 0x001163A0 with dst 0: dst is word aligned, so no leading bytes. The branches follow the flags its shifts set.
uint32_t memcpy_null_store_pc(uint32_t src, uint32_t count) {
    if (count <= 3) {
        if (count & 2)
            return 0x00116418;
        return (count & 1) ? 0x00116420 : 0;
    }
    if (src & 3)
        return count >= 8 ? 0x001163F0 : 0x00116400;
    if (count >= 32)
        return 0x00110D5C;
    if (count & 16)
        return 0x00110D80;
    if (count & 8)
        return 0x00110D88;
    if (count & 4)
        return 0x00110D98;
    if (count & 2)
        return 0x00110DAC;
    return (count & 1) ? 0x00110DB0 : 0;
}

}  // namespace albw
