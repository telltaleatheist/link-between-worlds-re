// A wave that swings and dies away over a number of frames, after an optional delay. Each starts from its address (USA
// build). A wave is 0x18 bytes: its length in frames (u16 at +0), the swing's size (float at +4), its speed (float at +8),
// a byte at +0xD that picks the cosine form, the frames left (u16 at +0x10), the frames of delay left (u16 at +0x12) and
// the value it gives this frame (float at +0x14).
#ifndef ALBW_GAME_ENGINE_FADING_WAVE_H
#define ALBW_GAME_ENGINE_FADING_WAVE_H

#include <cstdint>

#include "mtx_math.h"

namespace albw {

// 0x00394E74: one frame of the wave. False, and nothing changed, once no frames are left. While the delay runs the value
// is 0. Then, with t = frames left / length (0 for a length of 0) and the angle = (length - frames left) x g_00709A38 x
// speed, cut to an integer: the value is sin(angle) x t x size, or (cos(angle) - 1) x t x size with the byte at +0xD set,
// from the game's sine table, negated when the speed is below 0.
bool fading_wave_step(uint8_t* wave, const SinCosTable& table);

// 0x00351CB0: one frame of the two waves at +0x14 and +0x2C, clearing bit i of the byte at +0x10 when wave i has none
// left. (The original also passes i x 3 to 0x00394E74, which never reads it.)
void step_two_fading_waves(uint8_t* self, const SinCosTable& table);

}  // namespace albw

#endif
