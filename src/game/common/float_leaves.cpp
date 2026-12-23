#include "float_leaves.h"

#include "../../crt/arm_float.h"
#include "../../crt/arm_arith.h"
#include "../crt/float_to_s64.h"
#include "field_access.h"

namespace albw {

using namespace field;

void lower_value(float& value, uint32_t& timer, float amount) {
    const float v = value;
    timer = 60u;
    value = albw_f32_canon(v - amount);
}
static void lower_value(uint8_t* self, float amount) {
    float v = f32(self, 0x10);
    uint32_t timer;
    lower_value(v, timer, amount);
    put_u32(self, 0x1C, timer);
    put_f32(self, 0x10, v);
}
void lower_value_by_300(uint8_t* self) { lower_value(self, 300.0f); }   // 0x002D3B08, 0x002D3B94
void lower_value_by_150(uint8_t* self) { lower_value(self, 150.0f); }   // 0x002D3B54, 0x002D3B74, 0x002D3BB4, 0x002D3BD4, 0x002D3BF4
void lower_value_by_75(uint8_t* self) { lower_value(self, 75.0f); }   // 0x002D3C14, 0x002D3C34, 0x002D3C54

void round_angle(uint32_t& angle, int32_t n) {   // 0x0051D134
    const float step = 360.0f / float(n);
    const uint32_t k = uint32_t(float_bits_to_s64(albw_f32_bits(step * 11930465.0f)));
    if (k == 0) return;
    angle = (angle + (k >> 1)) / k * k;
}

void scale_pair_when_active(uint8_t* self, float scale) {   // 0x0037C320
    if (self[0x48] == 0) return;
    const float a = f32(self, 0x40), b = f32(self, 0x44);
    self[0x49] = 1;
    self[0x48] = 2;
    put_f32(self, 0x40, albw_f32_canon(a * scale));
    put_f32(self, 0x44, albw_f32_canon(b * scale));
}

void append_vertex(uint8_t* self) {   // 0x0041F5E4
    const uint32_t count = self[0x30];
    const uint32_t weight_word = u32(self, 0x608);
    const uint32_t bx = u32(self, 0x5FC), by = u32(self, 0x600), bz = u32(self, 0x604);
    uint8_t* slot = self + 0x88 + 16 * (int64_t)count;
    put_u32(slot, 0xC, weight_word);
    put_u32(slot, 0, bx);
    put_u32(slot, 4, by);
    put_u32(slot, 8, bz);
    if (self[0x5F8] != 0) put_f32(slot, 0, albw_f32_canon(albw_vfp_mla(f32(slot, 0), (float)(uint32_t)self[0x5F8], 0.00390625f)));
    if (self[0x5F9] != 0) put_f32(slot, 4, albw_f32_canon(albw_vfp_mla(albw_f32_from_bits(by), (float)(uint32_t)self[0x5F9], 0.0625f)));
    if (self[0x5FA] != 0) put_f32(slot, 8, albw_f32_canon(albw_vfp_mla(albw_f32_from_bits(bz), (float)(uint32_t)self[0x5FA], 0.015625f)));
    if ((int32_t)weight_word > 0x3F800000 && self[0x5FB] != 0)
        put_f32(slot, 0xC, albw_f32_canon(albw_vfp_mla(albw_f32_from_bits(weight_word), (float)(uint32_t)self[0x5FB], 0.25f)));
    self[0x30] = (uint8_t)(self[0x30] + 1);
}

void set_squared_radius(uint8_t* self, float x, uint8_t flag) {   // 0x004F86FC
    const float n = f32(self, 0x4C4) + x;
    put_f32(self, 0x84C, albw_f32_canon(n * n));
    self[0x850] = flag;
}

void set_scale_from_distance(uint8_t* self) {   // 0x00280948
    const float d = f32(self, 0x3D4) - f32(self, 0x468);
    float t = 1.0f;
    if (!albw_fcmp_ls(d, 0.0f)) {
        if (albw_fcmp_ge(d, 5.0f)) {
            t = 1.2f;
        } else {
            float s = d - 0.0f;
            s = albw_f32_from_bits(0x3E4CCCD0u) * s;
            t = s / 5.0f + t;
        }
    }
    t = albw_f32_canon(t);
    put_f32(self, 0x458, t);
    put_f32(self, 0x45C, t);
    put_f32(self, 0x460, t);
}

void ease_scale_toward_one(uint8_t* self) {   // 0x002B8AFC
    const float x = f32(self, 0x4E4);
    const float v = albw_f32_canon(albw_vfp_mla(x, 1.0f - x, 0.05f));
    put_f32(self, 0x4E4, v);
    put_f32(self, 0x4E8, v);
    put_f32(self, 0x4EC, v);
}

void settle_value_478(uint8_t* self) {   // 0x0031A110
    if ((int32_t)u32(self, 0x420) > 0x14) {
        self[0x7C4] = 1;
        return;
    }
    const float p = f32(self, 0x478);
    put_f32(self, 0x478, albw_f32_canon(albw_vfp_mla(p, 0.8f - p, 0.1f)));
    put_f32(self, 0x3D4, albw_f32_canon(f32(self, 0x3D4) - 0.2f));
}

int32_t counter_score(const uint8_t* self, int32_t k, float v) {   // 0x00224FB8
    const int32_t a = (int32_t)u32(self, 0x468);
    const int32_t b = (int32_t)((uint32_t)k + 15u);
    if (a < b) return 0;
    const int32_t d = (int32_t)((uint32_t)a - (uint32_t)b);
    const int32_t c = (int32_t)0xFE93E93Fu;
    if (d < 50) return c;
    if (d >= 60) return albw_f32_to_s32(v);
    const int32_t prod = (int32_t)((uint32_t)(60 - d) * (uint32_t)c);
    return prod / 10;
}

int32_t round_times_60(float value) {   // 0x00429F94
    float v = value * 60.0f;
    if (albw_fcmp_ge(v, 0.0f)) v = v + 0.5f;
    else v = v - 0.5f;
    return albw_f32_to_s32(v);
}

void set_nonnegative_c4(uint8_t* self, float x) {   // 0x0040D914
    if (albw_fcmp_lo(x, 0.0f)) x = 0.0f;
    put_f32(self, 0xC4, x);
}

uint8_t step_index(uint8_t a, int32_t b, int32_t c) {   // 0x002AB1CC
    if (b == 0 || a == 30) return a;
    if ((uint32_t)a - 14u > 3u) return a;
    float v = (float)(int32_t)((uint32_t)a + (uint32_t)b + 1u);
    if (albw_fcmp_gt(v, 17.0f)) v = 17.0f;
    const int32_t i = albw_f32_to_s32(v);
    float w = (float)(int32_t)((uint32_t)i - 1u);
    const float lo = (float)(uint32_t)(((uint32_t)c ^ 1u) + 14u);
    if (albw_fcmp_lo(w, lo)) w = lo;
    return (uint8_t)(uint32_t)albw_f32_to_s32(w);
}

void start_turn(uint8_t* self, float distance, float degrees, uint32_t duration) {   // 0x002F14EC
    put_f32(self, 0xC70, distance);
    const float product = degrees * 11930465.0f;     // 2^32 / 360, as a float
    put_u32(self, 0xC68, (uint32_t)float_bits_to_s64(albw_f32_bits(product)));
    put_u32(self, 0xC78, duration);
    put_f32(self, 0xC7C, duration == 0 ? 0.0f : 1.0f / (float)duration);
    put_u32(self, 0xC74, 0u);
}

void chase_integer(uint32_t& value, int32_t target, float rate) {   // 0x0051D2CC
    const float gap = (float)(int32_t)((uint32_t)target - value);
    const int32_t move = albw_f32_to_s32(gap * rate);
    value = (uint32_t)move + value;
}

void chase_angle_toward_zero(uint8_t* self) {   // 0x005142F8
    uint32_t value = u32(self, 0x3E8);
    chase_integer(value, 0, 0.18f);
    put_u32(self, 0x3E8, value);
}

void start_ramp(uint8_t* self, float a, float b) {   // 0x00489A8C
    const float cur = f32(self, 0x4);
    uint32_t steps = 0;
    if (!albw_fcmp_eq(cur, a)) {
        put_f32(self, 0x8, a);
        const float d = cur - a;
        if (albw_fcmp_lo(d, 0.0f)) b = albw_f32_from_bits(albw_f32_bits(b) ^ 0x80000000u);
        put_f32(self, 0xC, b);
        steps = albw_f32_to_u32(d / b) + 1u;
    }
    put_u32(self, 0x10, steps);
}

void init_motion_vectors(uint8_t* self, uint8_t v, float a, float b, float c, float d, float e) {   // 0x001E5B90
    self[0x475] = v;
    static const int offsets[4] = {0x478, 0x484, 0x490, 0x49C};
    for (int k = 0; k < 4; k++) {
        put_f32(self, offsets[k], a);
        put_f32(self, offsets[k] + 4, b);
        put_f32(self, offsets[k] + 8, c);
    }
    put_f32(self, 0x4A4, albw_f32_canon(c + d));
    put_f32(self, 0x3DC, 0.0f);
    put_f32(self, 0x3E0, 0.0f);
    put_f32(self, 0x3E4, e);
}

void set_nonnegative_3c(uint8_t* self, float x) {   // 0x00407F88
    if (albw_fcmp_lo(x, 0.0f)) x = 0.0f;
    put_f32(self, 0x3C, x);
}

float hermite_segment(float x, float x0, float y0, float t0, float x1, float y1, float t1) {   // 0x0068C7E0
    const float d = x - x0;
    const float span = x1 - x0;
    const float u = d / span;
    float u2 = u * u;
    const float q = albw_vfp_nmls(u, u, u);        // u * u - u
    const float r = q * u;
    u2 = albw_vfp_mls(u2, r, 2.0f);                // u2 - 2 r
    const float h = r - q;
    float v = y0;
    v = albw_vfp_mls(v, u2, y0);
    v = albw_vfp_mla(v, u2, y1);
    v = albw_vfp_mla(v, h, t0);
    v = albw_vfp_mla(v, r, t1);
    return albw_f32_canon(v);
}

void blend_bytes(uint8_t* dst, const uint8_t* p1, const uint8_t* p2, float t) {   // 0x0051D3EC
    for (int k = 0; k < 4; k++) {
        const float to = (float)(uint32_t)p2[k];
        const float from = (float)(uint32_t)p1[k];
        dst[k] = (uint8_t)albw_f32_to_u32(hermite_segment(t, 0.0f, from, 0.0f, 1.0f, to, 1.0f));
    }
}

// 0x00688C34
bool step_toward(float& value, float target, float step) {
    const float v = value;
    if (!(v < target)) {
        if (!(v > target))
            return true;
        const float next = v - step;
        if (!(next <= target) && !(next > v)) {
            value = next;
            return false;
        }
        value = target;
        return true;
    }
    const float next = v + step;
    if (target <= next || v > next) {
        value = target;
        return true;
    }
    value = next;
    return false;
}

// 0x0068C794
bool approach(float& value, float target, float rate, float minStep, float maxStep) {
    float step = (target - value) * rate;
    if (!(step > 0.0f))
        step = -step;
    if (step < minStep)
        step = minStep;
    else if (step > maxStep)
        step = maxStep;
    return step_toward(value, target, step);
}

}  // namespace albw
