// Trails (effect_trails.h), decompiled by hand.
#include "game/effect/effect_trails.h"

#include <cmath>
#include <cstring>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "crt/arm_int.h"
#include "game/common/not_ported.h"
#include "game/effect/effect_particles.h"
#include "game/effect/effect_parts.h"

namespace albw {
namespace effect {

namespace {

constexpr uint32_t kPairWords = 36;     // two corners
constexpr uint32_t kFullStrip = 18;     // the shader has room for this many corners at once
constexpr uint32_t kStateWords = 40;

void putBits(uint32_t* at, const float& x) { std::memcpy(at, &x, 4); }
// VNEG and VNMUL turn a NaN's sign round too.
void putNegative(uint32_t* at, float x) { *at = albw_f32_bits(x) ^ 0x80000000u; }

// --- what a strip is drawn with ---

TrailLook lookOf(const EmitterSlot* e) {
    TrailLook look{{}, e->record.colorRows[0]};
    for (int k = 0; k < 3; ++k)
        look.color[k] = e->set->color[k] * e->data->colorScale;
    return look;
}

// The cut to a byte keeps the low eight bits: unlike a particle's own color, one above 1 comes round to dark again.
uint8_t lowByte(float share) { return uint8_t(albw_f32_to_u32(share * 255.0f)); }

struct StateReads {
    uint32_t colors[2], out;   // the original's reads of the particle's colors, and its first write
};
// What the two states share. `textures`: where the two textures lie, twelve numbers as the shader takes them, the second's first.
uint32_t* putStripState(uint32_t* at, const ParticleSlot* p, const EmitterSlot* e, float m334, float width, const float textures[12],
                        const TrailLook& look, bool across, const StateReads& reads) {
    float tints[2][3];
    for (int c = 0; c < 2; ++c) {
        // FIX (A): a color past the two reads on into the particle.
        if (look.colors[c] < 0 || look.colors[c] > 1)
            originalFaults(reads.colors[c], "a trail's color past its particle's two");
        float color[3];
        std::memcpy(color, p->colors[look.colors[c]], sizeof color);
        const float* const animated = &e->animated[c == 0 ? 11 : 19];   // +0x194 and +0x1B4
        for (int k = 0; k < 3; ++k)
            tints[c][k] = color[k] * animated[k] * look.color[k];
    }
    at = putColors(e->record, at, lowByte(tints[1][0]), lowByte(tints[1][1]), lowByte(tints[1][2]), lowByte(e->fade), 0);

    uint32_t* const out = commandRoom(at, kStateWords, reads.out);
    out[0] = 0x8000004C;
    out[1] = 0x000F02C0;
    putBits(out + 2, across ? 1.0f : width);
    out[3] = 0x023F02C1;
    putBits(out + 4, m334);
    putBits(out + 5, across ? 1.0f : 0.0f);
    putBits(out + 6, across ? 0.0f : 1.0f);
    for (int k = 0; k < 12; ++k)
        putBits(out + 7 + k, textures[k]);
    for (int c = 0; c < 2; ++c) {
        putBits(out + 19 + 4 * c, e->fade);
        for (int k = 0; k < 3; ++k)
            put(out + 20 + 4 * c + k, tints[c][2 - k]);
    }
    for (int row = 0; row < 3; ++row)
        putBackward(out + 27 + 4 * row, e->worldScaled + 4 * row, 4);
    out[39] = 0;
    return out + kStateWords;
}

// --- strips ---

// The emitter's own commands, as beginParticles has them, and what the draw counts.
void begin(EmitterSlot* e, uint32_t* commands) {
    gParticleDraw.at = commands;
    gParticleDraw.waiting = 0;
    putEmitterCommands(e, 0);
}

void count(EmitterHandler* h) {
    ++h->m14;
    ++h->m0C;
    ++h->m08;
}

// The corners from `from` on drawn as a strip, a full one or the last. A crossed trail has them all written again and drawn a second
// time, wide the other way. Answers how many corners that added.
uint32_t drawStrip(const uint32_t* from, const TrailData& t, const ParticleSlot* p, const TrailLook& look, PutStripState putState, bool full) {
    ParticleDraw& draw = gParticleDraw;
    const uint32_t words = uint32_t(draw.at - from);
    const CommandCopy& list = renderer(0x003F1EF8).lists2[full ? 1 : 2];
    const bool crossed = t.crossed == 1 && t.kind != 0;
    for (int pass = 0; pass <= int(crossed); ++pass) {
        if (pass)
            draw.at = put(draw.at, from, words);
        draw.at = putState(draw.at, p, look, pass != 0);
        if (!full) {
            if (!list.list)
                originalFaults(0x003F20B8, "no room for the renderer's list: written through null");
            list.list[4] = draw.waiting;   // the corners to draw, in the renderer's own list
        }
        draw.at = putList(draw.at, list, 0x003F1F04);
    }
    return crossed ? draw.waiting : 0;
}

// The pair of corners at `pair` counted. When that fills the strip it is drawn, and the next begins with the same pair, unless it was the
// last: then the pair stays among the commands and nothing draws it.
void addPair(const uint32_t* pair, const uint32_t*& strip, uint32_t& corners, bool last, const TrailData& t, const ParticleSlot* p,
             const TrailLook& look, PutStripState putState) {
    ParticleDraw& draw = gParticleDraw;
    corners += 2;
    draw.waiting += 2;
    if (draw.waiting != kFullStrip)
        return;
    corners += drawStrip(strip, t, p, look, putState, true);
    uint32_t* const first = draw.at;
    strip = first;
    draw.at = put(first, pair, kPairWords);
    first[0] = 0x80000001;
    draw.waiting = last ? 0 : 2;
    corners += draw.waiting;
}

uint32_t* end(EmitterHandler* h, EmitterSlot* e, uint32_t corners) {
    e->trailCorners = corners;
    h->m10 = corners;
    return putList(gParticleDraw.at, renderer(0x003F1D4C).lists2[0], 0x003F1D5C);   // the draw's own place stays before it
}

// What both kinds of corners have at the same words, in each of the two.
void putPair(uint32_t* out, float strength, const float place[3], const float way[3]) {
    out[0] = (1 + 4 * gParticleDraw.waiting) | 0x80000000;   // where the shader has them: four registers a corner
    out[1] = 0x000F02C0;
    out[3] = 0x01FF02C1;
    for (uint32_t* const strengthAt : {out + 2, out + 19})
        put(strengthAt, strength);
    for (uint32_t* const corner : {out + 4, out + 20}) {
        putBackward(corner, place, 3);
        corner[3] = 0;
        putBackward(corner + 4, way, 3);
    }
    out[35] = 0;
}

// A whole number read from a float's bits, with a float added to it: what 0x003F2234 does to the first number of a texture cell's size.
uint32_t bitsPlus(float bits, float x) { return albw_f32_to_u32(float(albw_f32_bits(bits)) + x); }

// --- the ribbon ---

// The way a ribbon goes at each particle, turning to the new one only by the data's share.
void turnWay(float way[3], float kept[3], float share, bool first) {
    if (albw_f32_bits(share) == 0x3F800000)
        return;
    if (first) {
        std::memcpy(kept, way, 12);
        return;
    }
    for (int k = 0; k < 3; ++k)
        kept[k] = kept[k] + (way[k] - kept[k]) * share;
    const float length = std::sqrt(albw_vfp_mla(albw_vfp_mla(kept[0] * kept[0], kept[1], kept[1]), kept[2], kept[2]));
    if (albw_fcmp_gt(length, 0.0f))
        for (int k = 0; k < 3; ++k)
            kept[k] = kept[k] * (1.0f / length);
    std::memcpy(way, kept, 12);
}

// How wide it is there, and which way. A kind past the three leaves these words as the memory was.
void putSides(uint32_t* out, const TrailData& t, const EmitterSlot* e, const ParticleSlot* p, const float way[3]) {
    if (uint32_t(t.kind) > 2)
        return;
    float side[3] = {0.0f, 0.0f, 0.0f};
    if (t.kind != 0) {
        const float* const m = e->ownMatrices ? p->ownWorldScaled : e->worldScaled;
        const float up[3] = {m[1], m[5], m[9]};
        if (t.kind == 2) {
            std::memcpy(side, up, sizeof side);
        } else {
            for (int k = 0; k < 3; ++k) {
                const int a = (k + 1) % 3, b = (k + 2) % 3;
                side[k] = albw_vfp_mls(up[a] * way[b], up[b], way[a]);
            }
            const float length = std::sqrt(albw_vfp_mla(albw_vfp_mla(side[0] * side[0], side[1], side[1]), side[2], side[2]));
            if (albw_fcmp_gt(length, 0.0f))
                for (float& v : side)
                    v = v * (1.0f / length);
            for (float& v : side)
                v = albw_f32_canon(v);
        }
    }
    const float width = albw_f32_canon(p->scale[0] * e->set->m218[0]);
    putNegative(out + 11, width);
    putBits(out + 27, width);
    putBackward(out + 12, side, 3);
    putBackward(out + 28, side, 3);
}

// Where the texture is along the ribbon: 1 less `step` a pair, less `start`.
struct Along {
    float step, start;
};
// A texture that is not stretched over the ribbon while it grows: each piece has the share it will have once all of them are there.
Along growing(const EmitterSlot* e, const TrailData& t, int32_t particles) {
    const EmitterData& d = *e->data;
    const int32_t emits = albw_s32_sub(d.emitEnd, d.emitStart), every = albw_s32_add(d.waitBase, 1);
    const int32_t times = d.emitEnd != 0x7FFFFFFF && d.m31C > emits ? albw_s32_divmod(albw_s32_add(emits, d.waitBase), every).quotient
                                                                    : albw_s32_add(albw_s32_divmod(d.m31C, every).quotient, 1);   // 0x001104E4
    const int32_t joint = t.joins != 0;
    const int32_t all = albw_s32_add(albw_s32_mul(albw_f32_to_s32(d.emitCount), times), joint);
    const float step = 1.0f / float(albw_s32_sub(all, 1));
    return {step, albw_vfp_mls(1.0f, step, float(albw_s32_sub(albw_s32_add(particles, joint), 1)))};
}

}  // namespace

// 0x003F2234
uint32_t* putTrailCorners(uint32_t* at, const SetSlot* s, int32_t point, float strength, float along) {
    if (!s)
        return at;
    uint32_t* const out = commandRoom(at, kPairWords, 0x003F2260);
    // FIX (A): a trail longer than its ring reads on into what follows it.
    if (point < 0 || point >= SetSlot::kPoints)
        originalFaults(0x003F228C, "a trail's place past its 256");
    const ParticleSlot* const p = s->particle;
    const EmitterData& d = *s->data;
    const TrailPoint& at_ = s->points[point];
    putPair(out, p->emitter->animated[14] * strength, at_.place, at_.ahead);
    putBits(out + 11, at_.size);
    putNegative(out + 27, at_.size);
    putBackward(out + 12, at_.side, 3);
    putBackward(out + 28, at_.side, 3);
    for (uint32_t* const second : {out + 15, out + 31})
        put(second, albw_vfp_mla(p->cell2[1], along, d.cellSize2[1]));
    out[16] = bitsPlus(d.cellSize2[0], p->cell2[0]);
    for (uint32_t* const first : {out + 17, out + 33})
        put(first, albw_vfp_mla(p->cell[1], along, d.cellSize[1]));
    out[18] = bitsPlus(d.cellSize[0], p->cell[0]);
    putBits(out + 32, p->cell2[0]);
    putBits(out + 34, p->cell[0]);
    return out + kPairWords;
}

// 0x003F2E98
uint32_t* putTrailState(uint32_t* at, const ParticleSlot* p, const TrailLook& look, bool across) {
    if (!p || !p->childSet || !p->childSet->data)
        return at;
    const auto sum = albw_f32_canon;
    const float textures[12] = {sum(p->cell2[1] - p->m98[1]), sum(p->cell2[0] + p->m98[0]), sum(p->cell[1] - p->m7C[1]),
                                sum(p->cell[0] + p->m7C[0]), 0.0f, p->m70, p->m7C[3], p->m7C[2], 0.0f, p->m8C, p->m98[3], p->m98[2]};
    return putStripState(at, p, p->emitter, p->childSet->data->m334, p->scale[0], textures, look, across, {{0x003F2EF4, 0x003F2EE8}, 0x003F2FB8});
}

// 0x003F31AC: its textures lie by the emitter's age, not a particle's own numbers. The first one's height is the second's: the original
// reads the second's +0x410 and +0x408 for both.
uint32_t* putRibbonState(uint32_t* at, const ParticleSlot* p, const TrailLook& look, bool across) {
    if (!p || !p->emitter)
        return at;
    const EmitterSlot* const e = p->emitter;
    const EmitterData& d = *e->data;
    const float age = float(e->frame);
    const float height2 = albw_vfp_mla(d.m40C.base[1], age, d.scrollA0[1]);
    float textures[12] = {
        albw_vfp_mls(d.m3F4.base[1], age, d.scroll98[1]),
        albw_vfp_mla(d.m3F4.base[0], age, d.scroll98[0]),
        albw_vfp_mls(d.m37C.base[1], age, albw_f32_from_bits(d.cellOffset[1])),
        albw_vfp_mla(d.m37C.base[0], age, albw_f32_from_bits(d.cellOffset[0])),
        0.0f,
        age * d.scroll70,
        height2,
        albw_vfp_mla(d.m394.base[0], age, d.scroll2[0]),
        0.0f,
        age * d.scroll8C,
        height2,
        albw_vfp_mla(d.m40C.base[0], age, d.scrollA0[0])};
    for (float& x : textures)
        x = albw_f32_canon(x);
    return putStripState(at, p, e, d.m334, 1.0f, textures, look, across, {{0x003F31D8, 0x003F3210}, 0x003F32AC});
}

// 0x003F1AB8. Each trail goes from its newest place to its oldest but one.
uint32_t* drawTrails(EmitterHandler* h, uint32_t* commands, EmitterSlot* e) {
    ParticleDraw& draw = gParticleDraw;
    h->m10 = h->m14 = 0;
    e->trailCorners = 0;
    if (h->b18 || !e->headA || !e->headA->childSet || !e->headA->childSet->data)
        return draw.at;
    begin(e, commands);
    const TrailLook look = lookOf(e);
    uint32_t corners = 0;
    const uint32_t* strip = nullptr;   // where the strip being written begins; kept from the last trail when that one ended with a full strip
    for (const ParticleSlot* p = e->headA; p && p->childSet; p = p->next) {
        SetSlot* const s = p->childSet;
        if (!s->data)
            originalFaults(0x003F1C78, "a particle's set given back: its trail's numbers read through null");
        const TrailData& t = *s->data->trail;
        s->corners = 0;
        if (p->life == 0)
            continue;
        count(h);
        const int32_t places = t.shown > s->pointCount ? s->pointCount : t.shown;
        if (places < 3)
            continue;
        const float step = 1.0f / float(places - 2);
        const float textureStep = t.tiled == 1 && s->m5818 < t.shown ? 1.0f / float(t.shown - 2) : step;
        const float change = t.alphaEnd - t.alphaStart;
        const float back = float(s->pointCount - 2);
        s->firstCorner = corners;
        for (int32_t i = 0; i < places - 1; ++i) {
            const float share = float(i) * step;
            int32_t point = albw_s32_sub(albw_s32_sub(s->nextPoint, albw_f32_to_s32(share * back + 0.5f)), 1);
            if (point < 0)
                point = albw_s32_add(point, t.length);
            if (!strip)
                strip = draw.at;
            const ParticleSlot* const of = s->particle;
            const float strength = (of->alpha * of->emitter->set->alpha) * (albw_vfp_mla(t.alphaStart, change, share) * of->emitter->fade);
            const uint32_t* const pair = draw.at;
            draw.at = putTrailCorners(draw.at, s, point, strength, float(i) * textureStep);
            s->corners += 2;
            addPair(pair, strip, corners, i == places - 2, t, p, look, putTrailState);
        }
        if (draw.waiting != 0) {
            corners += drawStrip(strip, t, p, look, putTrailState, false);
            strip = nullptr;
            draw.waiting = 0;
        }
    }
    return end(h, e, corners);
}

// 0x003F23C4
uint32_t* drawRibbon(EmitterHandler* h, uint32_t* commands, EmitterSlot* e) {
    ParticleDraw& draw = gParticleDraw;
    if (e->countA == 0 || !e->headA)
        return draw.at;
    h->m10 = h->m14 = 0;
    e->trailCorners = 0;
    if (h->b18)
        return draw.at;
    draw.waiting = 0;
    draw.at = commands;
    const TrailData& t = *e->headA->data->trail;
    const bool joined = t.joins == 1 || t.joins == 2;   // one pair more, before the first particle's
    const int32_t pairs = albw_s32_add(e->countA, joined);
    if (uint32_t(e->countA) < 2 || uint32_t(pairs) * 2 == 0)
        return commands;
    const float step = 1.0f / float(albw_s32_sub(pairs, 1));
    const Along along = t.tiled == 1 && e->frame < e->data->m31C ? growing(e, t, e->countA) : Along{step, 0.0f};
    const float change = t.alphaEnd - t.alphaStart;
    const EmitterData& d = *e->data;
    const TrailLook look = lookOf(e);
    begin(e, commands);

    uint32_t corners = 0;
    const uint32_t* strip = draw.at;
    const ParticleSlot *p = e->headA, *next = p->next;
    // From this particle to the next. FIX (A): with one particle on the list and more in the count the original goes on with what its caller
    // left in six registers; ours with 0.
    float from[3] = {}, to[3] = {}, kept[3] = {};
    for (int32_t i = 0; i < pairs; ++i) {
        const float share = float(i) * step;
        const float texture = albw_vfp_mls(1.0f, float(i), along.step) - along.start;
        const float at = share * float(albw_s32_sub(pairs, 1));
        float past = at - float(albw_f32_to_s32(at + 0.5f));   // about 0: the pairs are where the particles are
        if (albw_fcmp_lo(past, 0.0f))
            past = 0.0f;
        const ParticleSlot* const last = e->tailA;
        if (t.joins == 1 && i == 0 && !last)
            originalFaults(0x003F27B8, "an emitter with no last particle: its place read through null");
        if (t.joins == 1 && (i == 0 || p == last)) {   // a ring: from the last particle to the first, at both ends
            std::memcpy(from, last->worldPosition, sizeof from);
            std::memcpy(to, e->headA->worldPosition, sizeof to);
        } else if (t.joins == 2 && i == 0) {   // from the emitter
            for (int k = 0; k < 3; ++k)
                from[k] = e->worldScaled[4 * k + 3];
            std::memcpy(to, p->worldPosition, sizeof to);
        } else {
            for (int k = 0; k < 3; ++k)
                to[k] = next ? next->worldPosition[k] : to[k] + (to[k] - from[k]);
            std::memcpy(from, p->worldPosition, sizeof from);
        }
        float way[3], place[3];
        for (int k = 0; k < 3; ++k) {
            way[k] = to[k] - from[k];
            place[k] = albw_f32_canon(from[k] + way[k] * past);
        }
        turnWay(way, kept, t.turn, i == 0);
        for (float& v : way)
            v = albw_f32_canon(v);

        uint32_t* const pair = commandRoom(draw.at, kPairWords, 0x003F291C);
        const EmitterSlot* const of = p->emitter;
        putPair(pair, (of->animated[14] * of->set->alpha) * (albw_vfp_mla(t.alphaStart, change, share) * p->alpha), place, way);
        putSides(pair, t, e, p, way);
        for (uint32_t* const corner : {pair + 15, pair + 31}) {
            put(corner, albw_vfp_mls(1.0f, texture, d.cellSize2[1]));
            put(corner + 2, albw_vfp_mls(1.0f, texture, d.cellSize[1]));
        }
        putBits(pair + 16, d.cellSize2[0]);
        putBits(pair + 18, d.cellSize[0]);
        pair[32] = pair[34] = 0;
        draw.at = pair + kPairWords;
        addPair(pair, strip, corners, i == pairs - 1, t, p, look, putRibbonState);

        if (joined && i == 0)
            continue;
        if (next) {
            p = next;
            next = p->next;
        }
        count(h);
    }
    if (draw.waiting != 0) {
        corners += drawStrip(strip, t, p, look, putRibbonState, false);
        draw.waiting = 0;
    }
    return end(h, e, corners);
}

}  // namespace effect
}  // namespace albw
