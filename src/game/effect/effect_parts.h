// What the handlers' own code for moving and writing a particle has in common (docs/effects.md, "The plain particles", "Child
// particles" and "The full particles"). The original has each of these inline, in every function that uses it. The names are ours.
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

// EmitterData::particleFlags, as the first two handlers read it.
constexpr uint32_t kChangesColor[2] = {0x100, 0x200};   // 0x006B4D70
constexpr uint32_t kFacesMotion = 0x10, kScrolls = 0x400, kScrolls2 = 0x800, kPattern = 0x2000, kPattern2 = 0x4000,
                   kSecondTexture = 0x10000;

// EmitterData::flags: new particles go to the end of the list. What moves them unwritten then goes from the end, the oldest last.
constexpr uint32_t kLinksAtEnd = 0x400;

// `motion`, the way a particle went, kept at +0x14 unless it is about 0.
void keepMotion(ParticleSlot* particle, const float motion[3]);
// What is kept there, turned into the world's directions.
void faceMotion(ParticleSlot* particle);
inline void turnTo(ParticleSlot* particle, const float motion[3]) {
    keepMotion(particle, motion);
    faceMotion(particle);
}

// The alpha and the size at the particle's age. FIX (A): without their numbers the original reads through null, at `at`.
void fade(ParticleSlot* particle, uint32_t at);
void resize(ParticleSlot* particle, uint32_t at);
// The spin, less by the data's drag.
void slowSpin(ParticleSlot* particle);
// The second texture's scroll, but for its first two numbers (the data's +0x3EC).
void scrollSecond(ParticleSlot* particle, const EmitterData& data);
// The second texture of a particle that isn't written: its pattern and its scroll, by the emitter's flags. `at`: the original's
// read of the pattern's cell.
void playSecondTexture(ParticleSlot* particle, const EmitterSlot* emitter, uint32_t at);

// How tall a particle is drawn: its size, and more by the data's share of its speed.
float drawnHeight(const ParticleSlot* particle);

// A place in the emitter's space, in the world's.
void placeInWorld(float out[3], const float worldScaled[12], const float place[3]);

// Words of a particle's commands: one number, or `n` in a row with the last one first.
void put(uint32_t* at, float x);
void putBackward(uint32_t* at, const void* words, int n);

// What every quad's block has; its handler puts in the rest, and the writer that comes next (gParticleWriters) finishes it. Some of its
// words are nobody's: they stay as they were. `worldScaled` places the particle; `at`: the original's first write.
uint32_t* writeBlock(const ParticleSlot* particle, const float worldScaled[12], uint32_t at);
// The block with all a particle has: both textures, and the way it goes when its emitter asks for it.
void writeWhole(const ParticleSlot* particle, float height, uint32_t at);

}  // namespace effect
}  // namespace albw

#endif
