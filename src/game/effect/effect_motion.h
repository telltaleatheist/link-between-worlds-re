// What moves a particle each frame, whatever draws it (docs/effects.md, "What every kind of particle shares"): the three tables of steps
// an emitter picks one each from, and the six fields its data can add. The names are ours.
#ifndef ALBW_GAME_EFFECT_EFFECT_MOTION_H
#define ALBW_GAME_EFFECT_EFFECT_MOTION_H

#include <cstdint>

#include "game/effect/effect_system.h"

namespace albw {
namespace effect {

using ParticleStep = void (*)(ParticleSlot* particle);

// The 19 steps from 0x00725730 on, in the order of the game's three tables, which lie one after another: how a particle's
// velocity changes (8, by the emitter's +0x2A8), how it turns and changes color (7 from 0x00725750, by +0x2A9), how its
// texture moves (4 from 0x0072576C, by +0x2AA).
constexpr int kMotionSteps = 8, kTurnSteps = 7, kScrollSteps = 4;
extern const ParticleStep gParticleSteps[kMotionSteps + kTurnSteps + kScrollSteps];
enum ParticleStepNumber : uint8_t {   // those that code calls by name, or has inline
    kGravityStep = 1,
    kDragStep = 2,
    kFollowStep = 3,
    kDragGravityStep = 4,
    kScrollTextureStep = kMotionSteps + kTurnSteps + 2,
};
// The step of each table for an emitter's number, called. A number past its table is the next table's; past the last, `at`
// (the call) stops ours.
void moveParticle(ParticleSlot* particle, uint8_t motion, uint32_t at);
void turnParticle(ParticleSlot* particle, uint8_t turn, uint32_t at);
void scrollParticle(ParticleSlot* particle, uint8_t scroll, uint32_t at);

// 0x003F6740: color `which` (0 or 1) of the particle at its age, from its data's three rows.
void colorOverLife(ParticleSlot* particle, int which);
// 0x003F6B40: the same a frame further on, for a particle that is written as it is moved.
void colorAsWritten(ParticleSlot* particle, int which);
// 0x003F41F8 (0x003EE3A0 and 0x003ED794 have it inline): the cell of the data's pattern for its first or second texture (0, 1) at
// the particle's age, as that texture's offset. A pattern that plays once leaves it from its end on. `at`: the original's read of
// the cell.
void playPattern(ParticleSlot* particle, const EmitterData& data, int texture, uint32_t at);

// A row of cells a texture plays through, wherever its numbers are.
struct CellRow {
    bool random, once;
    int32_t frames, count;
    const uint8_t* cells;
    uint32_t room;       // how many cells its table holds
    uint32_t across;
    const float* size;
};
// The same for any row, its offset put in `out`.
void playCells(ParticleSlot* particle, const CellRow& row, float out[2], uint32_t at);

// Gravity (`g`) added to the velocity, in the emitter's directions or, with the data's +0x17B, the world's.
void addGravity(ParticleSlot* particle, const float g[3]);

// The fields. Each reads its block of the emitter's data and answers the next one's; the handlers call those whose bits are
// set in the data's halfword at +0x54C, bit 0 first, from the first block (at the data's halfword +0x556) on.
using ParticleField = const void* (*)(EmitterSlot* emitter, ParticleSlot* particle, const void* block);
constexpr int kFields = 6;
extern const ParticleField gParticleFields[kFields];
// Those the data asks for, in their order. Inline in the original, in each piece of code that moves a particle that can have them.
void applyFields(EmitterSlot* emitter, ParticleSlot* particle);

struct RandomField {          // bit 0, 0x003EBDB4
    int32_t every;            // frames
    float amount[3];          // times the next of the 0x200 random vectors, added to the velocity
};
struct MagnetField {          // bit 1, 0x003EBB60
    float power;              // the share of the way to it the velocity is given
    float target[3];
    uint32_t axes;            // bits 0 to 2: x, y, z
    uint8_t followsEmitter;   // the target is from where the emitter is
    uint8_t pad[3];
};
struct SpinField {            // bit 2, 0x003EB564
    uint32_t angle;           // each frame, in 2^32ths of a turn
    int32_t axis;             // 0, 1, 2: about x, y, z
    float outward;            // and this far away from the axis
};
struct CollisionField {       // bit 3, 0x003EC100
    uint16_t kind;            // 0: the particle ends; 1: it bounces
    uint16_t inWorld;         // the height is the world's, not the emitter's
    float height;
    float bounce;             // the share of the speed it keeps
};
struct ConvergenceField {     // bit 4, 0x003ECC68
    uint32_t followsEmitter;
    float target[3];
    float power;              // the share of the way to it the position moves
};
struct AddField {             // bit 5, 0x003EBD0C
    float amount[3];          // added to the position
    uint8_t inWorld;          // in the world's directions
    uint8_t pad[3];
};
static_assert(sizeof(RandomField) == 0x10 && sizeof(MagnetField) == 0x18 && sizeof(SpinField) == 0xC &&
                  sizeof(CollisionField) == 0xC && sizeof(ConvergenceField) == 0x14 && sizeof(AddField) == 0x10,
              "the blocks lie one after another in the effect file");

}  // namespace effect
}  // namespace albw

#endif
