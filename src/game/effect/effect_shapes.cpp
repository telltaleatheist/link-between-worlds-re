// The emission shapes (effect_shapes.h), decompiled by hand.
#include "game/effect/effect_shapes.h"

#include <cmath>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "crt/arm_int.h"
#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
#include "game/effect/effect_emit.h"
#include "game/effect/effect_frame.h"
#include "game/effect/effect_tables.h"

namespace albw {
namespace effect {

namespace {

constexpr float kPi = 3.1415927410125732f;   // 0x40490FDB

// A turn's 2^32ths as radians: 2 pi / 2^32 (0x30C90FDB).
float turnsToRadians(float turns) { return turns * albw_f32_from_bits(0x30C90FDBu); }

// The emissions owed this frame: the emitter's animated +0x168 times the rate object's first float added to what was
// owed (+0x22C); an emitter on its first frame owing less than one (its bits compared as an integer) but some is owed
// one; by distance it is always one. What is taken is taken off what was owed, after that.
int32_t emissionCount(EmitterSlot* e) {
    const float owed = e->animated[0] * e->rate->m00;
    e->emitted = e->emitted + owed;
    if (e->frame == 0 && albw_f32_bits_s(e->emitted) < 0x3F800000 && !albw_fcmp_eq(owed, 0.0f))
        e->emitted = 1.0f;
    int32_t count = albw_f32_to_s32(e->emitted);
    if (e->data->byDistance)
        count = 1;
    e->emitted = e->emitted - float(count);
    return count;
}

// The push outward (the data's +0x310): the particle's position in the horizontal plane, or a direction drawn in it when
// the position is (nearly) on the axis, made unit length and added to the velocity at that strength.
void pushOutward(EmitterSlot* e, ParticleSlot* p) {
    const float zero = 0.0f;
    float x = p->position[0], z = p->position[2];
    float length = x * x;
    length = albw_vfp_mla(length, zero, zero);
    length = albw_vfp_mla(length, z, z);
    if (albw_f32_bits_s(length) <= 0x00800000) {
        x = albw_vfp_nmls(1.0f, unitOf(drawSeed(e)), 2.0f);
        z = albw_vfp_nmls(1.0f, unitOf(drawSeed(e)), 2.0f);
    }
    float n = x * x;
    n = albw_vfp_mla(n, zero, zero);
    n = albw_vfp_mla(n, z, z);
    float out[3] = {0.0f, 0.0f, 0.0f};
    if (!albw_fcmp_eq(n, 0.0f)) {
        const float inverse = 1.0f / std::sqrt(n);
        out[0] = x * inverse;
        out[1] = zero * inverse;
        out[2] = z * inverse;
    }
    const float push = e->data->push;
    for (int k = 0; k < 3; ++k)
        p->velocity[k] = p->velocity[k] + out[k] * push;
}

// The particle the next pass takes: the kind from the emitter's +0xD4 object (`handlerRead` is the shape's read
// through it, its virtual table), then one taken from the system at 0x00716288; null when none is free.
ParticleSlot* takeFor(EmitterSlot* e, uint32_t handlerRead) {
    if (!e->handler)   // FIX (A): the original reads its virtual table through null and faults
        originalFaults(handlerRead, "an emitter with no object at +0xD4");
    const int32_t kind = e->handler->particleKind();
    if (!gLastSystem)   // FIX (A): 0x003F856C reads the system through null and faults
        originalFaults(0x003F856C, "particles taken with no system at 0x00716288");
    return takeParticle(gLastSystem, kind);
}

// A placed particle pushed outward when the data's +0x310 is set, and started.
void pushAndStart(EmitterSlot* e, ParticleSlot* p) {
    if (!albw_fcmp_eq(e->data->push, 0.0f))
        pushOutward(e, p);
    if (e->data->flags & 0x400000)
        startSimpleParticle(e, p);
    else
        startParticle(e, p);
}

// Every shape's loop but 5 and 6's: `count` particles taken, each placed by `place`, pushed and started; then the
// emitter's flag 8.
template <class Place>
ParticleSlot* emitEach(EmitterSlot* e, int32_t count, uint32_t handlerRead, Place place) {
    const EmitterData* d = e->data;
    ParticleSlot* first = nullptr;
    for (int32_t i = 0; i < count; ++i) {
        ParticleSlot* p = takeFor(e, handlerRead);
        if (!p)
            continue;
        if (!first)
            first = p;
        p->childSet = nullptr;
        p->data = d;
        place(p);
        pushAndStart(e, p);
    }
    e->flags |= 8;
    return first;
}

// The arc the round shapes draw their turn over: from the start (+0x260, or drawn in a full turn when the byte +0x17F
// is set) over +0x264's share of a turn.
struct Arc {
    float start, span;
};
Arc arcOf(EmitterSlot* e) {
    const EmitterData* d = e->data;
    Arc a;
    a.span = turnsToRadians(float(d->arc));
    a.start = d->randomStart ? (unitOf(drawSeed(e)) * kPi) * 2.0f : turnsToRadians(float(d->startAngle));
    return a;
}

// The size of a shape on each axis: the data's times the set's times the emitter's animated +0x1C0, +0x1C4, +0x1C8.
void sizeOf(const EmitterSlot* e, float out[3]) {
    const EmitterData* d = e->data;
    const SetSlot* s = e->set;
    for (int k = 0; k < 3; ++k)
        out[k] = (d->size[k] * s->shapeScale[k]) * e->animated[22 + k];
}

// A point on the unit sphere (0x003E9470 and 0x003EAE54): its turn round y, then its height (a cap's from its edge's
// up to 1), the cap turned onto its axis.
void spherePoint(EmitterSlot* e, const Arc& arc, float at[3]) {
    const EmitterData* d = e->data;
    const SinCos t = d->cap ? sinCos((unitOf(drawSeed(e)) * kPi) * 2.0f)
                            : sinCos(albw_vfp_mla(arc.start, unitOf(drawSeed(e)), arc.span));
    float y;
    if (d->cap) {
        const float edge = sinCos(d->capAngle).cos;
        y = albw_vfp_mls(1.0f, 1.0f - edge, unitOf(drawSeed(e)));
    } else {
        y = albw_vfp_nmls(1.0f, unitOf(drawSeed(e)), 2.0f);
    }
    const float rr = albw_vfp_mls(1.0f, y, y);
    const float r = albw::arm_fcmp(rr, 0.0f).hi() ? std::sqrt(rr) : 0.0f;
    at[0] = r * t.sin;
    at[1] = y;
    at[2] = r * t.cos;
    if (d->cap && !(albw_fcmp_eq(d->axis[0], 0.0f) && albw_f32_bits(d->axis[1]) == 0x3F800000u &&
                    albw_fcmp_eq(d->axis[2], 0.0f))) {
        const float up[3] = {at[0], at[1], at[2]};
        turnFromUp(d->axis, up, at);
    }
}

// The distance out of a disc or a tube filled from its edge in (+0x26C, the share filled): drawn so the points spread
// evenly over the ring's area, from 1 less the share filled out to 1.
float ringRadius(EmitterSlot* e) {
    const float inner = 1.0f - e->data->fill;
    const float u = unitOf(drawSeed(e));
    const float rr = albw_vfp_mla(u, inner * inner, 1.0f - u);
    return albw::arm_fcmp(rr, 0.0f).hi() ? std::sqrt(rr) : 0.0f;
}

// Shapes 5 and 6 (0x003EC6A4, 0x003ECD88): one point of the list at `entry` of the table at 0x00716338 for each pass,
// in order, kept only inside the cap when +0x182 is set (the others pass by without a particle), turned onto the cap's
// axis, scaled by the shape's size; it is also the direction of the speed. A pass that finds no free particle ends the
// emission. `reads` are the shape's table read, point read and read through the +0xD4 object.
struct PointReads {
    uint32_t table, point, handler;
};
ParticleSlot* emitPoints(EmitterSlot* e, uint32_t entry, PointReads reads) {
    const int32_t count = emissionCount(e);
    if (count == 0)
        return nullptr;
    const EmitterData* d = e->data;
    float size[3];
    sizeOf(e, size);
    const float speed = e->animated[15] * e->set->shapeSpeed;
    // The table's 71 lists lie one after another in one block, so a list read past its end goes on into the next. The
    // two words after the table are the random vectors' pointers (0x00716454, 0x00716458), read as lists too.
    // FIX (A): past the block, the vectors or those two words, ours stops (the original reads what follows there).
    const auto& tables = gameTables();
    constexpr uint32_t kLists = sizeof(tables.effectPointLists) / sizeof(tables.effectPointLists[0]);
    constexpr uint32_t kPoints = sizeof(tables.effectPoints) / sizeof(tables.effectPoints[0]);
    auto point = [&](uint32_t k, float out[3]) {
        if (entry < kLists) {
            const uint32_t at = tables.effectPointLists[entry] + k;
            if (at >= kPoints)
                originalFaults(reads.point, "a read past the effect library's point lists");
            for (int i = 0; i < 3; ++i)
                out[i] = tables.effectPoints[at][i];
            return;
        }
        if (entry > kLists + 1)
            originalFaults(reads.table, "a list past the effect library's table of point lists");
        const Vec3* vectors = entry == kLists ? gRandomVectors : gRandomDirections;
        if (!vectors)   // FIX (A): the original reads through null and faults
            originalFaults(reads.point, "a point list of random vectors not yet made");
        if (k >= kRandomVectors)
            originalFaults(reads.point, "a read past a table of random vectors");
        out[0] = vectors[k].x;
        out[1] = vectors[k].y;
        out[2] = vectors[k].z;
    };
    ParticleSlot* first = nullptr;
    for (int32_t i = 0; i < count; ++i) {
        float at[3];
        point(uint32_t(i), at);
        if (d->cap && albw_f32_bits_s(d->capAngle) <= 0x40490E38 &&
            albw::arm_fcmp(at[1], sinCos(d->capAngle).cos).le())
            continue;
        ParticleSlot* p = takeFor(e, reads.handler);
        if (!first)
            first = p;
        if (!p)
            break;
        p->data = d;
        p->childSet = nullptr;
        if (d->cap && !(albw_fcmp_eq(d->axis[0], 0.0f) && albw_f32_bits(d->axis[1]) == 0x3F800000u &&
                        albw_fcmp_eq(d->axis[2], 0.0f))) {
            const float up[3] = {at[0], at[1], at[2]};
            turnFromUp(d->axis, up, at);
        }
        for (int k = 0; k < 3; ++k)
            p->position[k] = at[k] * size[k];
        for (int k = 0; k < 3; ++k)
            p->velocity[k] = at[k] * speed;
        pushAndStart(e, p);
    }
    e->flags |= 8;
    return first;
}

}  // namespace

// 0x003E83AC
ParticleSlot* emitPoint(EmitterSlot* e) {
    const int32_t count = emissionCount(e);
    if (count == 0)
        return nullptr;
    const float speed = e->animated[15] * e->set->shapeSpeed;
    return emitEach(e, count, 0x003E8468, [&](ParticleSlot* p) {
        static const float kZeros[3] = {0.0f, 0.0f, 0.0f};   // a function's static (guard 0x007270EC, value 0x007AF274)
        p->position[0] = kZeros[0];
        p->position[1] = kZeros[1];
        p->position[2] = kZeros[2];
        const Vec3& v = gRandomDirections[e->directionIndex & 0x1FF];
        e->directionIndex = uint16_t(e->directionIndex + 1);
        p->velocity[0] = v.x * speed;
        p->velocity[1] = v.y * speed;
        p->velocity[2] = v.z * speed;
    });
}

// 0x003E90EC
ParticleSlot* emitCircle(EmitterSlot* e) {
    const int32_t count = emissionCount(e);
    if (count == 0)
        return nullptr;
    const EmitterData* d = e->data;
    const SetSlot* s = e->set;
    const float sizeZ = d->size[2] * s->shapeScale[2];
    const float sizeX = d->size[0] * s->shapeScale[0];
    const float speed = e->animated[15] * s->shapeSpeed;
    const float span = turnsToRadians(float(d->arc));
    const float radiusX = sizeX * e->animated[22];
    const float radiusZ = sizeZ * e->animated[23];
    float start = turnsToRadians(float(d->startAngle));
    if (d->randomStart)
        start = (unitOf(drawSeed(e)) * kPi) * 2.0f;
    return emitEach(e, count, 0x003E9234, [&](ParticleSlot* p) {
        const SinCos t = sinCos(albw_vfp_mla(start, unitOf(drawSeed(e)), span));
        p->position[0] = t.sin * radiusX;
        p->position[1] = 0.0f;
        p->position[2] = t.cos * radiusZ;
        p->velocity[0] = t.sin * speed;
        p->velocity[1] = 0.0f;
        p->velocity[2] = t.cos * speed;
    });
}

// 0x003E9470
ParticleSlot* emitSphere(EmitterSlot* e) {
    const int32_t count = emissionCount(e);
    if (count == 0)
        return nullptr;
    const float speed = e->animated[15] * e->set->shapeSpeed;
    float radius[3];
    sizeOf(e, radius);
    const Arc arc = e->data->cap ? Arc{0.0f, 0.0f} : arcOf(e);
    return emitEach(e, count, 0x003E95EC, [&](ParticleSlot* p) {
        float at[3];
        spherePoint(e, arc, at);
        for (int k = 0; k < 3; ++k)
            p->position[k] = at[k] * radius[k];
        for (int k = 0; k < 3; ++k)
            p->velocity[k] = at[k] * speed;
    });
}

// 0x003EAE54
ParticleSlot* emitBall(EmitterSlot* e) {
    const int32_t count = emissionCount(e);
    if (count == 0)
        return nullptr;
    const float speed = e->animated[15] * e->set->shapeSpeed;
    float radius[3];
    sizeOf(e, radius);
    const Arc arc = e->data->cap ? Arc{0.0f, 0.0f} : arcOf(e);
    return emitEach(e, count, 0x003EAFD0, [&](ParticleSlot* p) {
        float at[3];
        spherePoint(e, arc, at);
        // How far out: from 1 less the share filled (+0x26C) to 1, evenly by area along the radius.
        const float u = unitOf(drawSeed(e));
        const float w = albw::arm_fcmp(u, 0.0f).hi() ? std::sqrt(u) : 0.0f;
        const float fill = e->data->fill;
        const float out = albw_vfp_mla(1.0f, w, fill) - fill;
        for (int k = 0; k < 3; ++k)
            p->position[k] = at[k] * (radius[k] * out);
        for (int k = 0; k < 3; ++k)
            p->velocity[k] = at[k] * speed;
    });
}

// 0x003EAA88
ParticleSlot* emitDisc(EmitterSlot* e) {
    const int32_t count = emissionCount(e);
    if (count == 0)
        return nullptr;
    const EmitterData* d = e->data;
    const SetSlot* s = e->set;
    const float speed = e->animated[15] * s->shapeSpeed;
    const float radiusX = (d->size[0] * s->shapeScale[0]) * e->animated[22];
    const float radiusZ = (d->size[2] * s->shapeScale[2]) * e->animated[23];   // the emitter's +0x1C4, as for y elsewhere
    const Arc arc = arcOf(e);
    return emitEach(e, count, 0x003EABCC, [&](ParticleSlot* p) {
        const SinCos t = sinCos(albw_vfp_mla(arc.start, unitOf(drawSeed(e)), arc.span));
        const float r = ringRadius(e);
        const float x = r * t.sin, z = r * t.cos;
        p->position[0] = x * radiusX;
        p->position[1] = 0.0f;
        p->position[2] = z * radiusZ;
        p->velocity[0] = x * speed;
        p->velocity[1] = 0.0f;
        p->velocity[2] = z * speed;
    });
}

// 0x003EA164
ParticleSlot* emitCylinder(EmitterSlot* e) {
    const int32_t count = emissionCount(e);
    if (count == 0)
        return nullptr;
    const float speed = e->animated[15] * e->set->shapeSpeed;
    float size[3];
    sizeOf(e, size);
    const Arc arc = arcOf(e);
    return emitEach(e, count, 0x003EA2BC, [&](ParticleSlot* p) {
        const SinCos t = sinCos(albw_vfp_mla(arc.start, unitOf(drawSeed(e)), arc.span));
        const float y = albw_vfp_nmls(1.0f, unitOf(drawSeed(e)), 2.0f);
        p->position[0] = t.sin * size[0];
        p->position[1] = y * size[1];
        p->position[2] = t.cos * size[2];
        p->velocity[0] = t.sin * speed;
        p->velocity[1] = 0.0f;
        p->velocity[2] = t.cos * speed;
    });
}

// 0x003EB748
ParticleSlot* emitTube(EmitterSlot* e) {
    const int32_t count = emissionCount(e);
    if (count == 0)
        return nullptr;
    const float speed = e->animated[15] * e->set->shapeSpeed;
    float size[3];
    sizeOf(e, size);
    const Arc arc = arcOf(e);
    return emitEach(e, count, 0x003EB8A0, [&](ParticleSlot* p) {
        const SinCos t = sinCos(albw_vfp_mla(arc.start, unitOf(drawSeed(e)), arc.span));
        const float r = ringRadius(e);
        const float y = albw_vfp_nmls(1.0f, unitOf(drawSeed(e)), 2.0f);
        p->position[0] = (t.sin * r) * size[0];
        p->position[1] = y * size[1];
        p->position[2] = (t.cos * r) * size[2];
        p->velocity[0] = t.sin * speed;
        p->velocity[1] = 0.0f;
        p->velocity[2] = t.cos * speed;
    });
}

// 0x003EA664
ParticleSlot* emitRectangle(EmitterSlot* e) {
    const int32_t count = emissionCount(e);
    if (count == 0)
        return nullptr;
    const EmitterData* d = e->data;
    const SetSlot* s = e->set;
    const float speed = e->animated[15] * s->shapeSpeed;
    const float sizeX = (d->size[0] * s->shapeScale[0]) * e->animated[22];
    const float sizeZ = (d->size[2] * s->shapeScale[2]) * e->animated[23];   // the emitter's +0x1C4, as for y elsewhere
    return emitEach(e, count, 0x003EA748, [&](ParticleSlot* p) {
        // Which pair of edges (the x edges or the z edges) and which of the two: the high half of a draw (the old seed
        // compared as an integer with 0x7FFFFFFF); then a point along the edge.
        const bool zEdges = drawSeed(e) >= 0x7FFFFFFFu;
        const bool far = drawSeed(e) >= 0x7FFFFFFFu;
        const float a = albw_vfp_nmls(1.0f, unitOf(drawSeed(e)), 2.0f);
        const float b = albw_vfp_nmls(1.0f, unitOf(drawSeed(e)), 2.0f);
        float* at = p->position;
        if (!zEdges) {
            at[0] = sizeX * a;
            at[2] = far ? -sizeZ : sizeZ;
        } else {
            at[0] = far ? -sizeX : sizeX;
            at[2] = sizeZ * b;
        }
        at[1] = 0.0f;
        // Outward from the middle in the horizontal plane. FIX (A): at the very middle the original skips the division
        // and uses what two VFP registers held (left by the set-up or the last particle's start); ours 0.
        float outX = 0.0f, outZ = 0.0f;
        if (!(albw_fcmp_eq(at[0], 0.0f) && albw_fcmp_eq(at[2], 0.0f))) {
            float n = at[0] * at[0];
            n = albw_vfp_mla(n, at[1], at[1]);
            n = albw_vfp_mla(n, at[2], at[2]);
            const float inverse = 1.0f / std::sqrt(n);
            outX = at[0] * inverse;
            outZ = at[2] * inverse;
        }
        p->velocity[0] = outX * speed;
        p->velocity[1] = 0.0f;
        p->velocity[2] = outZ * speed;
    });
}

// 0x003E9B28
ParticleSlot* emitBox(EmitterSlot* e) {
    const int32_t count = emissionCount(e);
    if (count == 0)
        return nullptr;
    const EmitterData* d = e->data;
    const SetSlot* s = e->set;
    const float speed = e->animated[15] * s->shapeSpeed;
    const float size[3] = {(d->size[0] * s->shapeScale[0]) * e->animated[22],
                           (d->size[1] * s->shapeScale[1]) * e->animated[23],
                           (d->size[2] * s->shapeScale[2]) * e->animated[24]};
    return emitEach(e, count, 0x003E9C28, [&](ParticleSlot* p) {
        float* at = p->position;
        // The empty core's share of the box (1 less the share filled): a core of the whole box is taken as 0.999.
        float inner = 1.0f - d->fill;
        if (albw_f32_bits(inner) == 0x3F800000u)
            inner = albw_f32_from_bits(0x3F7FBE77u);
        if (albw_fcmp_eq(inner, 0.0f)) {
            for (int k = 0; k < 3; ++k)
                at[k] = albw_vfp_nmls(1.0f, unitOf(drawSeed(e)), 2.0f) * size[k];
        } else {
            // One of the three slabs between the core and the box's corner in the positive octant, chosen by its share
            // of the volume, a point drawn in it; then each axis turned round half the time, then scaled.
            const float rest = 1.0f - inner;
            const float u = unitOf(drawSeed(e));
            const float pick = (1.0f - (inner * inner) * inner) * u;
            if (albw::arm_fcmp(rest, pick).gt()) {
                at[0] = unitOf(drawSeed(e));
                at[1] = albw_vfp_mla(inner, unitOf(drawSeed(e)), rest);
                at[2] = unitOf(drawSeed(e));
            } else if (albw::arm_fcmp(rest + rest * inner, pick).gt()) {
                at[0] = albw_vfp_mla(inner, unitOf(drawSeed(e)), rest);
                at[1] = unitOf(drawSeed(e)) * inner;
                at[2] = unitOf(drawSeed(e));
            } else {
                at[0] = unitOf(drawSeed(e)) * inner;
                at[1] = unitOf(drawSeed(e)) * inner;
                at[2] = albw_vfp_mla(inner, unitOf(drawSeed(e)), rest);
            }
            for (int k = 0; k < 3; ++k) {
                if (albw_f32_bits_s(unitOf(drawSeed(e))) < 0x3F000000)
                    at[k] = -at[k];
            }
            at[2] = at[2] * size[2];
            at[0] = at[0] * size[0];
            at[1] = at[1] * size[1];
        }
        // Outward from the middle. FIX (A): at the very middle the original skips the division and multiplies the
        // speed by what three VFP registers held (left by the set-up or the last particle's start); ours by 0.
        float out[3] = {0.0f, 0.0f, 0.0f};
        if (!(albw_fcmp_eq(at[0], 0.0f) && albw_fcmp_eq(at[1], 0.0f) && albw_fcmp_eq(at[2], 0.0f))) {
            float n = at[0] * at[0];
            n = albw_vfp_mla(n, at[1], at[1]);
            n = albw_vfp_mla(n, at[2], at[2]);
            const float inverse = 1.0f / std::sqrt(n);
            for (int k = 0; k < 3; ++k)
                out[k] = at[k] * inverse;
        }
        for (int k = 0; k < 3; ++k)
            p->velocity[k] = out[k] * speed;
    });
}

// 0x003EEC6C
ParticleSlot* emitLine(EmitterSlot* e) {
    const int32_t count = emissionCount(e);
    if (count == 0)
        return nullptr;
    const EmitterData* d = e->data;
    const SetSlot* s = e->set;
    const float length = (d->size[2] * s->shapeScale[2]) * e->animated[22];
    const float speed = e->animated[15] * s->shapeSpeed;
    const float spread = d->m280 * length;
    return emitEach(e, count, 0x003EED4C, [&](ParticleSlot* p) {
        p->velocity[2] = speed;
        p->position[0] = 0.0f;
        p->position[1] = 0.0f;
        p->velocity[0] = 0.0f;
        p->velocity[1] = 0.0f;
        p->position[2] = albw_vfp_mls(unitOf(drawSeed(e)) * length, length + spread, 0.5f);
    });
}

// 0x003EC2CC
ParticleSlot* emitSpacedCircle(EmitterSlot* e) {
    const int32_t count = emissionCount(e);
    if (count == 0)
        return nullptr;
    const EmitterData* d = e->data;
    const SetSlot* s = e->set;
    const float speed = e->animated[15] * s->shapeSpeed;
    const float radiusX = (d->size[0] * s->shapeScale[0]) * e->animated[22];
    const float radiusZ = (d->size[2] * s->shapeScale[2]) * e->animated[23];
    // The first angle in 2^32ths of a turn (+0x260, or a draw's old seed itself when +0x17F is set) and the step between
    // particles: +0x264's share spread over the count less one, or a whole turn over the count when it is all of one
    // (0xFFFFFFFF), both by the runtime's unsigned divide (0x00110710).
    uint32_t at = d->randomStart ? drawSeed(e) : uint32_t(d->startAngle);
    uint32_t step = 0;
    if (count > 1)
        step = d->arc == 0xFFFFFFFFu ? 0xFFFFFFFFu / uint32_t(count) : d->arc / uint32_t(count - 1);
    return emitEach(e, count, 0x003EC418, [&](ParticleSlot* p) {
        float angle = turnsToRadians(float(int32_t(at)));
        if (!albw_fcmp_eq(d->spacedJitter, 0.0f)) {
            // Up to +0x268 degrees either way: a draw less a half, times +0x268, over 90, times pi.
            const float off = d->spacedJitter * (unitOf(drawSeed(e)) - 0.5f);
            angle = angle + (off * albw_f32_from_bits(0x3C360B61u)) * kPi;
        }
        at += step;
        const SinCos t = sinCos(angle);
        p->position[0] = t.sin * radiusX;
        p->position[1] = 0.0f;
        p->position[2] = t.cos * radiusZ;
        p->velocity[0] = t.sin * speed;
        p->velocity[1] = 0.0f;
        p->velocity[2] = t.cos * speed;
    });
}

// 0x003EC6A4
ParticleSlot* emitSolid(EmitterSlot* e) {
    return emitPoints(e, e->data->pointList, {0x003EC768, 0x003EC7AC, 0x003EC830});
}

// 0x003ECD88
ParticleSlot* emitSpread(EmitterSlot* e) {
    return emitPoints(e, 10u + e->data->pointList, {0x003ECE58, 0x003ECE94, 0x003ECF18});
}

// 0x003EE804
ParticleSlot* emitBoxFaces(EmitterSlot* e) {
    const int32_t count = emissionCount(e);
    if (count == 0)
        return nullptr;
    const float speed = e->animated[15] * e->set->shapeSpeed;
    float size[3];
    sizeOf(e, size);
    return emitEach(e, count, 0x003EE90C, [&](ParticleSlot* p) {
        // Which face: a draw's old seed in thirds (unsigned) picks the z, y or x faces, the next one's high half the
        // negative side; three more place the point on it.
        const uint32_t face = drawSeed(e);
        const bool negative = drawSeed(e) >= 0x7FFFFFFFu;
        const float a = albw_vfp_nmls(1.0f, unitOf(drawSeed(e)), 2.0f);
        const float c = albw_vfp_nmls(1.0f, unitOf(drawSeed(e)), 2.0f);
        const float b = albw_vfp_nmls(1.0f, unitOf(drawSeed(e)), 2.0f);
        float* at = p->position;
        if (face < 0x55555555u) {
            at[0] = a * size[0];
            at[1] = c * size[1];
            at[2] = negative ? -size[2] : size[2];
        } else if (face < 0xAAAAAAAAu) {
            at[0] = a * size[0];
            at[1] = negative ? -size[1] : size[1];
            at[2] = b * size[2];
        } else {
            at[0] = negative ? -size[0] : size[0];
            at[1] = c * size[1];
            at[2] = b * size[2];
        }
        // Outward from the middle. FIX (A): at the very middle the original skips the division and multiplies the
        // speed by what three VFP registers held (left by the set-up or the last particle's start); ours by 0.
        float out[3] = {0.0f, 0.0f, 0.0f};
        if (!(albw_fcmp_eq(at[0], 0.0f) && albw_fcmp_eq(at[1], 0.0f) && albw_fcmp_eq(at[2], 0.0f))) {
            float n = at[0] * at[0];
            n = albw_vfp_mla(n, at[1], at[1]);
            n = albw_vfp_mla(n, at[2], at[2]);
            const float inverse = 1.0f / std::sqrt(n);
            for (int k = 0; k < 3; ++k)
                out[k] = at[k] * inverse;
        }
        for (int k = 0; k < 3; ++k)
            p->velocity[k] = out[k] * speed;
    });
}

// 0x003EBE38
ParticleSlot* emitSpacedLine(EmitterSlot* e) {
    const int32_t count = emissionCount(e);
    if (count == 0)
        return nullptr;
    const EmitterData* d = e->data;
    const SetSlot* s = e->set;
    const float length = (d->size[2] * s->shapeScale[2]) * e->animated[22];
    const float speed = e->animated[15] * s->shapeSpeed;
    const float spread = d->m280 * length;
    // The share of the length each particle is at: evenly from one end to the other, or the middle for one alone.
    float t = count == 1 ? 0.5f : 0.0f;
    const float step = count == 1 ? 0.0f : 1.0f / float(count - 1);
    return emitEach(e, count, 0x003EBF3C, [&](ParticleSlot* p) {
        const float along = t * length;
        t = t + step;
        p->velocity[2] = speed;
        p->position[0] = 0.0f;
        p->position[1] = 0.0f;
        p->velocity[0] = 0.0f;
        p->velocity[1] = 0.0f;
        p->position[2] = albw_vfp_mls(along, length + spread, 0.5f);
    });
}

}  // namespace effect
}  // namespace albw
