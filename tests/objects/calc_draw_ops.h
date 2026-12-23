// Our side of startup_calc_draw.py's ops: the render singleton's calc whole, the functions of it with no port answered.
#ifndef ALBW_TESTS_OBJECTS_CALC_DRAW_OPS_H
#define ALBW_TESTS_OBJECTS_CALC_DRAW_OPS_H

#include <array>
#include <cstring>
#include <new>
#include <string>
#include <vector>

#include "game/app/engine_singleton.h"
#include "game/common/object_0070bb18.h"
#include "game/common/play_camera.h"
#include "game/common/world_objects.h"
#include "game/graphics/asset_singleton.h"
#include "game/graphics/bch_animation.h"
#include "game/graphics/bch_model.h"
#include "game/graphics/calc_parts.h"
#include "game/graphics/fog.h"
#include "game/graphics/holder_2330f8.h"
#include "game/graphics/holder_50450c.h"
#include "game/graphics/light_ctrl.h"
#include "game/graphics/render_singleton.h"
#include "anim_ops.h"
#include "area_ops.h"
#include "cull_ops.h"
#include "h_ops.h"
#include "light_calc_ops.h"
#include "made_player.h"
#include "platform/ctr/le_bytes.h"
#include "pose_ops.h"
#include "sound_image.h"

namespace objtest {
namespace draw_ops {

using namespace albw::display;
using albw::EngineSingleton;
using albw::LightSingleton;
using h_ops::floats;
using h_ops::hx;

using light_ops::gLog;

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
    case 4: return gInstance;
    default: return PostEffectHolder::sInstance ? filter().instance : nullptr;
    }
}

inline EnvironmentSource* sources() {
    static EnvironmentSource made[10] = {};
    return made;
}

