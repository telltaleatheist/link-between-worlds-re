// The plain particles moved and written (effect_plain.h), decompiled by hand.
#include "game/effect/effect_plain.h"

#include <cmath>
#include <cstring>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "crt/arm_int.h"
#include "game/common/not_ported.h"
#include "game/effect/effect_frame.h"
#include "game/effect/effect_motion.h"
#include "game/effect/effect_particles.h"
#include "game/engine/mtx_math.h"

namespace albw {
namespace effect {

namespace {

// EmitterData::particleFlags
constexpr uint32_t kChangesColor[2] = {0x100, 0x200};   // 0x006B4D70
constexpr uint32_t kScrolls = 0x400, kScrolls2 = 0x800, kPattern = 0x2000, kPattern2 = 0x4000, kSecondTexture = 0x10000;

void addTo(float* to, const float* by, int n) {
    for (int k = 0; k < n; ++k)
        to[k] = to[k] + by[k];
}

// Gravity, then drag: here the original has the steps' code inline.
enum : uint8_t { kGravity = 1, kDrag = 2, kFollow = 3 };
void fall(ParticleSlot* p) {
    gParticleSteps[kGravity](p);
    gParticleSteps[kDrag](p);
}

// Where it goes: its velocity, kept as it last was while it stands still, in the world's directions.
void turnToMotion(ParticleSlot* p) {
    bool moves = false;
    for (float v : p->velocity)
        moves = moves || albw_f32_bits_s(std::fabs(v)) > 0x38D1B717;   // 0.0001; compared as integers, so a NaN moves
    if (moves)
        for (int k = 0; k < 3; ++k)
            p->startVelocity[k] = (p->velocity[k] - p->startVelocity[k]) + p->startVelocity[k];
    mtx34_transform_vector(p->offset, p->worldScaled, p->startVelocity);
}

// The alpha and the size at the particle's age. FIX (A): without their numbers the original reads through null, at `at`.
void fade(ParticleSlot* p, uint32_t at) {
    const ParticleAlpha* const t = p->alphaTiming;
    if (!t)
        originalFaults(at, "a particle with no numbers for its alpha: read through null");
    if (p->age <= t->inEnd)
        p->alpha = p->alpha + t->in;
    else if (p->age > t->outStart)
        p->alpha = p->alpha + t->out;
}
void resize(ParticleSlot* p, uint32_t at) {
    const ParticleScale* const t = p->scaleTiming;
    if (!t)
        originalFaults(at, "a particle with no numbers for its size: read through null");
    if (p->age <= t->inEnd)
        addTo(p->scale, t->in, 2);
    else if (p->age > t->outStart)
        addTo(p->scale, t->out, 2);
}

void slowSpin(ParticleSlot* p) {
    for (float& v : p->angularVelocity)
        v = v * p->data->spinDrag;
}

// A texture's offset, moved on and kept within 1000 of 0. The compares are of the bits: past 1000 as a signed integer, so a NaN
// too, and under -1000 as an unsigned one.
void scrollWithin(float& offset, float by) {
    offset = offset + by;
    const uint32_t bits = albw_f32_bits(offset);
    if (albw_s32_from_u32(bits) > 0x447A0000)
        offset = offset - 1000.0f;
    else if (bits > 0xC47A0000)
        offset = offset + 1000.0f;
}

void scrollSecond(ParticleSlot* p, const EmitterData& d) {
    addTo(p->m98 + 2, d.scrollA0, 2);
    p->m8C = p->m8C + d.scroll8C;
}

// The second and third parts of each sum are added first.
void placeInWorld(float out[3], const ParticleSlot* p) {
    const float* const v = p->position;
    for (int r = 0; r < 3; ++r) {
        const float* const row = p->worldScaled + 4 * r;
        out[r] = albw_f32_canon(albw_vfp_mla(row[1] * v[1], row[2], v[2]) + albw_vfp_mla(row[3], row[0], v[0]));
    }
}

void put(uint32_t* at, float x) {
    x = albw_f32_canon(x);
    std::memcpy(at, &x, 4);
}
void putBackward(uint32_t* at, const void* words, int n) {   // the last one first
    for (int k = 0; k < n; ++k)
        std::memcpy(at + k, static_cast<const uint8_t*>(words) + 4 * (n - 1 - k), 4);
}

// What both kinds of block have; the writer that comes next (gParticleWriters) finishes it. Some of its words are nobody's: they stay
// as they were. `at`: the original's first write.
uint32_t* writeBlock(const ParticleSlot* p, uint32_t at) {
    const ParticleDraw& draw = gParticleDraw;
    uint32_t* const out = draw.at;
    if (!out)   // FIX (A)
        originalFaults(at, "no place for a particle's commands: written through null");
    out[0] = (1 + 10 * draw.waiting) | 0x80000000;   // where the shader has this quad of the eight: ten registers each
    out[1] = 0x000F02C0;
    out[3] = 0x000F02C1 | ((draw.m0C << 22) - 0x100000);
    putBackward(out + 4, p->colors[draw.constantColor], 3);
    putBackward(out + 7, &p->m8C, 1);
    putBackward(out + 8, &p->m70, 1);
    putBackward(out + 11, &p->m7C[2], 2);
    put(out + 13, p->cell[1] - p->m7C[1]);
    put(out + 14, p->cell[0] + p->m7C[0]);
    float place[3];
    placeInWorld(place, p);
    putBackward(out + 20, place, 3);
    out[23] = 0;
    putBackward(out + 28, p->angle, 3);
    return out;
}

float speedOf(const float v[3]) { return std::sqrt(albw_vfp_mla(albw_vfp_mla(v[0] * v[0], v[1], v[1]), v[2], v[2])); }

void writePlain(ParticleSlot* p, uint32_t at) {
    const EmitterSlot* const e = p->emitter;
    if (e->ownMatrices == 2)
        gParticleSteps[kFollow](p);
    uint32_t* const out = writeBlock(p, at);
    if (e->facesMotion)
        putBackward(out + 24, p->offset, 3);
    put(out + 2, p->alpha * p->mA8);
    const float width = p->scale[0] * gParticleDraw.m30[0] * p->mAC;
    float height = p->scale[1] * gParticleDraw.m30[1] * p->mAC;
    if (albw_fcmp_gt(p->data->stretch, 0.0f))
        height = albw_vfp_mla(height, speedOf(p->velocity) + speedOf(p->startVelocity), p->data->stretch);
    put(out + 9, height);
    put(out + 10, width);
    putBackward(out + 15, &p->m98[2], 2);
    put(out + 17, p->cell2[1] - p->m98[1]);
    put(out + 18, p->cell2[0] + p->m98[0]);
}

void writeSimple(ParticleSlot* p, uint32_t at) {
    uint32_t* const out = writeBlock(p, at);
    putBackward(out + 2, &p->alpha, 1);
    put(out + 9, p->scale[1] * gParticleDraw.m30[1]);
    put(out + 10, p->scale[0] * gParticleDraw.m30[0]);
}

// --- the handlers' draws ---

struct Kind {
    void (*move)(EmitterSlot* emitter, ParticleSlot* particle);
    void (*draw)(ParticleSlot* particle);
    void (*drawHeld)(ParticleSlot* particle);
};

// Each particle of the emitter's first list: let go when its life is over, else moved, and written unless there is no writer for
// it. Held, they are only written.
uint32_t* drawAll(const Kind& kind, EmitterHandler* handler, uint32_t* commands, EmitterSlot* e, bool held) {
    if (!e->headA)
        return commands;
    const int32_t writer = beginParticles(handler, commands, e, 0);
    if (held && writer < 0)
        return endParticles(handler);
    for (ParticleSlot* p = e->headA; p;) {
        if (!held && p->age >= p->life) {
            p = releaseParticle(p);
            continue;
        }
        if (writer < 0) {
            kind.move(e, p);
        } else {
            (held ? kind.drawHeld : kind.draw)(p);
            gParticleWriters[writer](p);
        }
        ++e->written;
        p = p->next;
    }
    return endParticles(handler);
}

}  // namespace

// 0x003ED794
void movePlain(EmitterSlot* e, ParticleSlot* p) {
    if (e->facesMotion)
        turnToMotion(p);
    addTo(p->position, p->velocity, 3);
    moveParticle(p, e->motion, 0x003ED8C8);
    turnParticle(p, e->turn, 0x003ED8DC);
    slowSpin(p);
    scrollParticle(p, e->scroll, 0x003ED920);
    if (e->fadesAlpha)
        fade(p, 0x003ED938);
    if (e->scales)
        resize(p, 0x003ED988);
    if (e->particleFlags & kSecondTexture) {
        if (e->particleFlags & kPattern2)
            playPattern(p, *e->data, 1, 0x003EDA64);
        if (e->particleFlags & kScrolls2) {
            addTo(p->m98, e->data->scroll98, 2);
            scrollSecond(p, *e->data);
        }
    }
    placeInWorld(p->worldPosition, p);
    p->age = albw_s32_add(p->age, 1);
}

// 0x003EF924: what 0x003F13CC writes, worked out as it goes; what comes after writePlain changes only the next frame's.
void drawPlain(ParticleSlot* p) {
    const EmitterSlot* const e = p->emitter;
    const EmitterData& d = *p->data;
    const int32_t color = gParticleDraw.constantColor;
    if (e->ownMatrices == 2)
        gParticleSteps[kFollow](p);
    if (e->facesMotion)
        turnToMotion(p);
    addTo(p->position, p->velocity, 3);
    if (e->fadesAlpha)
        fade(p, 0x003EFB54);
    if (d.particleFlags & kChangesColor[color])
        colorAsWritten(p, color);
    if (e->scales)
        resize(p, 0x003EFBF8);
    if (d.particleFlags & kPattern)
        playPattern(p, d, 0, 0x003F4270);
    if (d.particleFlags & kScrolls) {
        scrollWithin(p->m7C[0], albw_f32_from_bits(d.cellOffset[0]));
        scrollWithin(p->m7C[1], albw_f32_from_bits(d.cellOffset[1]));
        addTo(p->m7C + 2, d.scroll2, 2);
        p->m70 = p->m70 + d.scroll70;
    }
    if (d.particleFlags & kPattern2)
        playPattern(p, d, 1, 0x003F4270);
    if (d.particleFlags & kScrolls2) {
        scrollWithin(p->m98[0], d.scroll98[0]);
        scrollWithin(p->m98[1], d.scroll98[1]);
        scrollSecond(p, d);
    }
    addTo(p->angle, p->angularVelocity, 3);
    writePlain(p, 0x003EF958);
    slowSpin(p);
    fall(p);
    p->age = albw_s32_add(p->age, 1);
}

void drawPlainHeld(ParticleSlot* p) { writePlain(p, 0x003F13F4); }   // 0x003F13CC

// 0x003EDB8C
void moveSimple(EmitterSlot* e, ParticleSlot* p) {
    addTo(p->position, p->velocity, 3);
    fall(p);
    p->angle[2] = p->angle[2] + p->angularVelocity[2];
    slowSpin(p);
    if (e->fadesAlpha)
        fade(p, 0x003EDD04);
    if (e->scales)
        resize(p, 0x003EDD54);
    placeInWorld(p->worldPosition, p);
    p->age = albw_s32_add(p->age, 1);
}

// 0x003F06D8. Unlike 0x003EDB8C it doesn't slow the turn.
void drawSimple(ParticleSlot* p) {
    const EmitterSlot* const e = p->emitter;
    addTo(p->position, p->velocity, 3);
    if (e->fadesAlpha)
        fade(p, 0x003F07DC);
    if (e->scales)
        resize(p, 0x003F0868);
    p->angle[2] = p->angle[2] + p->angularVelocity[2];
    writeSimple(p, 0x003F06FC);
    fall(p);
    p->age = albw_s32_add(p->age, 1);
}

void drawSimpleHeld(ParticleSlot* p) { writeSimple(p, 0x003F16B8); }   // 0x003F167C

// 0x003F43DC
uint32_t* Callback24A::draw(uint32_t* commands, EmitterSlot* e, bool held) {
    static constexpr Kind kPlain = {movePlain, drawPlain, drawPlainHeld};
    e->written = 0;
    m08 = m0C = m10 = m14 = 0;   // 0x003F11EC
    return drawAll(kPlain, this, commands, e, held);
}

// 0x003F4D34. It leaves the handler's counts as the last emitter's draw left them, so the count drawn goes on from there.
uint32_t* Callback24C::draw(uint32_t* commands, EmitterSlot* e, bool held) {
    static constexpr Kind kSimple = {moveSimple, drawSimple, drawSimpleHeld};
    e->written = 0;
    return drawAll(kSimple, this, commands, e, held);
}

}  // namespace effect
}  // namespace albw
