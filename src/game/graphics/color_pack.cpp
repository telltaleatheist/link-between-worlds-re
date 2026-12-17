#include "color_pack.h"

#include "../../crt/arm_float.h"
#include "../../crt/arm_arith.h"

namespace albw {

namespace {

uint32_t channel_byte(float x) {
    if (arm_fcmp(x, 1.0f).gt()) x = 1.0f;
    else if (arm_fcmp(x, 0.0f).lo()) x = 0.0f;
    return albw_f32_to_u32(albw_vfp_mla(0.5f, x, 255.0f)) & 0xFFu;
}

}  // namespace

uint32_t color_pack_rgba(const float rgba[4]) {   // 0x00420CB8
    const uint32_t r = channel_byte(rgba[0]);
    const uint32_t g = channel_byte(rgba[1]);
    const uint32_t b = channel_byte(rgba[2]);
    const uint32_t a = channel_byte(rgba[3]);
    return r | g << 8 | b << 16 | a << 24;
}

uint32_t color_pack_rgb_alpha(const float rgb[3], uint32_t alpha) {   // 0x00420DE8
    const uint32_t r = channel_byte(rgb[0]);
    const uint32_t g = channel_byte(rgb[1]);
    const uint32_t b = channel_byte(rgb[2]);
    return r | g << 8 | b << 16 | alpha << 24;
}

}  // namespace albw
