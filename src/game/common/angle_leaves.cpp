#include "game/common/angle_leaves.h"

#include "crt/arm_arith.h"
#include "game/crt/float_to_s64.h"

namespace albw {

uint32_t angle_size(uint32_t angle) { return int32_t(angle) < 0 ? 0u - angle : angle; }   // 0x0058E2B8

bool step_angle(uint32_t& angle, uint32_t target, int32_t most) {   // 0x0051D27C
    if (most != INT32_MIN) {
        const int32_t way = int32_t(target - angle);
        if (way > most) {
            angle += uint32_t(most);
            return false;
        }
        if (-most > way) {
            angle -= uint32_t(most);
            return false;
        }
    }
    angle = target;
    return true;
}

bool ease_angle(uint32_t& angle, uint32_t target, int32_t least, int32_t most, float ratio) {   // 0x0051D2F4
    const float way = float(int32_t(target - angle));
    int32_t step = int32_t(angle_size(uint32_t(albw_f32_to_s32(way * ratio))));
    if (step == INT32_MIN)
        step = most;
    if (step < least)
        step = least;
    else if (most < step)
        step = most;
    return step_angle(angle, target, step);
}

uint32_t angle_between(uint32_t from, uint32_t to, float share) {   // 0x0051D0B0
    constexpr float kDegrees = 360.0f / 4294967296.0f;
    float a = float(from) * kDegrees, b = float(to) * kDegrees;
    const float way = b - a;
    if (way > 180.0f)
        a = a + 360.0f;
    else if (way < -180.0f)
        b = b + 360.0f;
    return uint32_t(float_bits_to_s64(albw_f32_bits(albw_vfp_mla(a, b - a, share) * 11930465.0f)));
}

}  // namespace albw
