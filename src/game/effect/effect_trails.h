// Trails (docs/effects.md, "The trails"): the ribbon each particle of an emitter draws behind it, and the one an emitter draws through all
// of its particles. Both are strips of pairs of corners, written among the commands. The names are ours.
#ifndef ALBW_GAME_EFFECT_EFFECT_TRAILS_H
#define ALBW_GAME_EFFECT_EFFECT_TRAILS_H

#include "game/effect/effect_system.h"

namespace albw {
namespace effect {

// What an emitter's trails are drawn with.
struct TrailLook {
    float color[3];          // the set's color times the data's +0x4B8
    const int32_t* colors;   // which of a particle's two colors goes with the emitter's first color, and which with its second
};

// The emitter's trails written at `commands`, their end returned: what its draw ends with (Callback24B::draw).
uint32_t* drawTrails(EmitterHandler* handler, uint32_t* commands, EmitterSlot* emitter);   // 0x003F1AB8: a trail of each particle's own
uint32_t* drawRibbon(EmitterHandler* handler, uint32_t* commands, EmitterSlot* emitter);   // 0x003F23C4: one through all of them

// Two corners of a particle's trail, at place `point` of its ring; `along`: how far along the texture they are. The end.
uint32_t* putTrailCorners(uint32_t* at, const SetSlot* set, int32_t point, float strength, float along);   // 0x003F2234

// The colors and constants a strip of corners is drawn with, by the particle it belongs to; `across`: for a crossed trail's second strip.
using PutStripState = uint32_t* (*)(uint32_t* at, const ParticleSlot* particle, const TrailLook& look, bool across);
uint32_t* putTrailState(uint32_t* at, const ParticleSlot* particle, const TrailLook& look, bool across);    // 0x003F2E98
uint32_t* putRibbonState(uint32_t* at, const ParticleSlot* particle, const TrailLook& look, bool across);   // 0x003F31AC

}  // namespace effect
}  // namespace albw

#endif
