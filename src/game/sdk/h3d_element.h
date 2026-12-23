// NintendoWare's h3d animation elements as the game's camera reads them: the numbers of one element at a frame, each a
// constant, a curve or not there, and a curve's value with nothing kept from one read to the next (docs/animations.md,
// "How a camera's animation is read"). All are read from a .bch file as its loader leaves it. 3DS-level: no game header.
// The binary has no type names; these names are ours.
#ifndef ALBW_GAME_SDK_H3D_ELEMENT_H
#define ALBW_GAME_SDK_H3D_ELEMENT_H

#include <cstdint>

#include "game/graphics/bch_file.h"

namespace albw {
namespace display {

// An animation's record in its file; none while `file` is null.
struct H3dAnimationRef {
    const H3dResource* file = nullptr;
    BchRef record;

    explicit operator bool() const { return file != nullptr; }
};

// 0x005670A0: the curve's value at `frame`, its keys searched each time. How the keys are packed (+0x0D) and what lies
// between two of them (+0x0C: a step, a straight line, a cubic) pick one of 22 functions (the table at 0x00714BB0).
float h3dCurveAt(const H3dResource& h, BchRef curve, float frame);

// An element's numbers at `frame` written into `out`; what the element has not is left as it was.
// One: 0x006911F4. Three: 0x00691234. Nine (a scale, a turn and a place): 0x00690C88.
void h3dReadOne(float* out, const H3dResource& h, BchRef element, float frame);
void h3dReadThree(float out[3], const H3dResource& h, BchRef element, float frame);
void h3dReadNine(float out[9], const H3dResource& h, BchRef element, float frame);

}  // namespace display
}  // namespace albw

#endif
