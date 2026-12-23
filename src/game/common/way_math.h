// Small functions on ways across the ground that many places in the game call: an angle turns from +z toward +x, a full turn
// being 2^32.
#ifndef ALBW_GAME_COMMON_WAY_MATH_H
#define ALBW_GAME_COMMON_WAY_MATH_H

#include <cstdint>

namespace albw {

// 0x004D80A4: x and z of the way `length` long at `angle`; out[1] is left alone.
void way_along(float out[3], uint32_t angle, float length);

// 0x0068C690: the angle of `way`, its y not read; 0 for none.
uint32_t way_angle(const float way[3]);

// 0x004D8490: `v` made `most` long when it is longer; whether it was. With a NaN it is left alone.
bool shorten(float v[3], float most);

}  // namespace albw

#endif
