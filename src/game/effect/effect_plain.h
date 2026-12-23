// The plain particles (docs/effects.md, "The plain particles"): how the first and the third of the system's handlers move and write
// theirs. One quad each, with no fields and no trail. The names are ours.
#ifndef ALBW_GAME_EFFECT_EFFECT_PLAIN_H
#define ALBW_GAME_EFFECT_EFFECT_PLAIN_H

#include "game/effect/effect_system.h"

namespace albw {
namespace effect {

// The first handler's (0x003F43DC). A particle that is written is moved by code of its own, and one that is not by the steps of
// effect_motion.h; the two differ (docs/effects.md).
void movePlain(EmitterSlot* emitter, ParticleSlot* particle);   // 0x003ED794: moved, not written
void drawPlain(ParticleSlot* particle);                         // 0x003EF924: moved and written
void drawPlainHeld(ParticleSlot* particle);                     // 0x003F13CC: written as it is

// The third handler's (0x003F4D34), for the particles startSimpleParticle starts: always gravity and drag, a turn about one axis, one
// texture.
void moveSimple(EmitterSlot* emitter, ParticleSlot* particle);   // 0x003EDB8C
void drawSimple(ParticleSlot* particle);                         // 0x003F06D8
void drawSimpleHeld(ParticleSlot* particle);                     // 0x003F167C

}  // namespace effect
}  // namespace albw

#endif
