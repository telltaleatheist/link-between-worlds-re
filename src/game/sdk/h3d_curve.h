// NintendoWare's h3d animation curves (docs/animations.md, "How the game plays one"): a frame outside a curve's own
// frames brought into them, a curve's value at a frame, and the values of a baked track. All are read from a .bch file
// as its loader leaves it. 3DS-level: no game header. The binary has no type names; these names are ours.
#ifndef ALBW_GAME_SDK_H3D_CURVE_H
#define ALBW_GAME_SDK_H3D_CURVE_H

#include <cstdint>

#include "game/graphics/bch_file.h"
#include "game/sdk/h3d_animation.h"

namespace albw {
namespace display {

// 0x00566F70: `frame` brought into the range at `range` (its first and last frame, two floats, then what is done before
// the first and after the last, a byte each): 0 held at that end, 1 round again from the other end, 2 there and back,
// anything else left as it is.
float h3dWrapFrame(const uint8_t* range, float frame);

// 0x005670D8: the curve's value at `frame`. The slot the curve names (its +0x0A, in `slots`) holds the span read last
// and is read again without looking at the keys (h3d_keys.h) while the frame stays before its end.
float h3dReadCurve(const H3dResource& h, BchRef curve, const H3dFrames& slots, float frame);

// 0x0068FD18 (three floats) and 0x0068FC18 (four): a baked value, one for each frame from the range at `range` on
// (+0x0C points to them), at `frame`; between two frames, a straight line.
void h3dReadBaked3(float out[3], const H3dResource& h, BchRef range, float frame);
void h3dReadBaked4(float out[4], const H3dResource& h, BchRef range, float frame);

}  // namespace display
}  // namespace albw

#endif
