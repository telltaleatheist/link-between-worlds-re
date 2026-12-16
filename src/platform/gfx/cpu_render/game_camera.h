// The camera the game builds, put into the CPU renderer's terms (docs/cpu-render.md, "The game's camera"). The projection is the game's own
// perspective builder (0x0057F6C0) followed by its finishing step with the 3DS screen's pivot (0x0057D3E0); the view is the game's look-at
// (0x003E1B2C). The picture it gives is the 240 x 400 window the 3DS draws in, turned a quarter turn: rotate_pivot_to_landscape undoes that turn.
#pragma once
#include <cstdint>
#include <vector>

#include "cpu_render.h"

namespace albw_gfx {
namespace cpu {

struct GameCameraParams {
    float eye[3], target[3], up[3] = {0, 1, 0};
    float fov_y = 0.436332f;   // radians: 25 degrees, the in-play camera's (static init at 0x005A3F14)
    float aspect = 400.0f / 240.0f;
    float znear = 0.2f, zfar = 40.0f;
    uint32_t pivot = 1;        // the screen pivot's value in the game's globals (0x00715164)
};

// The clip z of the game's projection is 0 at the near plane and -w at the far plane, so the viewport's depth scale is -1 and offset 0.
constexpr float kGameDepthScale = -1.0f, kGameDepthOffset = 0.0f;

Camera make_game_camera(const GameCameraParams& p);

// The viewport the game's command builder (0x00563A5C, src/game/engine/viewport_math) programs for a window of x, y, width, height: registers 0x41 and
// 0x43 hold half the width and height as 24-bit floats (decoded here), 0x68 the corner. The 3DS's top screen is the 240 x 400 window at 0, 0 (the
// screen object's initializer 0x0016C9B0 stores 240.0 and 400.0). The depth registers are the constants above.
Viewport make_game_viewport(uint32_t x, uint32_t y, uint32_t width, uint32_t height);
// A 24-bit PICA float (sign bit 23, exponent bits 16 to 22 biased by 63, 16 mantissa bits) as a float.
float pica_f24_to_float(uint32_t f24);

// The portrait picture rendered through a pivoted camera (240 x 400 on the 3DS, or any multiple; rows top down) turned a quarter turn into the
// landscape one (portrait_height wide, portrait_width tall). Any bytes a pixel.
std::vector<uint8_t> rotate_pivot_to_landscape(const std::vector<uint8_t>& portrait, int portrait_width, int portrait_height, int bytes_per_pixel);

}  // namespace cpu
}  // namespace albw_gfx
