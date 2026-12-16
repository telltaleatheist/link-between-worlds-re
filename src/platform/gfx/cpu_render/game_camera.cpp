#include "game_camera.h"

#include "../../../game/engine/viewport_math.h"

#include <cmath>
#include <cstring>

#include "../../../game/engine/camera_math.h"
#include "../../../game/engine/projection_math.h"

namespace albw_gfx {
namespace cpu {

Camera make_game_camera(const GameCameraParams& p) {
    Camera c;
    albw::mtx34_look_at(c.view, p.eye, p.up, p.target);
    // the projection object's fields as the game keeps them (projection_math.h)
    uint8_t o[0xb8] = {};
    auto put = [&](int off, float v) { std::memcpy(o + off, &v, 4); };
    put(0x8c, -1.0f);   // the z flip (0x00715168); the second term (0x0071516C) is 0
    put(0x90, 0.0f);
    put(0x94, p.znear);
    put(0x98, p.zfar);
    put(0xa8, std::tan(p.fov_y * 0.5f));
    put(0xac, p.aspect);
    float base[16];
    albw::projection_perspective_matrix(o, base);
    albw::projection_finish_matrix(o, c.proj, base, p.pivot);
    return c;
}

float pica_f24_to_float(uint32_t v) {
    const uint32_t e = (v >> 16) & 0x7F, m = v & 0xFFFF;
    if (e == 0) return (v >> 23 & 1) ? -0.0f : 0.0f;
    const float x = std::ldexp(1.0f + (float)m / 65536.0f, (int)e - 63);
    return (v >> 23 & 1) ? -x : x;
}

Viewport make_game_viewport(uint32_t x, uint32_t y, uint32_t width, uint32_t height) {
    uint8_t rect[16];
    const uint32_t w[4] = {x, y, width, height};
    std::memcpy(rect, w, 16);
    uint32_t cmd[10];
    albw::viewport_commands(rect, cmd);
    Viewport v;
    v.half_width = pica_f24_to_float(cmd[0] & 0xFFFFFF);
    v.half_height = pica_f24_to_float(cmd[4] & 0xFFFFFF);
    v.corner_x = (int)(cmd[8] & 0xFFFF);
    v.corner_y = (int)(cmd[8] >> 16);
    v.depth_scale = kGameDepthScale;
    v.depth_offset = kGameDepthOffset;
    return v;
}

std::vector<uint8_t> rotate_pivot_to_landscape(const std::vector<uint8_t>& portrait, int pw, int ph, int bpp) {
    const int w = ph, h = pw;
    std::vector<uint8_t> out((size_t)w * h * bpp);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) std::memcpy(&out[((size_t)y * w + x) * bpp], &portrait[((size_t)x * pw + (pw - 1 - y)) * bpp], bpp);
    return out;
}

}  // namespace cpu
}  // namespace albw_gfx
