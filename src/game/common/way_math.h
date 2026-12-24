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

// 0x0014D7F4: `at` pulled toward `goal` as a spring pulls it: `pull` of the way to it is added to `speed`, `at` moves on by `speed`,
// and `drag` is what is left of the speed afterward.
void spring(float at[3], float speed[3], const float goal[3], float pull, float drag);
// 0x0014D8A4: the same; whether the speed that is left is below `rest`.
bool spring(float at[3], float speed[3], const float goal[3], float pull, float drag, float rest);

// 0x004D7EB0: the matrix (3x4) of a thing at `place` that stands `yaw` round and is tipped by `pitch`.
void mtx34_standing(float out[12], uint32_t pitch, uint32_t yaw, const float place[3]);

// 0x004D89B8: the angle between two ways, 0 to pi; 0 when either has no length.
float way_between(const float a[3], const float b[3]);

// 0x004D8650: the way `t` of the way from `from` to `to`: the direction turned evenly, the length taken evenly. `axis`: what
// two opposite ways are turned about; with none they are mixed in a straight line, and so the direction stays `from`'s until
// half way. docs/link.md, "His head".
void way_turned(float out[3], const float from[3], const float to[3], const float* axis, float t);

// 0x004D891C: the way from `from` toward `to`, turned no further than `most` (an angle, in radians) and by `t` of the angle
// between them; its length is that far between theirs.
void way_held(float out[3], const float from[3], const float to[3], const float* axis, float t, float most);

}  // namespace albw

#endif
