// A new particle taken and started (effect_emit.h), decompiled by hand.
#include "game/effect/effect_emit.h"

#include <cmath>
#include <cstring>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "crt/arm_int.h"
#include "game/common/not_ported.h"
#include "game/effect/effect_frame.h"
#include "game/effect/effect_tables.h"
#include "game/engine/camera_math.h"
#include "game/engine/mtx_math.h"

namespace albw {
namespace effect {

namespace {

sead::Random gEffectRandom(1, 0x6C078967u, 0x714ACB41u, 0x48077044u);   // 0x007A3548, set by 0x005A819C

constexpr float kTwoToMinus31 = 4.656612873077393e-10f;

// The high word of a draw (unsigned) times a signed number, as umull and the sign's mla make it.
int32_t highOfDraw(uint32_t drawn, int32_t n) {
    uint32_t high = uint32_t((uint64_t(drawn) * uint32_t(n)) >> 32);
    if (n < 0)
        high -= drawn;
    return albw_s32_from_u32(high);
}

// A number drawn around a base: (base + range) - draw * range * 2^-31.
float drawnAround(float base, float range, uint32_t drawn) {
    return albw_vfp_mls(base + range, float(drawn) * range, kTwoToMinus31);
}

// The emission speed's factor, kept: 1 less the random part (the data's +0x2E0 times the set's +0x244) times a draw.
float speedKept(EmitterSlot* e) {
    const uint32_t drawn = drawSeed(e);
    return albw_vfp_mls(1.0f, e->data->speedRandom * e->set->speedRandomScale, unitOf(drawn));
}

// The emitter's matrices, or copies of them kept in the particle (the emitter's +0xC8).
void takeMatrices(EmitterSlot* e, ParticleSlot* p) {
    if (e->ownMatrices) {
        mtx34_copy(p->ownWorld, e->world);               // 0x001119F4
        mtx34_copy(p->ownWorldScaled, e->worldScaled);
        p->world = p->ownWorld;
        p->worldScaled = p->ownWorldScaled;
    } else {
        p->world = e->world;
        p->worldScaled = e->worldScaled;
    }
}

// The velocity along a direction at a speed, all of it scaled by what the speed keeps.
void launch(ParticleSlot* p, const float direction[3], float speed, float kept) {
    for (int k = 0; k < 3; ++k)
        p->velocity[k] = albw_vfp_mla(p->velocity[k], direction[k], speed) * kept;
}

// The next of the 0x200 random vectors (0x00716454), each axis scaled by the data's +0x2F4.
void addRandomVelocity(EmitterSlot* e, ParticleSlot* p) {
    const Vec3& v = gRandomVectors[e->vectorIndex & 0x1FF];
    e->vectorIndex = uint16_t(e->vectorIndex + 1);
    const float* scale = e->data->randomVelocity;
    p->velocity[0] = albw_vfp_mla(p->velocity[0], v.x, scale[0]);
    p->velocity[1] = albw_vfp_mla(p->velocity[1], v.y, scale[1]);
    p->velocity[2] = albw_vfp_mla(p->velocity[2], v.z, scale[2]);
}

// The set's velocity (+0x248) through the set's matrix added; the velocity kept as the start's, the age 0.
void addSetVelocity(const SetSlot* s, ParticleSlot* p) {
    const float* m = s->matrix;
    const float* v = s->velocity;
    const float x = albw_vfp_mla(v[1] * m[4], v[2], m[8]) + albw_vfp_mla(p->velocity[0], v[0], m[0]);
    const float y = albw_vfp_mla(v[1] * m[5], v[2], m[9]) + albw_vfp_mla(p->velocity[1], v[0], m[1]);
    const float z = albw_vfp_mla(v[1] * m[6], v[2], m[10]) + albw_vfp_mla(p->velocity[2], v[0], m[2]);
    p->age = 0;
    p->velocity[0] = p->startVelocity[0] = x;
    p->velocity[1] = p->startVelocity[1] = y;
    p->velocity[2] = p->startVelocity[2] = z;
}

// The life: for ever (0x7FFFFFFF) when the data says so, else the emitter's animated +0x16C less a draw's share of the
// data's range, times the rate object's +8.
int32_t lifeOf(EmitterSlot* e) {
    if (e->data->m31C == 0x7FFFFFFF)
        return 0x7FFFFFFF;
    const int32_t taken = highOfDraw(drawSeed(e), e->data->lifeRange);
    return albw_f32_to_s32((e->animated[1] - float(taken)) * e->rate->life);
}

// The alpha and the scale over the life: the frames each fade ends or starts (hundredths of the life less one), the
// step of each, and the starting alpha and scale. `scale` is the data's or the emitter's curve-driven one.
void startTimings(EmitterSlot* e, ParticleSlot* p, const float scale[2]) {
    const EmitterData* d = e->data;
    const SetSlot* s = e->set;
    const float kept = albw_vfp_mls(1.0f, d->scaleRandom, unitOf(drawSeed(e)));
    const float sx = s->particleScale[0] * kept;
    const float sy = s->particleScale[1] * kept;
    const int32_t last = albw_s32_sub(p->life, 1);
    ParticleAlpha* alpha = p->alphaTiming;
    ParticleScale* sc = p->scaleTiming;
    if (last == 0) {
        static const float kNone[2] = {0.0f, 0.0f};   // a function's static (guard 0x007270E0, value 0x007270E4)
        alpha->inEnd = -1;
        alpha->outStart = 0x7FFFFFFF;
        alpha->in = 0.0f;
        alpha->out = 0.0f;
        sc->inEnd = -1;
        sc->outStart = 0x7FFFFFFF;
        std::memcpy(&p->alpha, &d->alpha, 4);
        std::memcpy(sc->in, kNone, 8);
        std::memcpy(sc->out, kNone, 8);
        p->scale[0] = (d->scaleStart[0] * scale[0]) * sx;
        p->scale[1] = (d->scaleStart[1] * scale[1]) * sy;
        return;
    }
    alpha->inEnd = albw_s32_mul(d->alphaInEnd, last) / 100;
    alpha->outStart = albw_s32_mul(d->alphaOutStart, last) / 100;
    alpha->in = alpha->inEnd == 0 ? 0.0f : d->alphaIn / float(alpha->inEnd);
    alpha->out = d->alphaOutStart == 100 ? 0.0f : d->alphaOut / float(albw_s32_sub(last, alpha->outStart));
    sc->inEnd = albw_s32_mul(d->scaleInEnd, last) / 100;
    sc->outStart = albw_s32_mul(d->scaleOutStart, last) / 100;
    const float inStep = 1.0f / float(sc->inEnd);
    const float outStep = 1.0f / float(albw_s32_sub(last, sc->outStart));
    const float inX = d->scaleIn[0] * inStep, inY = d->scaleIn[1] * inStep;
    const float outX = d->scaleOut[0] * outStep, outY = d->scaleOut[1] * outStep;
    sc->in[0] = scale[0] * (inX * sx);
    sc->in[1] = scale[1] * (inY * sy);
    sc->out[0] = scale[0] * (outX * sx);
    sc->out[1] = scale[1] * (outY * sy);
    p->alpha = d->alpha - alpha->in;
    p->scale[0] = scale[0] * ((d->scaleStart[0] - inX) * sx);
    p->scale[1] = scale[1] * ((d->scaleStart[1] - inY) * sy);
}

// The angles (the data's and the set's, with a drawn spread), the angular velocity, and each axis's turn round half the
// time; then the two colors, the row drawn from the particle's random number where the data says so.
void startAnglesAndColors(EmitterSlot* e, ParticleSlot* p) {
    const EmitterData* d = e->data;
    const SetSlot* s = e->set;
    for (int k = 0; k < 3; ++k)
        p->angle[k] = albw_vfp_mla(d->angle[k] + s->angle[k], d->spin[k], unitOf(drawSeed(e)));
    for (int k = 0; k < 3; ++k)
        p->angularVelocity[k] = albw_vfp_mla(d->angularVelocity[k], d->angularRandom[k], unitOf(drawSeed(e)));
    for (int k = 0; k < 3; ++k) {
        if (!d->flips[k])
            continue;
        if (albw_f32_bits_s(unitOf(drawSeed(e))) > 0x3F000000) {
            p->angle[k] = -p->angle[k];
            p->angularVelocity[k] = -p->angularVelocity[k];
        }
    }
    for (int c = 0; c < 2; ++c) {
        const ColorRow& row = d->colors[c][d->colorChoice[c] == 1 ? p->random % 3 : 0];
        std::memcpy(p->colors[c], row.words, sizeof row.words);
    }
}

// A texture cell drawn among `count` (1 or less: none), `across` to a row: its column and row times the cell's size.
void drawCell(EmitterSlot* e, uint8_t count, uint8_t across, const float size[2], float cell[2]) {
    if (count <= 1) {
        cell[0] = 0.0f;
        cell[1] = 0.0f;
        return;
    }
    const albw_s32_divmod_t at = albw_s32_divmod(highOfDraw(drawSeed(e), count), across);   // 0x001104E4
    cell[0] = size[0] * float(at.remainder);
    cell[1] = size[1] * float(at.quotient);
}

// The scale the emitter's curves drive (target 17, the animated +0x1AC and +0x1B0), when one of its curves has it.
bool curvesDriveScale(const EmitterSlot* e) {
    const EffectAnimation* a = e->animation;
    if (!a)
        return false;
    const EffectCurve* c = a->first();
    for (uint32_t i = 0; i < a->count; ++i) {
        if (i != 0)
            c = EffectAnimation::after(c);
        if (c->target == 0x11)
            return true;
    }
    return false;
}

}  // namespace

const EffectCurve* EffectAnimation::first() const {
    return reinterpret_cast<const EffectCurve*>(reinterpret_cast<const uint8_t*>(this) + 8);
}
const EffectCurve* EffectAnimation::after(const EffectCurve* curve) {
    return reinterpret_cast<const EffectCurve*>(reinterpret_cast<const uint8_t*>(curve) + curve->m10);
}

// The turn taking +y onto `direction` applied to `in` (0x003E728C's cone, 0x003E9470's cap: the same code in both).
void turnFromUp(const float direction[3], const float in[3], float out[3]) {
    // The rotation taking +y to the direction, as a quaternion: the cross product (0, 1, 0) x a and the dot
    // product plus 1, halved; a direction (nearly) opposite +y gives the half turn round x.
    const float zero = 0.0f, one = 1.0f;
    const float* a = direction;
    float cx = one * a[2];
    float cy = zero * a[0];
    float cz = zero * a[1];
    float dot = zero * a[0];
    dot = albw_vfp_mla(dot, one, a[1]);
    cz = albw_vfp_mls(cz, one, a[0]);
    cx = albw_vfp_mls(cx, zero, a[1]);
    cy = albw_vfp_mls(cy, zero, a[2]);
    dot = albw_vfp_mla(dot, zero, a[2]);
    dot = dot + one;
    float qx, qy, qz, qw;
    if (albw_f32_bits_s(dot) > 0x34000000) {
        const float root = std::sqrt(dot * 2.0f);
        qw = root * 0.5f;
        const float inv = one / root;
        qx = cx * inv;
        qy = cy * inv;
        qz = cz * inv;
    } else {
        qx = one;
        qy = zero;
        qz = zero;
        qw = zero;
    }
    float n = qx * qx;
    n = albw_vfp_mla(n, qy, qy);
    n = albw_vfp_mla(n, qz, qz);
    n = albw_vfp_mla(n, qw, qw);
    const float k = 2.0f / n;
    const float x2 = qx * k, y2 = qy * k, z2 = qz * k;
    const float yy = qy * y2, zz = qz * z2, yz = qy * z2, xx = qx * x2;
    const float wy = qw * y2, wx = qw * x2, wz = qw * z2, xy = qx * y2, xz = qx * z2;
    const float m[12] = {one - (yy + zz), xy - wz,          xz + wy,          0.0f,
                         xy + wz,          one - (xx + zz), yz - wx,          0.0f,
                         xz - wy,          yz + wx,          one - (xx + yy), 0.0f};    mtx34_transform_point(out, m, in);   // 0x00115074
}

// 0x003F856C
ParticleSlot* takeParticle(EffectSystem* system, int32_t kind) {
    for (int32_t tried = 0;;) {
        system->m330 = (system->m330 + 1) & system->particleLast;
        if (!system->particles[system->m330].data)
            break;
        ++tried;
        if (!(system->particleMax > tried))
            return nullptr;
    }
    system->particlesTaken = albw_s32_add(system->particlesTaken, 1);
    ParticleSlot* p = &system->particles[system->m330];
    p->kind = kind;
    return p;
}

// 0x003F80EC
SetSlot* startParticleSet(EffectSystem* system, EmitterSlot* e, ParticleSlot* p) {
    if (!system)   // FIX (A): no system at 0x00716288 reads through null in the original, which faults
        originalFaults(0x003F80FC, "a set started for a particle with no system at 0x00716288");
    for (int32_t tried = 0;;) {
        system->m444 = (system->m444 + 1) & system->setLast;
        if (!system->sets[system->m444].data)
            break;
        ++tried;
        if (!(system->setMax > tried))
            return nullptr;
    }
    SetSlot* s = &system->sets[system->m444];
    // FIX (A): a group past the 64 lists stops ours; the original reads and writes past them, in the system's object.
    if (e->group < 0 || e->group >= 64)
        originalFaults(0x003F8164, "an emitter's group past the system's 64 lists");
    SetSlot*& head = system->setLists[e->group];
    if (head) {
        head->prev = s;
        s->next = head;
        head = s;
        s->prev = nullptr;
    } else {
        head = s;
        s->next = nullptr;
        s->prev = nullptr;
    }
    static const float kZeros[3] = {0.0f, 0.0f, 0.0f};   // a function's static (guard 0x007270EC, value 0x007AF274)
    s->m580C = 0;
    s->m08 = 0;
    s->particle = p;
    s->liveEmitters = 0;
    s->data = e->data;
    s->group = e->group;
    s->m5818 = 0;
    std::memcpy(s->m4C, kZeros, sizeof kZeros);
    return s;
}

// 0x003E8698
void linkParticle(EmitterSlot* e, ParticleSlot* p) {
    if (e->data->flags & 0x400) {
        if (!e->tailA) {
            e->tailA = p;
            p->prev = nullptr;
        } else {
            e->tailA->next = p;
            p->prev = e->tailA;
            e->tailA = p;
        }
        p->next = nullptr;
        if (!e->headA)
            e->headA = p;
    } else {
        if (!e->headA) {
            e->headA = p;
            p->prev = nullptr;
            p->next = nullptr;
        } else {
            e->headA->prev = p;
            p->next = e->headA;
            e->headA = p;
            p->prev = nullptr;
        }
        if (!e->tailA)
            e->tailA = p;
    }
    e->countA = albw_s32_add(e->countA, 1);
}

// 0x00112388
sead::Random& effectRandom() { return gEffectRandom; }

// 0x003E8730
void startSimpleParticle(EmitterSlot* e, ParticleSlot* p) {
    const EmitterData* d = e->data;
    const SetSlot* s = e->set;
    const float kept = speedKept(e);
    const float speed = d->speed * s->speedScale;
    p->kind = 3;
    p->emitter = e;
    takeMatrices(e, p);
    launch(p, s->hasDirection ? s->direction : d->direction, speed, kept);
    addRandomVelocity(e, p);
    if (!albw_fcmp_eq(d->inherit, 0.0f)) {
        for (int k = 0; k < 3; ++k)
            p->velocity[k] = albw_vfp_mla(p->velocity[k], p->velocity[k], d->inherit);
    }
    addSetVelocity(s, p);
    p->random = effectRandom().getU32();   // 0x00111A64, inlined
    p->life = lifeOf(e);
    startTimings(e, p, d->baseScale);
    startAnglesAndColors(e, p);
    p->m7C[0] = drawnAround(d->m37C.base[0], d->m37C.range[0], drawSeed(e));
    p->m7C[1] = drawnAround(d->m37C.base[1], d->m37C.range[1], drawSeed(e));
    p->m7C[2] = drawnAround(d->m394.base[0], d->m394.range[0], drawSeed(e));
    p->m7C[3] = drawnAround(d->m394.base[1], d->m394.range[1], drawSeed(e));
    p->m70 = drawnAround(d->m3A8[0], d->m3A8[1], drawSeed(e));
    std::memcpy(p->cell, d->cellOffset, sizeof p->cell);
    p->mA8 = 1.0f;
    p->mAC = 1.0f;
    linkParticle(e, p);
}

// 0x003E728C
void startParticle(EmitterSlot* e, ParticleSlot* p) {
    const EmitterData* d = e->data;
    const SetSlot* s = e->set;
    const float kept = speedKept(e);
    const float speed = e->animated[16] * s->speedScale;
    // The original's stack under its inverse (sp+8, 12 floats): what the inverse leaves when it cannot invert. FIX (A):
    // the bytes no one wrote there are 0 in ours; the cone's direction lands in its last row, as in the original.
    float stack[12] = {};
    takeMatrices(e, p);
    if (!albw_fcmp_eq(d->randomOffset, 0.0f)) {
        const Vec3& r = gRandomDirections[e->directionIndex & 0x1FF];
        e->directionIndex = uint16_t(e->directionIndex + 1);
        p->position[0] = albw_vfp_mla(p->position[0], r.x, d->randomOffset);
        p->position[1] = albw_vfp_mla(p->position[1], r.y, d->randomOffset);
        p->position[2] = albw_vfp_mla(p->position[2], r.z, d->randomOffset);
    }
    if (s->hasDirection) {
        launch(p, s->direction, speed, kept);
    } else if (albw_fcmp_eq(d->coneAngle, 0.0f)) {
        launch(p, d->direction, speed, kept);
    } else {
        // A direction in the cone round +y: its height drawn between the cone's edge and the top, its turn round y drawn.
        const float edge = 1.0f - d->coneAngle * albw_f32_from_bits(0x3C360B61u);   // 1/90
        const SinCos turn = sinCos((unitOf(drawSeed(e)) * 2.0f) * albw_f32_from_bits(0x40490FDBu));   // pi
        const float y = albw_vfp_mla(edge, unitOf(drawSeed(e)), 1.0f - edge);
        const float rr = albw_vfp_mls(1.0f, y, y);
        const float r = albw::arm_fcmp(rr, 0.0f).hi() ? std::sqrt(rr) : 0.0f;
        const float local[3] = {r * turn.cos, y, r * turn.sin};
        turnFromUp(d->direction, local, &stack[8]);   // into the original's sp+0x28
        for (int i = 0; i < 3; ++i)
            p->velocity[i] = albw_vfp_mla(p->velocity[i], stack[8 + i], speed) * kept;
    }
    addRandomVelocity(e, p);
    if (!albw_fcmp_eq(d->inherit, 0.0f)) {
        // The emitter's motion since its last frame, in the space of its scaled matrix, added at the data's share.
        const float where[3] = {e->world[3], e->world[7], e->world[11]};
        const float* scaled = e->ownMatrices ? p->ownWorldScaled : e->worldScaled;
        float now[3], before[3];
        mtx34_try_inverse(stack, scaled);   // 0x00114F58: its answer is not read
        mtx34_transform_point(now, stack, where);
        mtx34_try_inverse(stack, scaled);
        mtx34_transform_point(before, stack, e->lastPosition);
        for (int i = 0; i < 3; ++i)
            p->velocity[i] = p->velocity[i] + (now[i] - before[i]) * d->inherit;
    }
    addSetVelocity(s, p);
    p->random = drawSeed(e);
    p->life = lifeOf(e);
    startTimings(e, p, curvesDriveScale(e) ? &e->animated[17] : d->baseScale);
    startAnglesAndColors(e, p);
    p->m7C[0] = drawnAround(d->m37C.base[0], d->m37C.range[0], drawSeed(e));
    p->m7C[1] = drawnAround(d->m37C.base[1], d->m37C.range[1], drawSeed(e));
    p->m7C[2] = drawnAround(d->m394.base[0], d->m394.range[0], drawSeed(e));
    p->m7C[3] = drawnAround(d->m394.base[1], d->m394.range[1], drawSeed(e));
    p->m70 = drawnAround(d->m3A8[0], d->m3A8[1], drawSeed(e));
    p->m98[0] = drawnAround(d->m3F4.base[0], d->m3F4.range[0], drawSeed(e));
    p->m98[1] = drawnAround(d->m3F4.base[1], d->m3F4.range[1], drawSeed(e));
    p->m98[2] = drawnAround(d->m40C.base[0], d->m40C.range[0], drawSeed(e));
    p->m98[3] = drawnAround(d->m40C.base[1], d->m40C.range[1], drawSeed(e));
    p->m8C = drawnAround(d->m420[0], d->m420[1], drawSeed(e));
    drawCell(e, d->cellCount, d->cellsAcross, d->cellSize, p->cell);
    drawCell(e, d->cellCount2, d->cellsAcross2, d->cellSize2, p->cell2);
    if (d->childKind == 5)
        p->childSet = startParticleSet(gLastSystem, e, p);
    p->emitter = e;
    p->m154 = 1000000.0f;
    p->mA8 = 1.0f;
    p->mAC = 1.0f;
    linkParticle(e, p);   // inlined in the original
}

}  // namespace effect
}  // namespace albw
