#include "fast_math.h"

#include <cstring>

#include "../../crt/arm_float.h"
#include "../../crt/arm_arith.h"

namespace albw {

bool load_fast_math_tables(const uint8_t* code, size_t size, FastMathTables* out) {
    const size_t exp_at = 0x6C4AC8u - 0x100000u, log_at = 0x6C4BD0u - 0x100000u;
    if (size < log_at + sizeof(out->log_table)) return false;
    memcpy(out->exp_table, code + exp_at, sizeof(out->exp_table));
    memcpy(out->log_table, code + log_at, sizeof(out->log_table));
    return true;
}

float fast_exp(const FastMathTables& t, float x) {   // 0x00490628
    const float log2e = albw_f32_from_bits(0x3FB8AA3Bu), ln2 = albw_f32_from_bits(0x3F317218u), steps = albw_f32_from_bits(0x41B8AA3Bu);
    float s = log2e * x;
    const int32_t k = (int16_t)albw_f32_to_s32(s);   // sxth
    const float kf = (float)k;
    float r = albw_vfp_mls(x, kf, ln2);                   // x - k ln 2
    r = ln2 + r;
    s = r * steps;
    const uint32_t index = albw_f32_to_u32(s) & 0xFFFFu;   // uxth
    float value = 0.0f, slope = 0.0f;
    if (index < 33u) { value = t.exp_table[index][0]; slope = t.exp_table[index][1]; }
    const float frac = s - (float)index;
    float y = albw_vfp_mla(value, frac, slope);
    uint32_t bits = albw_f32_bits(y) + ((uint32_t)k << 23);
    bits &= ~0x80000000u;
    return albw_f32_from_bits(bits);
}

float fast_log(const FastMathTables& t, float x) {   // 0x004906A8
    const float one = 1.0f, scale = 256.0f, ln2 = albw_f32_from_bits(0x3F317218u);
    const uint32_t bits = albw_f32_bits(x);
    const int32_t e = (int32_t)((bits << 1) >> 24) - 0x7F;
    const float ef = (float)e;
    const float m = albw_f32_from_bits((bits & ~0xC0000000u) | 0x3F800000u);
    float s = m - one;
    s = s * scale;
    const uint32_t index = albw_f32_to_u32(s) & 0xFFFFu;
    const float value = t.log_table[index & 0xFFu][0], slope = t.log_table[index & 0xFFu][1];
    const float frac = s - (float)index;
    float y = albw_vfp_mla(value, frac, slope);
    y = albw_vfp_mla(y, ef, ln2);
    return y;
}

}  // namespace albw
