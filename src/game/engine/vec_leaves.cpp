#include "vec_leaves.h"

#include <cmath>

#include "../../crt/arm_float.h"
#include "../../crt/arm_arith.h"
#include "../common/field_access.h"

namespace albw {

using namespace field;

void copy_position_raised(const uint8_t* self, uint8_t* out) {   // 0x00524898, 0x0052B2BC, 0x00551D70
    if (out == nullptr) return;
    put_u32(out, 0, u32(self, 0x3D0));
    const uint32_t y = u32(self, 0x3D4);
    put_u32(out, 4, y);
    put_u32(out, 8, u32(self, 0x3D8));
    put_f32(out, 4, albw_f32_canon(albw_f32_from_bits(y) + 0.5f));
}

void normalize_or_copy(uint8_t* out, const uint8_t* v, const uint8_t* fallback) {   // 0x003E1980
    const float x = f32(v, 0), y = f32(v, 4), z = f32(v, 8);
    float l = x * x;
    l = albw_vfp_mla(l, y, y);
    l = albw_vfp_mla(l, z, z);
    if (albw_fcmp_eq(l, 0.0f)) {
        const uint32_t a = u32(fallback, 0), b = u32(fallback, 4), c = u32(fallback, 8);
        put_u32(out, 8, c);
        put_u32(out, 0, a);
        put_u32(out, 4, b);
        return;
    }
    const float inv = 1.0f / sqrtf(l);
    put_f32(out, 0, albw_f32_canon(x * inv));
    put_f32(out, 4, albw_f32_canon(y * inv));
    put_f32(out, 8, albw_f32_canon(z * inv));
}

bool set_vector_length(uint8_t* v, float length) {   // 0x0068A3EC
    const float x = f32(v, 0), y = f32(v, 4), z = f32(v, 8);
    float s = x * x;
    s = albw_vfp_mla(s, y, y);
    s = albw_vfp_mla(s, z, z);
    const float norm = sqrtf(s);
    if (albw_fcmp_gt(norm, 0.0f)) {      // the original branches away on ble, which an unordered compare takes too
        const float scale = length / norm;
        put_f32(v, 0, albw_f32_canon(x * scale));
        put_f32(v, 4, albw_f32_canon(y * scale));
        put_f32(v, 8, albw_f32_canon(z * scale));
        return true;
    }
    return albw_fcmp_eq(length, 0.0f) != 0;
}

float normalize_vector_into(uint8_t* out, const uint8_t* in) {   // 0x0068A458
    const float x = f32(in, 0), y0 = f32(in, 4), z0 = f32(in, 8);
    float s = x * x;
    s = albw_vfp_mla(s, y0, y0);
    s = albw_vfp_mla(s, z0, z0);
    const float length = albw_f32_canon(sqrtf(s));
    if (albw_fcmp_gt(length, 0.0f)) {
        const float inv = 1.0f / length;
        put_f32(out, 0, albw_f32_canon(x * inv));
        put_f32(out, 4, albw_f32_canon(f32(in, 4) * inv));    // read again, after the store above
        put_f32(out, 8, albw_f32_canon(f32(in, 8) * inv));
    }
    return length;
}

void lerp_vector(uint8_t* out, const uint8_t* a, const uint8_t* b, float t) {   // 0x0068A560
    for (int k = 0; k < 3; k++) {
        const float bv = f32(b, 4 * k);
        const float av = f32(a, 4 * k);
        const float d = bv - av;
        put_f32(out, 4 * k, albw_f32_canon(albw_vfp_mla(av, d, t)));
    }
}

void add_velocity(uint8_t* self) {   // 0x003EE36C
    const float px = f32(self, 0x44), vx = f32(self, 0x50);
    const float py = f32(self, 0x48), vy = f32(self, 0x54);
    const float pz = f32(self, 0x4C), vz = f32(self, 0x58);
    put_f32(self, 0x44, albw_f32_canon(px + vx));
    put_f32(self, 0x48, albw_f32_canon(py + vy));
    put_f32(self, 0x4C, albw_f32_canon(pz + vz));
}

void spring_step(uint8_t* p, float target, float rate, float drag) {   // 0x0014D994
    const float pos = f32(p, 0), vel = f32(p, 4);
    float d = target - pos;
    d = d * rate;
    d = vel + d;
    const float newvel = d * drag;
    const float newpos = pos + d;
    put_f32(p, 0, albw_f32_canon(newpos));
    put_f32(p, 4, albw_f32_canon(newvel));
}

void copy_segment_and_measure(uint8_t* self) {   // 0x001215C0
    for (int k = 0; k < 3; k++) put_u32(self, 0x1B0 + 4 * k, u32(self, 0xC8 + 4 * k));
    for (int k = 0; k < 3; k++) put_u32(self, 0x1BC + 4 * k, u32(self, 0xD4 + 4 * k));
    const float ax = f32(self, 0x1B0), bx = f32(self, 0x1BC), ay = f32(self, 0x1B4), by = f32(self, 0x1C0);
    const float az = f32(self, 0x1B8), bz = f32(self, 0x1C4);
    const float dx = ax - bx, dy = ay - by, dz = az - bz;
    float s = dx * dx;
    s = albw_vfp_mla(s, dy, dy);
    s = albw_vfp_mla(s, dz, dz);
    put_f32(self, 0xE4, albw_f32_canon(sqrtf(s)));
    put_u32(self, 0xE8, u32(self, 0xE0));
    const uint32_t a = u32(self, 0x1CC), b = u32(self, 0x1D0), c = u32(self, 0x1D4);
    put_u32(self, 0x198, a);
    put_u32(self, 0x19C, b);
    put_u32(self, 0x1A0, c);
}

float sample_curve(const uint8_t* curve, const uint8_t* values, float x) {   // 0x00689F5C
    if (albw_fcmp_lo(x, 0.0f)) return f32(values, 0);
    const int32_t last = (int32_t)curve[3] - 1;
    const float u = x * (float)last;
    const int32_t i = albw_f32_to_s32(u);
    if (i >= last) return f32(values, (int64_t)i * 4);
    const float lo = f32(values, (int64_t)i * 4);
    const float hi = f32(values, (int64_t)i * 4 + 4);
    const float frac = u - (float)i;
    return albw_f32_canon(albw_vfp_mla(lo, hi - lo, frac));
}

void cross_product(uint8_t* out, const uint8_t* a, const uint8_t* b) {   // 0x003E2298
    const float bx = f32(b, 0), by = f32(b, 4), bz = f32(b, 8);
    const float ax = f32(a, 0), ay = f32(a, 4), az = f32(a, 8);
    float z = ax * by;
    float x = ay * bz;
    float y = az * bx;
    z = albw_vfp_mls(z, ay, bx);
    x = albw_vfp_mls(x, az, by);
    y = albw_vfp_mls(y, ax, bz);
    put_f32(out, 0, albw_f32_canon(x));
    put_f32(out, 4, albw_f32_canon(y));
    put_f32(out, 8, albw_f32_canon(z));
}

int normalize_vector_to(uint8_t* out, const uint8_t* v) {   // 0x003FBE8C
    const float x = f32(v, 0), y = f32(v, 4), z = f32(v, 8);
    float l = x * x;
    l = albw_vfp_mla(l, y, y);
    l = albw_vfp_mla(l, z, z);
    if (albw_fcmp_eq(l, 0.0f)) return 0;
    const float inv = 1.0f / sqrtf(l);
    put_f32(out, 0, albw_f32_canon(x * inv));
    put_f32(out, 4, albw_f32_canon(y * inv));
    put_f32(out, 8, albw_f32_canon(z * inv));
    return 1;
}

void move_to_position(uint8_t* self, const uint8_t* v) {   // 0x00408794
    if (self[0x80] == 0) {
        for (int k = 0; k < 3; k++) {
            const float a = f32(v, 4 * k), b = f32(self, 0x68 + 4 * k);
            put_f32(self, 0x74 + 4 * k, albw_f32_canon(a - b));
        }
    }
    const uint32_t x = u32(v, 0), y = u32(v, 4), z = u32(v, 8);
    put_u32(self, 0x70, z);
    put_u32(self, 0x68, x);
    put_u32(self, 0x6C, y);
    self[0x80] = 0;
}

void multiply_mtx34_mtx33(uint8_t* out, const uint8_t* a, const uint8_t* b) {   // 0x004916EC
    float t[9];
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            float s = f32(a, 16 * i) * f32(b, 4 * j);
            s = albw_vfp_mla(s, f32(a, 16 * i + 4), f32(b, 12 + 4 * j));
            s = albw_vfp_mla(s, f32(a, 16 * i + 8), f32(b, 24 + 4 * j));
            t[3 * i + j] = albw_f32_canon(s);
        }
    }
    for (int k = 0; k < 9; k++) put_f32(out, 4 * k, t[k]);
}

void scale_twelve_floats(uint8_t* p, float s) {   // 0x00491AFC
    float v[12];
    for (int k = 0; k < 12; k++) v[k] = f32(p, 4 * k);
    for (int k = 0; k < 12; k++) put_f32(p, 4 * k, albw_f32_canon(v[k] * s));
}

void grow_bounds(uint8_t* box, const uint8_t* v) {   // 0x0068B200
    for (int k = 0; k < 3; k++) {
        float m = f32(box, 4 * k);
        const float x = f32(v, 4 * k);
        if (albw_fcmp_gt(m, x)) m = x;
        put_f32(box, 4 * k, m);
    }
    for (int k = 0; k < 3; k++) {
        float m = f32(box, 12 + 4 * k);
        const float x = f32(v, 4 * k);
        if (albw_fcmp_le(m, x)) m = x;
        put_f32(box, 12 + 4 * k, m);
    }
}

}  // namespace albw
