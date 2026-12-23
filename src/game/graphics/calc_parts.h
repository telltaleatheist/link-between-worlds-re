// What the functions of the render task's calc share (docs/render-task.md, "The calc").
#ifndef ALBW_GAME_GRAPHICS_CALC_PARTS_H
#define ALBW_GAME_GRAPHICS_CALC_PARTS_H

#include <cstdint>

namespace albw {

namespace display {

// How much of the way left to go a count of `frames` steps, each `step` of the whole, takes at step `count`, as three
// of the calc's functions have it inline: 0 with no steps, all of it at the last and at most all of it.
float fadeShare(uint32_t count, uint32_t frames, float step);

// 0x0049C154: the color `share` of the way from `a` to `b` (held to 0 to 1, a NaN kept), each of the four parts.
void mixColors(float out[4], const float a[4], const float b[4], float share);

}  // namespace display
}  // namespace albw

#endif
