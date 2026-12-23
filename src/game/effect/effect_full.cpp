// The full particles moved and written (effect_full.h), decompiled by hand.
#include "game/effect/effect_full.h"

#include <cstring>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "crt/arm_int.h"
#include "game/common/not_ported.h"
#include "game/effect/effect_children.h"
#include "game/effect/effect_frame.h"
#include "game/effect/effect_motion.h"
#include "game/effect/effect_particles.h"
#include "game/effect/effect_parts.h"
#include "game/effect/effect_tables.h"
#include "game/effect/effect_trails.h"

namespace albw {
namespace effect {

namespace {

// How far it has come since it was at `was`, its fields' part too, kept as the way it goes.
void keepWay(ParticleSlot* p, const float was[3]) {
    float went[3];
    for (int k = 0; k < 3; ++k)
        went[k] = p->position[k] - was[k];
    keepMotion(p, went);
}

// A particle whose life is over stays, unmoved, until its trail has run out: each frame the oldest place is taken off, and its
// textures scroll on. False when it has no trail left.
bool runOutTrail(ParticleSlot* p) {
    SetSlot* const s = p->childSet;
    if (!s || s->oldestPoint == s->nextPoint)
        return false;
    s->oldestPoint = albw_s32_add(s->oldestPoint, 1);
    if (s->oldestPoint >= p->data->trail->length)
        s->oldestPoint = 0;
    s->pointCount = albw_s32_sub(s->pointCount, 1);
    std::memcpy(s->worldScaled, p->emitter->worldScaled, sizeof s->worldScaled);
    gParticleSteps[kScrollTextureStep](p);
    addTo(p->m98, p->data->scroll98, 2);
    scrollSecond(p, *p->data);
    s->m5818 = albw_s32_add(s->m5818, 1);
    return true;
}

}  // namespace

// 0x003EAA08
void pulse(const EmitterSlot* e, ParticleSlot* p) {
    const EmitterData& d = *e->data;
    const PulseData& f = *d.pulse;
    if (!gWeights)   // FIX (A)
        originalFaults(0x003EAA60, "no weights at 0x007162C0: read through null");
    const int32_t at = albw_s32_add(albw_s32_mul(int32_t(p->random), f.spread), albw_f32_to_s32(float(p->age) * f.speed));
    const float left = albw_vfp_mls(1.0f, gWeights[at & 0x7F], f.depth);
    if (d.pulseFlags & kPulseAlpha)
        p->mA8 = left;
    if (d.pulseFlags & kPulseSize)
        p->mAC = left;
}

// 0x003EDE3C
void moveFull(EmitterSlot* e, ParticleSlot* p) {
    const float was[3] = {p->position[0], p->position[1], p->position[2]};
    addTo(p->position, p->velocity, 3);
    if (e->fadesAlpha)
        fade(p, 0x003EDE90);
    if (e->scales)
        resize(p, 0x003EDEE0);
    moveParticle(p, e->motion, 0x003EDF4C);
    turnParticle(p, e->turn, 0x003EDF60);
    slowSpin(p);
    scrollParticle(p, e->scroll, 0x003EDFA4);
    if (e->particleFlags & kScrolls)   // the step before may have done this already: then it scrolls twice as fast
        gParticleSteps[kScrollTextureStep](p);
    playSecondTexture(p, e, 0x003EE080);
    if (e->data->pulseFlags & kPulses)
        pulse(e, p);
    applyFields(e, p);
    keepWay(p, was);
    placeInWorld(p->worldPosition, p->worldScaled, p->position);
    if (e->particleFlags & kFacesMotion)
        faceMotion(p);
    p->age = albw_s32_add(p->age, 1);
}

// 0x003F0A54
void drawFull(ParticleSlot* p) {
    EmitterSlot* const e = p->emitter;
    const EmitterData& d = *p->data;
    const int32_t color = gParticleDraw.constantColor;
    if (e->ownMatrices == 2)
        gParticleSteps[kFollowStep](p);
    const float was[3] = {p->position[0], p->position[1], p->position[2]};
    addTo(p->position, p->velocity, 3);
    gParticleSteps[kDragGravityStep](p);
    if (d.pulseFlags & kPulses)
        pulse(e, p);
    if (e->fadesAlpha)
        fade(p, 0x003F0C08);
    if (e->scales)
        resize(p, 0x003F0C70);
    const float height = drawnHeight(p);   // by the speed before the fields change it
    addTo(p->angle, p->angularVelocity, 3);
    slowSpin(p);
    if (d.particleFlags & kChangesColor[color])
        colorAsWritten(p, color);
    if (d.particleFlags & kPattern)
        playPattern(p, d, 0, 0x003F4270);
    if (d.particleFlags & kScrolls)
        gParticleSteps[kScrollTextureStep](p);
    if (d.particleFlags & kPattern2)
        playPattern(p, d, 1, 0x003F4270);
    if (d.particleFlags & kScrolls2) {
        addTo(p->m98, d.scroll98, 2);
        scrollSecond(p, d);
    }
    applyFields(e, p);
    keepWay(p, was);
    if (e->facesMotion)
        faceMotion(p);
    writeWhole(p, height, 0x003F0A84);
    p->age = albw_s32_add(p->age, 1);
}

// 0x003F17EC
void drawFullHeld(ParticleSlot* p) {
    if (p->emitter->ownMatrices == 2)
        gParticleSteps[kFollowStep](p);
    writeWhole(p, drawnHeight(p), 0x003F1814);
}

// 0x003F5498
uint32_t* Callback24B::draw(uint32_t* commands, EmitterSlot* e, bool held) {
    e->written = 0;
    m08 = m0C = m10 = m14 = 0;   // 0x003F11EC
    if (!e->headA)
        return commands;
    const int32_t writer = beginParticles(this, commands, e, 0);
    for (ParticleSlot* p = held && writer < 0 ? nullptr : e->headA; p;) {
        if (!held && p->age >= p->life) {
            p = runOutTrail(p) ? p->next : releaseParticle(p);
            continue;
        }
        if (writer < 0) {
            moveFull(e, p);
        } else {
            (held ? drawFullHeld : drawFull)(p);
            gParticleWriters[writer](p);
        }
        if (!held)
            leaveBehind(e, p);
        ++e->written;
        p = p->next;
    }
    commands = endParticles(this);
    if (e->countA != 0) {
        if (e->data->childKind == 5)
            commands = drawTrails(this, commands, e);
        if (e->data->childKind == 6)
            commands = drawRibbon(this, commands, e);
    }
    return commands;
}

// 0x003F62DC
void Callback24B::moveParticles(EmitterSlot* e) {
    e->written = 0;
    const bool backward = e->data->flags & kLinksAtEnd;
    for (ParticleSlot* p = backward ? e->tailA : e->headA; p;) {
        ParticleSlot* const after = backward ? p->prev : p->next;
        if (p->age < p->life) {
            moveFull(e, p);
            leaveBehind(e, p);
            ++e->written;
        } else if (!runOutTrail(p)) {
            releaseParticle(p);
        }
        p = after;
    }
}

}  // namespace effect
}  // namespace albw