inline void log(const std::string& line) { gLog += ";" + line; }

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
    } else if (name[0] == 'c') {
        return &lights().lights[off]->lists[1]->at(0)->bytes[0x29];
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

// The environments' whole bytes; a fog's table told differently from its words, or kept with none written, is said.
inline std::string fogs() {
    const LightBuffers& b = lights().buffers;
    std::string out;
    for (uint32_t i = 0; i < b.envCount; ++i) {
        const uint8_t* const env = b.envs + 0x218 * i;
        out += (i ? "/" : "") + bytes({env[0], env[1], env[2], env[3], env[4]});
        for (uint32_t at = 8; at < 0x218; at += 4)
            out += "," + word(env + at);
        const bool written = albw_ctr::le32(env + 0x0C) != 0;
        bool right = written == (b.fogs[i] != nullptr) && (!written || b.fogs[i]->size() == 128);
        for (uint32_t k = 0; written && right && k < 128; ++k) {
            const uint32_t w = albw_ctr::le32(env + (k ? 0x14 + 4 * k : 0x10));
            const albw_gfx::record::Step& s = (*b.fogs[i])[k];
            right = uint32_t(s.value) == w >> 13 && (uint32_t(int32_t(s.to_next)) & 0x1FFF) == (w & 0x1FFF) && s.to_next >= -4096 && s.to_next < 4096;
        }
        if (!right)
            out += " told wrongly";
    }
    const Holder50450C& h = *Holder50450C::sInstance;
    for (int32_t i = 0; i < h.entries.ptrNum; ++i) {
        const Entry50450C& e = *static_cast<const Entry50450C*>(h.entries.ptrs[i]);
        out += "|" + hx(e.m8A) + "," + floats(&e.m14, 1);
        if (e.m14 == 0.0f)
            out += "," + floats(e.heights, 2);
        if (e.source)
            out += "," + floats(std::array<float, 2>{e.source->floatAt(0x30), e.source->floatAt(0x34)}.data(), 2);
    }
    return out;
}

inline std::string line() {
    RenderSingleton& s = *RenderSingleton::sInstance;
    std::string out = gLog;
    gLog.clear();
    const PostEffectHolder* const filters = PostEffectHolder::sInstance;
    out += "/";
    if (filters && filters->filter && filters->filter->animator)
        out += area_ops::animator(*filters->filter->animator);
    out += "/" + bytes({s.m28CC, s.views[1].planeCount, s.m2C18[3], s.culling->m8C}) + "," + floats(s.m29E8, 3) + "," + floats(&s.m29F4, 1);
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
    for (uint32_t k = 0; k < 5; ++k)
        if (const ModelInstance* m = instanceNamed(k))
            out += "," + hx(slotIndex(m->poolSlot));
    out += "," + hx(uint32_t(s.poolB.array.ptrNum));
    for (int32_t i = 0; i < s.poolB.array.ptrNum; ++i)
        out += "," + hx(a3(s.poolB.array.ptrs[i]));
    // the culling singleton
    if (const Holder2330F8* h = Holder2330F8::sInstance) {
        out += "/" + bytes({h->mB848, h->view.hasBox, h->view.planeCount, h->mB8C8, h->mB904}) + "," + floats(h->view.box, 6) + "," +
               floats(h->view.planes[0], 24);
        for (int k = 0; k < 2; ++k) {
            const Half2334E0& half = h->halves[k];
            out += "/" + bytes({half.view.hasBox, half.view.planeCount, half.m7C, half.m7D, half.view2.hasBox, half.view2.planeCount,
                                half.m1608, half.m1609, half.m5C18});
            for (uint32_t i = 0; i < half.count; ++i)
                out += "," + hx(at(half.array[i].owner));
            if (half.view.planeCount == 0 || half.m5C18)
                for (const H3dCullView* v : {&half.view, &half.view2})
                    out += "," + floats(v->box, 6) + "," + floats(v->planes[0], 24);
        }
        for (uint32_t k = 0; k < 5; ++k)
            if (const ModelInstance* m = instanceNamed(k))
                if (m->shadowSlot >= 0)
                    out += "/" + cull_ops::holder(*m, uint32_t(m->shadowSlot));
    }
    // the instances themselves, with the slot each has
    for (uint32_t k = 0; k < 5; ++k)
        if (const ModelInstance* m = instanceNamed(k))
            out += "/" + cull_ops::state(*m) + "/" + pose_ops::placed(*m);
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
                out += "," + bytes({e.m7C, e.m88, e.m89, e.m8A}) + "," + floats(std::array<float, 1>{e.source->floatAt(0x38)}.data(), 1);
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
        light_ops::gStandIn = true;
        return true;
    }
    if (op == "rcall") {
        RenderSingleton::calc(RenderSingleton::sInstance, x(0) != 0);
        answer = line();
        return true;
    }
    if (op == "rcnum") {
        answer = hx(albw::Object70BB18::colorSetNumber(&lights()));
        return true;
    }
    if (op == "rchand") {
        Holder2330F8::sInstance->handOver();
        answer = line();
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
        m->m154 = f(3);
        if (m->shadowSlot >= 0)
            cull_ops::unset(uint32_t(m->shadowSlot));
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
        static albw::Object70BB18Entry part;
        static albw::LightColorSet part08;
        part08.m04 = x(1);
        part.sets[0] = x(0) >= 2 ? &part08 : nullptr;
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
        static objtest::MadeMachine part14;
        static albw::player::WallWay part28;
        part28.m04 = f(1);
        part14.renew().current = int16_t(x(2));
        link.m14 = x(0) == 2 ? nullptr : &part14.get();
        link.m28 = x(0) == 3 ? nullptr : &part28;
        albw::Object0070FB60::sInstance = x(0) ? &link : nullptr;
        return true;
    }
    if (op == "rcmode") {
        alignas(albw::PlayCamera) static unsigned char camera[sizeof(albw::PlayCamera)];   // cleared: only these are read
        alignas(albw::CameraView) static unsigned char view[sizeof(albw::CameraView)];
        auto* const play = reinterpret_cast<albw::PlayCamera*>(camera);
        auto* const part = reinterpret_cast<albw::CameraView*>(view);
        static albw::Object0070B728 game;
        static albw::Object0070B728Part44 other;
        static albw::Object006F650C kind;
        part->m10C = int32_t(x(1));
        play->view = x(0) == 2 ? nullptr : part;
        albw::PlayCamera::sInstance = x(0) ? play : nullptr;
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
        s.bytes[0x29] = uint8_t(x(9));
        for (size_t k = 0; k < 3; ++k)
            s.bytes[0x2C + k] = uint8_t(x(10 + k));
        s.setFloat(0x38, f(13));
        h.entries.ptrs[i] = e;
        h.entries.ptrNum = int32_t(i) + 1;
        return true;
    }
    if (op == "rcfogof") {
        EnvironmentSource& s = sources()[x(0)];
        s.bytes[0x28] = uint8_t(x(1));
        s.setFloat(0x30, f(2));
        s.setFloat(0x34, f(3));
        return true;
    }
    if (op == "rcheight" || op == "rcpin") {
        Entry50450C& e = *static_cast<Entry50450C*>(Holder50450C::sInstance->entries.ptrs[x(0)]);
        e.m10 = f(1);
        if (op == "rcpin") {
            e.m14 = f(2);
            e.m08 = f(3);
            e.m0C = f(4);
            e.heights[0] = f(5);
            e.heights[1] = f(6);
        }
        return true;
    }
    if (op == "rcstep") {
        Entry50450C& e = *static_cast<Entry50450C*>(Holder50450C::sInstance->entries.ptrs[x(0)]);
        e.m8A = 0;
        e.followHeights();
        answer = fogs();
        return true;
    }
    if (op == "rcfog") {
        answer = fogs();
        return true;
    }
    if (op == "rcblank") {
        LightBuffers& b = lights().buffers;
        for (uint32_t i = 0; i < b.envCount; ++i)
            std::memset(b.envs + 0x218 * i + 5, 0, 3);
        for (uint32_t i = 0; i < b.viewCount; ++i)
            std::memset(b.views + 0x6C * i + 2, 0, 2);
        return true;
    }
    if (op == "rcfogs") {
        EnvironmentSource s = {};
        s.bytes[0x28] = uint8_t(x(1));
        s.bytes[0x29] = uint8_t(x(2));
        for (size_t k = 0; k < 3; ++k)
            s.bytes[0x2C + k] = uint8_t(x(3 + k));
        for (uint32_t k = 0; k < 3; ++k)
            s.setFloat(0x30 + 4 * k, f(6 + k));
        LightBuffers& b = lights().buffers;
        const float nearest = b.m58, farthest = b.m5C;
        b.m58 = f(9);
        b.m5C = f(10);
        float inverse[16];
        for (uint32_t k = 0; k < 16; ++k)
            inverse[k] = float(k) - 7.5f;
        for (uint32_t k = 0; k < 4; ++k)
            inverse[10 + k % 2 + 4 * (k / 2)] = f(11 + k);
        writeEnvironment(&s, b, x(0), inverse);
        b.m58 = nearest;
        b.m5C = farthest;
        answer = fogs();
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
    return area_ops::op(op, words, x, answer) || light_ops::op(op, words, x, answer);
}

}  // namespace draw_ops
}  // namespace objtest

#endif
