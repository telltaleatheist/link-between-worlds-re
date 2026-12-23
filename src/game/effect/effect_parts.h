// What the handlers' own code for moving and writing a particle has in common (docs/effects.md, "The plain particles" and "Child
// particles"). The original has each of these inline, in every function that uses it. The names are ours.
#ifndef ALBW_GAME_EFFECT_EFFECT_PARTS_H
#define ALBW_GAME_EFFECT_EFFECT_PARTS_H

#include <cstdint>

#include "game/effect/effect_system.h"

namespace albw {
namespace effect {

inline void addTo(float* to, const float* by, int n) {
    for (int k = 0; k < n; ++k)
        to[k] = to[k] + by[k];
}

// `motion`, the way a particle went, kept at +0x14 unless it is about 0, and what is kept there turned into the world's directions.
void turnTo(ParticleSlot* particle, const float motion[3]);

// A place in the emitter's space, in the world's.
void placeInWorld(float out[3], const float worldScaled[12], const float place[3]);

// Words of a particle's commands: one number, or `n` in a row with the last one first.
void put(uint32_t* at, float x);
void putBackward(uint32_t* at, const void* words, int n);

// What every quad's block has; its handler puts in the rest, and the writer that comes next (gParticleWriters) finishes it. Some of its
// words are nobody's: they stay as they were. `worldScaled` places the particle; `at`: the original's first write.
uint32_t* writeBlock(const ParticleSlot* particle, const float worldScaled[12], uint32_t at);

}  // namespace effect
}  // namespace albw

#endif
