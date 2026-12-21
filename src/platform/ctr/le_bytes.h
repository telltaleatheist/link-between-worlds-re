// SPDX-License-Identifier: MIT
// The 3DS's byte order: its files and memory are little-endian. These read and write it byte by byte, so they give the
// same answer on any host and need no alignment.
#ifndef ALBW_PLATFORM_CTR_LE_BYTES_H
#define ALBW_PLATFORM_CTR_LE_BYTES_H

#include <cstdint>
#include <cstring>

namespace albw_ctr {

inline uint16_t le16(const uint8_t* p) { return uint16_t(p[0] | p[1] << 8); }

inline uint32_t le32(const uint8_t* p) {
    return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}

// A float stored as its four bytes: the bits as they are, a NaN's included.
inline float f32(const uint8_t* p) {
    const uint32_t w = le32(p);
    float f;
    std::memcpy(&f, &w, 4);
    return f;
}

// `n` floats one after another.
inline void floats(float* out, const uint8_t* p, uint32_t n) {
    for (uint32_t i = 0; i < n; ++i)
        out[i] = f32(p + 4 * i);
}

inline void putLe16(uint8_t* p, uint16_t v) {
    p[0] = uint8_t(v);
    p[1] = uint8_t(v >> 8);
}

inline void putLe32(uint8_t* p, uint32_t v) {
    p[0] = uint8_t(v);
    p[1] = uint8_t(v >> 8);
    p[2] = uint8_t(v >> 16);
    p[3] = uint8_t(v >> 24);
}

}  // namespace albw_ctr

#endif
