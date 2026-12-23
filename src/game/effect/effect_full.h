// The full particles (docs/effects.md, "The full particles"): how the second of the system's handlers moves and writes its own. They have
// all the plain ones have, and fields, a pulse, trails and child particles besides. The names are ours.
#ifndef ALBW_GAME_EFFECT_EFFECT_FULL_H
#define ALBW_GAME_EFFECT_EFFECT_FULL_H

#include "game/effect/effect_system.h"

namespace albw {
namespace effect {

// As with the plain particles, one that is written is moved by code of its own, and the two differ (docs/effects.md).
void moveFull(EmitterSlot* emitter, ParticleSlot* particle);   // 0x003EDE3C: moved, not written
void drawFull(ParticleSlot* particle);                         // 0x003F0A54: moved and written
void drawFullHeld(ParticleSlot* particle);                     // 0x003F17EC: written as it is

// 0x003EAA08: the particle's alpha (+0xA8) and size (+0xAC) at its age, for an emitter whose data has them come and go.
void pulse(const EmitterSlot* emitter, ParticleSlot* particle);

}  // namespace effect
}  // namespace albw

#endif
