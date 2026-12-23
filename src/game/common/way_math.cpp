// Small functions on ways across the ground (way_math.h), decompiled by hand.
#include "game/common/way_math.h"

#include <cmath>

#include "crt/arm_arith.h"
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

}  // namespace albw
