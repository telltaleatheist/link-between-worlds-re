// Motion counted in steps. Each starts from its address (USA build); floats follow the VFP, nothing is fused.
#ifndef ALBW_GAME_ENGINE_STEP_MOTION_H
#define ALBW_GAME_ENGINE_STEP_MOTION_H

#include <cstdint>

namespace albw {

// 0x004F8184: the starting speed that carries a value from `from` to `to` in n steps when the speed drops by `drop` each
// step: (to - S - from) / n, where S = -drop - 2 drop - ... - n drop is summed step by step. armcc's fast mode summed it in
// two halves (odd steps and even steps, docs/arm-arithmetic.md, "What armcc emitted"), and so does this. n = 0 divides by zero.
float start_speed_to_reach(uint32_t n, float drop, float from, float to);

}  // namespace albw

#endif
