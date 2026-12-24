// Our side of startup_area.py's ops: what a new area changes (area_change.cpp, model_animator.cpp).
#ifndef ALBW_TESTS_OBJECTS_AREA_OPS_H
#define ALBW_TESTS_OBJECTS_AREA_OPS_H

#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <vector>

#include "cull_ops.h"
#include "game/common/actors.h"
#include "game/common/byaml_iter.h"
#include "game/common/object_0070bb18.h"
#include "game/common/object_00709df8.h"
#include "game/common/play_camera.h"
#include "game/common/world_objects.h"
#include "game/effect/effect_links.h"
#include "game/graphics/asset_singleton.h"
#include "game/graphics/bch_animation.h"
#include "game/graphics/model_animator.h"
#include "game/graphics/model_instance2.h"
#include "game/graphics/render_singleton.h"
#include "game/player/flat_link.h"
#include "game/player/player_host.h"
#include "game/sead/heap.h"
#include "game/sead/resource_mgr.h"
#include "h_ops.h"
#include "light_calc_ops.h"
#include "made_player.h"
#include "quiet_actor.h"
#include "sound_image.h"

namespace objtest {
sead::Heap* renderHeap();   // the render task's heap (render_ops.cpp)
namespace area_ops {

using namespace albw::display;
using albw::Object0070FB60;
using albw::Object006E62DC;
using cull_ops::toFloat;
using cull_ops::words;
using h_ops::hx;

inline uint32_t a3(const void* p) { return p ? sound_image::a3(p) : 0; }
inline uint32_t at(const ModelInstance* m) { return m ? a3(dynamic_cast<const void*>(m)) : 0; }

struct Group : albw::Actor006F6314 {
    void endSetUp() override {}
    bool mayCalc() override { return false; }
};
struct World {
    albw::Object00706E20 object;
    albw::Actor* places[8] = {};
    QuietActor<> actors[8];
    Group group;
    albw::ActorProfile infos[8];
    WorldPair pairs[4];
    Object0070FB60 link;
    albw::player::Player player;
    Bare<albw::LinkModel> model;
    albw::player::PlayerPart604 part604;
    albw::player::FlatLink part28;
    Bare<albw::player::EffectSlot> slots[25];
    float place[3] = {};
    albw::Object00709DF8 room;
};
inline World& world() {
    static World* const w = new World;
    return *w;
}
inline PostEffectFilter* gMade[4];
inline Object006E62DC& object(uint32_t i) {
    return i & 1 ? static_cast<Object006E62DC&>(light_ops::gSecond[i / 2]) : light_ops::gFirst[i / 2];
}
inline SceneEnv& env(uint32_t i) {
    AssetSingleton& a = *AssetSingleton::sInstance;
    return i < 0x10 ? static_cast<SceneEnv&>(a.pool[int(i)]) : *a.environments[i - 0x10];
}
inline PostEffectFilter* filter(uint32_t k) {
    PostEffectHolder& h = *PostEffectHolder::sInstance;
    return k < 4 ? gMade[k] : k == 4 ? h.filter : k == 5 ? h.m14 : h.m18;
}

// startup_anim.py's effects(): one whose names are noted. Never let go of: its end asks for what the start-up has made.
inline std::string gEffectsTold;
inline albw::ActorEffects* noted() {
    static albw::ActorEffects& made = *new albw::ActorEffects;
    static albw::EffectLink& link = *new albw::EffectLink(albw::EffectLinkArg("", nullptr), nullptr, nullptr, nullptr);
    made.m20 = &link;
    albw::gEffectLinkParts.play = [](albw::EffectLink*, const char* name, int32_t frame, int32_t how) {
        gEffectsTold += "~" + std::string(name) + "," + hx(uint32_t(frame)) + "," + hx(uint32_t(how));
    };
    return &made;
}

inline std::string animator(const ModelAnimator& a) {
    std::string out = hx(uint32_t(a.plays0.num)) + "," + hx(uint32_t(a.plays1.num)) + "," + hx(uint32_t(a.next.count)) + "," + words(&a.m88, 1) + "," +
                      words(&a.m8C, 1);
    for (const AnimatorArray<AnimatorPlay>* list : {&a.plays0, &a.plays1})
        for (int32_t i = 0; i < list->num && i < list->max; ++i) {
            const AnimatorPlay& p = list->ptr[i];
            out += "|" + hx(uint32_t(p.m00)) + "," + hx(a3(p.m04)) + "," + words(&p.m08, 1) + "," + words(&p.m0C, 1) + "," + words(&p.m10, 1) + "," +
                   words(&p.m14, 1) + "," + hx(p.m18) + "," + hx(p.m1C) + "," + words(&p.m20, 1) + "," + hx(p.m24) + "," + hx(p.m25) + "," + hx(p.m26);
        }
    for (int32_t i = 0; i < a.slotCount && a.slots; ++i) {
        const AnimatorSlot& s = a.slots[i];
        out += "/" + hx(s.m10);
        if (!s.m10)
            continue;
        out += "," + hx(s.m11) + ":";
        for (uint32_t k = 0; k < s.targets.size; ++k)
            out += hx(s.targets.data[k]) + ",";
        const BchAnimation* clip = a.tableSize ? a.table[0] : nullptr;   // the one whose keys the slot's spans name
        for (const AnimatorArray<AnimatorPlay>* list : {&a.plays0, &a.plays1})
            for (int32_t k = 0; k < list->num && k < list->max; ++k)
                if (list->ptr[k].m24 == i)
                    clip = list->ptr[k].m04;
        for (uint32_t k = 0; k < s.frames.size; ++k) {
            const H3dFrame& f = s.frames.data[k];
            out += hx(f.key ? clip->h3d->contents.address3ds + f.key - 1 : 0) + "," + words(&f.rounds, 3) + ",";
        }
    }
    out += gEffectsTold;
    gEffectsTold.clear();
    return out;
}

inline std::string filterText(const PostEffectFilter& f) {
    std::string out = hx(at(f.instance)) + "," + hx(f.resource ? sead::Heap::address3dsOf(dynamic_cast<const void*>(f.resource)) : 0) + "," +
                      hx(a3(f.task)) + "," + hx(a3(f.animator)) + "," + hx(uint32_t(f.m10)) + "," + words(f.color, 1) + "," + hx(f.m18) + "," +
                      hx(f.m1C) + "," + words(&f.m20, 1) + "," + hx(a3(f.heap)) + "," + words(f.m28, 3) + "," +
                      hx(uint32_t(f.m34) | uint32_t(f.m35) << 8 | uint32_t(f.scroll) << 16 | uint32_t(f.morningFog) << 24);
    if (f.instance)
        out += ";" + cull_ops::state(*f.instance);
    if (f.animator)
        out += ";" + animator(*f.animator);
    return out;
}

// All that the calls may write but the lights (light_calc_ops.h).
inline std::string line() {
    std::string out = light_ops::changed();
    if (const albw::Object70BB18* const l = albw::Object70BB18::sInstance) {
        const auto place = [l](const albw::Object70BB18Entry* e) { return e ? hx(uint32_t(e - l->slotsA4)) : std::string("n"); };
        out += " L" + place(l->mF74) + "," + hx(l->mF95) + "," + place(l->mF98) + "," + words(&l->mF7C, 3);
        for (uint32_t i = 0; i < 8; ++i)
            if (light_ops::gEntries.count(i))
                for (uint32_t k = 0; k < 2; ++k) {
                    const Object006E62DC& o = object(2 * i + k);
                    out += "|" + hx(o.flags) + "," + hx(uint8_t(o.follow)) + "," + words(o.places, 9) + "," + words(&o.distance, 3) + "," +
                           hx(o.moveCount) + "," + hx(o.moveFrames) + "," + words(&o.moveStep, 1) + "," + words(o.way, 3);
                }
    }
    if (const AssetSingleton* const a = AssetSingleton::sInstance) {
        out += " A";
        for (const SceneEnv* e : a->inUse)
            out += hx(e ? e->address3ds : 0) + ",";
        out += words(a->colors.words, 38);
    }
    if (const PostEffectHolder* const h = PostEffectHolder::sInstance) {
        out += " H" + hx(a3(h->filter)) + "," + hx(a3(h->m14)) + "," + hx(a3(h->m18)) + "," + hx(a3(h->m1C)) + "," + hx(a3(h->m20));
        for (uint32_t k = 4; k < 7; ++k)
            if (const PostEffectFilter* const f = filter(k))
                out += " F" + filterText(*f);
    }
    for (const PostEffectFilter* const f : gMade)
        if (f)
            out += " M" + filterText(*f);
    return out;
}

template <class T>
void put(T& field, uint32_t v) {
    std::memcpy(&field, &v, sizeof field);
}

inline void poke(const std::string& name, uint32_t off, uint32_t v) {
    const uint32_t i = name.size() > 1 ? uint32_t(std::stoul(name.substr(1), nullptr, 16)) : 0;
    switch (name[0]) {
    case 'o': {
        Object006E62DC& o = object(i);
        switch (off) {
        case 0x04: return put(o.count, v);
        case 0x7C: return put(o.distance, v);
        case 0x80: return put(o.rate, v);
        case 0x84: return put(o.wantedRate, v);
        case 0x88: return put(o.moveCount, v);
        case 0x8C: return put(o.moveFrames, v);
        case 0x90: return put(o.moveStep, v);
        case 0xA0: return put(o.flags, v);
        case 0xA2: return put(o.follow, v);
        }
        if (off >= 0x58 && off < 0x7C)
            return put(o.places[(off - 0x58) / 12][(off - 0x58) / 4 % 3], v);
        if (off >= 0x94 && off < 0xA0)
            return put(o.way[(off - 0x94) / 4], v);
        if (off >= 0x10 && off < 0x58) {
            Object006E62DC::Item& item = o.items[(off - 0x10) / 4];
            item.set = uint16_t(v);
            item.m02 = uint8_t(v >> 16);
            item.place = int8_t(v >> 24);
            return;
        }
        break;
    }
    case 'e': {
        albw::Object70BB18Entry& e = light_ops::lights().slotsA4[i];
        if (off == 6)
            return put(e.m06, v);
        if (off == 0x35)
            return put(e.m35, v);
        break;
    }
    case 'l': {
        albw::Object70BB18& l = light_ops::lights();
        switch (off) {
        case 0x90: return put(l.m90, v);
        case 0xFA5: return put(l.mFA5, v);
        case 0xFA9: return put(l.mFA9, v);
        case 0xFAA: return put(l.mFAA, v);
        }
        break;
    }
    case 'd': return put(light_ops::lights().colors284[i].m04, v);
    case 'k': return put(AssetSingleton::sInstance->colors.counts[off], v);
    case 'a': return put(off == 0x7CAC ? AssetSingleton::sInstance->m7CAC : AssetSingleton::sInstance->m7CB4, v);
    case 'g': return put(albw::EngineSingleton::sInstance->m25, v);
    case 'v': {
        SceneEnv& e = env(i);
        switch (off) {
        case 0x57A: put(e.postEffectFlags, v); return put(e.fixedFlags, v >> 8);   // the two together
        case 0x57B: return put(e.fixedFlags, v);
        case 0x580: return put(e.follow, v);
        case 0x581: return put(e.kind, v);
        }
        if (off >= 0x348 && off < 0x358)
            return put(e.postEffectColor[(off - 0x348) / 4], v);
        if (off >= 0x368 && off < 0x380)
            return put(e.fixed[(off - 0x368) / 12][(off - 0x368) / 4 % 3], v);
        if (off >= 0x568 && off < 0x574)
            return put(e.effect[(off - 0x568) / 4], v);
        if (off >= 0x380 && off < 0x3A0)
            return put(e.colors.counts[(off - 0x380) / 8], v);
        if (off >= 0x3A0 && off < 0x438)
            return put(e.colors.words[(off - 0x3A0) / 4], v);
        break;
    }
    case 'f': {
        PostEffectFilter& f = *filter(i);
        switch (off) {
        case 0x04: f.resource = nullptr; return;
        case 0x10: return put(f.m10, v);
        case 0x18: return put(f.m18, v);
        case 0x1C: return put(f.m1C, v);
        case 0x24: f.heap = nullptr; return;
        case 0x34: return put(f.m34, v);
        case 0x35: return put(f.m35, v);
        }
        break;
    }
    case 'n': {
        ModelAnimator& a = *filter(i)->animator;
        switch (off) {
        case 0x04: return put(a.tableSize, v);
        case 0x08: a.table = nullptr; return;
        case 0x10: return put(a.plays0.max, v);
        case 0x0C: return put(a.plays0.num, v);
        case 0x18: return put(a.plays1.num, v);
        case 0x1C: return put(a.plays1.max, v);
        case 0x88: return put(a.m88, v);
        case 0x90: return put(a.slotCount, v);
        case 0x94: a.slots = nullptr; return;
        case 0x98: return put(a.stepNum, v);
        case 0xA4: a.effects = noted(); return;
        }
        break;
    }
    case 't':   // the animator's table: entry `off` null, or its record's place taken away
        if (v)
            filter(i)->animator->table[off]->hasRecord = false;
        else
            filter(i)->animator->table[off] = nullptr;
        return;
    case 's': return put(filter(i)->animator->steps[off], v);
    case 'q': return put(filter(i)->animator->slots[off].m10, v);
    case 'r': return put(filter(i)->animator->slots[off].targets.size, v);
    case 'w': return put(filter(i)->animator->slots[off].frames.size, v);
    case 'j': return put(filter(i)->animator->table[off]->targets.size, v);
    case 'p': return put((off >= 8 ? filter(i)->animator->plays1 : filter(i)->animator->plays0).ptr[off & 7].m24, v);
    case 'u': {   // an animation's record, in the file's bytes
        const BchAnimation& n = *filter(i)->animator->table[off >> 8];
        *const_cast<uint8_t*>(bchBytes(*n.h3d, n.record, 0xC, 0) + (off & 0xFF)) = uint8_t(v);
        return;
    }
    }
    std::abort();
}

inline void setUp() {
    World& w = world();
    w.object.begin = w.places;
    w.object.end = w.places + 8;
    w.object.slotCount = 8;
    w.link.m10 = &w.player;
    w.link.m1C = w.place;
    w.player.model = &w.model.get();
    w.player.m604 = &w.part604;
    w.part604.m28 = &w.part28;
    AssetSingleton& a = *AssetSingleton::sInstance;
    for (uint32_t i = 0; i < 13; ++i) {
        SceneEnv& e = env(i < 10 ? i : i + 6);
        e.SceneEnv::reset();   // 0x001B8B1C
        e.kind = int8_t(i < 10 ? 0 : i - 10);
        e.kindSet = true;
        if (i >= 10)
            a.inUse[i - 10] = &e;
    }
}

inline void camera(uint32_t kind, const float eye[3]) {
    alignas(albw::PlayCamera) static unsigned char bytes[sizeof(albw::PlayCamera)];   // cleared: only these are read
    alignas(albw::CameraView) static unsigned char viewBytes[sizeof(albw::CameraView)];
    auto* const play = reinterpret_cast<albw::PlayCamera*>(bytes);
    auto* const view = reinterpret_cast<albw::CameraView*>(viewBytes);
    for (int i = 0; i < 3; ++i)
        view->poseEye[i] = eye[i];
    play->view = kind == 1 ? nullptr : view;
    albw::PlayCamera::sInstance = kind ? play : nullptr;
}

template <class X>
bool op(const std::string& op, const std::vector<std::string>& text, X x, std::string& answer) {
    if (op.compare(0, 2, "ry") != 0)
        return false;
    World& w = world();
    const auto f = [&](size_t i) { return toFloat(x(i)); };
    const auto instance = [&](size_t i) { return x(i) == 0xFF ? nullptr : gMade[x(i)]->instance; };
    albw::Object70BB18* const lights = albw::Object70BB18::sInstance;
    AssetSingleton* const a = AssetSingleton::sInstance;
    PostEffectHolder* const h = PostEffectHolder::sInstance;
    if (op == "rynew") {
        setUp();
    } else if (op == "rymake") {
        sead::ScopedCurrentHeapSetter current(renderHeap());
        void* const block = sead::allocFromCurrentHeap(PostEffectFilter::k3dsSize, sizeof(PostEffectFilter));
        gMade[x(0)] = new (block) PostEffectFilter(sead::Heap::address3ds(block));
        static std::string path;
        path = text[1];
        gMade[x(0)]->setUp(sead::SafeString(path.c_str()), renderHeap());
    } else if (op == "ryanim") {
        sead::ScopedCurrentHeapSetter current(renderHeap());
        ModelAnimator* const old = filter(x(0))->animator;
        void* const block = sead::allocFromCurrentHeap(ModelAnimator::k3dsSize, sizeof(ModelAnimator));
        auto* const made = new (block) ModelAnimator(old->tableSize, nullptr, int32_t(x(1)));
        made->address3ds = sead::Heap::address3ds(block);
        for (int32_t i = 0; i < old->tableSize; ++i)
            made->set(uint32_t(i), old->table[i]);
        made->setUp(-1, -1, filter(x(0))->instance);
        filter(x(0))->animator = made;
    } else if (op == "ryp") {
        poke(text[0], x(1), x(3));
    } else if (op == "ryf74") {
        lights->mF74 = x(0) == 0xFF ? nullptr : &lights->slotsA4[x(0)];
    } else if (op == "ryuse") {
        a->inUse[x(0)] = x(1) == 0xFF ? nullptr : &env(x(1));
    } else if (op == "rytext") {
        SceneEnv& e = env(x(1));
        (text[0] == "c" ? e.colorSet : e.postEffect).copy(sead::SafeString(text.size() > 2 ? text[2].c_str() : ""), -1);
    } else if (op == "ryread") {
        SceneEnv& e = env(x(0));
        albw::ByamlIter list, entry;
        if (!albw::ByamlIter(a->sceneEnv->data, a->sceneEnv->dataSize).tryGetIterByKey(&list, text[1].c_str()) || !list.tryGetIterByIndex(&entry, int32_t(x(2))))
            std::abort();
        sead::ScopedCurrentHeapSetter current(renderHeap());
        e.SceneEnv::reset();
        e.kind = -1;
        e.SceneEnv::read(entry);
    } else if (op == "ryactors") {
        albw::Object00706E20::sInstance = x(0) ? &w.object : nullptr;
    } else if (op == "ryactor") {   // actor i in place i: its number; 2: of the class the last call is for
        albw::Actor& actor = x(2) == 2 ? static_cast<albw::Actor&>(w.group) : w.actors[x(0)];
        w.places[x(0)] = &actor;
        actor.m2CC = x(1);
        actor.m2D7 = 0;
        w.infos[x(0)].m22 = uint8_t(x(3));
        actor.profile = x(2) ? &w.infos[x(0)] : nullptr;
        actor.record.room = -1;
        actor.record.m52 = -1;
    } else if (op == "rypair") {
        w.pairs[x(0)].m04 = x(2);
        instance(0)->world = x(1) ? &w.pairs[x(0)] : nullptr;
    } else if (op == "rylink") {   // how much of Link there is (startup_area.py), then his place
        const uint32_t gone = x(0);
        w.link.m10 = gone == 2 ? nullptr : &w.player;
        w.player.model = gone == 3 ? nullptr : &w.model.get();
        w.player.m604 = gone == 4 ? nullptr : &w.part604;
        w.part604.m28 = gone == 5 ? nullptr : &w.part28;
        w.link.m1C = gone == 6 ? nullptr : w.place;
        for (size_t i = 0; i < 3; ++i)
            w.place[i] = f(1 + i);
        Object0070FB60::sInstance = gone == 1 ? nullptr : &w.link;
    } else if (op == "ryhis") {
        w.model->instance = instance(0);
        w.part28.painting = static_cast<ModelInstance2*>(instance(1));   // of what it shares with every instance nothing more is used
        w.player.m620 = x(2);
    } else if (op == "ryslot") {
        w.slots[x(0)]->set = instance(2);
        w.player.m630[x(0)] = x(1) ? &w.slots[x(0)].get() : nullptr;
    } else if (op == "ryeye") {
        const float eye[3] = {f(1), f(2), f(3)};
        camera(x(0), eye);
    } else if (op == "ryroom") {
        w.room.room.kind = int8_t(x(1));
        albw::Object00709DF8::sInstance = x(0) ? &w.room : nullptr;
    } else if (op == "ryfil") {   // the holder's word at an offset: none (ff), or filter k
        PostEffectFilter* const p = x(1) == 0xFF ? nullptr : filter(x(1));
        switch (x(0)) {
        case 0x10: h->filter = p; break;
        case 0x14: h->m14 = p; break;
        case 0x18: h->m18 = p; break;
        case 0x1C: h->m1C = p; break;
        case 0x20: h->m20 = p; break;
        case 0x58: h->heap = nullptr; break;
        }
    } else if (op == "rygone") {
        switch (x(0)) {
        case 0: albw::Object70BB18::sInstance = nullptr; break;
        case 1: RenderSingleton::sInstance = nullptr; break;
        case 2: PostEffectHolder::sInstance = nullptr; break;
        case 3: albw::EngineSingleton::sInstance = nullptr; break;
        case 4:
            while (RenderSingleton::sInstance->list50.popFront()) {
            }
            break;
        }
    } else if (op == "ryfull") {   // the filters' heap filled
        for (uint32_t size : {0x1000u, 0x100u, 0x10u, 4u})
            while (h->heap->getMaxAllocatableSize(4) >= size)
                sead::allocFromHeap(size, h->heap, 4, size);
    } else if (op == "rycall") {
        sead::ScopedCurrentHeapSetter current(renderHeap());
        switch (x(0)) {
        case 0: albw::Object70BB18::useArea(lights, int32_t(x(1)), f(2)); break;
        case 1: a->changeLightPlaces(); break;
        case 2: a->changeColors(); break;
        case 3: albw::player::gameHost().call271D94(); break;
        case 4: a->changeEffect(); break;
        case 5: lights->tellLink(); break;
        case 6: albw::player::gameHost().call270784(h, int32_t(x(1))); break;
        case 7: object(x(1)).step(); break;
        case 8: albw::player::gameHost().call2706E0(h, int32_t(x(1))); break;
        }
        answer = line();
    } else if (op == "ryshow") {
        sead::ScopedCurrentHeapSetter current(renderHeap());
        static std::string path;
        path = text[0];
        const auto* const named = text[0] == "@" ? dynamic_cast<const sead::NamedResource*>(filter(5)->resource) : nullptr;
        const uint32_t color = x(3);
        uint8_t bytes[4];
        std::memcpy(bytes, &color, 4);
        albw::player::StateMachineHost& host = albw::player::gameHost();   // as Link asks for one
        host.call27033C(PostEffectHolder::sInstance ? host.object70BB80() : h, sead::SafeString(named ? named->name.cstr() : path.c_str()), x(2) ? bytes : nullptr, int32_t(x(1)));
        answer = line();
    } else if (op == "ryplay") {
        AnimatorRequest r;
        r.frames = int32_t(x(1));
        r.keep = uint8_t(x(2));
        const size_t plays = (text.size() - 3) / 6;
        r.count = x(2) >> 8 & 1 ? -1 : int32_t(plays);
        for (size_t i = 0; i < plays; ++i) {
            AnimatorRequest::Play& p = r.plays[i];
            p.number = int32_t(x(3 + 6 * i));
            p.from = f(4 + 6 * i);
            p.rate = f(5 + 6 * i);
            p.last = f(6 + 6 * i);
            p.m10 = f(7 + 6 * i);
            p.loop = int8_t(x(8 + 6 * i));
        }
        ModelAnimator& n = *filter(x(0))->animator;
        std::string got = "-";
        if (x(2) >> 9)   // as Link's states ask, which hear nothing back
            albw::player::gameHost().call1696F8(&n, r);
        else
            got = hx(n.play(r));
        answer = got + " " + animator(n);
    } else if (op == "ryseen") {
        answer = line();
    } else {
        return false;
    }
    return true;
}

}  // namespace area_ops
}  // namespace objtest

#endif
