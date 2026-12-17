#include "numeric_leaves.h"

#include "../../crt/arm_float.h"
#include "../../crt/arm_arith.h"

namespace albw {

uint32_t float_to_fixed12(float x) {   // 0x003CC140
    const float zero = 0.0f, two = 2.0f, scale = 2048.0f, wrap = 4096.0f, top = 8191.0f;
    uint32_t bits = albw_f32_bits(x);
    if (x == zero) return 0;
    if (((bits << 1) >> 24) == 0xFFu) return 0;   // an infinity or a NaN
    float y = x + two;
    y = y * scale;
    if (zero > y) y = zero;                       // bgt: the value fell below zero (a -0.0 stays as it is)
    else {
        const int32_t b = (int32_t)albw_f32_bits(y);
        if (b >= 0x46000000) return albw_f32_to_u32(top - wrap);   // 8192.0 or more: held at 8191.0, then 4096 off
        if (b >= 0x45800000) return albw_f32_to_u32(y - wrap);     // 4096.0 up to 8192.0: take 4096 off
    }
    return albw_f32_to_u32(y + wrap);             // below 4096.0: add 4096
}

static int32_t floor_toward_cell(float v, float zero) {
    int32_t i = albw_f32_to_s32(v);
    const float back = (float)i;
    const ArmFlags eq = arm_fcmp(back, v);
    if (!eq.eq()) {                               // vcmpene: only when the first compare was not equal
        const ArmFlags neg = arm_fcmp(zero, v);
        if (neg.hi()) i -= 1;                     // subhi
    }
    return i;
}

uint32_t grid_cell_index(float x, float y) {   // 0x004AD7A0
    const float offset = -128.0f, step = 0.03125f, zero = 0.0f;
    const float sx = (x - offset) * step;
    const int32_t cx = floor_toward_cell(sx, zero);
    const float sy = (y - offset) * step;
    const int32_t cy = floor_toward_cell(sy, zero);
    return ((uint32_t)cx + ((uint32_t)cy << 3)) & 0xFFu;
}

int32_t date_to_day_number(int32_t year, int32_t month, int32_t day) {   // 0x003D32CC
    const int32_t m = month <= 2 ? month + 9 : month - 3;   // March is month 0
    int32_t y = (int32_t)((uint32_t)year - 0x7D0u);        // years from 2000
    if (month <= 2) y = (int32_t)((uint32_t)y - 1u);
    int32_t leap = 1;
    if (y < 0) {
        const int32_t q400 = (int32_t)(((int64_t)0x51EB851F * y) >> 32) >> 7;
        const int32_t q400b = q400 - ((int32_t)(((int64_t)0x51EB851F * y) >> 32) >> 31);
        const int32_t rem400 = (int32_t)((uint32_t)y + ((uint32_t)(q400b * -25) << 4));
        if (rem400 == 0) {
            leap = 1;
        } else {
            const int32_t hi = (int32_t)(((int64_t)0x51EB851F * y) >> 32);
            const int32_t q100 = (hi >> 5) - (hi >> 31);
            const int32_t rem100 = (int32_t)((uint32_t)y + ((uint32_t)(q100 * -25) << 2));
            if (rem100 == 0) leap = 0;
            else leap = (y & 3) != 0 ? 0 : 1;
        }
    }
    const int32_t hi = (int32_t)(((int64_t)0x51EB851F * y) >> 32);
    const int32_t q100 = (hi >> 5) - (hi >> 31);                       // y / 100, toward zero
    const int32_t cm = (int32_t)(((uint32_t)m + ((uint32_t)m << 4)));  // m * 17
    const int32_t m153 = (int32_t)((uint32_t)cm + ((uint32_t)cm << 3));  // m * 153
    const int32_t t = m153 + 2;
    const int32_t h2 = (int32_t)(((int64_t)0x66666667 * t) >> 32);
    const int32_t m_days = (h2 >> 1) - (h2 >> 31);                      // (153 m + 2) / 5
    const int32_t eras = (int32_t)((uint32_t)q100 * 0x23AB1u);         // q100 * 146097
    const int32_t rem = (int32_t)((uint32_t)y + ((uint32_t)(q100 * -25) << 2));   // y - 100 q100
    const int32_t r1461 = (int32_t)((uint32_t)rem * 0x5B5u);
    const int32_t quarter_eras = (int32_t)((uint32_t)eras + ((uint32_t)(eras >> 31) >> 30)) >> 2;
    const int32_t quarter_years = (int32_t)((uint32_t)r1461 + ((uint32_t)(r1461 >> 31) >> 30)) >> 2;
    uint32_t r = (uint32_t)quarter_eras + (uint32_t)quarter_years + (uint32_t)m_days + (uint32_t)(day - 1) + (uint32_t)leap;
    return (int32_t)(r + 0x3Bu);
}

bool float_in_wrapped_span(float x, float a, float b, float c) {   // 0x00260C78
    const float zero = 0.0f;
    if (!arm_fcmp(b, a).hi()) {
        // b is not above a: the span is (b, a]
        if (arm_fcmp(b, x).hs()) return false;
        return arm_fcmp(a, x).ge();
    }
    if (arm_fcmp(c, b).hi()) {
        if (arm_fcmp(x, b).le() || !arm_fcmp(x, c).ls()) {
            // fall to the check against [0, a]
        } else {
            return true;
        }
    }
    if (arm_fcmp(x, zero).lt()) return false;
    if (arm_fcmp(x, a).hi()) return false;
    return true;
}

uint32_t size_constant_140294() {   // 0x003239BC
    return 0x80u + 0xA8u + 0x140000u + 0x16Cu;
}

}  // namespace albw
