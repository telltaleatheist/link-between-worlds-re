// The emission shapes (the table at 0x007162E8; docs/effects.md, "The shapes"), decompiled by hand: each makes an
// emitter's particles for one emission, places them and starts them (effect_emit.h).
#ifndef ALBW_GAME_EFFECT_EFFECT_SHAPES_H
#define ALBW_GAME_EFFECT_EFFECT_SHAPES_H

#include "game/effect/effect_system.h"

namespace albw {
namespace effect {

// Every shape: the emissions owed this frame (the emitter's +0x22C, below), then that many particles taken from the
// system at 0x00716288, each placed, pushed outward when the data's +0x310 is set and started; then the emitter's flag 8.
// Each answers the first particle it took, or null (and leaves the flag) when none were owed.

ParticleSlot* emitPoint(EmitterSlot* emitter);    // 0x003E83AC, shape 0: at the emitter, along random unit vectors
ParticleSlot* emitCircle(EmitterSlot* emitter);   // 0x003E90EC, shape 1: on an ellipse round y, outward
ParticleSlot* emitSphere(EmitterSlot* emitter);   // 0x003E9470, shape 4: on an ellipsoid or a cap of it, outward
ParticleSlot* emitBox(EmitterSlot* emitter);      // 0x003E9B28, shape 11: in a box less a core, outward
ParticleSlot* emitLine(EmitterSlot* emitter);     // 0x003EEC6C, shape 12: along z, all at one speed along z
ParticleSlot* emitDisc(EmitterSlot* emitter);     // 0x003EAA88, shape 3: on a disc or ring in xz, outward
ParticleSlot* emitBall(EmitterSlot* emitter);     // 0x003EAE54, shape 7: in a sphere filled from its surface in, outward
ParticleSlot* emitCylinder(EmitterSlot* emitter); // 0x003EA164, shape 8: on a cylinder round y, outward
ParticleSlot* emitTube(EmitterSlot* emitter);     // 0x003EB748, shape 9: in a cylinder filled from its surface in, outward
ParticleSlot* emitRectangle(EmitterSlot* emitter);   // 0x003EA664, shape 14: on a rectangle's edges in xz, outward
ParticleSlot* emitSpacedCircle(EmitterSlot* emitter);  // 0x003EC2CC, shape 2: evenly round an ellipse round y, outward
ParticleSlot* emitSolid(EmitterSlot* emitter);   // 0x003EC6A4, shape 5: at a list's points (a regular solid's), outward
ParticleSlot* emitSpread(EmitterSlot* emitter);  // 0x003ECD88, shape 6: at a list's points (spread over the sphere)
ParticleSlot* emitBoxFaces(EmitterSlot* emitter);   // 0x003EE804, shape 10: on a box's faces, outward
ParticleSlot* emitSpacedLine(EmitterSlot* emitter);  // 0x003EBE38, shape 13: evenly along z, all at one speed along z

}  // namespace effect
}  // namespace albw

#endif
