// The effect system's per-frame work (effect_frame.h), decompiled by hand.
#include "game/effect/effect_frame.h"
#include "game/effect/effect_shapes.h"

#include <cmath>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "crt/arm_int.h"
#include "crt/arm_mathf.h"
#include "game/common/not_ported.h"
#include "game/crt/float_to_s64.h"
#include "game/effect/effect_tables.h"
#include "game/engine/camera_math.h"
#include "game/engine/mtx_math.h"

namespace albw {
namespace effect {

// 0x003F42A4
float curveValue(const EffectCurve* curve, float time) {
    const EffectCurveKey* keys = curve->keys();
    const uint32_t count = curve->count;
    if (count == 1)
        return keys[0].value;
    const EffectCurveKey* last = keys + (int32_t(count) - 1);
    const EffectCurveKey* at;
    if (curve->loop) {
        time = albw_crt::fmodf(time, last->time);   // 0x00590DEC
        at = keys;
        if (!albw::arm_fcmp(time, keys[0].time).ls())
            at = nullptr;
    } else if (!albw::arm_fcmp(keys[0].time, time).lt()) {
        return keys[0].value;
    } else {
        at = last;
        if (!albw::arm_fcmp(last->time, time).ls())
            at = nullptr;
    }
    if (!at) {
        // The last key at or before the time (the first after it, less one).
        int32_t before = -1;
        for (uint32_t i = 0; i < count; ++i) {
            if (albw::arm_fcmp(keys[i].time, time).gt())
                break;
            ++before;
        }
        const EffectCurveKey* a = keys + before;
        const EffectCurveKey* b = uint32_t(before + 1) != count ? a + 1 : a;
        const float span = b->time - a->time;
        if (span == 0.0f)
            return a->value;
        float f = (time - a->time) / span;
        if (curve->mode == 1)
            f = (f * f) * albw_vfp_mls(3.0f, f, 2.0f);
        const float rest = 1.0f - f;
        return albw_vfp_mla(a->value * rest, b->value, f);
    }
    return at->value;
}

namespace {

// One emission through the table at 0x007162E8. Its 16th word is -1: an index of 15 calls that address and faults.
// FIX (A): an index past the table stops ours (the original would call whatever word it read).
void emit(uint32_t at, int32_t shape, EmitterSlot* emitter) {
    if (shape < 0 || shape >= kEmitShapes)
        originalFaults(at, "an emission shape past the table at 0x007162E8");
    gEmitShapes[shape](emitter);
}


// The matrix builder 0x003F4750 and 0x0011410C share (the same instructions in each): localScaled from the scale,
// the angles (x, then y, then z) and the translation, then local from the angles and the translation alone.
void buildMatrices(EmitterSlot* e, const float scale[3], const float angle[3], const float t[3]) {
    {
        const SinCos x = sinCos(angle[0]), y = sinCos(angle[1]), z = sinCos(angle[2]);
        float* m = e->localScaled;
        const float sxsy = x.sin * y.sin;
        const float m8 = -(scale[0] * y.sin);
        const float cxcy = x.cos * y.cos, sxcy = x.sin * y.cos, cycz = y.cos * z.cos, cysz = y.cos * z.sin;
        const float sxsz = x.sin * z.sin;
        const float m10 = cxcy * scale[2], m9 = sxcy * scale[1], m0 = cycz * scale[0];
        const float cxsz = x.cos * z.sin, m4 = cysz * scale[0], cxcz = x.cos * z.cos;
        m[0] = m0;
        float r6 = y.sin * cxsz;
        const float r1 = albw_vfp_nmls(cxsz, sxsy, z.cos);
        const float r2 = albw_vfp_mla(sxsz, cxcz, y.sin);
        const float r5 = albw_vfp_mla(cxcz, sxsy, z.sin);
        m[4] = m4;
        m[8] = m8;
        r6 = albw_vfp_mls(r6, x.sin, z.cos);
        m[1] = scale[1] * r1;
        m[5] = scale[1] * r5;
        m[9] = m9;
        m[2] = r2 * scale[2];
        m[6] = r6 * scale[2];
        m[10] = m10;
        m[3] = t[0];
        m[7] = t[1];
        m[11] = t[2];
    }
    {
        const SinCos x = sinCos(angle[0]), y = sinCos(angle[1]), z = sinCos(angle[2]);
        float* m = e->local;
        const float sxcy = x.sin * y.cos, cxcy = x.cos * y.cos, sxsy = x.sin * y.sin, cxsz = x.cos * z.sin;
        m[0] = y.cos * z.cos;
        const float sxsz = x.sin * z.sin, cxcz = x.cos * z.cos;
        m[4] = y.cos * z.sin;
        m[8] = -y.sin;
        const float r6 = y.sin * cxsz;
        m[1] = albw_vfp_nmls(cxsz, sxsy, z.cos);
        m[2] = albw_vfp_mla(sxsz, cxcz, y.sin);
        m[5] = albw_vfp_mla(cxcz, sxsy, z.sin);
        m[6] = albw_vfp_mls(r6, x.sin, z.cos);
        m[9] = sxcy;
        m[10] = cxcy;
        m[3] = t[0];
        m[7] = t[1];
        m[11] = t[2];
    }
}

void worldMatrices(EmitterSlot* e) {
    mtx34_multiply(e->world, e->set->matrix, e->local);                     // 0x00114E74
    mtx34_multiply(e->worldScaled, e->set->matrixScaled, e->localScaled);   // 0x00114E74
}

void keepPosition(EmitterSlot* e) {
    e->lastPosition[0] = e->world[3];
    e->lastPosition[1] = e->world[7];
    e->lastPosition[2] = e->world[11];
}


// One emission for each offset of the emitter's set, the particles it made moved by it, or one alone without any. The addresses: the
// call for an offset, the move, the call alone.
void emitAtOffsets(EmitterSlot* e, uint32_t atOffset, uint32_t atMove, uint32_t atAlone) {
    const Slot288* const set = e->set;
    const int32_t shape = e->data->shape;
    if (set->offsetCount <= 0) {
        emit(atAlone, shape, e);
        return;
    }
    for (int32_t i = 0; i < set->offsetCount; ++i) {
        ParticleSlot* const before = e->headA;
        emit(atOffset, shape, e);
        for (ParticleSlot* p = e->headA; p != before; p = p->next) {
            if (!p)
                originalFaults(atMove, "the new particles' list ends before the old head: read through null");
            const float* off = set->offsets[i];
            p->position[0] = off[0] + p->position[0];
            p->position[1] = off[1] + p->position[1];
            p->position[2] = off[2] + p->position[2];
        }
    }
}

// The next wait: base plus the high word of the old seed (unsigned) times the range (signed).
void nextWait(EmitterSlot* e) {
    const int32_t range = e->data->waitRange;
    const uint32_t seed = drawSeed(e);
    uint32_t high = uint32_t((uint64_t(seed) * uint32_t(range)) >> 32);
    if (range < 0)
        high -= seed;
    e->wait = albw_s32_from_u32(high + uint32_t(e->data->waitBase));
}

// Whether an emitter with `every` frames between emissions is to emit in this one: at once with none, or when the counter is there.
bool waited(EmitterSlot* e, int32_t every) {
    if (every == 0)
        return true;
    if (every <= e->emitCounter) {
        e->emitCounter = 0;
        return true;
    }
    e->emitCounter = albw_s32_add(e->emitCounter, 1);
    return !(e->flags & 8);
}

// A draw as a number in [-1, 1) times a range.
float jitterOf(uint32_t drawn, float range) {
    return albw_vfp_nmls(1.0f, float(drawn) * 2.3283064365386963e-10f, 2.0f) * range;   // 2^-32
}

}  // namespace

// 0x006BE07C's lookup (effect_frame.h)
SinCos sinCos(float angle) {
    const float turns = angle * albw_f32_from_bits(0x4E22F983u);
    const uint32_t turn = uint32_t(albw::float_bits_to_s64(albw_f32_bits(turns)));
    const SineRow& row = sineRows()[turn >> 24];
    const float fraction = float(turn & 0x00FFFFFFu) * 5.9604644775390625e-08f;   // 2^-24
    return {albw_vfp_mla(row.sin, row.dsin, fraction), albw_vfp_mla(row.cos, row.dcos, fraction)};
}

uint32_t drawSeed(EmitterSlot* e) {
    const uint32_t seed = e->seed;
    e->seed = seed * kLcgMul + kLcgAdd;
    return seed;
}

ParticleSlot* (*gEmitShapes[kEmitShapes])(EmitterSlot*) = {
    emitPoint,  emitCircle,     emitSpacedCircle, emitDisc, emitSphere,       emitSolid,    emitSpread, emitBall,
    emitCylinder, emitTube,     emitBoxFaces,     emitBox,  emitLine,         emitSpacedLine, emitRectangle,
};

// 0x003EA528
ParticleSlot* releaseParticle(ParticleSlot* p) {
    ParticleSlot* const next = p->next;
    EmitterSlot* const e = p->emitter;
    const bool second = p->kind == 2;
    int32_t& count = second ? e->countB : e->countA;
    ParticleSlot*& head = second ? e->headB : e->headA;
    ParticleSlot*& tail = second ? e->tailB : e->tailA;
    count = albw_s32_sub(count, 1);
    if (p->prev && p->next) {
        p->prev->next = p->next;
        p->next->prev = p->prev;
    } else if (head == p) {
        head = p->next;
        if (!p->next)
            tail = nullptr;
        else
            p->next->prev = p->prev;
    } else if (tail == p) {
        tail = p->prev;
        if (!p->prev)
            head = nullptr;
        else
            p->prev->next = p->next;
    }
    p->data = nullptr;
    if (p->childSet)
        unlinkSet(p->emitter->set->system, p->childSet);
    return next;
}

// 0x003F7BE8
void unlinkSet(EffectSystem* system, SetSlot* set) {
    // FIX (A): a group past the 64 lists stops ours; the original reads and writes past them, in the system's object.
    if (set->group < 0 || set->group >= 64)
        originalFaults(0x003F7C10, "a set's group past the system's 64 lists");
    set->data = nullptr;
    SetSlot*& head = system->setLists[set->group];
    SetSlot* const next = set->next;
    if (head == set) {
        head = next;
        if (next)
            next->prev = nullptr;
        return;
    }
    if (next)
        next->prev = set->prev;
    if (!set->prev)
        originalFaults(0x003F7C68, "a set off its list's head with no set before it: written through null");
    set->prev->next = set->next;
}

namespace {

// What 0x003F7B0C and 0x003F7FB0 both do to an emitter; where the original faults in each.
void stopEmitter(EffectSystem* system, EmitterSlot* e, uint32_t groupPc, uint32_t prevPc) {
    for (ParticleSlot* p = e->headA; p;)
        p = releaseParticle(p);   // 0x003EA524
    for (ParticleSlot* p = e->headB; p;)
        p = releaseParticle(p);
    e->record.release();          // 0x003F3544
    e->handler = nullptr;
    e->set->liveEmitters = albw_s32_sub(e->set->liveEmitters, 1);
    e->m20 = -1;
    if (e->set->liveEmitters == 0)
        system->m474 = albw_s32_sub(system->m474, 1);
    system->emitterCount = albw_s32_add(system->emitterCount, 1);
    // FIX (A): as in unlinkSet, a group past the 64 lists stops ours.
    if (e->group < 0 || e->group >= 64)
        originalFaults(groupPc, "an emitter's group past the system's 64 lists");
    EmitterSlot*& head = system->emitterLists[e->group];
    EmitterSlot* const next = e->next;
    if (head == e) {
        head = next;
        if (next)
            next->prev = nullptr;
        return;
    }
    if (next)
        next->prev = e->prev;
    if (!e->prev)
        originalFaults(prevPc, "an emitter off its list's head with no emitter before it: written through null");
    e->prev->next = e->next;
}

}  // namespace

// 0x003F7B0C
void killEmitter(EffectSystem* system, EmitterSlot* e) { stopEmitter(system, e, 0x003F7BB0, 0x003F7BE0); }

// 0x003F7FB0
void EffectSystem::endSet(Slot288& set) {
    if (set.liveEmitters <= 0)
        return;
    for (int32_t i = 0; i < set.emitterCount; ++i) {
        // FIX (A): past its 16 the original takes what follows them in the set for emitters.
        EmitterSlot* const e = i < Slot288::kEmitters ? set.emitters[i] : nullptr;
        if (!e)
            originalFaults(0x003F7FEC, "no emitter in the set's place for one: read through null");
        if (e->m20 == set.generation && e->handler)
            stopEmitter(this, e, 0x003F8094, 0x003F80C4);
    }
    unlinkDrawn(&set);   // 0x003F8470
}

// 0x003F4750
void animateEmitter(EffectSystem*, EmitterSlot* e) {
    for (uint32_t i = 0; i < e->curveCount; ++i) {
        // FIX (A): past the 25 curve pointers the original reads the emitter's other members as curves, and a target
        // past the 25 animated values writes into them; ours stops.
        if (i >= uint32_t(EmitterSlot::kCurves))
            originalFaults(0x003F4778, "an emitter's curve count past its 25 curves");
        const float v = curveValue(e->curves[i], float(e->frame));   // 0x003F42A4
        const uint32_t target = e->curves[i]->target;
        if (target >= uint32_t(EmitterSlot::kAnimated))
            originalFaults(0x003F4790, "a curve's target past the emitter's 25 animated values");
        e->animated[target] = v;
    }
    if (!(e->flags & 4))
        return;
    const float scale[3] = {e->animated[2], e->animated[3], e->animated[4]};
    const float angle[3] = {e->animated[5], e->animated[6], e->animated[7]};
    const float t[3] = {e->animated[8], e->animated[9], e->animated[10]};
    buildMatrices(e, scale, angle, t);
}

// 0x0011410C
void jitterEmitter(EmitterSlot* e) {
    e->jitter[0] = e->jitter[1] = e->jitter[2] = 0.0f;
    const uint32_t flags = e->flags;
    if (flags & 2) {
        e->jitter[3] = e->jitter[4] = e->jitter[5] = 0.0f;
    } else {
        for (int k = 0; k < 3; ++k)
            e->jitter[3 + k] = jitterOf(drawSeed(e), e->data->jitterRange[k]);
    }
    if (flags & 1) {
        e->jitter[6] = e->jitter[7] = e->jitter[8] = 0.0f;
    } else {
        for (int k = 0; k < 3; ++k)
            e->jitter[6 + k] = jitterOf(drawSeed(e), e->data->jitterRange[3 + k]);
    }
    const EmitterData* d = e->data;
    // The scale has 0 added: a -0 becomes +0.
    const float scale[3] = {d->scale[0] + 0.0f, d->scale[1] + 0.0f, d->scale[2] + 0.0f};
    const float angle[3] = {d->angles[0] + e->jitter[3], d->angles[1] + e->jitter[4], d->angles[2] + e->jitter[5]};
    const float t[3] = {d->translation[0] + e->jitter[6], d->translation[1] + e->jitter[7],
                        d->translation[2] + e->jitter[8]};
    buildMatrices(e, scale, angle, t);
}

// 0x003F44EC
void emitOverDistance(EffectSystem*, const EmitterData* d, EmitterSlot* e) {
    if (!(e->flags & 0x10)) {
        emit(0x003F4670, d->shape, e);
        return;
    }
    const float cur[3] = {e->world[3], e->world[7], e->world[11]};
    const float last[3] = {e->lastPosition[0], e->lastPosition[1], e->lastPosition[2]};
    const float dx = last[0] - cur[0], dy = last[1] - cur[1], dz = last[2] - cur[2];
    float sum = dx * dx;
    sum = albw_vfp_mla(sum, dy, dy);
    sum = albw_vfp_mla(sum, dz, dz);
    float dist = std::sqrt(sum);
    if (albw::arm_fcmp(d->distanceThreshold, dist).gt())
        dist = 0.0f;
    if (albw::arm_fcmp(dist, 0.0f).eq())
        dist = d->distanceMin;
    else if (albw::arm_fcmp(d->distanceMin, dist).gt())
        dist = d->distanceMin;
    else if (!albw::arm_fcmp(d->distanceMax, dist).hs())
        dist = d->distanceMax;
    float left = e->distanceLeft + dist;
    float perStep = 0.0f;
    if (!albw::arm_fcmp(d->distanceStep, 0.0f).eq())
        perStep = 1.0f / d->distanceStep;
    const int32_t n = albw_f32_to_s32(left * perStep);
    float perDistance = 0.0f;
    if (!albw::arm_fcmp(dist, 0.0f).eq())
        perDistance = 1.0f / dist;
    for (int32_t i = 0; i < n; ++i) {
        left = left - d->distanceStep;
        const float f = left * perDistance;
        const float g = 1.0f - f;
        const float p0 = last[0] * f, p1 = last[1] * f, p2 = last[2] * f;
        const float x = cur[0] * g + p0, y = cur[1] * g + p1, z = cur[2] * g + p2;
        e->world[3] = x;
        e->world[7] = y;
        e->world[11] = z;
        e->worldScaled[3] = x;
        e->worldScaled[7] = y;
        e->worldScaled[11] = z;
        emit(0x003F4628, d->shape, e);
        e->world[3] = cur[0];
        e->worldScaled[3] = cur[0];
        e->world[7] = cur[1];
        e->worldScaled[7] = cur[1];
        e->world[11] = cur[2];
        e->worldScaled[11] = cur[2];
    }
    e->distanceLeft = left;
}

// 0x003F77B4
void updateEmitter(EffectSystem* system, EmitterSlot* e) {
    Slot288* const set = e->set;
    const EmitterData* const d = e->data;
    bool emitting = true;
    if (set->fades) {
        e->fade = e->fade - d->fadeStep;
        emitting = d->keepsEmitting == 0;
        if (albw::arm_fcmp(e->fade, 0.0f).ls() ||
            (!albw::arm_fcmp(d->fadeStep, 0.0f).hi() && d->m31C == 0x7FFFFFFF)) {
            killEmitter(gLastSystem, e);
            return;
        }
    } else {
        e->fade = e->fade + d->fadeStep;
        if (int32_t(albw_f32_bits(e->fade)) > 0x3F800000)   // compared as a signed integer: past 1.0, and any NaN
            e->fade = 1.0f;
    }
    if (e->animation)
        animateEmitter(system, e);
    worldMatrices(e);
    if (e->frame == 0)
        keepPosition(e);
    const int32_t at = albw_s32_sub(e->frame, set->startFrame);
    if (d->emitEnd > at && emitting) {
        if (d->emitStart <= at) {
            if (d->byDistance) {
                emitOverDistance(system, d, e);
            } else {
                const int32_t every = albw_f32_to_s32(float(e->wait) * e->rate->rate);
                if (waited(e, every)) {
                    emitAtOffsets(e, 0x003F7990, 0x003F79B4, 0x003F7A20);
                    if (e->data->jitters) {
                        jitterEmitter(e);
                        worldMatrices(e);
                    }
                }
                nextWait(e);
            }
        }
    } else if (!e->headA && !e->headB) {
        killEmitter(gLastSystem, e);
        return;
    }
    e->flags |= 0x10;
    keepPosition(e);
    e->frame = albw_s32_add(e->frame, 1);
}

// 0x003F4A48
void updateSimpleEmitter(EffectSystem* system, EmitterSlot* e) {
    Slot288* const set = e->set;
    const EmitterData* const d = e->data;
    bool emitting = true;
    if (set->fades) {
        e->fade = e->fade - d->fadeStep;
        emitting = d->keepsEmitting == 0;
        if (albw_fcmp_ls(e->fade, 0.0f)) {
            killEmitter(gLastSystem, e);
            return;
        }
    } else {
        e->fade = e->fade + d->fadeStep;
        if (int32_t(albw_f32_bits(e->fade)) > 0x3F800000)   // as in updateEmitter
            e->fade = 1.0f;
    }
    worldMatrices(e);
    const int32_t at = albw_s32_sub(e->frame, set->startFrame);
    if (d->emitEnd > at && emitting) {
        if (d->emitStart <= at) {
            if (d->byDistance) {
                emitOverDistance(system, d, e);
            } else {
                // The rate is cut to a whole number before it is multiplied: under 1 it is none, and every frame emits.
                if (waited(e, albw_s32_mul(e->wait, albw_f32_to_s32(e->rate->rate)))) {
                    emitAtOffsets(e, 0x003F4BC0, 0x003F4BE4, 0x003F4C50);
                    if (e->data->jitters) {
                        jitterEmitter(e);
                        // Not made again from the new jitter: until the next frame the emitter is where its set is.
                        mtx34_copy(e->world, e->set->matrix);
                        mtx34_copy(e->worldScaled, e->set->matrixScaled);
                    }
                }
                nextWait(e);
            }
        }
    } else if (!e->headA && !e->headB) {
        killEmitter(gLastSystem, e);
        return;
    }
    e->flags |= 0x10;
    keepPosition(e);
    e->frame = albw_s32_add(e->frame, 1);
}

}  // namespace effect
}  // namespace albw
