// Small functions on ways across the ground (way_math.h), decompiled by hand.
#include "game/common/way_math.h"

#include <cmath>
#include <cstring>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "crt/arm_mathf.h"
#include "game/common/game_tables.h"
#include "game/engine/mtx_math.h"
#include "game/engine/vec_math.h"
#include "game/sead/mathf.h"

namespace albw {

// 0x004D80A4
void way_along(float out[3], uint32_t angle, float length) {
    float x, z;
    angle_table_pair(gameTables().sinCos, &x, &z, angle);
    out[0] = x * length;
    out[2] = z * length;
}

// 0x0068C690
uint32_t way_angle(const float way[3]) { return sead::angleIdx(way[2], way[0]); }

// 0x004D8490
bool shorten(float v[3], float most) {
    const float length = std::sqrt(albw_vfp_mla(albw_vfp_mla(v[0] * v[0], v[1], v[1]), v[2], v[2]));
    if (albw_fcmp_le(length, 0.0f) || albw_fcmp_le(length, most))
        return false;
    vec3_scale(v, v, most / length);
    return true;
}

// 0x0014D7F4
void spring(float at[3], float speed[3], const float goal[3], float pull, float drag) {
    float way[3];
    vec3_sub(way, goal, at);
    vec3_scale(way, way, pull);
    vec3_add(speed, speed, way);
    vec3_add(at, at, speed);
    vec3_scale(speed, speed, drag);
}

// 0x0014D8A4
bool spring(float at[3], float speed[3], const float goal[3], float pull, float drag, float rest) {
    spring(at, speed, goal, pull, drag);
    const float left = std::sqrt(albw_vfp_mla(albw_vfp_mla(speed[0] * speed[0], speed[1], speed[1]), speed[2], speed[2]));
    return albw_fcmp_lo(left, rest);
}

// 0x004D7EB0
void mtx34_standing(float out[12], uint32_t pitch, uint32_t yaw, const float place[3]) {
    const SinCosTable& table = gameTables().sinCos;
    float sinYaw, cosYaw, sinPitch = 0.0f, cosPitch = 1.0f;
    angle_table_pair(table, &sinYaw, &cosYaw, yaw);
    if (pitch != 0)
        angle_table_pair(table, &sinPitch, &cosPitch, pitch);
    const float made[12] = {cosYaw,  sinPitch * sinYaw, cosPitch * sinYaw, place[0],    //
                            0.0f,    cosPitch,          -sinPitch,         place[1],    //
                            -sinYaw, sinPitch * cosYaw, cosPitch * cosYaw, place[2]};
    for (int i = 0; i < 12; ++i)
        out[i] = made[i];
}

namespace {

constexpr int32_t kOneBits = 0x3F800000;

// The bits of a number; the 3DS's NaN has no sign, a PC's may.
uint32_t bitsOf(float x) { return albw_f32_bits(albw_f32_canon(x)); }

float dot3(const float a[3], const float b[3]) {
    return albw_vfp_mla(albw_vfp_mla(a[0] * b[0], a[1], b[1]), a[2], b[2]);
}

// `v` made 1 long into `out` when it has a length; the length.
float unit(float out[3], const float v[3]) {
    const float length = __builtin_sqrtf(dot3(v, v));
    if (length > 0.0f) {
        const float scale = 1.0f / length;
        for (int i = 0; i < 3; ++i)
            out[i] = v[i] * scale;
    }
    return length;
}

}  // namespace

// 0x004D89B8
float way_between(const float a[3], const float b[3]) {
    float u[3], v[3];
    // FIX (A): of a way with no number in it the original goes on with what its registers had (docs/fixes.md).
    if (!(unit(u, a) > 0.0f) || !(unit(v, b) > 0.0f))
        return 0.0f;
    const float dot = dot3(u, v);
    if (int32_t(bitsOf(dot)) >= kOneBits)
        return 0.0f;
    if (bitsOf(dot) >= 0xBF800000u)
        return albw_f32_from_bits(0x40490FDB);
    return albw_crt::acosf(dot);
}

// 0x004D8650
void way_turned(float out[3], const float from[3], const float to[3], const float* axis, float t) {
    if (t <= 0.0f) {
        std::memmove(out, from, 3 * sizeof(float));
        return;
    }
    if (int32_t(albw_f32_bits(t)) >= kOneBits) {   // by its bits, so a NaN by its sign: the caller's has none
        std::memmove(out, to, 3 * sizeof(float));
        return;
    }
    // FIX (A): a way whose length is no number is taken as none; the original reads what its stack or registers had.
    float u[3] = {}, v[3] = {};
    const float fromLength = unit(u, from);
    const float toLength = unit(v, to);
    const float dot = dot3(u, v);
    float one = 1.0f - t, other = t;
    if (int32_t(bitsOf(dot)) <= 0x3F7FFFEF) {
        if (bitsOf(dot) <= 0xBF7FFFEFu) {
            const float angle = albw_crt::acosf(dot);
            const float sine = albw_crt::sinf(angle);
            one = albw_crt::sinf(one * angle) / sine;
            other = albw_crt::sinf(t * angle) / sine;
        } else if (axis) {
            float side[3];
            vec3_cross(side, axis, u);   // 0x00115E10
            const float length = __builtin_sqrtf(dot3(side, side));
            if (length > 0.0f) {
                const float scale = 1.0f / length;
                for (float& c : side)
                    c *= scale;
            }
            if (length != 0.0f) {   // round by a quarter turn, then on from there
                if (int32_t(albw_f32_bits(t)) <= 0x3F000000) {
                    t = t * 2.0f;
                    std::memcpy(v, side, sizeof v);
                } else {
                    std::memcpy(u, side, sizeof u);
                    t = (t - 0.5f) * 2.0f;
                }
                const float quarter = albw_f32_from_bits(0x3FC90FDB);
                one = albw_crt::sinf(quarter * (1.0f - t));
                other = albw_crt::sinf(quarter * t);
            }
        }
    }
    const float keep = 1.0f - t;
    for (int i = 0; i < 3; ++i) {
        const float way = albw_vfp_mla(u[i] * one, other, v[i]);
        const float length = albw_vfp_mla(keep * fromLength, t, toLength);
        out[i] = albw_f32_canon(way * length);
    }
}

// 0x004D891C
void way_held(float out[3], const float from[3], const float to[3], const float* axis, float t, float most) {
    float angle = way_between(from, to);
    if (angle <= 0.0f)
        angle = -angle;
    if (!(angle > 0.0f)) {
        std::memmove(out, from, 3 * sizeof(float));
        return;
    }
    float part = angle * t;
    if (part > most)
        part = most;
    way_turned(out, from, to, axis, albw_f32_canon(part / angle));
}

}  // namespace albw
