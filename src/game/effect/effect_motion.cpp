// A particle's motion, turn, color, texture and fields (effect_motion.h), decompiled by hand.
#include "game/effect/effect_motion.h"

#include <cmath>
#include <cstring>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "crt/arm_int.h"
#include "game/common/not_ported.h"
#include "game/effect/effect_tables.h"
#include "game/engine/mtx_math.h"

namespace albw {
namespace effect {

namespace {

// The runtime's unsigned divide (0x00110710): by 0, the quotient is 0 and the remainder the number divided.
struct Division {
    uint32_t quotient, remainder;
};
Division divide(uint32_t a, uint32_t b) { return b ? Division{a / b, a % b} : Division{0, a}; }

// A vector in the world's directions, in the emitter's: by the matrix's rows (its rotation turned back). The second and third
// parts of each sum are added first.
void toEmitter(float out[3], const float* m, const float v[3], const float plus[3]) {
    for (int k = 0; k < 3; ++k)
        out[k] = albw_vfp_mla(v[1] * m[4 + k], v[2], m[8 + k]) + albw_vfp_mla(plus[k], v[0], m[k]);
}

}  // namespace

void addGravity(ParticleSlot* p, const float g[3]) {
    if (p->data->worldGravity) {
        const float before[3] = {p->velocity[0], p->velocity[1], p->velocity[2]};
        toEmitter(p->velocity, p->world, g, before);
    } else {
        for (int k = 0; k < 3; ++k)
            p->velocity[k] = p->velocity[k] + g[k];
    }
}

namespace {

void applyGravity(ParticleSlot* p) { addGravity(p, p->data->gravity); }   // 0x003EF02C (0x003EF028, an empty instruction, runs on into it)
void applyDrag(ParticleSlot* p) {   // 0x003EE644
    for (float& v : p->velocity)
        v = v * p->data->drag;
}
// 0x003EE678: a particle with matrices of its own goes where its emitter goes, but does not turn with it.
void followEmitter(ParticleSlot* p) {
    const EmitterSlot* const e = p->emitter;
    for (int k = 3; k < 12; k += 4)
        std::memcpy(&p->ownWorldScaled[k], &e->worldScaled[k], 4);
    for (int k = 3; k < 12; k += 4)
        std::memcpy(&p->ownWorld[k], &e->world[k], 4);
}
void dragGravity(ParticleSlot* p) {   // 0x003EE6B0
    applyDrag(p);
    applyGravity(p);
}
void gravityFollow(ParticleSlot* p) {   // 0x003EE6E4
    applyGravity(p);
    followEmitter(p);
}
void dragFollow(ParticleSlot* p) {   // 0x003EE728
    applyDrag(p);
    followEmitter(p);
}
void gravityDragFollow(ParticleSlot* p) {   // 0x003EE790: the drag after the gravity, unlike 0x003EE6B0
    applyGravity(p);
    applyDrag(p);
    followEmitter(p);
}

void turn(ParticleSlot* p) {   // 0x003EE36C
    for (int k = 0; k < 3; ++k)
        p->angle[k] = p->angle[k] + p->angularVelocity[k];
}
void color0(ParticleSlot* p) { colorOverLife(p, 0); }   // 0x003EE34C
void color1(ParticleSlot* p) { colorOverLife(p, 1); }   // 0x003EE35C
void turnColor0(ParticleSlot* p) {   // 0x003EE5C4
    turn(p);
    colorOverLife(p, 0);
}
void turnColor1(ParticleSlot* p) {   // 0x003EE604
    turn(p);
    colorOverLife(p, 1);
}
void bothColors(ParticleSlot* p) {   // 0x003EE5A4
    colorOverLife(p, 0);
    colorOverLife(p, 1);
}

void firstPattern(ParticleSlot* p) { playPattern(p, *p->data, 0, 0x003EE41C); }   // 0x003EE3A0
void scrollTexture(ParticleSlot* p) {   // 0x003EE454
    const EmitterData* const d = p->data;
    p->m7C[0] = p->m7C[0] + albw_f32_from_bits(d->cellOffset[0]);
    p->m7C[1] = p->m7C[1] + albw_f32_from_bits(d->cellOffset[1]);
    p->m7C[2] = p->m7C[2] + d->scroll2[0];
    p->m7C[3] = p->m7C[3] + d->scroll2[1];
    p->m70 = p->m70 + d->scroll70;
}
void patternScroll(ParticleSlot* p) {   // 0x003EE4B0
    firstPattern(p);
    scrollTexture(p);
}

void nothing(ParticleSlot*) {}   // 0x003EE4AC, 0x003EE348, 0x003EE450

void stepAt(int32_t first, uint8_t number, ParticleSlot* p, uint32_t at) {
    // FIX (A): the word after the last table is -1, and what follows is not functions either.
    if (first + number >= kMotionSteps + kTurnSteps + kScrollSteps)
        originalFaults(at, "a particle step past the tables from 0x00725730");
    gParticleSteps[first + number](p);
}

}  // namespace

const ParticleStep gParticleSteps[kMotionSteps + kTurnSteps + kScrollSteps] = {
    nothing, applyGravity, applyDrag, followEmitter, dragGravity, gravityFollow, dragFollow, gravityDragFollow,
    nothing, turn, color0, color1, turnColor0, turnColor1, bothColors,
    nothing, firstPattern, scrollTexture, patternScroll,
};

void moveParticle(ParticleSlot* p, uint8_t motion, uint32_t at) { stepAt(0, motion, p, at); }
void turnParticle(ParticleSlot* p, uint8_t number, uint32_t at) { stepAt(kMotionSteps, number, p, at); }
void scrollParticle(ParticleSlot* p, uint8_t scroll, uint32_t at) { stepAt(kMotionSteps + kTurnSteps, scroll, p, at); }

// 0x003F41F8
void playPattern(ParticleSlot* p, const EmitterData& d, int texture, uint32_t at) {
    const TexturePattern& t = d.patterns[texture];
    playCells(p, {t.random != 0, t.once != 0, t.frames, t.count, t.cells, sizeof t.cells, texture == 0 ? d.cellsAcross : d.cellsAcross2,
                  texture == 0 ? d.cellSize : d.cellSize2}, texture == 0 ? p->cell : p->cell2, at);
}

void playCells(ParticleSlot* p, const CellRow& pattern, float out[2], uint32_t at) {
    const int32_t frames = pattern.frames, count = pattern.count;
    uint32_t cell = uint32_t(frames == 0 ? albw_s32_divmod(albw_s32_mul(p->age, count), p->life).quotient
                                         : albw_s32_divmod(p->age, frames).quotient);
    if (pattern.once && uint32_t(count) <= cell)
        return;
    if (frames != 0 && !pattern.once && pattern.random)
        cell += p->random;
    cell = divide(cell, uint32_t(count)).remainder;
    // FIX (A): a pattern longer than its table reads on into what follows it.
    if (cell >= pattern.room)
        originalFaults(at, "a texture pattern's place past its cells");
    const Division place = divide(pattern.cells[cell], pattern.across);
    out[0] = pattern.size[0] * float(int32_t(place.remainder));
    out[1] = pattern.size[1] * float(int32_t(place.quotient));
}

namespace {

void colorAt(ParticleSlot* p, int which, int32_t at) {
    const EmitterData* const d = p->data;
    int32_t period = albw_s32_divmod(p->life, d->colorRepeat[which]).quotient;
    if (period == 0)
        period = p->life;
    if (d->colorRandom[which])
        at = albw_s32_add(at, int32_t(p->random >> 6));
    at = albw_s32_divmod(at, period).remainder;
    const ColorRow* const rows = d->colors[which];
    uint32_t* const out = p->colors[which];
    int32_t mark[3];
    for (int k = 0; k < 3; ++k)
        mark[k] = albw_s32_mul(d->colorMarks[k][which], period) / 100;
    if (at < mark[0]) {
        std::memcpy(out, rows[0].words, sizeof rows[0].words);
        return;
    }
    if (at >= mark[1] && at >= mark[2]) {
        std::memcpy(out, rows[2].words, sizeof rows[2].words);
        return;
    }
    const int k = at < mark[1] ? 0 : 1;
    const float share = float(albw_s32_sub(at, mark[k])) / float(albw_s32_sub(mark[k + 1], mark[k]));
    for (int i = 0; i < 3; ++i) {
        const float from = albw_f32_from_bits(rows[k].words[i]), to = albw_f32_from_bits(rows[k + 1].words[i]);
        out[i] = albw_f32_bits(albw_vfp_mla(from, to - from, share));
    }
}

}  // namespace

void colorOverLife(ParticleSlot* p, int which) { colorAt(p, which, albw_s32_sub(p->age, 1)); }   // 0x003F6740
void colorAsWritten(ParticleSlot* p, int which) { colorAt(p, which, p->age); }                   // 0x003F6B40

namespace {

// Where the emitter is, in the particle's own space.
// FIX (A): with a matrix that has no inverse (a scale of 0) the original goes on with what its stack held; ours with zeros.
void emitterPlace(float out[3], const EmitterSlot* e, const ParticleSlot* p) {
    const float place[3] = {e->world[3], e->world[7], e->world[11]};
    float inverse[12] = {};
    mtx34_try_inverse(inverse, e->ownMatrices ? p->ownWorldScaled : e->worldScaled);   // 0x00114F58: its answer is not read
    mtx34_transform_point(out, inverse, place);                                       // 0x00115074
}

const void* randomField(EmitterSlot* e, ParticleSlot* p, const void* block) {   // 0x003EBDB4
    const RandomField* const f = static_cast<const RandomField*>(block);
    if (albw_s32_divmod(p->age, f->every).remainder == 0) {
        if (!gRandomVectors)
            originalFaults(0x003EBE0C, "no random vectors at 0x00716454: read through null");
        const Vec3& v = gRandomVectors[e->vectorIndex & 0x1FF];
        e->vectorIndex = uint16_t(e->vectorIndex + 1);
        p->velocity[0] = albw_vfp_mla(p->velocity[0], v.x, f->amount[0]);
        p->velocity[1] = albw_vfp_mla(p->velocity[1], v.y, f->amount[1]);
        p->velocity[2] = albw_vfp_mla(p->velocity[2], v.z, f->amount[2]);
    }
    return f + 1;
}

const void* magnetField(EmitterSlot* e, ParticleSlot* p, const void* block) {   // 0x003EBB60
    const MagnetField* const f = static_cast<const MagnetField*>(block);
    float place[3] = {};
    if (f->followsEmitter)
        emitterPlace(place, e, p);
    for (int k = 0; k < 3; ++k) {
        if (!(f->axes >> k & 1))
            continue;
        const float target = f->followsEmitter ? place[k] + f->target[k] : f->target[k];
        const float v = p->velocity[k];
        p->velocity[k] = albw_vfp_mla(v, (target - p->position[k]) - v, f->power);
    }
    return f + 1;
}

const void* spinField(EmitterSlot*, ParticleSlot* p, const void* block) {   // 0x003EB564
    const SpinField* const f = static_cast<const SpinField*>(block);
    const SineRow& row = sineRows()[f->angle >> 24];
    const float part = float(f->angle & 0xFFFFFF) * 5.9604644775390625e-08f;
    const float sin = albw_vfp_mla(row.sin, row.dsin, part), cos = albw_vfp_mla(row.cos, row.dcos, part);
    if (f->axis >= 0 && f->axis <= 2) {
        float& a = p->position[(f->axis + 1) % 3];
        float& b = p->position[(f->axis + 2) % 3];
        const float a0 = a, b0 = b;
        a = albw_vfp_mla(a0 * cos, b0, sin);
        b = albw_vfp_mls(b0 * cos, a0, sin);
        if (!albw_fcmp_eq(f->outward, 0.0f)) {
            const float away = albw_vfp_mla(a * a, b, b);
            if (albw_fcmp_hi(away, 0.0f)) {   // a NaN goes on
                const float share = (1.0f / std::sqrt(away)) * f->outward;
                a = albw_vfp_mla(a, a, share);
                b = albw_vfp_mla(b, b, share);
            }
        }
    }
    return f + 1;
}

const void* collisionField(EmitterSlot* e, ParticleSlot* p, const void* block) {   // 0x003EC100
    const CollisionField* const f = static_cast<const CollisionField*>(block);
    if (!f->inWorld) {
        if (f->kind <= 1 && albw_fcmp_lo(p->position[1], f->height)) {
            p->position[1] = f->height;
            if (f->kind == 0)
                p->age = p->life;
            else
                p->velocity[1] = -(p->velocity[1] * f->bounce);
        }
        return f + 1;
    }
    const float* const m = e->ownMatrices ? p->ownWorldScaled : e->worldScaled;
    float place[3];
    mtx34_transform_point(place, m, p->position);   // 0x00115074
    if (f->kind > 1 || !albw_fcmp_lo(place[1], f->height))
        return f + 1;
    if (f->kind == 0) {   // it ends where it is, under the height
        p->age = p->life;
        return f + 1;
    }
    place[1] = f->height + 0.0001f;
    float v[3];
    for (int r = 0; r < 3; ++r)
        v[r] = albw_vfp_mla(albw_vfp_mla(m[4 * r] * p->velocity[0], m[4 * r + 1], p->velocity[1]), m[4 * r + 2], p->velocity[2]);
    v[1] = -(v[1] * f->bounce);
    float inverse[12] = {};   // FIX (A): as emitterPlace's
    mtx34_try_inverse(inverse, m);   // 0x00114F58
    mtx34_transform_point(p->position, inverse, place);
    for (int r = 0; r < 3; ++r)
        p->velocity[r] = albw_vfp_mla(albw_vfp_mla(inverse[4 * r] * v[0], inverse[4 * r + 1], v[1]), inverse[4 * r + 2], v[2]);
    return f + 1;
}

const void* convergenceField(EmitterSlot* e, ParticleSlot* p, const void* block) {   // 0x003ECC68
    const ConvergenceField* const f = static_cast<const ConvergenceField*>(block);
    float place[3] = {};
    if (f->followsEmitter)
        emitterPlace(place, e, p);
    for (int k = 0; k < 3; ++k) {
        const float target = f->followsEmitter ? place[k] + f->target[k] : f->target[k];
        p->position[k] = albw_vfp_mla(p->position[k], target - p->position[k], f->power);
    }
    return f + 1;
}

const void* addField(EmitterSlot*, ParticleSlot* p, const void* block) {   // 0x003EBD0C
    const AddField* const f = static_cast<const AddField*>(block);
    if (f->inWorld) {
        const float before[3] = {p->position[0], p->position[1], p->position[2]};
        toEmitter(p->position, p->world, f->amount, before);
    } else {
        for (int k = 0; k < 3; ++k)
            p->position[k] = p->position[k] + f->amount[k];
    }
    return f + 1;
}

}  // namespace

const ParticleField gParticleFields[kFields] = {randomField, magnetField, spinField, collisionField, convergenceField, addField};

void applyFields(EmitterSlot* e, ParticleSlot* p) {
    const void* block = p->data->fields;
    for (int k = 0; k < kFields; ++k)
        if (p->data->fieldBits >> k & 1)
            block = gParticleFields[k](e, p, block);
}

}  // namespace effect
}  // namespace albw
