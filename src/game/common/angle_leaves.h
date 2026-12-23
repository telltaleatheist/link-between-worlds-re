// Small functions on angles (a full turn is 2^32) that many places in the game call, the camera and the actors among them.
#ifndef ALBW_GAME_COMMON_ANGLE_LEAVES_H
#define ALBW_GAME_COMMON_ANGLE_LEAVES_H

#include <cstdint>

namespace albw {

// 0x0058E2B8: how far an angle is from 0, either way: half a turn at most.
uint32_t angle_size(uint32_t angle);

// 0x0051D27C: the angle goes to `target` the shorter way, by `most` at most (half a turn: at once). Whether it is there.
bool step_angle(uint32_t& angle, uint32_t target, int32_t most);

// 0x0051D2F4: the same by `ratio` of the way, `least` at least and `most` at most.
bool ease_angle(uint32_t& angle, uint32_t target, int32_t least, int32_t most, float ratio);

// 0x0051D0B0: the angle `share` of the way from `from` to `to`, the shorter way. It is worked out in degrees.
uint32_t angle_between(uint32_t from, uint32_t to, float share);

}  // namespace albw

#endif
