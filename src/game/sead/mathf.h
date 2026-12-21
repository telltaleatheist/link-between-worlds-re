// sead's float math the game's code calls (names from sead's public decomp; not in this binary).
#ifndef ALBW_GAME_SEAD_MATHF_H
#define ALBW_GAME_SEAD_MATHF_H

#include <cstdint>

namespace sead {

// 0x004905E0, sead::Mathf::atanIdx_: the angle (a full turn is 2^32) whose tangent is `t`, from 0 to 1, by sead's table
// of 129 rows (0x006C53D8, from the player's code.bin through albw::GameTables) and a straight line across each row.
// Every caller is an inlined atan2 that divides the smaller side by the larger. The float library's own atan2f
// (0x0059069C, crt/arm_mathf.h) is called from two places in code.bin: 0x004098D0 (in 0x00409838, nw::snd's angle
// of a sound round its listener) and 0x004984A8 (in 0x00498470, not ported).
uint32_t atanIdx(float t);

// The angle of (a, b) as the game's code inlines it around atanIdx (0x003B5BC4 to 0x003B5CE0, 0x002DD998 to
// 0x002DDAB0): 0 along a, a quarter turn along b, 0 for (0, 0). Each compare takes a NaN as "less" (and as "higher"
// in the last), as the VFP's flags do. Which sead function it is: not checked.
uint32_t angleIdx(float a, float b);

}  // namespace sead

#endif
