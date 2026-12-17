#include "float_to_s64.h"

#include "../../crt/arm_arith.h"

namespace albw {

static uint64_t out_of_range(uint32_t bits) {   // 0x0011466C: the runtime's special-case routine, whose table sends every class but a NaN here
    if ((bits << 1) > 0xFF000000u) return 0;    // a NaN
    return (int32_t)bits < 0 ? 0x8000000000000000ull : 0x7FFFFFFFFFFFFFFFull;
}

uint64_t float_bits_to_s64(uint32_t bits) {   // 0x00114608
    const int32_t top = (int32_t)bits >> 23;   // the exponent, with the sign above it
    uint32_t m = bits << 8;
    if (top != 0) m |= 0x80000000u;
    if (top < 0) {
        if (bits > 0xDF000000u) return out_of_range(bits);
        const uint32_t e = (uint32_t)top & 0xFFu;
        const uint32_t shift = 0xBEu - e;
        if (e == 0) m &= ~0x80000000u;
        const uint32_t hi = albw_lsr(m, shift);
        const uint32_t lo = shift >= 32 ? albw_lsr(m, shift - 32) : albw_lsl(m, 32 - shift);
        return 0ull - (((uint64_t)hi << 32) | lo);
    }
    const uint32_t e = (uint32_t)top;
    if (e >= 0xBEu) return out_of_range(bits);
    const uint32_t shift = 0xBEu - e;
    const uint32_t hi = albw_lsr(m, shift);
    const uint32_t lo = shift >= 32 ? albw_lsr(m, shift - 32) : albw_lsl(m, 32 - shift);
    return ((uint64_t)hi << 32) | lo;
}

}  // namespace albw
