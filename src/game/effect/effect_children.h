// Child particles (docs/effects.md, "Child particles"): those a particle of the second handler's throws off, and the trail it leaves.
// The names are ours.
#ifndef ALBW_GAME_EFFECT_EFFECT_CHILDREN_H
#define ALBW_GAME_EFFECT_EFFECT_CHILDREN_H

#include "game/effect/effect_system.h"

namespace albw {
namespace effect {

// 0x003F4E98, once a frame for each particle in the emitter's first list, after it has moved: its trail's next place laid down, when it
// has one, and child particles thrown off, when their time has come.
void leaveBehind(EmitterSlot* emitter, ParticleSlot* particle);
// 0x003F58E8: child particles started where `from` is, and put at the head of the emitter's second list.
void startChildren(EmitterSlot* emitter, const ParticleSlot* from);

// As with the plain particles, one that is written is moved by code of its own, and the two differ (docs/effects.md).
void moveChild(EmitterSlot* emitter, ParticleSlot* child);   // 0x003ED284: moved, not written
void drawChild(ParticleSlot* child);                         // 0x003EF31C: moved and written
void drawChildHeld(ParticleSlot* child);                     // 0x003F1234: written as it is

}  // namespace effect
}  // namespace albw

#endif
