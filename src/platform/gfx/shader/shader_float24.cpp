// The 24-bit float: conversions to and from its words, and the rounding every result goes through.
#include <cmath>
#include <cstring>

#include "shader.h"

namespace albw_gfx {
namespace shader {

namespace {
uint32_t bits_of(float f) { uint32_t b; memcpy(&b, &f, 4); return b; }
float float_of(uint32_t b) { float f; memcpy(&f, &b, 4); return f; }
uint64_t bits_of(double d) { uint64_t b; memcpy(&b, &d, 8); return b; }
}  // namespace

float f24_from_raw(uint32_t raw) {
    const uint32_t sign = (raw >> 23 & 1u) << 31;
    const uint32_t exponent = raw >> 16 & 0x7Fu;
    const uint32_t mantissa = raw & 0xFFFFu;
    if (exponent == 0) return float_of(sign);                                                    // zero and denormals
    if (exponent == 0x7F) return float_of(sign | (mantissa ? 0x7FC00000u : 0x7F800000u));       // infinity and NaN
    return float_of(sign | (exponent - 63 + 127) << 23 | mantissa << 7);
}

uint32_t f24_to_raw(float x) {
    const uint32_t b = bits_of(x);
    const uint32_t sign = (b >> 31) << 23;
    const int32_t e32 = (int32_t)(b >> 23 & 0xFF);
    const uint32_t mant = b & 0x7FFFFFu;
    if (e32 == 0xFF) return sign | 0x7Fu << 16 | (mant ? 0x8000u : 0u);
    if (e32 == 0) return sign;
    int32_t e = e32 - 127 + 63;
    if (e <= 0) return sign;                       // below the smallest normal number: flushed
    uint32_t m = mant >> 7;
    const uint32_t rest = mant & 0x7Fu;
    if (rest > 0x40u || (rest == 0x40u && (m & 1u))) m++;
    if (m == 0x10000u) { m = 0; e++; }
    if (e >= 0x7F) return sign | 0x7Fu << 16;      // too large: an infinity
    return sign | (uint32_t)e << 16 | m;
}

float f24_round(double x, Float24Mode mode) {
    if (mode == Float24Mode::Float32) return (float)x;
    if (x != x) return float_of(0x7FC00000u);
    const uint64_t b = bits_of(x);
    const uint32_t sign = (uint32_t)(b >> 63) << 31;
    const int32_t e64 = (int32_t)(b >> 52 & 0x7FF);
    if (e64 == 0x7FF) return float_of(sign | 0x7F800000u);
    if (e64 == 0) return float_of(sign);
    int32_t e = e64 - 1023;
    if (e < -62) return float_of(sign);            // flushed (the smallest normal number is 2^-62)
    if (e > 63) return float_of(sign | 0x7F800000u);
    const uint64_t mant = b & 0xFFFFFFFFFFFFFull;
    uint32_t m = (uint32_t)(mant >> 36);
    const uint64_t rest = mant & ((1ull << 36) - 1), half = 1ull << 35;
    if (mode == Float24Mode::Round && (rest > half || (rest == half && (m & 1u)))) m++;
    if (m == 0x10000u) { m = 0; e++; if (e > 63) return float_of(sign | 0x7F800000u); }
    return float_of(sign | (uint32_t)(e + 127) << 23 | m << 7);
}

}  // namespace shader
}  // namespace albw_gfx
