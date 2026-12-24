// Effects and the light (docs/effects.md, "An effect and the light"): an effect takes the color of the light where it is, and some give
// light themselves.
#ifndef ALBW_GAME_EFFECT_EFFECT_LIT_H
#define ALBW_GAME_EFFECT_EFFECT_LIT_H

namespace albw {

struct Object70BB18;
struct PoolEntry40;

namespace effect {

struct ParticleSlot;
struct Slot288;

// 0x0016BCBC: `color` times the light of the area at `position`, as `set`'s file says which.
void lightByArea(const Object70BB18* lights, float color[3], const float position[3], const Slot288& set);
// 0x0016C0FC: `color` darkened as far as `position` is from the light that shines in a dark area. False, with nothing done, in an area
// that isn't dark or near that light.
bool darkenByDistance(const Object70BB18* lights, float color[3], const float position[3], const Slot288& set);

void lightSet(Slot288& set);                               // 0x00351FC0: `set`'s own color times those
void lightSetAgain(Slot288& set, const float color[3]);    // 0x00352034: `color` times those from now on; the alpha stays

// 0x0020029C, as an effect gets its color: lit, and put among those lit anew each frame when its file says so and there is room.
void lightStarted(PoolEntry40& entry);
// 0x001FFE2C, after each step of an effect that gives light: one of the two effect lights held where the newest particle of its first
// emitter is, as strong as that is opaque and as far as it is large.
void giveLight(PoolEntry40& entry);

// 0x003EEF88: the color a particle is drawn in: its own first one times its set's and its emitter's, then its alpha.
void colorOf(const ParticleSlot& particle, float out[4]);

}  // namespace effect
}  // namespace albw

#endif
