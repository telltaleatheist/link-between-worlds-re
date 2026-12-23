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

}  // namespace albw
