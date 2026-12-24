// The effect system's per-frame work (docs/effects.md, "Each frame"): the emitters' animation curves, their matrices and
// their emission, decompiled by hand.
#ifndef ALBW_GAME_EFFECT_EFFECT_FRAME_H
#define ALBW_GAME_EFFECT_EFFECT_FRAME_H

#include <cstdint>

#include "game/effect/effect_system.h"

namespace albw {
namespace effect {

// An animation curve as the effect resource holds it: a header of five words, then `count` keys of a time and a value.
struct EffectCurveKey {
    float time, value;
};
struct EffectCurve {
    uint32_t count;    // +0x00
    uint32_t mode;     // +0x04: 1 eases between keys (3f^2 - 2f^3); anything else is straight
    uint32_t target;   // +0x08: which of the emitter's animated values (+0x168 + 4 * target) it drives
    uint32_t loop;     // +0x0C: the time wraps at the last key's (fmodf)
    uint32_t m10;      // +0x10
    // The keys follow the header in the resource's memory.
    const EffectCurveKey* keys() const { return reinterpret_cast<const EffectCurveKey*>(this + 1); }
};

// 0x003F42A4: the curve's value at `time`. Before the first key it holds the first value and after the last the last
// (unless it loops); between two keys it blends them; two keys at one time give the first's value. A curve of no keys
// reads its own header as a key, as the original does.
float curveValue(const EffectCurve* curve, float time);

// The emitter's seed (+0x88) moved on (x * 0x41C64E6D + 0x3039): the old value.
constexpr uint32_t kLcgMul = 0x41C64E6Du, kLcgAdd = 0x3039u;
uint32_t drawSeed(EmitterSlot* e);
// A draw as the original turns it into a float: the unsigned value converted, times 2^-32, in [0, 1].
inline float unitOf(uint32_t drawn) { return float(drawn) * 2.3283064365386963e-10f; }

// The sine and cosine of an angle in radians from the table at 0x006BE07C: the angle in 2^32ths of a turn (times
// 0x4E22F983, 2^32 / 2 pi, cut to an integer by 0x00114608), the top byte the row, the low 24 bits the fraction.
struct SinCos {
    float sin, cos;
};
SinCos sinCos(float angle);

// The emission shapes (the table at 0x007162E8: 0x003E83AC, 0x003E90EC, ... 15 of them, then -1): each makes an
// emitter's particles for one emission and answers the first (effect_shapes.h). Tests set them.
constexpr int kEmitShapes = 15;
extern ParticleSlot* (*gEmitShapes[kEmitShapes])(EmitterSlot* emitter);

// 0x003EA528 (and 0x003EA524, an empty instruction before it): the particle taken off its emitter's list (the second
// for kind 2, else the first) and that list's count, marked free (+0x138), and the set it started stopped
// (0x003F7BE8); its own links are left. Gives the particle that was after it.
ParticleSlot* releaseParticle(ParticleSlot* particle);
// 0x003F7BE8: the set taken off the system's list for its group, its +0x5814 cleared; its own links are left.
void unlinkSet(EffectSystem* system, SetSlot* set);
// 0x003F7B0C: the emitter stopped: its particles released, its record's buffers given back (0x003F3544, the same code
// as 0x003F3600), one emitter fewer alive in its set (a set left with none counts at the system's +0x474), its slot
// free again (+0x328) and the emitter taken off its group's list.
void killEmitter(EffectSystem* system, EmitterSlot* emitter);
// The two matrices 0x003F4750, 0x0011410C and 0x00113A34 make (the same instructions in each): localScaled from the scale, the angles (x,
// then y, then z) and the translation, then local from the angles and the translation alone.
void buildMatrices(EmitterSlot* emitter, const float scale[3], const float angle[3], const float translation[3]);
// 0x003F4750: each curve's value at the emitter's frame stored at its target; then, with flag 4, the two matrices
// built from the animated scale, angles and translation. The system is not used.
void animateEmitter(EffectSystem* system, EmitterSlot* emitter);
// 0x0011410C: new jitter from the emitter's seed (flag 2 zeroes the angles', flag 1 the translation's), and the two
// matrices from the data's scale, angles and translation with the jitter added.
void jitterEmitter(EmitterSlot* emitter);
// 0x003F44EC: on an emitter's first frame one emission; after it, one every `distanceStep` along the straight line
// from where it was to where it is (the distance clamped to the data's range, a move under the threshold none), each
// with the translations set to its point on the line and put back after.
void emitOverDistance(EffectSystem* system, const EmitterData* data, EmitterSlot* emitter);
// 0x003F77B4: an emitter's frame: its fade, its curves, its world matrices, its emissions when the frame is in its
// range (by distance, or by its wait and rate, once per offset of its set), the next wait, and the frame count. A
// faded-out emitter, or one past its range with no particles left, is stopped (0x003F7B0C, on the system at
// 0x00716288).
void updateEmitter(EffectSystem* system, EmitterSlot* emitter);
// 0x003F4A48: the same for the emitters of simple particles (data flag 0x400000): no curves, an emitter that can't fade out dies only
// at a fade of 0, and new jitter puts the emitter where its set is until the next frame.
void updateSimpleEmitter(EffectSystem* system, EmitterSlot* emitter);

}  // namespace effect
}  // namespace albw

#endif
