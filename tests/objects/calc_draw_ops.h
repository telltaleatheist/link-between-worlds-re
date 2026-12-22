// Our side of startup_calc_draw.py's ops: the render singleton's calc whole, the functions of it with no port answered.
#ifndef ALBW_TESTS_OBJECTS_CALC_DRAW_OPS_H
#define ALBW_TESTS_OBJECTS_CALC_DRAW_OPS_H

#include <cstring>
#include <new>
#include <string>
#include <vector>

#include "game/app/engine_singleton.h"
#include "game/common/object_0070bb18.h"
#include "game/common/world_objects.h"
#include "game/graphics/asset_singleton.h"
#include "game/graphics/bch_animation.h"
#include "game/graphics/bch_model.h"
#include "game/graphics/calc_parts.h"
#include "game/graphics/holder_2330f8.h"
#include "game/graphics/holder_50450c.h"
#include "game/graphics/light_ctrl.h"
#include "game/graphics/render_singleton.h"
#include "h_ops.h"
#include "platform/ctr/le_bytes.h"
#include "sound_image.h"

namespace objtest {
namespace draw_ops {

using namespace albw::display;
using albw::EngineSingleton;
using albw::LightSingleton;
using h_ops::floats;
using h_ops::hx;

inline std::string gLog;
inline uint32_t gVisible = 0, gAdds = 0;

inline uint32_t a3(const void* p) { return p ? sound_image::a3(p) : 0; }
inline uint32_t at(const ModelInstance* m) { return m ? a3(dynamic_cast<const void*>(m)) : 0; }
inline LightSingleton& lights() { return static_cast<LightSingleton&>(*albw::Object70BB18::sInstance); }
inline PostEffectFilter& filter() { return *PostEffectHolder::sInstance->filter; }

inline ModelInstance* instanceNamed(uint32_t which) {
    RenderSingleton& s = *RenderSingleton::sInstance;
    switch (which) {
    case 0: return s.surface;
    case 1: return s.stencilSphere;
    case 2: return s.stencilPlane;
    default: return PostEffectHolder::sInstance ? filter().instance : nullptr;
    }
}

inline EnvironmentSource* sources() {
    static EnvironmentSource made[10];
    return made;
}

inline void log(const std::string& line) { gLog += ";" + line; }

inline std::string shadowLine(const char* name, Holder2330F8* h, ModelInstance* m, int32_t slot) {
    return name + hx(h == Holder2330F8::sInstance) + "," + hx(at(m)) + "," + hx(uint32_t(slot));
}

inline void standIn() {
    CalcParts& p = gCalcParts;
    p.environments = [](AssetSingleton* a, int32_t one) { log("A" + hx(a == AssetSingleton::sInstance) + "," + hx(uint32_t(one))); };
    p.stepLight = [](LightCtrl* l) { log("L" + hx(a3(l))); };
    p.stepLightEntry = [](albw::Object70BB18Entry* e) { log("E" + hx(uint32_t(e - lights().slotsA4))); };
    p.addLight = [](LightCtrl* l, LightBuffers& b, uint16_t row, uint16_t place, const float* left, const float* right) {
        log("l" + hx(a3(l)) + "," + hx(&b == &lights().buffers) + "," + hx(row) + "," + hx(place) + "," + floats(left, 4) + "," +
            floats(right, 4));
        const bool on = gAdds & 1;
        gAdds = gAdds >> 1 | gAdds << 31;
        return on;
    };
    p.addLights = [](LightList* l, int32_t row, uint32_t place, LightBuffers& b, const float* center, const float* left,
                     const float* right, int32_t own) {
        log("i" + hx(uint32_t(l->items.ptrNum)) + "," + hx(l->flags) + "," + hx(uint32_t(row)) + "," + hx(place) + "," +
            hx(&b == &lights().buffers) + "," + floats(center, 3) + "," + floats(left, 4) + "," + floats(right, 4) + "," +
            hx(uint32_t(own)));
    };
    p.updateInstance = [](ModelInstance* m, uint32_t frame) {
        log("V" + hx(at(m)) + "," + hx(frame));
        const bool on = gVisible & 1;
        gVisible = gVisible >> 1 | gVisible << 31;
        return on;
    };
    p.instanceMatrices = [](ModelInstance* m, const float* view, const float* inverse, int32_t whole) {
        log("M" + hx(at(m)) + "," + floats(view, 12) + "," + floats(inverse, 12) + "," + hx(uint32_t(whole)));
    };
    p.shadowStillA = [](Holder2330F8* h, ModelInstance* m, int32_t slot) { log(shadowLine("S", h, m, slot)); };
    p.shadowMovedA = [](Holder2330F8* h, ModelInstance* m, int32_t slot) { log(shadowLine("T", h, m, slot)); };
    p.shadowStillB = [](Holder2330F8* h, ModelInstance* m, int32_t slot) { log(shadowLine("U", h, m, slot)); };
    p.shadowMovedB = [](Holder2330F8* h, ModelInstance* m, int32_t slot) { log(shadowLine("W", h, m, slot)); };
    p.placeInstance = [](ModelInstance* m) {
        log("P" + hx(at(m)) + "," + floats(m->scale, 3) + "," + floats(m->matrix80, 12) + "," + hx(m->flags));
    };
    p.stepEntry = [](Entry50450C* e) {
        uint32_t i = 0;
        while (e != Holder50450C::sInstance->entries.slot(int(i)))
            ++i;
        log("e" + hx(i) + "," + hx(e->m8A));
    };
    p.writeEnvironment = [](EnvironmentSource* s, LightBuffers* b, uint32_t number, const float* inverse) {
        log("w" + hx(uint32_t(s - sources())) + "," + hx(b == &lights().buffers) + "," + hx(number) + "," + floats(inverse, 16));
    };
    p.stepAnimator = [](ModelAnimator* a) { log("a" + hx(a3(a))); };
    p.applyAnimator = [](ModelAnimator* a, ModelInstance* m, int32_t zero) {
        log("b" + hx(a3(a)) + "," + hx(at(m)) + "," + hx(uint32_t(zero)));
    };
}

// The place 'rcp' names: the object's letter and the 3DS offset.
inline void* place(const std::string& name) {
    const uint32_t off = uint32_t(std::stoul(name.substr(1), nullptr, 16));
    if (name[0] == 's') {
        RenderSingleton& s = *RenderSingleton::sInstance;
        switch (off) {
        case 0x2C1A: return &s.m2C18[2];
        case 0x2C1B: return &s.m2C18[3];
        case 0x2C1F: return &s.m2C18[7];
        case 0x29E8: return &s.m29E8[0];
        case 0x29EC: return &s.m29E8[1];
        case 0x29F0: return &s.m29E8[2];
        case 0x1874: return &s.poolB.array.ptrNumMax;
        }
    } else if (name[0] == 'n') {
        return &Holder50450C::sInstance->inverseProjection[(off - 0x14) / 4];
    } else if (name[0] == 'h') {
        Holder2330F8& h = *Holder2330F8::sInstance;
        if (off == 0xB848)
            return &h.mB848;
        if (off == 0xB904)
            return &h.mB904;
        Half2334E0& half = h.halves[off >= 0x5C2C];
        switch (off >= 0x5C2C ? off - 0x5C2C : off - 0x10) {
        case 0x7C: return &half.m7C;
        case 0x7D: return &half.m7D;
        case 0x80: return &half.count;
        case 0x1608: return &half.m1608;
        case 0x1609: return &half.m1609;
        case 0x5C18: return &half.m5C18;
        }
    } else if (name[0] == 'l') {
        switch (off) {
        case 0x90: return &lights().m90;
        case 0xFA4: return &lights().mFA4;
        case 0xFA6: return &lights().mFA6;
        case 0xFA7: return &lights().mFA7;
        case 0xFA8: return &lights().mFA8;
        case 0xF78: return &lights().mF78;
        }
    } else if (name[0] == 'f') {
        PostEffectFilter& f = filter();
        switch (off) {
        case 0x10: return &f.m10;
        case 0x18: return &f.m18;
        case 0x1C: return &f.m1C;
        case 0x20: return &f.m20;
        case 0x28: return &f.m28[0];
        case 0x2C: return &f.m28[1];
        case 0x30: return &f.m28[2];
        case 0x34: return &f.m34;
        case 0x35: return &f.m35;
        case 0x36: return &f.scroll;
        case 0x37: return &f.morningFog;
        case 0x39: return &f.task->entries[0].word;
        }
    } else if (name[0] == 'g') {
        BchMaterialState& s = filter().instance->states->states[0];
        switch (off) {
        case 0x0: return &s.flags;
        case 0xF8: return &s.coordinators[0][4];
        case 0xFC: return &s.coordinators[0][5];
        case 0x110: return &s.coordinators[1][4];
        case 0x114: return &s.coordinators[1][5];
        }
    } else if (name[0] == 'p' && off == 0x5C) {
        return &PostEffectHolder::sInstance->m5C;
    } else if (name[0] == 'e') {
        return off == 0x22 ? &EngineSingleton::sInstance->m22 : &EngineSingleton::sInstance->m25;
    } else if (name[0] == 'k') {
        return &lights().lights[off]->m71;
    } else if (name[0] == 'a') {
        const BchAnimation& a = *filter().animator->plays0.ptr[0].m04;
        return const_cast<uint8_t*>(bchBytes(*a.h3d, a.record, off + 4, 0)) + off;
    } else if (name[0] == 'x') {
        return &gFilterScroll.rates[0][0] + off / 4;
    }
    std::abort();
}

inline std::string bytes(std::initializer_list<uint32_t> v) {
    std::string out;
    for (uint32_t b : v)
        out += (out.empty() ? "" : ",") + hx(b);
    return out;
}

inline std::string word(const uint8_t* p) {
    float f;
    const uint32_t v = albw_ctr::le32(p);
    std::memcpy(&f, &v, 4);
    return floats(&f, 1);
}

inline std::string line() {
    RenderSingleton& s = *RenderSingleton::sInstance;
    std::string out = gLog;
    gLog.clear();
    out += "/" + bytes({s.m28CC, s.m29E5, s.m2C18[3], s.culling->m8C}) + "," + floats(s.m29E8, 3) + "," + floats(&s.m29F4, 1);
    // the pools
    const auto slotIndex = [&](const PoolSlot* p) { return p ? uint32_t(p - s.poolA.slots) : 0xFFFFFFFFu; };
    out += "/" + hx(uint32_t(s.poolA.array.ptrNum));
    for (int32_t i = 0; i < s.poolA.array.ptrNum; ++i) {
        const auto* p = static_cast<const PoolSlot*>(s.poolA.array.ptrs[i]);
        out += "," + bytes({slotIndex(p), at(p->taken.instance), p->taken.leaving});
    }
    const PoolSlot* free = s.poolA.freeHead;
    for (int i = 0; i < 5; ++i, free = free->next)
        out += "," + hx(slotIndex(free));
    for (uint32_t k = 0; k < 4; ++k)
        if (const ModelInstance* m = instanceNamed(k))
            out += "," + hx(slotIndex(m->poolSlot));
    out += "," + hx(uint32_t(s.poolB.array.ptrNum));
    for (int32_t i = 0; i < s.poolB.array.ptrNum; ++i)
        out += "," + hx(a3(s.poolB.array.ptrs[i]));
    // the culling singleton
    if (const Holder2330F8* h = Holder2330F8::sInstance) {
        out += "/" + bytes({h->mB848, h->mB8C4, h->mB8C5, h->mB8C8, h->mB904}) + "," + floats(h->volume.least, 30);
        for (int k = 0; k < 2; ++k) {
            const Half2334E0& half = h->halves[k];
            out += "/" + bytes({half.m78, half.m79, half.m7C, half.m7D, half.m1604, half.m1605, half.m1608, half.m1609, half.m5C18});
            for (uint32_t i = 0; i < half.count; ++i)
                out += "," + hx(at(half.array[i].owner));
            if (half.m79 == 0 || half.m5C18)
                out += "," + floats(half.volume.least, 30) + "," + floats(half.volume2.least, 30);
        }
    }
    // the lights
    if (albw::Object70BB18::sInstance) {
        const LightSingleton& l = lights();
        out += "/" + bytes({l.mFA6, l.mFA9, l.mFAA, l.mFAB, l.mF78}) + "," + floats(&l.mF88, 1);
        const uint8_t* const v = l.buffers.views;
        out += "," + bytes({v[0], v[1]});
        for (int i = 1; i < 27; ++i)
            out += "," + word(v + 4 * i);
        const uint32_t rows = albw_ctr::le32(l.buffers.table) - sead::Heap::address3dsOf(l.buffers.block);
        for (uint32_t i = 0; i < 51; ++i) {
            const uint8_t* const g = l.buffers.lights + 0x278 * i;
            uint32_t on = 0;
            for (uint32_t k = 0; k < 8; ++k)
                on |= uint32_t(l.buffers.block[rows + (i << 8) + 0x20 * k + 0x1C]) << k;
            out += "," + bytes({l.colors284[i].m15, l.colors284[i].m16, on, g[0], albw_ctr::le32(g + 0x168),
                                albw_ctr::le32(g + 0x16C), albw_ctr::le32(g + 0x234)});
        }
        // the environments and the camera holder
        if (const Holder50450C* h = Holder50450C::sInstance) {
            out += "/" + floats(h->inverseProjection, 16);
            for (uint32_t i = 0; i < 4; ++i)
                for (uint32_t k = 0; k < 5; ++k)
                    out += "," + hx(l.buffers.envs[0x218 * i + k]);
            for (int32_t i = 0; i < h->entries.ptrNum; ++i) {
                const Entry50450C& e = *static_cast<const Entry50450C*>(h->entries.ptrs[i]);
                out += "," + bytes({e.m7C, e.m88, e.m89, e.m8A}) + "," + floats(&e.source->m38, 1);
            }
        }
    }
    // the filter
    if (PostEffectHolder::sInstance) {
        const PostEffectFilter& f = filter();
        out += "/" + bytes({uint32_t(f.m10), f.m18, f.m1C, f.m34, f.m35, f.task->entries[0].word}) + "," + floats(&f.m20, 1) + "," +
               floats(f.m28, 3);
        const ModelInstance& m = *f.instance;
        out += "," + bytes({m.flags, m.bits.filled}) + "," + floats(m.scale, 3) + "," + floats(m.matrix80, 12);
        for (uint32_t i = 0; i < m.states->count; ++i) {
            const BchMaterialState& st = m.states->states[i];
            out += "," + hx(st.flags) + "," + floats(st.coordinators[0] + 4, 2) + "," + floats(st.coordinators[1] + 4, 2);
        }
    }
    return out;
}

template <class X>
bool op(const std::string& op, const std::vector<std::string>& words, X x, std::string& answer) {
    const auto f = [&](size_t i) {
        const uint32_t v = x(i);
        float out;
        std::memcpy(&out, &v, 4);
        return out;
    };
    if (op == "rcon") {
        standIn();
        return true;
    }
    if (op == "rcall") {
        RenderSingleton::calc(RenderSingleton::sInstance, x(0) != 0);
        answer = line();
        return true;
    }
    if (op == "rcnum") {
        answer = hx(lights().colorSetNumber());
        return true;
    }
    if (op == "rchand") {
        Holder2330F8::sInstance->handOver();
        answer = line();
        return true;
    }
    if (op == "rcvis") {
        gVisible = x(0);
        gAdds = x(1);
        return true;
    }
    if (op == "rcp") {
        const uint32_t size = uint32_t(std::stoul(words[1], nullptr, 16)), v = uint32_t(std::stoul(words[2], nullptr, 16));
        std::memcpy(place(words[0]), &v, size);
        return true;
    }
    if (op == "rcshow") {
        instanceNamed(x(0))->setShown(int32_t(x(1)));
        return true;
    }
    if (op == "rcinst") {
        ModelInstance* const m = instanceNamed(x(0));
        m->shadowSlot = int32_t(x(1));
        m->flags = x(2);
        return true;
    }
    if (op == "rcslot") {   // an instance taken down: its slot names none
        ModelInstance* const m = instanceNamed(x(0));
        m->poolSlot->taken.instance = nullptr;
        m->poolSlot->taken.leaving = uint8_t(x(1));
        m->poolSlot = nullptr;
        return true;
    }
    if (op == "rclist") {
        auto* const mesh = static_cast<MeshDraw*>(instanceNamed(x(0))->meshes.ptrs[x(1)]);
        RenderSingleton::sInstance->lists[0].pushBack(&mesh->slots[0]);
        return true;
    }
    if (op == "rcrow") {
        const LightBuffers& b = lights().buffers;
        b.block[albw_ctr::le32(b.table) - sead::Heap::address3dsOf(b.block) + (x(0) << 8) + 0x20 * x(1) + 0x1C] = 1;
        return true;
    }
    if (op == "rcscene") {
        static uint32_t scene;
        EngineSingleton::sInstance->m28 = x(0) ? reinterpret_cast<sead::TaskBase*>(&scene) : nullptr;
        return true;
    }
    if (op == "rcf74") {
        static albw::Object70BB18PartF74 part;
        static albw::Object70BB18PartF74Part08 part08;
        part08.m04 = x(1);
        part.m08 = x(0) >= 2 ? &part08 : nullptr;
        lights().mF74 = x(0) ? &part : nullptr;
        return true;
    }
    if (op == "rcsc") {
        albw::LightColorSet& c = lights().colors284[x(0)];
        static LightList made[2];
        LightCtrl& l = *lights().lights[0];
        made[0].flags = made[1].flags = 0;
        made[1].items.ptrNum = 1;
        made[1].items.ptrs = made[1].buffer;
        made[1].buffer[0] = l.lists[0]->items.ptrs[1];
        LightList* const from[5] = {nullptr, l.lists[0], l.lists[1], &made[0], &made[1]};
        c.m00 = from[x(1)];
        c.m14 = uint8_t(x(2));
        c.m16 = uint8_t(x(3));
        c.m17 = uint8_t(x(4));
        c.m08 = f(5);
        c.m0C = f(6);
        c.m10 = f(7);
        for (size_t i = 0; i < 4; ++i)
            c.colors[0][i] = f(8 + i);
        return true;
    }
    if (op == "rclink") {
        static albw::Object0070FB60 link;
        static albw::Object0070FB60::Part14 part14;
        static albw::Object0070FB60::Part28 part28;
        part28.m04 = f(1);
        part14.m42 = int16_t(x(2));
        link.m14 = x(0) == 2 ? nullptr : &part14;
        link.m28 = x(0) == 3 ? nullptr : &part28;
        albw::Object0070FB60::sInstance = x(0) ? &link : nullptr;
        return true;
    }
    if (op == "rcmode") {
        static albw::Object00708998 play;
        static albw::Object00708998::Part18 part;
        static albw::Object0070B728 game;
        static albw::Object0070B728Part44 other;
        static albw::Object006F650C kind;
        part.m10C = int32_t(x(1));
        play.m18 = x(0) == 2 ? nullptr : &part;
        albw::Object00708998::sInstance = x(0) ? &play : nullptr;
        game.m44 = x(2) == 2 ? &other : x(2) == 3 ? &kind : nullptr;
        albw::Object0070B728::sInstance = x(2) ? &game : nullptr;
        return true;
    }
    if (op == "rcfil") {   // the holder's +0x14, +0x18 or +0x1C: the filter itself again, or none
        PostEffectHolder& h = *PostEffectHolder::sInstance;
        (x(0) == 0x14 ? h.m14 : x(0) == 0x18 ? h.m18 : h.m1C) = x(1) ? h.filter : nullptr;
        return true;
    }
    if (op == "rcplay") {
        ModelAnimator& a = *filter().animator;
        a.plays0.ptr[0].m04 = a.table[x(0)];
        return true;
    }
    if (op == "rcentry") {
        Holder50450C& h = *Holder50450C::sInstance;
        const uint32_t i = x(0);
        auto* const e = new (const_cast<void*>(h.entries.slot(int(i)))) Entry50450C();
        EnvironmentSource& s = sources()[i];
        e->source = &s;
        e->m70 = uint8_t(x(1));
        e->m78 = f(2);
        e->m7C = x(3);
        e->m80 = x(4);
        e->m84 = f(5);
        e->m88 = uint8_t(x(6));
        e->m89 = uint8_t(x(7));
        e->m8A = uint8_t(x(8));
        s.m29 = uint8_t(x(9));
        for (size_t k = 0; k < 3; ++k)
            s.m2C[k] = uint8_t(x(10 + k));
        s.m38 = f(13);
        h.entries.ptrs[i] = e;
        h.entries.ptrNum = int32_t(i) + 1;
        return true;
    }
    if (op == "rcnull") {
        if (x(0) == 0)
            static_cast<Entry50450C*>(Holder50450C::sInstance->entries.ptrs[x(1)])->source = nullptr;
        else if (x(0) == 1)
            RenderSingleton::sInstance->poolA.array.ptrs[x(1)] = nullptr;
        else
            filter().animator->plays0.ptr[0].m04->hasRecord = false;
        return true;
    }
    if (op == "rcents") {
        for (uint32_t i = 0; i < 8; ++i)
            lights().m98[i] = &lights().slotsA4[7 - i];
        lights().m90 = int32_t(x(0));
        return true;
    }
    if (op == "rcgone") {   // a singleton the calc reads through, taken away
        switch (x(0)) {
        case 0: albw::Object70BB18::sInstance = nullptr; break;
        case 1: Holder50450C::sInstance = nullptr; break;
        case 2: PostEffectHolder::sInstance = nullptr; break;
        case 3: Holder2330F8::sInstance = nullptr; break;
        case 4: lights().lights[0] = nullptr; break;
        case 5: Holder50450C::sInstance->m10 = nullptr; break;
        }
        return true;
    }
    if (op == "rcwire") {   // the camera holder given the light buffers, as the prepare does (0x0014BF3C)
        Holder50450C::sInstance->m10 = &lights().buffers;
        return true;
    }
    return false;
}

}  // namespace draw_ops
}  // namespace objtest

#endif
