// The keys of NintendoWare's h3d animation curves (docs/animations.md, "The keys"): the span of two keys a frame is in,
// found and written into the curve's slot as a cubic. A curve's keys are packed in one of eight ways, by the byte at its
// +0x0D. The original has a function for each way in each of two tables, and two more for each under the second; they
// differ only in how a key is packed and in what H3dKeyForm (h3d_keys.cpp) says. 3DS-level: no game header. The binary
// has no type names; these names are ours.
#ifndef ALBW_GAME_SDK_H3D_KEYS_H
#define ALBW_GAME_SDK_H3D_KEYS_H

#include <cstdint>

#include "game/graphics/bch_file.h"
#include "game/sdk/h3d_animation.h"

namespace albw {
namespace display {

constexpr uint32_t kH3dKeyForms = 8;

// The table at 0x00714C34: the slot moved on to the span after the one it has, through the curve's end and round again
// when it must. False when `frame` is not in that span; the slot then keeps all but its rounds, which count the end
// passed. `form` is the curve's +0x0D, below kH3dKeyForms.
bool h3dNextSpan(const H3dResource& h, BchRef curve, uint32_t form, H3dFrame& slot, float frame);

// The table at 0x00714C10: the span `frame` (counted from the curve's first frame) is in, looked for from the key the
// slot has, or from where the key would be if they were evenly spread when it has none.
void h3dFindSpan(const H3dResource& h, BchRef curve, uint32_t form, H3dFrame& slot, float frame);

}  // namespace display
}  // namespace albw

#endif
