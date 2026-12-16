#include "yaz0.h"

#include <cstring>

namespace albw_fs {

const char* yaz0_status_text(Yaz0Status s) {
    switch (s) {
    case Yaz0Status::Ok: return "ok";
    case Yaz0Status::NotYaz0: return "not a Yaz0 stream";
    case Yaz0Status::TooBig: return "the stated size is over the limit";
    case Yaz0Status::SizeUnreachable: return "the stated size cannot be made from this much data";
    case Yaz0Status::Truncated: return "the stream ends before the stated size";
    case Yaz0Status::BadReference: return "a back-reference reaches before the start";
    case Yaz0Status::Overrun: return "a match runs past the stated size";
    }
    return "?";
}

bool yaz0_is(const uint8_t* d, size_t n) { return n >= 16 && !memcmp(d, "Yaz0", 4); }

uint32_t yaz0_declared_size(const uint8_t* d, size_t n) {
    if (!yaz0_is(d, n)) return 0;
    return ((uint32_t)d[4] << 24) | ((uint32_t)d[5] << 16) | ((uint32_t)d[6] << 8) | d[7];
}

// Layout (the game's loop at 00115E38 and albw-native agree): 16 header bytes, then groups of a flag byte and up to eight items,
// the flag's top bit first; a set bit is one literal byte, a clear bit a back-reference of two bytes N DDD (distance = the low 12
// bits + 1, length = N + 2) or, when N is 0, of three bytes with the length in the third byte plus 0x12.
Yaz0Status yaz0_decompress(const uint8_t* src, size_t n, size_t max_out, std::vector<uint8_t>* out) {
    out->clear();
    if (!yaz0_is(src, n)) return Yaz0Status::NotYaz0;
    const size_t want = yaz0_declared_size(src, n);
    if (want > max_out) return Yaz0Status::TooBig;
    // One flag byte and eight three-byte matches (25 bytes) make at most 8 * 273 = 2184 bytes, so no stream of n bytes
    // can make more than this; a larger stated size is refused before anything is allocated.
    const size_t body = n - 16;
    if (want > (body / 25 + 1) * 2184) return Yaz0Status::SizeUnreachable;
    out->assign(want, 0);
    uint8_t* dst = want ? &(*out)[0] : nullptr;
    size_t si = 16, di = 0;
    unsigned flags = 0, bits = 0;
    while (di < want) {
        if (!bits) {
            if (si >= n) { out->clear(); return Yaz0Status::Truncated; }
            flags = src[si++];
            bits = 8;
        }
        if (flags & 0x80) {
            if (si >= n) { out->clear(); return Yaz0Status::Truncated; }
            dst[di++] = src[si++];
        } else {
            if (si + 2 > n) { out->clear(); return Yaz0Status::Truncated; }
            const unsigned b0 = src[si], b1 = src[si + 1];
            si += 2;
            const size_t dist = (((b0 & 0xF) << 8) | b1) + 1;
            size_t len = b0 >> 4;
            if (!len) {
                if (si >= n) { out->clear(); return Yaz0Status::Truncated; }
                len = (size_t)src[si++] + 0x12;
            } else {
                len += 2;
            }
            if (dist > di) { out->clear(); return Yaz0Status::BadReference; }
            if (len > want - di) { out->clear(); return Yaz0Status::Overrun; }
            for (size_t k = 0; k < len; k++, di++) dst[di] = dst[di - dist];
        }
        flags = (flags << 1) & 0xFF;
        bits--;
    }
    return Yaz0Status::Ok;
}

}  // namespace albw_fs
