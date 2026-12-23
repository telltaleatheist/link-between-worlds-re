// Our side of link_models_read.py's operation, run from startup_cli.cpp.
#include "link_models_ops.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <sstream>

#include "bch_image.h"
#include "block_image.h"
#include "made_player.h"
#include "game/actor/actor_profile.h"
#include "game/app/resource_root.h"
#include "game/common/object_00709df8.h"
#include "game/common/world_objects.h"
#include "game/graphics/bch_animation.h"
#include "game/graphics/model_instance.h"
#include "game/graphics/render_mgr.h"
#include "game/player/effect_slots.h"
#include "game/player/hit_receiver.h"
#include "game/player/link_models.h"
#include "game/sead/resource_mgr.h"
#include "render_ops.h"
#include "resload_ops.h"
#include "sound_image.h"

namespace objtest {

namespace {

using albw::LinkModels;
using albw::Object00709DF8;
using albw::Object00711010;
using albw::Object0070FB60;
using albw::display::BchAnimation;
using albw::display::BchModel;
using albw::display::BchResource;
using albw::player::Player;

constexpr uint32_t kLink = 0x20;

// What the rest of the game would have made.
struct Around {
    alignas(Object00709DF8) unsigned char world[sizeof(Object00709DF8)];
    Object0070FB60 link;
    Player player;
    MadeMachine part614;
    albw::player::HitReceiver part608;
    Bare<albw::EffectLink> part344;
    BchResource* file = nullptr;
};
Around* gAround;

Object00709DF8* world() { return reinterpret_cast<Object00709DF8*>(gAround->world); }

std::string hex(uint32_t v) {
    char b[12];
    std::snprintf(b, sizeof b, "%x", unsigned(v));
    return b;
}
uint32_t a3(const void* p) { return p ? sead::Heap::address3dsOf(p) : 0; }
uint32_t resource3(const BchResource* r) { return r ? a3(dynamic_cast<const void*>(r)) : 0; }

void begin() {
    gAround = new Around();
    std::memset(gAround->world, 0, sizeof gAround->world);
    Object00709DF8::sInstance = world();
    Around& a = *gAround;
    a.player.m608 = &a.part608;
    a.player.m614 = &a.part614.renew();
    a.player.effects.m20 = &a.part344.get();
    a.player.part40C.m00 = &a.player;
    a.part608.player = &a.player;
    a.player.profile = albw::actorProfile(kLink);
    a.link.m10 = &a.player;
    Object0070FB60::sInstance = &a.link;
}

void gone(const std::string& what) {
    LinkModels* const models = Object00711010::sInstance ? Object00711010::sInstance->models : nullptr;
    Around& a = *gAround;
    if (what == "world")
        Object00709DF8::sInstance = nullptr;
    else if (what == "root")
        albw::ResourceRoot::sInstance = nullptr;
    else if (what == "resources")
        sead::ResourceMgr::sInstance = nullptr;
    else if (what == "render")
        albw::display::RenderMgr::sInstance = nullptr;
    else if (what == "links")
        Object00711010::sInstance = nullptr;
    else if (what == "link")
        Object0070FB60::sInstance = nullptr;
    else if (what == "player")
        a.link.m10 = nullptr;
    else if (what == "own")
        Object00711010::sInstance->m14 = nullptr;
    else if (what == "p608")
        a.player.m608 = nullptr;
    else if (what == "p614")
        a.player.m614 = nullptr;
    else if (what == "p344")
        a.player.effects.m20 = nullptr;
    else if (what == "actor")
        a.part608.player = nullptr;
    else if (what == "profile")
        a.player.profile = nullptr;
    else if (what == "owner")
        a.player.part40C.m00 = nullptr;
    else if (what == "model")
        models->models[0] = nullptr;
    else if (what == "second")
        models->seconds[0] = nullptr;
    else if (what.compare(0, 6, "record") == 0)
        albw::ResourceRoot::sInstance->records[std::stoul(what.substr(6), nullptr, 16)] = nullptr;
    else if (what.compare(0, 4, "file") == 0)
        albw::actorProfile(kLink)->models[std::stoul(what.substr(4), nullptr, 16)] = nullptr;
    else
        std::abort();
}

void writeModels(BlockImage& image, const LinkModels& m) {
    const BlockImage::Writer w = image.block(&m);
    sound_image::disposer(w, 0x006E3024, m);
    for (uint32_t i = 0; i < 0x20; ++i) {
        w.u32(0x10 + 4 * i, a3(m.models[i]));
        w.u32(0x90 + 4 * i, a3(m.seconds[i]));
    }
    for (uint32_t i = 0; i < 0xB0; ++i)
        w.u32(0x110 + 4 * i, a3(m.motions[i]));
    w.u32(0x3D0, m.m3D0 ? 1 : 0);   // given back: only whether it was set
    w.u32(0x3D4, a3(m.getItems));
    for (uint32_t i = 0; i < 11; ++i) {
        w.u32(0x3D8 + 4 * i, uint32_t(m.itemLevels[i]));
        w.u32(0x404 + 4 * i, resource3(m.itemFiles[i]));
    }
    w.u32(0x430, uint8_t(m.m430));
}

void writeTable(BlockImage& image, const albw::GetItemTable& t) {
    const BlockImage::Writer all = image.block(&t);
    for (uint32_t i = 0; i < 0x61; ++i) {
        const albw::GetItemRow& r = t.rows[i];
        const BlockImage::Writer w = all.sub(0xEC * i);
        for (uint32_t j = 0; j < 0xEC; j += 4)
            w.u32(j, 0);
        const sead::FixedSafeString<32>* const texts[4] = {&r.m00, &r.m2C, &r.m58, &r.m84};
        for (uint32_t k = 0; k < 4; ++k) {
            const BlockImage::Writer s = w.sub(0x2C * k);
            s.u32(0, 0x006F5BF8);
            s.u32(4, s.address() + 0xC);
            s.u32(8, 0x20);
            s.bytes(0xC, texts[k]->cstr(), uint32_t(std::strlen(texts[k]->cstr())));
            s.u8(0xC + 31, uint8_t(texts[k]->cstr()[31]));
        }
        for (uint32_t k = 0; k < 6; ++k)
            w.f32(0xB0 + 4 * k, r.mB0[k]);
        w.f32(0xC8, r.mC8);
        for (uint32_t k = 0; k < 3; ++k) {
            w.f32(0xCC + 4 * k, r.mCC[k]);
            w.u32(0xD8 + 4 * k, uint32_t(r.mD8[k]));
        }
        w.u32(0xE4, uint32_t(r.mE4));
        w.u8(0xE8, r.mE8);
    }
}

// The holder, its models, the table and each motion's object; with the files of the items too when they were just read.
void everything(BlockImage& image, bool items) {
    const BlockImage::Writer words = image.at(0x00711010);
    const Object00711010* const o = Object00711010::sInstance;
    words.u32(0, a3(o));
    words.u32(4, Object00711010::sSingletonDisposer_ ? Object00711010::sSingletonDisposer_->objectAddress3ds : 0);
    if (!o)
        return;
    const BlockImage::Writer w = image.block(o);
    sound_image::disposer(w, 0x006F8174, o->singletonDisposer);
    w.u32(0x10, a3(o->models));
    w.u32(0x14, o->m14 ? 1 : 0);
    if (!o->models)
        return;
    const LinkModels& m = *o->models;
    writeModels(image, m);
    if (m.getItems)
        writeTable(image, *m.getItems);
    std::set<const BchAnimation*> seen;
    for (const BchAnimation* a : m.motions)
        if (a && seen.insert(a).second)
            writeBchAnimationObject(image, *a);
    for (uint32_t i = 0; items && i < 11; ++i)
        writeLoadedFile(image, m.itemFiles[i]);
}

std::string playerLine() {
    const Around& a = *gAround;
    const albw::player::PlayerItems& p = a.player.part40C;
    std::string out;
    const auto add = [&out](uint32_t v) { out += "," + hex(v); };
    for (uint32_t v : p.m04)
        add(v);
    for (uint32_t v : {p.m18, uint32_t(uint8_t(p.m1C)), uint32_t(p.m20), uint32_t(p.m24), uint32_t(p.m25), uint32_t(p.m28[0x11])})
        add(v);
    for (const albw::ActorReaction* r : a.part608.m5C8)
        add(r ? uint32_t(r - albw::actorProfile(kLink)->reactions) : 0xFF);
    add(uint8_t(a.part614.kept->mBC[4]));
    add(uint32_t(a.part344->room));
    return out;
}

}  // namespace

bool linkModelsOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(text);
    std::string op, verb;
    in >> op;
    if (op != "lm")
        return false;
    in >> verb;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    answer = "-";
    sead::Heap* const heap = renderHeap();
    LinkModels* const models = Object00711010::sInstance ? Object00711010::sInstance->models : nullptr;
    const auto state = [&](const std::string& got, bool items = false) {
        BlockImage image;
        everything(image, items);
        std::ostringstream out;
        image.print(out);
        blocks = out.str();
        answer = got + "," + hex(resource3(albw::display::gModelFallback)) + "," + hex(uint32_t(albw::display::ModelInstance::sShadowMode));
        heaps = {heap};
        if (const albw::ResourceRoot* r = albw::ResourceRoot::sInstance)
            for (const sead::Heap* h : {r->m1950.heap, r->m1C78.heap})
                if (h)
                    heaps.push_back(h);
    };
    if (verb == "names") {   // ours are never without
    } else if (verb == "on") {
        begin();
    } else if (verb == "scene") {
        albw::ResourceRoot::sInstance->openScene();
    } else if (verb == "make") {
        for (int i = 0; i < 2; ++i) {   // the second time there is one already
            sead::ScopedCurrentHeapSetter current(heap);
            Object00711010::createInstance(w.empty() ? nullptr : heap);
        }
        state("");
    } else if (verb == "items") {
        const bool any = models->readItems();
        state(hex(any), any);
    } else if (verb == "stage") {
        state(hex(models->readStageMotions()));
    } else if (verb == "level") {
        gAround->player.part40C.m28[x(0)] = int32_t(x(1));
    } else if (verb == "room") {
        world()->room.kind = int8_t(x(0));
        world()->room.number = int32_t(x(1));
    } else if (verb == "of") {
        albw::Room room;
        if (!w.empty()) {
            room.kind = int8_t(x(0));
            room.number = int32_t(x(1));
        }
        answer.clear();
        for (int32_t n = 0x95; n < 0xB2; ++n)
            answer += LinkModels::ofStage(n, w.empty() ? nullptr : &room) ? '1' : '0';
        answer += LinkModels::ofStage(-1, w.empty() ? nullptr : &room) ? '1' : '0';
    } else if (verb == "name") {   // 0x0028E064, the number a signed one
        answer = LinkModels::motionName(int32_t(x(0))).cstr();
    } else if (verb == "hold") {
        Player& p = gAround->player;
        for (uint32_t i = 0; i < 5; ++i)
            p.part40C.mDC[i] = 0x201 + i;
        p.part40C.m28[0x11] = 0x206;
        for (uint32_t i = 0; i < 0x40; ++i) {
            p.part40C.m10C[i] = uint8_t(i + 1);
            p.part40C.m14C[i] = uint8_t(0x80 + i);
        }
        for (uint32_t i = 0; i < 3; ++i)
            p.m694[i].m05 = int8_t(x(i));
        gAround->part614->mBC[4] = 0x55;
        gAround->part344->room = 0x66;
        Object00711010::sInstance->m14 = &gAround->player;
    } else if (verb == "kind") {
        Object00711010::prepareKind(Object00711010::sInstance);
        answer = playerLine() + "," + hex(uint32_t(albw::display::ModelInstance::sShadowMode));
    } else if (verb == "part") {   // 0x002557A0 alone
        gAround->player.part40C.prepareKind(x(0) != 0);
        answer = playerLine();
    } else if (verb == "file") {   // a file of the player's read in the task's heap
        const sead::FixedSafeString<256>* const path = [&] {
            auto* const s = new sead::FixedSafeString<256>;
            s->copy(sead::SafeString(w.at(0).c_str()));
            return s;
        }();
        albw::display::RenderMgr::LoadArg arg = albw::display::RenderMgr::loadArg(sead::SafeString(path->cstr()));
        arg.arg.b35 = 0xFF;
        arg.heap = heap;
        arg.m4C = 0;
        gAround->file = static_cast<BchResource*>(albw::display::RenderMgr::load(albw::display::RenderMgr::sInstance, arg));
        answer = hex(resource3(gAround->file));
        heaps = {heap};
    } else if (verb == "give") {
        if (w[0] == "m" || w[0] == "s")
            (w[0] == "m" ? models->models : models->seconds)[0] = static_cast<BchModel*>(gAround->file->models.ptrs[x(1)]);
        else
            albw::actorProfile(kLink)->models[x(0)] = gAround->file;
    } else if (verb == "find") {   // in it, or in none
        const std::string name = w.size() > 1 ? w[1] : "";
        const char* text = name.c_str();
        if (name == "@") {
            const BchAnimation& a = *static_cast<BchAnimation*>(gAround->file->animations.ptrs[0]);
            text = reinterpret_cast<const char*>(albw::display::bchTarget(*a.h3d, a.record, 0).host);
        }
        answer = hex(a3(albw::display::findAnimation(w.size() > 2 ? nullptr : gAround->file, sead::SafeString(text), x(0))));
    } else if (verb == "bind") {   // its animation bound to its model; '-' for none of either
        BchResource& f = *gAround->file;
        BchAnimation* const a = w[0] == "-" ? nullptr : static_cast<BchAnimation*>(f.animations.ptrs[x(0)]);
        BchModel* const m = w[1] == "-" ? nullptr : static_cast<BchModel*>(f.models.ptrs[x(1)]);
        if (a) {
            for (uint32_t i = 0; i < a->targets.size; ++i)
                a->targets.data[i] = 0x7777;
            for (uint32_t i = 0; i < a->textures.size; ++i)
                a->textures.data[i] = {};
        }
        for (uint32_t i = 0; m && i < m->unit->count; ++i)
            m->unit->states[i].flags = 0;
        answer = hex(BchAnimation::rebind(a, m));
        BlockImage image;
        writeBchAnimationObject(image, *a);
        std::ostringstream out;
        image.print(out);
        blocks = out.str();
        for (uint32_t i = 0; i < m->unit->count; ++i)
            answer += "," + hex(m->unit->states[i].flags);
    } else if (verb == "record") {   // a byte of its animation's record
        const BchAnimation& a = *static_cast<BchAnimation*>(gAround->file->animations.ptrs[x(0)]);
        const_cast<uint8_t*>(albw::display::bchBytes(*a.h3d, a.record, 0x20, 0))[x(1)] = uint8_t(x(2));
    } else if (verb == "rows") {
        std::vector<uint8_t> file;
        for (size_t i = 0; i + 1 < w.at(0).size(); i += 2)
            file.push_back(uint8_t(std::stoul(w[0].substr(i, 2), nullptr, 16)));
        sead::ScopedCurrentHeapSetter current(heap);
        void* const at = sead::allocFromCurrentHeap(albw::GetItemTable::k3dsSize, sizeof(albw::GetItemTable));
        BlockImage image;
        writeTable(image, *new (at) albw::GetItemTable(file.data(), uint32_t(file.size())));
        std::ostringstream out;
        image.print(out);
        blocks = out.str();
        heaps = {heap};
    } else if (verb == "gone") {
        gone(w.at(0));
    } else if (verb == "drop") {   // 0x00518454, for the one that counts or, with a word, when that is another
        auto* const d = Object00711010::sSingletonDisposer_;
        if (!w.empty())
            Object00711010::sSingletonDisposer_ = reinterpret_cast<sead::SingletonDisposer<Object00711010>*>(uintptr_t(0x55));
        d->~SingletonDisposer();
        answer = hex(a3(Object00711010::sInstance)) + "," + hex(uint32_t(reinterpret_cast<uintptr_t>(Object00711010::sSingletonDisposer_)));
        heaps = {heap};
    } else if (verb == "away") {   // 0x00346B20
        models->~LinkModels();
        heaps = {heap};
    } else {
        std::abort();
    }
    return true;
}

}  // namespace objtest
