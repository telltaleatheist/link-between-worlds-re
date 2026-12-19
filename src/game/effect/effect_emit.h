// A new particle taken and started (docs/effects.md, "A particle's start"), decompiled by hand: what every emission
// shape (the table at 0x007162E8) does with each particle it makes.
#ifndef ALBW_GAME_EFFECT_EFFECT_EMIT_H
#define ALBW_GAME_EFFECT_EFFECT_EMIT_H

#include <cstdint>

#include "game/effect/effect_system.h"
#include "game/sead/random.h"

namespace albw {
namespace effect {

// 0x003F856C: the next free particle of the system's ring after its cursor (+0x330, wrapping by +0x458), trying at most
// +0x44C of them; it is counted (+0x478) and given `kind` (+0x14C). Null when every one tried is in use.
ParticleSlot* takeParticle(EffectSystem* system, int32_t kind);

// 0x003E8698: the particle put in its emitter's first list, at its end when the data's flag 0x400 is set and at its
// head otherwise, and counted.
void linkParticle(EmitterSlot* emitter, ParticleSlot* particle);

// 0x00112388: the effect library's own random generator (0x007A3548), whose state its static initializer 0x005A819C
// sets to 1, 0x6C078967, 0x714ACB41, 0x48077044. Its other callers (0x00111F60, 0x001124F0, 0x003F614C) only draw from
// it (docs/effects.md).
sead::Random& effectRandom();

// 0x003E8730: a simple particle started (the data's flag 0x400000): kind 3; its velocity from the direction, the speed,
// a random vector and itself; the set's velocity; its random number from effectRandom(); its life, alpha and scale over
// its life, angles and spin, colors and the drawn numbers; then linked (0x003E8698).
void startSimpleParticle(EmitterSlot* emitter, ParticleSlot* particle);

// 0x003E728C: a particle started: as 0x003E8730, but its position moved by a random unit vector, its direction spread
// over the data's cone, the emitter's own motion since its last frame added, its random number from the emitter's seed,
// its scale from the emitter's curves when one drives target 17, random texture cells, more drawn numbers, and (data
// +0x328 of 5) an emitter set of its own.
void startParticle(EmitterSlot* emitter, ParticleSlot* particle);

}  // namespace effect
}  // namespace albw

#endif
