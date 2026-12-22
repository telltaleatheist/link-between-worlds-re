// What the render singleton's calc does with each model instance every frame before it is drawn: which passes draw it,
// how solid it is, what of it the camera sees, and its meshes and colors made ready (docs/bch.md, "What the camera
// sees"). Decompiled by hand; the binary has no names for these.
#include "game/graphics/model_instance.h"

#include <cmath>
#include <cstring>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "crt/arm_mul_fz.h"
#include "game/common/actors.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070bb18.h"
#include "game/common/stage_object.h"
#include "game/common/world_objects.h"
#include "game/engine/mtx_math.h"
#include "game/graphics/asset_singleton.h"
#include "game/graphics/bch_model.h"
#include "game/graphics/calc_parts.h"
#include "game/graphics/holder_2330f8.h"
#include "game/graphics/render_singleton.h"
#include "platform/ctr/le_bytes.h"

namespace albw {
namespace display {

namespace {

using albw_ctr::le16;
using albw_ctr::le32;

constexpr int32_t kOne = 0x3F800000;   // 1.0's bits, which several of these compare as signed numbers

BchRef plus(BchRef r, uint32_t off) { return {r.section, r.offset + off}; }

int32_t bitsOf(float f) { return int32_t(albw_f32_bits(f)); }

MeshDraw* meshAt(const sead::PtrArrayImpl& a, int32_t i) { return static_cast<MeshDraw*>(a.ptrs[i]); }

// Whether the instance's bits show the mesh whose record is at `mesh` (its +0x04, a bit's number).
bool shownByBits(const MeshDraw& d, uint32_t faultAt) {
    const uint16_t bit = le16(bchBytes(*d.meshFile, d.mesh, 6, faultAt) + 4);
    const BchBits& b = d.instance->bits;
    if (!b.bits)
        originalFaults(faultAt, "an instance with no bits for its meshes: read through null");
    return (b.bits[bit >> 3] >> (bit & 7) & 1) != 0;
}

// The layer and the fade's bit of a mesh, in its bytes and its key.
void setMeshLayer(MeshDraw& d, uint8_t layer, bool fading) {
    d.layer = layer;
    d.keyHigh = (d.keyHigh & ~0x07F80000u) | uint32_t(layer) << 19;
    d.m88 = fading;
    d.keyHigh = fading ? d.keyHigh | 0x08000000u : d.keyHigh & ~0x08000000u;
}

// A tree's leaf (0x004CFAD4, 0x004CFCF0): the box round the model's box at `from` (its center, then half its size) once
// `m` moved it.
void moveBox(float out[6], const float m[12], const uint8_t* from) {
    float center[3], half[3], c[3], reach[3];
    std::memcpy(center, from, sizeof center);
    std::memcpy(half, from + 0xC, sizeof half);
    mtx34_transform_point(c, m, center);   // 0x00115074
    for (int i = 0; i < 3; ++i) {
        const float* const row = m + 4 * i;
        const float x = albw_f32_mul_fz(std::fabs(row[0]), half[0]), y = albw_f32_mul_fz(std::fabs(row[1]), half[1]);
        reach[i] = albw_f32_mul_fz(std::fabs(row[2]), half[2]) + (y + x);
    }
    for (int i = 0; i < 3; ++i) {
        out[i] = c[i] - reach[i];
        out[3 + i] = c[i] + reach[i];
    }
}

// Any other node: the box round its two children's. A NaN on either side gives the first child's.
void joinBoxes(float out[6], const float a[6], const float b[6]) {
    for (int i = 0; i < 3; ++i) {
        out[i] = a[i] > b[i] ? b[i] : a[i];
        out[3 + i] = a[3 + i] < b[3 + i] ? b[3 + i] : a[3 + i];
    }
}

// 0x004ECF14: the instance faded by its actor's room (+0x54), unless the actor is the one Link's object names (+0x2C).
void fadeByActor(const Actor& actor, ModelInstance& instance) {
    if (const Object0070FB60* const link = Object0070FB60::sInstance) {
        if (!link->m2C)
            originalFaults(0x004ECF30, "Link's object with nothing at +0x2C: read through null");
        if (link->m2C->m00 == actor.m2CC)
            return;
    }
    const Object0070C8E0* const map = Object0070C8E0::sInstance;
    if (map && actor.record.room >= 0)
        instance.fadeByRoom(*map, actor.record.room);
}

}  // namespace

uint32_t ColorPair::sSteps = 20;

// 0x0026EEE0. FIX (A): with no colors, or a step with no asset singleton, read through null (docs/fixes.md).
int32_t ColorPair::step(int32_t force) {
    int32_t took = 0;
    for (int i = 0; i < 2; ++i) {
        ColorSlot& s = slots[i];
        const int8_t next = int8_t(s.m01);
        if (int8_t(s.m00) != next && next >= 0) {
            s.m00 = uint8_t(next);
            s.m01 = 0xFF;
            s.m08 = sSteps;
            s.m0C = sSteps ? 1.0f / float(sSteps) : 0.0f;
            s.m04 = 0;
        }
        if (force) {
            s.m08 = 1;
            s.m0C = 1.0f;
            s.m04 = 0;
        }
        if (s.m08 <= s.m04) {
            if (!s.m00)
                s.m02 = 1;
            continue;
        }
        s.m04 += 1;
        // how much of what is left this step goes
        float t = 1.0f;
        if (s.m08 > s.m04) {
            const float done = albw_f32_mul_fz(float(s.m04), s.m0C) - s.m0C;
            t = s.m0C / (1.0f - done);
            if (bitsOf(t) > kOne)
                t = 1.0f;
        }
        const AssetSingleton* const assets = AssetSingleton::sInstance;
        if (!assets)
            originalFaults(i ? 0x0026F000 : 0x0026F0C8, "no asset singleton: its colors read through null");
        const uint32_t place = uint32_t(int32_t(int8_t(s.m00)));
        const uint32_t* const list = assets->colors.list(i);
        uint8_t to[4];
        std::memcpy(to, list + (uint32_t(assets->colors.counts[i]) > place ? place : 0), 4);
        for (int k = 0; k < 3; ++k) {
            const int32_t c = s.color[k];
            s.color[k] = uint8_t(albw_f32_to_s32(albw_vfp_mla(float(c), float(int32_t(to[k]) - c), t)));
        }
        s.m02 = 0;
        took = 1;
    }
    return took;
}

// 0x005234B8
bool MeshDraw::drawnIn(int32_t pass) const {
    if (pass == 7 && shownByBits(*this, 0x005234D4))
        return true;
    return m9C && uint32_t(pass) < 8 && (instance->m168 >> pass & 1) != 0;
}

// 0x00550954
bool MeshDraw0First::drawnIn(int32_t pass) const {
    return MeshDraw::drawnIn(pass) && !mB0 && instance->m154 > 0.0f;
}

// 0x005507F0. A NaN passes the first compare (hi) and is drawn or not by its sign in the second.
bool MeshDraw0Second::drawnIn(int32_t pass) const {
    return MeshDraw::drawnIn(pass) && !(instance->m154 <= 0.0f) && (mB0 || bitsOf(instance->m154) < kOne);
}

// 0x00330D80
void MeshDraw0First::updated() { other->m9C = m9C != 0; }

// 0x001710CC. FIX (A): with no render holder, or a slot with no room for its bytes, read through null (docs/fixes.md).
void MeshDraw::update(int32_t force) {
    const bool was = m9C != 0;
    m9C = 0;
    bool inView = true;
    if (instance->flags & 0x2000000) {
        Holder2330F8* const holder = Holder2330F8::sInstance;
        if (!holder)
            originalFaults(0x00171110, "no render holder: an instance's slot read through null");
        Half2334E0* h = &holder->halves[holder->mB848];
        if (!h->m7C)
            h = &holder->halves[1 - holder->mB848];
        const uint32_t slot = uint32_t(instance->shadowSlot);
        const Entry1B80C0& e = h->array[h->count > slot ? slot : 0];
        if (e.m6C) {
            if (!e.visible)
                originalFaults(0x00171188, "a slot with no room for its meshes' bytes: read through null");
            inView = !e.visible[e.visibleCount > uint32_t(index) ? index : 0];
        }
    }
    BchMaterialState& state = instance->states->states[le16(bchBytes(*meshFile, mesh, 6, 0x001711A4))];
    if (inView && shownByBits(*this, 0x001711C8)) {
        m9C = 1;
        if (int8_t(state20) != int16_t(state.m20)) {
            state20 = uint8_t(state.m20);
            keyHigh = packed();
            keyLow = materialWord;
        }
    }
    if (state.flags & 0x80) {
        state.m1C += 1;
        if (state.m1C >= 2)
            state.m1C = 0;
        state.flags &= uint16_t(~0x80);
    }
    if ((force || (!was && m9C)) && (state.flags & 1))
        state.flags |= 0x100;
    updated();
}

// 0x004CF514
void ModelInstance::setFade(int32_t, float f) { m154 = f; }

// 0x002C3EB4
void ModelInstance0::setFade(int32_t layerAdd, float f) {
    if (m154 == f)
        return;
    const bool fading = bitsOf(m154) < kOne, fades = bitsOf(f) < kOne;
    if (fading && !fades)
        for (int32_t i = 0; i < firsts.ptrNum; ++i)
            setMeshLayer(*meshAt(firsts, i), layer, false);
    if (!fading && fades)
        for (int32_t i = 0; i < firsts.ptrNum; ++i) {
            setMeshLayer(*meshAt(firsts, i), uint8_t(layer + layerAdd), true);
            if (i >= seconds.ptrNum)
                originalFaults(0x002C4010, "a mesh with no second of its pair: written through null");
            setMeshLayer(*meshAt(seconds, i), uint8_t(layer + layerAdd + 1), true);
        }
    m154 = f < 0.0f ? 0.0f : f > 1.0f ? 1.0f : f;
}

// 0x00582014
void ModelInstance::fadeByRoom(const Object0070C8E0& map, int32_t room) {
    float f = m158;
    int32_t layerAdd = 0;
    const StageObject* const stage = map.stage;
    if (stage && stage->roomCount > room) {
        const StageRoom& r = stage->rooms[room];
        layerAdd = uint8_t(r.layer);
        f = albw_f32_mul_fz(r.m3F8, f);
    }
    setFade(bitsOf(f) < kOne ? layerAdd : 0, f);
}

// 0x004CEF4C. FIX (A): with a shadow slot and no render holder read through null (docs/fixes.md).
int32_t ModelInstance::choosePasses(uint32_t frame) {
    m169 = m58 + 1 == frame ? m168 : 0;
    m58 = frame;
    const Object00706E20* const actors = Object00706E20::sInstance;
    m168 = 0;
    int32_t shown = 0;
    int32_t inView = 1;
    if (bits.filled && (!actors || actors->showsModelOf(world))) {
        if ((flags & 0x20000000) && world && actors)
            if (const Actor* const actor = Object00706E20::find(actors, world->m04))
                fadeByActor(*actor, *this);
        shown = m154 > 0.0f;
    }
    if (shown && (flags & 0x4000000)) {
        Holder2330F8* const holder = Holder2330F8::sInstance;
        if (!holder)
            originalFaults(0x004CF024, "no render holder: an instance's shadow slot read through null");
        const Half2334E0& h = holder->halves[holder->mB848];
        int32_t out = 0;
        if (h.m1608) {
            const Entry3A40D0& e = h.array2[h.count2 > uint32_t(shadowSlot) ? shadowSlot : 0];
            if (e.used)
                out = int8_t(e.m35);
        }
        inView = out ^ 1;
    }
    for (int i = 0; i < 7; ++i)
        if ((shown & inView) && !(flags >> i & 1))
            m168 = uint8_t(m168 | 1u << i);
    flags = inView == 1 ? flags & ~0x20000u : flags | 0x20000;
    return shown;
}

// 0x004D033C. FIX (A): with no render singleton, or no skeleton where one is asked for, read through null
// (docs/fixes.md).
void ModelInstance::prepareDraw(const float[12], const float[12], int32_t update) {
    if (!m168)
        return;
    if (flags & 0x800000) {
        flags &= ~0x800000u;
        const Object00706E20* const actors = Object00706E20::sInstance;
        if (m15C < 0 && world && actors) {
            Actor* const actor = Object00706E20::find(actors, world->m04);
            const uint32_t number = actor ? actor->lightsNumber(this) : Object70BB18::colorSetNumber(Object70BB18::sInstance);
            setStateNumber(number & 0xFFFF, 0, 0);   // 0x004CE804
        }
        if (!(flags & 0x8000000))
            gCalcParts.placeInstance(this);   // 0x004CEAF0
    }
    const int32_t appears = !m169;   // no pass drew it the frame before
    for (int32_t i = 0; i < meshes.ptrNum; ++i) {
        MeshDraw* const d = meshAt(meshes, i);
        d->update(appears);
        if (d->drawnIn(0) || d->m9D)
            RenderSingleton::addToDraw(RenderSingleton::sInstance, d, 0);
    }
    for (int32_t i = 0; i < meshes68.ptrNum; ++i) {
        MeshDraw* const d = meshAt(meshes68, i);
        if (d->drawnIn(0) || d->m9D)
            RenderSingleton::addToDraw(RenderSingleton::sInstance, d, 0);
    }
    // bits 19 and 16: its states' first and second color are not its own to set
    if ((flags & 0x80000) && (flags & 0x10000)) {
        flags &= ~0x40000u;
    } else {
        if (!RenderSingleton::sInstance)
            originalFaults(0x004D0630, "no render singleton: read through null");
        const bool back = (RenderSingleton::sInstance->m2C18[7] & 8) != 0;
        if (!colors)
            originalFaults(back ? 0x004D0640 : 0x0026EF2C, "an instance with no colors: read through null");
        if (back)
            colors->slots[0].m01 = colors->slots[1].m01 = 0;
        colors->step(appears || (flags & 0x4000));
        if (flags & 0x4000)
            for (uint32_t i = 0; i < states->count; ++i) {
                BchMaterialState& s = states->states[i];
                auto give = [](uint32_t& word, const uint8_t color[4]) {   // the word's high byte stays
                    word = uint32_t(color[0]) | uint32_t(color[1]) << 8 | uint32_t(color[2]) << 16 | (word & 0xFF000000u);
                };
                if (!(flags & 0x80000))
                    give(s.m24[0], colors->slots[0].color);
                if (!(flags & 0x10000))
                    give(s.m24[1], colors->slots[1].color);
            }
        flags &= ~0x4000u;
        const bool first = colors->slots[0].m02 && colors->slots[1].m02;
        flags = first ? flags & ~0x40000u : flags | 0x40000u;
    }
    if (!(flags & 0x8000000) && update)
        gCalcParts.placeInstance(this);
    flags &= ~0x8000000u;
    if (flags & 0x10000000) {
        if (!skeleton)
            originalFaults(0x004D07D8, "an instance with no skeleton: read through null");
        if (skeleton->flags & 1)
            notPorted(0x003FA428);
    }
}

// 0x004CFA28. FIX (A): a tree or a node past the room made for its boxes is written past it by the original, and a tree's
// bone past the skeleton's is read past them (docs/fixes.md).
void ModelInstance::cull(BchCulling& culling, const float matrix[12], const H3dCullView& view) {
    if (shadowSlot < 0)
        return;
    const H3dResource& h = *model->h3d;
    const BchRef record = model->model;
    const uint32_t trees = le32(bchBytes(h, record, 0x70, 0x004CFA68) + 0x6C);
    for (uint32_t t = 0; t < trees; ++t) {
        const BchTarget table = bchTarget(h, plus(record, 0x68), 0x004CFCC0);
        const BchRef tree = plus(table.ref, 0x1C * t);
        const uint8_t* const r = bchBytes(*table.file, tree, 0x1C, 0x004CFCD0);
        const int32_t nodes = int32_t(le32(r + 4));
        const float* m = matrix;
        if (nodes <= 0)
            continue;
        if (skinned) {
            const uint16_t bone = le16(r + 0x1A);
            if (bone >= skeleton->inverseCount)
                originalFaults(0x004CFAF4, "a culling tree's bone past its skeleton's: read past them");
            m = skeleton->inverses[bone];
        }
        if (t >= culling.boxCount || uint32_t(nodes) > culling.boxes[t].count)
            originalFaults(skinned ? 0x004CFB98 : 0x004CFDB4, "a culling tree past the room made for its boxes: written past it");
        float (*const boxes)[6] = culling.boxes[t].boxes;
        const BchTarget list = bchTarget(*table.file, tree, 0x004CFCE4);
        for (int32_t n = nodes - 1; n >= 0; --n) {   // the children come after their node
            const uint8_t* const node = bchBytes(*list.file, plus(list.ref, 8 * uint32_t(n)), 8, 0x004CFCE4);
            if (node[0] == n) {
                const BchTarget from = bchTarget(*table.file, plus(tree, 8), 0x004CFCF8);
                moveBox(boxes[n], m, bchBytes(*from.file, plus(from.ref, 0x18 * uint32_t(n)), 0x18, 0x004CFD10));
            } else {
                if (node[0] >= nodes || node[1] >= nodes)
                    originalFaults(skinned ? 0x004CFBF8 : 0x004CFE14, "a culling node's child past its tree's nodes: read past them");
                joinBoxes(boxes[n], boxes[node[0]], boxes[node[1]]);
            }
        }
    }
    model->cullMeshes(culling, view, 0x004CFF08);
}

// 0x004CF600
int32_t ModelInstance::inView(const float matrix[12], const H3dCullView& view) const {
    if (shadowSlot < 0)
        return shadowSlot;
    float c[3];
    mtx34_transform_point(c, matrix, shadowCenter);   // 0x00115074
    // the largest scale; with a NaN the z one, or what is above it
    const float xy = scale[1] < scale[0] ? scale[0] : scale[1];
    const float radius = albw_f32_mul_fz(shadowCenter[3], xy > scale[2] ? xy : scale[2]);
    for (uint32_t i = 0; i < view.planeCount; ++i) {
        const float* const p = view.planes[i];
        const float yz = albw_f32_mul_fz(p[1], c[1]) + albw_f32_mul_fz(p[2], c[2]);
        const float distance = yz + (p[3] + albw_f32_mul_fz(p[0], c[0]));
        if (radius < distance)
            return 0;
    }
    return 1;
}

}  // namespace display
}  // namespace albw
