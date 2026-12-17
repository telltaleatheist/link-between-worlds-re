#include "runtime_leaves.h"

#include "../../crt/arm_float.h"
#include "../../crt/arm_arith.h"

namespace albw {

int32_t busy_wait_countdown(int32_t units) {   // 0x00106348
    // `subs r0, r0, #2; bgt`: the loop repeats while the result is above zero by the signed compare (the overflow flag counts).
    // From a positive count it takes ceil(units / 2) steps; from any other it takes one, and its result wraps.
    if (units > 0) return (units & 1) ? -1 : 0;
    return (int32_t)((uint32_t)units - 2u);
}

uint64_t shift_right_s64(uint32_t lo, uint32_t hi, uint32_t shift) {   // 0x00116224
    const uint32_t over = shift - 0x20u;   // subs r3, r2, #0x20
    uint32_t rlo, rhi;
    if ((int32_t)over >= 0) {              // bpl: 32 or more (the flags of the 32-bit subtraction)
        rlo = (uint32_t)albw_asr((int32_t)hi, over);
        rhi = (uint32_t)albw_asr((int32_t)hi, 31);
    } else {
        const uint32_t back = 0x20u - shift;   // rsb r3, r2, #0x20
        rlo = albw_lsr(lo, shift) | albw_lsl(hi, back);
        rhi = (uint32_t)albw_asr((int32_t)hi, shift);
    }
    return ((uint64_t)rhi << 32) | rlo;
}

NormalizedMantissa normalize_mantissa(int32_t exponent, uint32_t mant) {   // 0x00114E20
    uint32_t zeros = 0;
    if ((mant >> 16) == 0) { mant <<= 16; zeros = 16; }
    if ((mant >> 24) == 0) { mant <<= 8; zeros += 8; }
    if ((mant >> 28) == 0) { mant <<= 4; zeros += 4; }
    if ((mant >> 30) == 0) { mant <<= 2; zeros += 2; }
    if ((mant >> 31) == 0) { mant <<= 1; zeros += 1; }
    return {(int32_t)((uint32_t)exponent - 0x1Fu - zeros), mant, 0u};
}

uint32_t float_bits_to_u32(uint32_t float_bits) {   // 0x00691F18
    return albw_f32_to_u32(albw_f32_from_bits(float_bits));
}

uint32_t s64_to_float_bits(uint32_t lo, uint32_t hi) {   // 0x00691F30
    const int64_t v = (int64_t)(((uint64_t)hi << 32) | lo);
    return albw_f32_bits((float)v);
}

uint64_t divide_u64_by_10(uint64_t n) {   // 0x00300180
    uint64_t q = n - (n >> 2);
    q += q >> 4;
    q += q >> 8;
    q += q >> 16;
    q += q >> 32;
    q >>= 3;
    const uint64_t diff = (n - 10u) - q * 10u;   // subs / sbcs: the sign of the 64-bit result decides
    return (int64_t)diff < 0 ? q : q + 1u;
}

float game_ceilf(float x) {   // 0x0059090C
    uint32_t bits = albw_f32_bits(x);
    const int32_t e = (int32_t)(((bits << 1) >> 24)) - 0x7F;
    if (e >= 23) return x;
    const float huge = albw_f32_from_bits(0x7149F2CAu), zero = 0.0f;
    if (e < 0) {
        const float s = x + huge;
        if (!(zero < s)) return albw_f32_from_bits(bits);   // bhs: 0 >= s or unordered
        if ((int32_t)bits > 0) bits = 0x3F800000u;
        else if ((int32_t)bits < 0) bits = 0x80000000u;
        return albw_f32_from_bits(bits);
    }
    const uint32_t mask = 0x7FFFFFu >> e;
    if ((bits & mask) == 0) return x;
    const float s = x + huge;
    if (!(s > zero)) return albw_f32_from_bits(bits);   // ble: s <= 0 or unordered
    if ((int32_t)bits > 0) bits += 0x800000u >> e;
    bits &= ~mask;
    return albw_f32_from_bits(bits);
}

float game_floorf(float x) {   // 0x00590D4C
    uint32_t bits = albw_f32_bits(x);
    const int32_t e = (int32_t)(((bits << 1) >> 24)) - 0x7F;
    if (e >= 23) return x;
    const float huge = albw_f32_from_bits(0x7149F2CAu), zero = 0.0f;
    if (e < 0) {
        const float s = x + huge;
        if (zero < s) {   // bhs on (0, s) skips when 0 >= s or unordered
            if ((int32_t)bits >= 0) bits = 0;
            else if (bits != 0x80000000u) bits = 0xBF800000u;
        }
        return albw_f32_from_bits(bits);
    }
    const uint32_t mask = 0x7FFFFFu >> e;
    if ((bits & mask) == 0) return x;
    const float s = x + huge;
    if (zero < s) {
        if ((int32_t)bits < 0) bits += 0x800000u >> e;
        bits &= ~mask;
    }
    return albw_f32_from_bits(bits);
}

}  // namespace albw
