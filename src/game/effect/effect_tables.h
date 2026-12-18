// The effect system's shared tables (docs/effects.md): the sine table the effect code reads (0x006BE07C, computed), the two
// tables of random vectors (0x003E70C8) and the table of 128 weights (0x003ECB98), both made in the effect heap.
#ifndef ALBW_GAME_EFFECT_EFFECT_TABLES_H
#define ALBW_GAME_EFFECT_EFFECT_TABLES_H

#include <cstdint>

namespace albw {
namespace effect {

class EffectHeap;

// One row of the table at 0x006BE07C: sine and cosine of row/256 of a turn, each with the step to the next row. The same
// values as src/crt/game_sine.h's rows, in another order, and a 257th row that is the first again; computed, not read
// from the game.
struct SineRow {
    float sin, dsin, cos, dcos;
};
constexpr int kSineRows = 257;
const SineRow* sineRows();

struct Vec3 {
    float x, y, z;
};

constexpr uint32_t kRandomVectors = 0x200;
// 0x00716454: 0x200 vectors with each coordinate drawn in [-1, 1); 0x00716458: 0x200 drawn the same way and made unit
// length. Null until 0x003E70C8 has run.
extern Vec3* gRandomVectors;
extern Vec3* gRandomDirections;
// 0x003E70C8: both tables made in `heap` (0x1800 bytes each, alignment 0x80) and filled from a xorshift generator with
// fixed seeds, so they are the same every run.
void makeRandomVectors(EffectHeap* heap);

constexpr uint32_t kWeights = 0x80;
// 0x007162C0: 128 weights, (1 + cos(2 pi i / 128)) / 2 as the table at 0x006BE07C gives it. Null until 0x003ECB98 has run.
extern float* gWeights;
// 0x003ECB98: the table made in `heap` (0x200 bytes, alignment 0x80) and filled.
void makeWeights(EffectHeap* heap);

}  // namespace effect
}  // namespace albw

#endif
