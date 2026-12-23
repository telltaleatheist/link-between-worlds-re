// Our side of startup_cull.py's ops: a model instance's frame, from what the camera sees of it to the list of what is
// drawn. Every value is set and read by its 3DS offset.
#ifndef ALBW_TESTS_OBJECTS_CULL_OPS_H
#define ALBW_TESTS_OBJECTS_CULL_OPS_H

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <vector>

#include "game/common/actors.h"
#include "game/common/object_0070bb18.h"
#include "game/common/stage_object.h"
#include "game/common/world_objects.h"
#include "game/graphics/asset_singleton.h"
#include "game/graphics/bch_model.h"
#include "game/graphics/holder_2330f8.h"
#include "game/graphics/model_instance.h"
#include "game/graphics/render_singleton.h"
#include "h_ops.h"
#include "made_player.h"
#include "pose_ops.h"
#include "quiet_actor.h"

namespace objtest {
extern albw::display::ModelInstance* gInstance;   // the last one 'minst' made (resload_ops.cpp)
namespace cull_ops {

using namespace albw::display;
using h_ops::hx;

constexpr uint32_t kUnset = 0x7F812345;   // what a matrix or a box holds before the call: a signaling NaN's bits

inline float toFloat(uint32_t v) {
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}
inline std::string words(const void* p, size_t n) {
    std::string out;
    for (size_t i = 0; i < n; ++i) {
        uint32_t v;
        std::memcpy(&v, static_cast<const uint8_t*>(p) + 4 * i, 4);
        out += (i ? "," : "") + hx(v);
    }
    return out;
}

inline Half2334E0& half(uint32_t h) { return Holder2330F8::sInstance->halves[int(h)]; }
inline Entry1B80C0& slotAt(uint32_t h, uint32_t i) { return half(h).array[half(h).count > i ? i : 0]; }
inline Entry3A40D0& shadowAt(uint32_t h, uint32_t i) { return half(h).array2[half(h).count2 > i ? i : 0]; }

inline MeshDraw* meshOf(const ModelInstance& inst, uint32_t list, uint32_t i) {
    const sead::PtrArrayImpl& a = list ? inst.meshes68 : inst.meshes;
    return static_cast<MeshDraw*>(a.ptrs[i]);
}

inline std::string meshName(const ModelInstance& inst, const void* p) {
    for (uint32_t list = 0; list < 2; ++list) {
        const sead::PtrArrayImpl& a = list ? inst.meshes68 : inst.meshes;
        for (int32_t i = 0; i < a.ptrNum; ++i)
            if (a.ptrs[i] == p)
                return (list ? "b" : "a") + hx(uint32_t(i));
    }
    return "?";
}

// What the frame's functions write but the holder: the instance, its meshes, states and colors, and the meshes to draw.
inline std::string state(const ModelInstance& inst) {
    std::string out = hx(inst.m58) + "," + words(&inst.m154, 1) + "," + hx(uint32_t(inst.m15C)) + "," + hx(inst.flags) + "," +
                      hx(inst.m168) + "," + hx(inst.m169) + "," + hx(inst.layer) + ";";
    for (uint32_t list = 0; list < 2; ++list)
        for (int32_t i = 0; i < (list ? inst.meshes68 : inst.meshes).ptrNum; ++i) {
            const MeshDraw& d = *meshOf(inst, list, uint32_t(i));
            out += hx(d.m9C) + "," + hx(d.state20) + "," + hx(d.layer) + "," + hx(d.m88) + "," + hx(d.keyHigh) + "," +
                   hx(d.keyLow) + "|";
        }
    out += ";";
    for (uint32_t i = 0; i < inst.states->count; ++i) {
        const BchMaterialState& s = inst.states->states[i];
        out += hx(s.flags) + "," + hx(s.m1C) + "," + hx(s.m20) + "," + words(s.m24, 2) + "|";
    }
    out += ";";
    if (inst.colors)
        for (const ColorSlot& s : inst.colors->slots)
            out += hx(s.m00) + "," + hx(s.m01) + "," + hx(s.m02) + "," + hx(s.m04) + "," + hx(s.m08) + "," + words(&s.m0C, 1) +
                   "," + words(s.color, 1) + "|";
    out += ";";
    if (const RenderSingleton* const rs = RenderSingleton::sInstance) {
        out += hx(uint32_t(rs->poolB.array.ptrNum)) + ":";
        for (int32_t i = 0; i < rs->poolB.array.ptrNum && i < 0x40; ++i)
            out += meshName(inst, rs->poolB.array.ptrs[i]) + ",";
    }
    return out;
}

// The two entries of number `slot` in each half: whose they are, their matrices, and what is seen of each mesh.
inline std::string holder(const ModelInstance& inst, uint32_t slot) {
    std::string out;
    auto owner = [&](const ModelInstance* o) { return std::string(!o ? "0" : o == &inst ? "1" : "2"); };
    for (uint32_t h = 0; h < 2; ++h) {
        const Entry3A40D0& s = shadowAt(h, slot);
        out += ";" + hx(s.used) + "," + hx(s.m35) + "," + hx(s.m36) + "," + owner(s.owner) + "," + words(s.matrix, 12);
        const Entry1B80C0& e = slotAt(h, slot);
        out += "|" + hx(e.m6C) + "," + hx(e.m6D) + "," + owner(e.owner) + "," + words(e.matrix, 12) + "|";
        for (uint32_t i = 0; i < e.visibleCount; ++i)
            out += hx(e.visible[i]) + ",";
        for (uint32_t t = 0; t < e.culling.boxCount; ++t)
            out += "|" + words(e.culling.boxes[t].boxes, 6 * e.culling.boxes[t].count);
        for (uint32_t t = 0; t < e.culling.runCount; ++t)
            out += "|" + hx(e.culling.runs[t].used) + ":" + words(e.culling.runs[t].runs, 2 * e.culling.runs[t].used);
    }
    return out;
}

// The holder's own part of a half handed over and made, then every slot of both arrays.
inline std::string halves(const ModelInstance& inst) {
    const Holder2330F8& all = *Holder2330F8::sInstance;
    std::string out;
    uint32_t slots = 0;
    for (uint32_t h = 0; h < 2; ++h) {
        const Half2334E0& part = half(h);
        out += hx(part.m7C) + "," + hx(part.m7D) + "," + hx(part.m1608) + "," + hx(part.m1609) + "," + hx(part.m5C18) + ";";
        for (uint32_t n : {part.count, part.count2})
            slots = std::max(slots, int32_t(n) > 0 ? n : 0u);
    }
    for (const sead::CriticalSection* lock : {&all.lockA, &all.lockB})
        out += lock->cs.owner ? "1" : "0";
    for (uint32_t i = 0; i < std::min(slots, 8u); ++i)
        out += "/" + holder(inst, i);
    return out;
}

inline sead::CriticalSection& lockOf(uint32_t k, uint32_t slot) {
    Holder2330F8& all = *Holder2330F8::sInstance;
    return k == 0 ? all.lockA : k == 1 ? all.lockB : half(1 - all.mB848).array[slot].lock;
}

inline void unset(uint32_t slot) {
    auto fill = [&](void* p, size_t n) {
        for (size_t i = 0; i < n; ++i)
            std::memcpy(static_cast<uint8_t*>(p) + 4 * i, &kUnset, 4);
    };
    for (uint32_t h = 0; h < 2; ++h) {
        fill(shadowAt(h, slot).matrix, 12);
        Entry1B80C0& e = slotAt(h, slot);
        fill(e.matrix, 12);
        for (uint32_t t = 0; t < e.culling.boxCount; ++t)
            fill(e.culling.boxes[t].boxes, 6 * e.culling.boxes[t].count);
    }
}

// The instance's words and bytes at their 3DS offsets.
inline void* instanceAt(ModelInstance& i, uint32_t off) {
    const struct {
        uint32_t at, bytes;
        void* p;
    } parts[] = {{0x30, 1, &i.bits.filled}, {0x58, 4, &i.m58}, {0x74, 12, i.scale}, {0x104, 48, i.matrix104},
                 {0x13C, 4, &i.shadowSlot}, {0x140, 16, i.shadowCenter}, {0x154, 4, &i.m154}, {0x158, 4, &i.m158},
                 {0x15C, 4, &i.m15C}, {0x164, 4, &i.flags}, {0x168, 1, &i.m168}, {0x169, 1, &i.m169}, {0x16A, 1, &i.layer},
                 {0x16B, 1, &i.skinned}};
    for (const auto& p : parts)
        if (off >= p.at && off < p.at + p.bytes)
            return static_cast<uint8_t*>(p.p) + (off - p.at);
    std::abort();
}

struct World {
    albw::Object00706E20 object;
    albw::Actor* places[8] = {};
    QuietActor<> actors[8];
    albw::ActorProfile infos[8];
    albw::ActorProfile owner;
    WorldPair pair;
    albw::Object0070FB60 link;
    uint32_t linkPart = 0;
    albw::Object0070C8E0 map;
    albw::StageObject* stage = nullptr;
    albw::Object70BB18 lights;
    albw::Object70BB18Entry part;
    albw::LightColorSet numbers[2];
    albw::Object70BB18Entry entries[8];
    albw::LightColorSet entryNumbers[8][2];
    albw::Object70BB18Entry* list[8] = {};
};
inline World& world() {
    static World* const w = new World;
    return *w;
}

inline AssetSingleton& assets() {
    if (!AssetSingleton::sInstance) {   // only its colors are made
        alignas(AssetSingleton) static unsigned char bytes[sizeof(AssetSingleton)];
        auto* const a = reinterpret_cast<AssetSingleton*>(bytes);
        new (&a->colors) EnvColors;
        for (uint32_t& w : a->colors.words)
            w = ~0u;
        for (int32_t& n : a->colors.counts)
            n = 0;
        AssetSingleton::sInstance = a;
    }
    return *AssetSingleton::sInstance;
}

template <class X>
bool op(const std::string& kind, const std::vector<std::string>& text, X x, ModelInstance* inst, std::string& answer) {
    if (kind[0] != 'v')
        return false;
    World& w = world();
    Holder2330F8* const holderNow = Holder2330F8::sInstance;
    auto number = [&](size_t i) { return text[i] == "n" ? 0u : x(i); };
    std::string got;
    if (kind == "vflip") {
        holderNow->mB904 = uint8_t(x(0));
        holderNow->mB848 = uint8_t(x(1));
    } else if (kind == "vmade") {
        half(x(0)).m7C = uint8_t(x(1));
        half(x(0)).m1608 = uint8_t(x(2));
    } else if (kind == "vview") {
        H3dCullView& v = x(1) == 1 ? half(x(0)).view : half(x(0)).view2;
        v.hasBox = uint8_t(x(2));
        v.planeCount = uint8_t(x(3));
        for (size_t i = 0; i < 6; ++i)
            v.box[i] = toFloat(x(4 + i));
        for (size_t i = 0; i + 10 < text.size(); ++i)
            v.planes[i / 4][i % 4] = toFloat(x(10 + i));
    } else if (kind == "vslot") {
        ModelInstance* const owner = x(5) ? inst : nullptr;
        if (x(1) == 1) {
            Entry1B80C0& e = half(x(0)).array[x(2)];
            e.m6C = uint8_t(x(3));
            e.m6D = uint8_t(x(4));
            e.owner = owner;
        } else {
            Entry3A40D0& e = half(x(0)).array2[x(2)];
            e.used = uint8_t(x(3));
            e.m36 = uint8_t(x(4));
            e.owner = owner;
            e.m35 = uint8_t(x(6));
        }
    } else if (kind == "vslotn") {
        half(x(0)).array[x(1)].visibleCount = x(2);
    } else if (kind == "vi" && (x(0) == 0x178 || x(0) == 0x184)) {
        auto& pairs = dynamic_cast<ModelInstance0&>(*inst);
        (x(0) == 0x178 ? pairs.firsts : pairs.seconds).ptrNum = int32_t(x(1));
    } else if (kind == "vi") {
        for (size_t i = 1; i < text.size(); ++i) {
            const uint32_t v = x(i);
            std::memcpy(instanceAt(*inst, x(0) + 4 * uint32_t(i - 1)), &v, 4);
        }
    } else if (kind == "vb") {
        *static_cast<uint8_t*>(instanceAt(*inst, x(0))) = uint8_t(x(1));
    } else if (kind == "vme") {
        MeshDraw& d = *meshOf(*inst, x(0), x(1));
        const uint8_t v = uint8_t(x(3));
        switch (x(2)) {
        case 0x84: d.state20 = v; break;
        case 0x88: d.m88 = v; break;
        case 0x9C: d.m9C = v; break;
        case 0x9D: d.m9D = v; break;
        case 0xB0: static_cast<MeshDraw0&>(d).mB0 = v; break;
        default: std::abort();
        }
    } else if (kind == "vbits") {
        inst->bits.bits[x(0)] = uint8_t(x(1));
    } else if (kind == "vst" && x(1) == 4) {
        inst->states->count = x(2);
    } else if (kind == "vst") {
        BchMaterialState& s = inst->states->states[x(0)];
        switch (x(1)) {
        case 0x00: s.flags = uint16_t(x(2)); break;
        case 0x1C: s.m1C = x(2); break;
        case 0x20: s.m20 = uint16_t(x(2)); break;
        case 0x24: s.m24[0] = x(2); break;
        case 0x28: s.m24[1] = x(2); break;
        default: std::abort();
        }
    } else if (kind == "vco") {   // the slot's fields in order: +0x00 to +0x02, then the words from +0x04
        ColorSlot& s = inst->colors->slots[x(0)];
        s.m00 = uint8_t(x(1));
        s.m01 = uint8_t(x(2));
        s.m02 = uint8_t(x(3));
        s.m04 = x(4);
        s.m08 = x(5);
        s.m0C = toFloat(x(6));
        const uint32_t c = x(7);
        std::memcpy(s.color, &c, 4);
    } else if (kind == "venv") {
        EnvColors& c = assets().colors;
        c.counts[x(0)] = int32_t(x(1));
        for (size_t i = 2; i < text.size(); ++i)
            c.list(int(x(0)))[i - 2] = x(i);
    } else if (kind == "vsteps") {
        ColorPair::sSteps = x(0);
    } else if (kind == "vactors") {
        w.object.begin = w.places;
        w.object.end = w.places + 8;
        w.object.slotCount = 8;
        for (albw::Actor*& p : w.places)
            p = nullptr;
        albw::Object00706E20::sInstance = x(0) ? &w.object : nullptr;
    } else if (kind == "vactor") {
        albw::Actor& a = w.actors[x(0)];
        w.places[x(0)] = &a;
        a.m2CC = x(1);
        a.m2D7 = uint8_t(x(2));
        a.m2D6 = uint8_t(x(3));
        w.infos[x(0)].m22 = uint8_t(x(4) - 1);
        a.profile = x(4) ? &w.infos[x(0)] : nullptr;
        a.record.room = int16_t(x(5));
        a.record.m52 = int16_t(x(6));
    } else if (kind == "vpair") {
        w.pair.object = x(0) == 2 ? &w.owner : nullptr;
        w.pair.m04 = x(1);
        inst->world = x(0) ? &w.pair : nullptr;
    } else if (kind == "vlink") {
        w.linkPart = x(1);
        w.link.m2C = x(0) == 2 ? &w.linkPart : nullptr;
        albw::Object0070FB60::sInstance = x(0) ? &w.link : nullptr;
    } else if (kind == "vmap") {
        if (x(0) == 2 && !w.stage) {   // its rooms' state tables come from the current heap: one of its own, not the game's
            static sead::Heap* const heap = sead::ExpHeap::create(0x2B000000, 0x100000, "CullTest", false);
            sead::ScopedCurrentHeapSetter current(heap);
            w.stage = new albw::StageObject(0);
        }
        w.map.stage = x(0) == 2 ? w.stage : nullptr;
        albw::Object0070C8E0::sInstance = x(0) ? &w.map : nullptr;
    } else if (kind == "vstage") {
        w.stage->roomCount = int32_t(x(0));
        w.stage->room = int16_t(x(1));
    } else if (kind == "vroom") {
        albw::StageRoom& r = w.stage->rooms[x(0)];
        r.m3F8 = toFloat(x(1));
        r.m3FC = int8_t(x(2));
        r.layer = int8_t(x(3));
    } else if (kind == "vlights") {
        w.numbers[0].m04 = x(0) == 2 ? 0xABCD0000 | number(1) : 0;
        w.numbers[1].m04 = x(0) == 2 ? 0xABCD0000 | number(2) : 0;
        w.part.sets[0] = x(0) == 2 && text[1] != "n" ? &w.numbers[0] : nullptr;
        w.part.sets[3] = x(0) == 2 && text[2] != "n" ? &w.numbers[1] : nullptr;
        w.lights.mF74 = x(0) == 2 ? &w.part : nullptr;
        w.lights.m90 = 0;
        w.lights.m98 = w.list;
        albw::Object70BB18::sInstance = x(0) ? &w.lights : nullptr;
    } else if (kind == "vlset") {
        const uint32_t i = x(0);
        albw::Object70BB18Entry& e = w.entries[i];
        w.list[i] = &e;
        e.m06 = int16_t(x(1));
        w.entryNumbers[i][0].m04 = 0xABCD0000 | number(2);
        w.entryNumbers[i][1].m04 = 0xABCD0000 | number(3);
        e.sets[0] = text[2] != "n" ? &w.entryNumbers[i][0] : nullptr;
        e.sets[3] = text[3] != "n" ? &w.entryNumbers[i][1] : nullptr;
        w.lights.m90 = int32_t(i + 1);
    } else if (kind == "vskel") {
        for (size_t i = 0; i < 12; ++i)
            inst->skeleton->inverses[x(0)][i] = toFloat(x(1 + i));
    } else if (kind == "vskelf") {
        inst->skeleton->flags = uint8_t(x(0));
    } else if (kind == "vnone") {
        const uint32_t slot = uint32_t(inst->shadowSlot);
        switch (x(0)) {
        case 0: inst->skeleton = nullptr; break;
        case 1: inst->skeleton->inverses = nullptr; break;
        case 2: Holder2330F8::sInstance = nullptr; break;
        case 3: RenderSingleton::sInstance = nullptr; break;
        case 4: inst->colors = nullptr; break;
        case 5: AssetSingleton::sInstance = nullptr; break;
        case 6: slotAt(0, slot).visible = slotAt(1, slot).visible = nullptr; break;
        case 7: inst->bits.bits = nullptr; break;
        default: std::abort();
        }
    } else if (kind == "vpast") {   // the original's alone: ours stops before it writes there
    } else if (kind == "vdrawn") {
        RenderSingleton::sInstance->poolB.array.ptrNum = int32_t(x(0));
    } else if (kind == "vback") {
        RenderSingleton::sInstance->m2C18[7] = uint8_t(x(0));
    } else if (kind == "vcull") {
        const int32_t slot = int32_t(x(1));
        if (!x(2))
            unset(uint32_t(slot));
        void (Holder2330F8::*const fns[4])(ModelInstance*, int32_t) = {
            &Holder2330F8::placeSlot, &Holder2330F8::cullPlacedSlot, &Holder2330F8::placeShadowSlot,
            &Holder2330F8::cullPlacedShadowSlot};
        (holderNow->*fns[x(0)])(inst, slot);
        answer = holder(*inst, uint32_t(slot));
        return true;
    } else if (kind == "vhand") {
        half(x(0)).m7D = uint8_t(x(1));
        half(x(0)).m1609 = uint8_t(x(2));
    } else if (kind == "vtimes") {
        holderNow->mB8C8 = x(0);
        half(0).m5C18 = x(1);
        half(1).m5C18 = x(2);
    } else if (kind == "vhold") {
        lockOf(x(0), x(1)).lock();
    } else if (kind == "vfree") {
        lockOf(x(0), x(1)).unlock();
    } else if (kind == "vwork" || kind == "vslots" || kind == "vsee") {
        if (kind == "vwork")
            holderNow->cullHandedOver();
        else if (kind == "vslots")
            Holder2330F8::cullSlots(half(x(0)), x(1) ? &holderNow->lockA : nullptr);
        answer = halves(*inst);
        return true;
    } else if (kind == "vpick") {
        got = hx(uint32_t(inst->choosePasses(x(0))));
    } else if (kind == "vdraw") {
        static const float camera[2][12] = {};
        inst->prepareDraw(camera[0], camera[1], int32_t(x(0)));
    } else if (kind == "vfade") {
        inst->setFade(int32_t(x(0)), toFloat(x(1)));
    } else if (kind == "vstep") {
        got = hx(uint32_t(inst->colors->step(int32_t(x(0)))));
    } else if (kind == "vseen") {
        got = hx(meshOf(*inst, x(0), x(1))->drawnIn(int32_t(x(2))));
    } else if (kind == "vput") {
        RenderSingleton::addToDraw(RenderSingleton::sInstance, meshOf(*inst, x(0), x(1)), int32_t(x(2)));
    } else if (kind == "vmesh") {
        meshOf(*inst, x(0), x(1))->update(int32_t(x(2)));
    } else if (kind == "vact") {
        got = hx(w.places[x(0)]->lightsNumber(inst));
    } else if (kind == "vlit") {
        const albw::Object70BB18* const l = albw::Object70BB18::sInstance;
        const int32_t room = int32_t(x(1));
        got = hx(x(0) == 0   ? albw::Object70BB18::colorSetNumber(l)
                 : x(0) == 1 ? albw::Object70BB18::firstNumberOf(l, room)
                             : albw::Object70BB18::secondNumberOf(l, room));
    } else if (kind == "vroomn" || kind == "vroomc") {
        const albw::StageRoom* const r = kind == "vroomn" ? w.map.roomOf(int32_t(x(0))) : w.map.currentRoom();
        got = r ? hx(uint32_t(r - w.stage->rooms)) : "-";
    } else {
        return false;
    }
    if (kind == "vpick" || kind == "vdraw" || kind == "vfade" || kind == "vstep" || kind == "vseen" || kind == "vput" ||
        kind == "vmesh")
        answer = got + ";" + state(*inst) + (kind == "vdraw" ? ";" + pose_ops::placed(*inst) : std::string());
    else if (!got.empty())
        answer = got;
    return true;
}

}  // namespace cull_ops
}  // namespace objtest

#endif
