// Child particles and the trail a particle leaves (effect_children.h), decompiled by hand.
#include "game/effect/effect_children.h"

#include <cstring>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "crt/arm_int.h"
#include "game/common/not_ported.h"
#include "game/effect/effect_emit.h"
#include "game/effect/effect_frame.h"
#include "game/effect/effect_motion.h"
#include "game/effect/effect_particles.h"
#include "game/effect/effect_parts.h"
#include "game/effect/effect_tables.h"
#include "game/engine/camera_math.h"
#include "game/engine/vec_leaves.h"

namespace albw {
namespace effect {

namespace {

void copy3(float to[3], const float from[3]) { std::memcpy(to, from, 12); }

// Made a unit long; one of no length stays as it is.
void normalize(float v[3]) {
    uint8_t* const at = reinterpret_cast<uint8_t*>(v);
    normalize_or_copy(at, at, at);   // 0x003E1980
}

// `v` a share of the way to `to`.
void moveToward(float v[3], const float to[3], float share) {
    for (int k = 0; k < 3; ++k)
        v[k] = v[k] + (to[k] - v[k]) * share;
}

// --- the trail ---

TrailPoint& pointAt(SetSlot* s, int32_t i, uint32_t at) {
    // FIX (A): a trail longer than its ring goes on into what follows it.
    if (i < 0 || i >= SetSlot::kPoints)
        originalFaults(at, "a trail's place past its 256");
    return s->points[i];
}
int32_t before(int32_t i, const TrailData& t) {
    i = albw_s32_sub(i, 1);
    return i < 0 ? albw_s32_sub(t.length, 1) : i;
}

void layTrail(const EmitterSlot* e, const ParticleSlot* p, SetSlot* s, int32_t age) {
    static const float kIdentity[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};   // a function's static (guard 0x007270F4, value 0x007AF2A4)
    const TrailData& t = *e->data->trail;
    TrailPoint& point = pointAt(s, s->nextPoint, 0x003F4F10);
    if (e->data->trailFlags & 1) {
        copy3(point.place, p->position);
        mtx34_copy(point.matrix, kIdentity);   // 0x001119F4
    } else {
        const float* const place = p->worldPosition;
        // The compare is of the bits, as integers: a NaN follows only when it is negative.
        if (age > 2 && t.length > 3 && albw_f32_bits_s(t.follow) < 0x3F800000 && s->nextPoint != s->oldestPoint) {
            // The two places before this one are put on a line that lags behind the particle, so that its corners are round.
            const int32_t last = before(s->nextPoint, t), secondLast = before(last, t);
            moveToward(s->behind, place, t.follow);
            moveToward(s->behind2, s->behind, t.follow);
            copy3(pointAt(s, secondLast, 0x003F50AC).place, s->behind2);
            float between[3];
            copy3(between, s->behind2);
            moveToward(between, place, 0.7f);
            copy3(pointAt(s, last, 0x003F50FC).place, between);
        } else {
            copy3(s->behind2, place);
            copy3(s->behind, place);
        }
        copy3(point.place, place);
        std::memcpy(point.matrix, e->worldScaled, sizeof point.matrix);
    }
    point.size = p->scale[0] * e->set->m218[0];

    if (s->nextPoint != s->oldestPoint) {
        const float* const from = pointAt(s, before(s->nextPoint, t), 0x003F51C4).place;
        float ahead[3];
        for (int k = 0; k < 3; ++k)
            ahead[k] = point.place[k] - from[k];
        if (age < 2) {
            copy3(s->ahead, ahead);
        } else {
            normalize(ahead);
            moveToward(s->ahead, ahead, t.turn);
        }
        normalize(s->ahead);
        copy3(point.ahead, s->ahead);
        const float up[3] = {point.matrix[1], point.matrix[5], point.matrix[9]};
        if (t.kind == 2) {
            copy3(point.side, up);
        } else {
            const float* const a = s->ahead;
            float side[3] = {albw_vfp_mls(up[1] * a[2], up[2], a[1]), albw_vfp_mls(up[2] * a[0], up[0], a[2]),
                             albw_vfp_mls(up[0] * a[1], up[1], a[0])};
            normalize(side);
            copy3(point.side, side);
        }
    }

    s->nextPoint = albw_s32_add(s->nextPoint, 1);
    if (s->nextPoint >= t.length)
        s->nextPoint = 0;
    if (s->nextPoint == s->oldestPoint) {   // the ring is full
        s->oldestPoint = albw_s32_add(s->oldestPoint, 1);
        if (s->oldestPoint >= t.length)
            s->oldestPoint = 0;
    }
    s->pointCount = albw_s32_add(s->pointCount, 1);
    if (s->pointCount > t.length)
        s->pointCount = t.length;
    std::memcpy(s->worldScaled, e->worldScaled, sizeof s->worldScaled);
    s->m5818 = albw_s32_add(s->m5818, 1);
}

// --- a child's start ---

float oneOver(int32_t frames) { return frames == 0 ? 0.0f : 1.0f / float(frames); }

// 1 less the data's random part times a draw.
float scaleKept(EmitterSlot* e) { return albw_vfp_mls(1.0f, e->data->childScaleRandom, unitOf(drawSeed(e))); }

void startColor(uint32_t color[3], uint32_t& last, const uint32_t from[3], uint32_t fromLast) {
    std::memcpy(color, from, 12);
    last = fromLast;
}
void startColor(uint32_t color[3], uint32_t& last, const float from[3]) {
    std::memcpy(color, from, 12);
    last = 0x3F800000;
}

void startAngles(EmitterSlot* e, ParticleSlot* p, const ParticleSlot* from) {
    const EmitterData& d = *e->data;
    if (d.childFlags & kChildTakesAngle) {
        for (int k = 0; k < 3; ++k)
            p->angle[k] = d.childAxis < 1 || d.childAxis > 3 || d.childAxis == k + 1 ? from->angle[k] : 0.0f;
    } else {
        for (int k = 0; k < 3; ++k)
            p->angle[k] = albw_vfp_mla(d.childAngle[k], d.childAngleRandom[k], unitOf(drawSeed(e)));
    }
}
// The spin, and each axis turned round half the time. An angle taken from the other particle stays as it is.
void startSpin(EmitterSlot* e, ParticleSlot* p) {
    const EmitterData& d = *e->data;
    for (int k = 0; k < 3; ++k)
        p->angularVelocity[k] = albw_vfp_mla(d.childSpin[k], d.childSpinRandom[k], unitOf(drawSeed(e)));
    for (int k = 0; k < 3; ++k) {
        if (!d.childFlips[k] || albw_f32_bits_s(unitOf(drawSeed(e))) <= 0x3F000000)
            continue;
        if (!(d.childFlags & kChildTakesAngle))
            p->angle[k] = -p->angle[k];
        p->angularVelocity[k] = -p->angularVelocity[k];
    }
}

// The alpha it starts at and what each frame adds, up to `alpha` and then to its end; the size each frame adds at its end.
void startTimings(ParticleSlot* p, const EmitterData& d, float alpha) {
    ParticleAlpha* const a = p->alphaTiming;
    ParticleScale* const s = p->scaleTiming;
    if (!a)   // FIX (A)
        originalFaults(d.childAlphaInEnd ? 0x003F5F4C : 0x003F6218, "a particle with no numbers for its alpha: written through null");
    if (!s)
        originalFaults(0x003F5FDC, "a particle with no numbers for its size: written through null");
    if (d.childAlphaInEnd == 0) {
        a->in = 0.0f;
        p->alpha = alpha;
    } else {
        a->in = (alpha - d.childAlphaStart) / float(d.childAlphaInEnd);
        p->alpha = d.childAlphaStart;
    }
    a->out = (d.childAlphaEnd - alpha) * oneOver(albw_s32_sub(p->life, d.childAlphaOutStart));
    const float share = oneOver(albw_s32_sub(p->life, d.childScaleOutStart));
    for (int k = 0; k < 2; ++k)
        s->in[k] = p->scale[k] * ((d.childScaleEnd[k] - 1.0f) * share);
}

// Off from the other particle in a random direction, and away from it.
void startMotion(EmitterSlot* e, ParticleSlot* p, const ParticleSlot* from) {
    if (!gRandomDirections || !gRandomVectors)   // FIX (A)
        originalFaults(gRandomDirections ? 0x003F60E4 : 0x003F60A0, "no random vectors at 0x00716454: read through null");
    const EmitterData& d = *e->data;
    const Vec3& way = gRandomDirections[e->directionIndex & 0x1FF];
    e->directionIndex = uint16_t(e->directionIndex + 1);
    const Vec3& more = gRandomVectors[e->vectorIndex & 0x1FF];
    e->vectorIndex = uint16_t(e->vectorIndex + 1);
    const float ways[3] = {way.x, way.y, way.z}, mores[3] = {more.x, more.y, more.z};
    for (int k = 0; k < 3; ++k) {
        p->velocity[k] = albw_vfp_mla(ways[k] * d.childBurst, mores[k], d.childRandomVelocity[k]) + p->velocity[k];
        p->startVelocity[k] = p->velocity[k];
        p->position[k] = albw_vfp_mla(from->position[k], ways[k], d.childOffset) - p->velocity[k];   // the first frame adds it back
    }
}

// Its emitter's matrices, or copies of them. With an emitter that gives each particle its own it takes the other's, and
// +0x130 and +0x134 point into the other's slot, not at its own copies.
void startMatrices(const EmitterSlot* e, ParticleSlot* p, const ParticleSlot* from) {
    p->world = e->world;
    p->worldScaled = e->worldScaled;
    if (e->data->childFlags & kChildFollows)   // copied anew each frame
        return;
    if (e->ownMatrices) {
        p->world = from->ownWorld;
        p->worldScaled = from->ownWorldScaled;
    }
    std::memcpy(p->ownWorld, p->world, sizeof p->ownWorld);
    std::memcpy(p->ownWorldScaled, p->worldScaled, sizeof p->ownWorldScaled);
}

void linkChild(EmitterSlot* e, ParticleSlot* p) {
    p->next = e->headB;
    if (e->headB)
        e->headB->prev = p;
    e->headB = p;
    p->prev = nullptr;
    if (!e->tailB)
        e->tailB = p;
    e->countB = albw_s32_add(e->countB, 1);
}

// --- a child's frame ---

// FIX (A): without its numbers the original reads through null, at `in` or `out` (the first, a frame of the fade in).
void fadeChild(ParticleSlot* p, uint32_t in, uint32_t out) {
    const bool rises = p->age < p->data->childAlphaInEnd;
    if (!rises && p->age < p->data->childAlphaOutStart)
        return;
    if (!p->alphaTiming)
        originalFaults(rises ? in : out, "a particle with no numbers for its alpha: read through null");
    p->alpha = p->alpha + (rises ? p->alphaTiming->in : p->alphaTiming->out);
}
void resizeChild(ParticleSlot* p, uint32_t at) {
    if (p->age < p->data->childScaleOutStart)
        return;
    if (!p->scaleTiming)
        originalFaults(at, "a particle with no numbers for its size: read through null");
    addTo(p->scale, p->scaleTiming->in, 2);
}

void playChildPattern(ParticleSlot* p, uint32_t at) {
    const EmitterData& d = *p->data;
    playCells(p, {(d.childFlags & kChildRandomPattern) != 0, d.childOnce != 0, d.childFrames, d.childPatternCount, d.childCells,
                  sizeof d.childCells, d.childCellsAcross, d.childCellSize}, p->cell, at);
}

// What both pieces of code that move a child do up to where it is placed, in the same order. The fields push last.
struct At {
    uint32_t alphaIn, alphaOut, size, cell;   // the original's reads
};
void advance(EmitterSlot* e, ParticleSlot* p, const At& at) {
    const EmitterData& d = *p->data;
    const uint32_t does = e->childMotion;
    addTo(p->position, p->velocity, 3);
    if (does & kChildDrag)
        for (float& v : p->velocity)
            v = v * d.childDrag;
    if (does & kChildGravity)
        addGravity(p, d.childGravity);
    fadeChild(p, at.alphaIn, at.alphaOut);
    if (does & kChildResizes)
        resizeChild(p, at.size);
    if (does & kChildTurns)
        addTo(p->angle, p->angularVelocity, 3);
    if (does & kChildSlowsSpin)
        for (float& v : p->angularVelocity)
            v = v * d.childSpinDrag;
    if (does & kChildPattern)
        playChildPattern(p, at.cell);
    if (d.childFlags & kChildHasFields)
        applyFields(e, p);
}

// Placed by its own copy of the emitter's matrix, whatever +0x134 says.
void writeChild(ParticleSlot* p, uint32_t at) {
    uint32_t* const out = writeBlock(p, p->ownWorldScaled, at);
    put(out + 2, p->alpha * p->mA8);
    put(out + 9, p->scale[1] * gParticleDraw.m30[1]);
    put(out + 10, p->scale[0] * gParticleDraw.m30[0]);
    if (p->emitter->childMotion & kChildFacesMotion)
        putBackward(out + 24, p->offset, 3);
}

// Off the second list. The list's tail and any set the particle has are left as they are, unlike in releaseParticle.
ParticleSlot* dropChild(EmitterSlot* e, ParticleSlot* p, uint32_t at) {
    p->data = nullptr;
    if (e->headB == p) {
        e->headB = p->next;
        if (p->next)
            p->next->prev = nullptr;
    } else {
        if (p->next)
            p->next->prev = p->prev;
        if (!p->prev)   // FIX (A)
            originalFaults(at, "a child particle off its list's head with none before it: written through null");
        p->prev->next = p->next;
    }
    e->countB = albw_s32_sub(e->countB, 1);
    return p->next;
}

// One that moves with its emitter takes its matrices anew.
void followEmitter(const EmitterSlot* e, ParticleSlot* p, uint32_t at) {
    if (e->data->kind != 1)   // FIX (A): asked of the data's part for child particles, which only this kind has
        originalFaults(at, "child particles of an emitter whose kind has none: read through null");
    if (e->data->childFlags & kChildFollows) {
        std::memcpy(p->ownWorldScaled, e->worldScaled, sizeof p->ownWorldScaled);
        std::memcpy(p->ownWorld, e->world, sizeof p->ownWorld);
    }
}

}  // namespace

// 0x003F58E8
void startChildren(EmitterSlot* e, const ParticleSlot* from) {
    const EmitterData& d = *e->data;
    for (int32_t i = 0; i < d.childCount; ++i) {
        if (!gLastSystem)   // FIX (A)
            originalFaults(0x003F8574, "a child particle started with no system at 0x00716288: read through null");
        ParticleSlot* const p = takeParticle(gLastSystem, 2);
        if (!p)
            continue;
        p->childSet = nullptr;
        p->life = d.childLife;
        p->emitter = e;
        p->data = &d;
        for (int k = 0; k < 3; ++k)
            p->velocity[k] = d.childFlags & kChildTakesVelocity ? from->startVelocity[k] * d.childInherit : 0.0f;
        const float alpha = d.childFlags & kChildTakesAlpha ? from->alpha * from->mA8 : d.childAlpha;
        const float kept = scaleKept(e);
        for (int k = 0; k < 2; ++k)
            p->scale[k] = d.childFlags & kChildTakesScale
                              ? ((from->scale[k] * d.childScaleShare) * (from->mAC * kept)) * e->animated[17 + k]
                              : d.childScale[k] * kept;
        startAngles(e, p, from);
        if (d.childFlags & kChildTakesColor)
            startColor(p->colors[0], p->colorLast[0], from->colors[0], from->colorLast[0]);
        else
            startColor(p->colors[0], p->colorLast[0], d.childFirstColor);
        if (d.childFlags & kChildTakesColor2)
            startColor(p->colors[1], p->colorLast[1], from->colors[1], from->colorLast[1]);
        else
            startColor(p->colors[1], p->colorLast[1], d.childColor);
        startSpin(e, p);
        p->m7C[0] = p->m7C[1] = p->m70 = 0.0f;
        p->m7C[2] = p->m7C[3] = 1.0f;
        startTimings(p, d, alpha);
        p->mA8 = p->mAC = 1.0f;
        drawCell(e, d.childCellCount, d.childCellsAcross, d.childCellSize, p->cell);
        startMotion(e, p, from);
        p->age = 0;
        effectRandom().getU32();   // kept at +0x150 until the emitter's own draw takes its place
        startMatrices(e, p, from);
        p->random = drawSeed(e);
        linkChild(e, p);
    }
}

// 0x003F4E98
void leaveBehind(EmitterSlot* e, ParticleSlot* p) {
    const EmitterData& d = *e->data;
    const int32_t age = albw_s32_sub(p->age, 1);
    if (d.childKind == 5 && p->childSet)
        layTrail(e, p, p->childSet, age);
    if (!(d.childFlags & kHasChildren))
        return;
    if (age == 0)
        p->m154 = 2147483648.0f;
    if (age < albw_s32_mul(albw_s32_sub(p->life, 1), d.childStart) / 100)
        return;
    if (!albw_fcmp_ge(p->m154, float(d.childEvery)) && !(d.childEvery == 0 && d.childLife == 1)) {
        p->m154 = p->m154 + 1.0f;
        return;
    }
    p->m154 = 0.0f;
    startChildren(e, p);
}

// 0x003ED284
void moveChild(EmitterSlot* e, ParticleSlot* p) {
    const float was[3] = {p->position[0], p->position[1], p->position[2]};
    advance(e, p, {0x003ED3F0, 0x003ED414, 0x003ED440, 0x003ED540});
    placeInWorld(p->worldPosition, p->ownWorldScaled, p->position);
    if (e->childMotion & kChildFacesMotion) {   // the way it really went, the fields' part too
        float went[3];
        for (int k = 0; k < 3; ++k)
            went[k] = p->position[k] - was[k];
        turnTo(p, went);
    }
    p->age = albw_s32_add(p->age, 1);
}

// 0x003EF31C: what 0x003F1234 writes, worked out as it goes.
void drawChild(ParticleSlot* p) {
    EmitterSlot* const e = p->emitter;
    advance(e, p, {0x003EF4B0, 0x003EF4D4, 0x003EF528, 0x003EF67C});
    if (e->childMotion & kChildFacesMotion)   // its velocity, which gravity and the drag have changed since it moved
        turnTo(p, p->velocity);
    writeChild(p, 0x003EF354);
    p->age = albw_s32_add(p->age, 1);
}

void drawChildHeld(ParticleSlot* p) { writeChild(p, 0x003F1260); }   // 0x003F1234

// 0x003F5734
uint32_t* Callback24B::drawChildren(uint32_t* commands, EmitterSlot* e, bool held) {
    e->childrenWritten = 0;
    m08 = m0C = m10 = m14 = 0;   // 0x003F11EC
    if (e->countB == 0)
        return commands;
    const int32_t writer = beginParticles(this, commands, e, 1);
    if (held && writer < 0)
        return endParticles(this);
    for (ParticleSlot* p = e->headB; p;) {
        if (!held && p->age >= p->life) {
            p = dropChild(e, p, 0x003F57F4);
            continue;
        }
        if (!held)
            followEmitter(e, p, 0x003F580C);
        if (writer < 0) {
            moveChild(e, p);
        } else {
            (held ? drawChildHeld : drawChild)(p);
            gParticleWriters[writer](p);
        }
        ++e->childrenWritten;
        p = p->next;
    }
    return endParticles(this);
}

// 0x003F6638
void Callback24B::moveChildren(EmitterSlot* e) {
    e->childrenWritten = 0;
    for (ParticleSlot* p = e->countB != 0 ? e->headB : nullptr; p;) {
        if (p->age >= p->life) {
            p = dropChild(e, p, 0x003F66B4);
            continue;
        }
        followEmitter(e, p, 0x003F66CC);
        moveChild(e, p);
        ++e->childrenWritten;
        p = p->next;
    }
}

}  // namespace effect
}  // namespace albw
