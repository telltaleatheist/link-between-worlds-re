// The table of sines and cosines at 0x006C3AB8 that angle_table_pair (0x00115154, mtx_math.h) reads.
#ifndef ALBW_GAME_ENGINE_SIN_COS_TABLE_H
#define ALBW_GAME_ENGINE_SIN_COS_TABLE_H

#include "game/engine/mtx_math.h"

namespace albw {

// 256 to a turn, each {sine, its slope, cosine, its slope}: the same values, bit for bit, as the Euler angles' table at
// 0x006A6D54, which is computed (src/crt/game_sine.h), so nothing is read from the game.
const SinCosTable& sinCosTable();

}  // namespace albw

#endif
