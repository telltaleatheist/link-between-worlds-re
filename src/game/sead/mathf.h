// sead's float math the game's code calls (names from sead's public decomp; not in this binary).
#ifndef ALBW_GAME_SEAD_MATHF_H
#define ALBW_GAME_SEAD_MATHF_H

#include <cstdint>

namespace sead {

// 0x004905E0, sead::Mathf::atanIdx_: the angle (a full turn is 2^32) whose tangent is `t`, from 0 to 1, by sead's table
// of 129 rows (0x006C53D8, from the player's code.bin through albw::GameTables) and a straight line across each row.
// Every caller is an inlined atan2 that divides the smaller side by the larger.
uint32_t atanIdx(float t);

}  // namespace sead

#endif
