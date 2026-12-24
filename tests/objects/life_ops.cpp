// Our side of life_run.py's operations, run from startup_cli.cpp.
#include "life_ops.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>
#include <sstream>

#include "block_image.h"
#include "course_ops.h"
#include "enemy_made_ops.h"
#include "game/sead/unit_heap.h"
#include "game/actor/actor_profile.h"
#include "game/actor/area_change_clip.h"
#include "game/app/resource_root.h"
#include "game/collision/collision_mgr.h"
#include "game/common/actors.h"
#include "game/common/byaml_iter.h"
#include "game/common/play_camera.h"
#include "game/common/object_00709df8.h"
#include "game/common/object_0070a500.h"
#include "game/common/stage_lookups.h"
#include "game/common/stage_object.h"
#include "game/common/world_objects.h"
#include "game/enemies/enemy.h"
#include "game/graphics/model_instance.h"
#include "game/sead/exp_heap.h"
#include "collision_ops.h"
#include "link_made_ops.h"
#include "made_player.h"
#include "sound_image.h"
#include "stage_ops.h"

namespace objtest {

namespace {

using Writer = BlockImage::Writer;
using World = albw::Object00706E20;
using albw::Actor006F64F4;
using albw::CollisionMgr;

constexpr uint32_t kMgr = 0x203A2000;   // life_run.py's MGR
constexpr uint32_t kTargets = 0x203A0E00;                  // its TARGETS
constexpr uint32_t kTold = 0x203A1900;                     // its TOLD

std::string hex(uint32_t v) {
    char b[12];
    std::snprintf(b, sizeof b, "%x", unsigned(v));
    return b;
}
uint32_t a3(const void* p) { return p ? sead::Heap::address3dsOf(p) : 0; }
uint32_t number(const std::string& s) { return uint32_t(std::stoul(s, nullptr, 16)); }
float asFloat(uint32_t bits) {
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}
std::vector<std::string> split(const std::string& text, char by) {
    std::vector<std::string> out;
    std::istringstream in(text);
    for (std::string s; std::getline(in, s, by);)
        out.push_back(s);
    return out;
}

void clear(const Writer& w, uint32_t size) {
    const std::vector<uint8_t> zeros(size);
    w.bytes(0, zeros.data(), size);
}

std::string gLog;
void log(const std::string& text) { gLog += (gLog.empty() ? "" : " ") + text; }

// A shape in a collider's +0x10: the made-up box it stands for, its number the box's second matrix word.
struct Owned : albw::FileShape {
    explicit Owned(albw::BoxShape& box_) : box(box_) { from(box_, *this); }
    static void from(const albw::Shape& a, albw::Shape& b) {
        for (int i = 0; i < 3; ++i) {
            b.position[i] = a.position[i];
            b.from[i] = a.from[i];
            b.last[i] = a.last[i];
            b.boxMin[i] = a.boxMin[i];
            b.boxMax[i] = a.boxMax[i];
        }
        b.flags = a.flags;
        b.updated = a.updated;
    }
    void toBox() {
        from(*this, box);
        std::memcpy(&box.matrix[1], &number, 4);
    }
    void updateBox() override {
        toBox();
        box.updateBox();
        from(box, *this);
    }
    albw::BoxShape& box;
};

struct Target final : albw::CollisionTarget {
    bool touchedBy(float push[6], albw::CollisionQuery& q) override {
        const uint32_t first = uint32_t(reinterpret_cast<uintptr_t>(q.first));
        log("t" + hex(index) + ":" + (push ? "1" : "0") + "," + hex(first) + "." + hex(q.number) + "." + hex(uint16_t(q.room)) + "." +
            hex(q.m14) + "." + (q.shape ? "1" : "0") + "." + hex(q.m20));
        if (push)
            for (int i = 0; i < 6; ++i)
                push[i] += add[i];
        if (stops)
            CollisionMgr::sInstance->stop = 1;
        if (stands) {
            for (int i = 0; i < 3; ++i)
                if (!(q.shape->boxMin[i] <= stands[i] && stands[i] <= q.shape->boxMax[i]))
                    return false;
            return true;
        }
        return answer;
    }
    uint32_t index = 0;
    bool answer = false, stops = false;
    const float* stands = nullptr;   // 'lvstand': it answers by whether this is in the shape's box
    float add[6] = {};
};

struct Predicate : albw::ActorPredicate {
    bool test(const albw::Actor& actor) const override {
        log("p" + hex(actor.m2CC));
        return answer;
    }
    bool answer = false;
};

sead::Heap* gOwn;
World* gWorld;
albw::Placement gRecord;
Bare<albw::display::ModelInstance> gModel;
albw::display::ColorPair gColors;
std::vector<albw::Actor*> gMade;
std::vector<albw::sound::Entry109994*> gSounds;
std::vector<albw::Shape*> gShapes;
std::vector<std::unique_ptr<Owned>> gOwned;
std::vector<albw::Collider*> gColliders;
std::vector<std::pair<const albw::Collider*, uint32_t>> gLeft;   // a deleted clip's: they stay in their lists while the heap is there
std::vector<std::pair<const albw::PlaceFlagGroup*, uint32_t>> gGroups;   // each made, with its address on the 3DS
std::unique_ptr<CollisionMgr> gMgr;
std::vector<void (*)(BlockImage&)> gMore;
std::array<std::unique_ptr<Target>, 12> gTargets;
albw::Object0070B728::Event gTold;
alignas(albw::PlayCamera) unsigned char gCamera[sizeof(albw::PlayCamera)];   // only its view, and that one's matrix, are read
alignas(albw::CameraView) unsigned char gView[sizeof(albw::CameraView)];
albw::Object0070FB60 gLink;
float gLinkPlace[3];
MadeMachine gLinkState;   // its +0x14 ('lvgo')
bool gGo;
float gStands[12][3];
albw::PlaceFlagList* gLists[16];

// The object at 0x0070A500 and what of it an actor's maker reads.
struct Effects {
    alignas(albw::Object70A500) unsigned char object[sizeof(albw::Object70A500)] = {};
    alignas(std::remove_pointer_t<decltype(albw::Object70A500::pool48)>) unsigned char
        pool[sizeof(*std::declval<albw::Object70A500>().pool48)] = {};
    alignas(albw::LinkFiles) unsigned char files[sizeof(albw::LinkFiles)] = {};
    albw::LinkFile* places[16] = {};
} gEffects;
std::vector<uint8_t> gSoundFile;
std::unique_ptr<albw::LinkFile> gSoundLinks;

// A pointer to a profile, or into one, as its actor's number and one, and how far in.
uint32_t profileWord(const albw::ActorProfile* p, uint32_t in = 0) {
    if (!p)
        return 0;
    for (uint32_t id = 0; id < albw::kActorIds; ++id)
        if (albw::actorProfile(id) == p)
            return in << 16 | (id + 1);
    std::abort();
}
uint32_t reactionWord(const albw::ActorProfile& p, const albw::ActorReaction* r) {
    return r ? profileWord(&p, 0xE8 + 0x38 * uint32_t(r - p.reactions)) : 0;
}

// A profile as the 3DS has it from +0x20 to +0x1C8 (life_run.py's PROFILE_PART), field by field.
std::string profileBytes(const albw::ActorProfile& p) {
    std::string out;
    const auto add = [&out](auto value) {
        unsigned char b[sizeof value];
        std::memcpy(b, &value, sizeof value);
        for (const unsigned char c : b) {
            char text[3];
            std::snprintf(text, sizeof text, "%02x", unsigned(c));
            out += text;
        }
    };
    const auto addAll = [&add](const auto& values) {
        for (const auto& v : values)
            add(v);
    };
    addAll(std::array<uint8_t, 4>{p.m20, p.m21, p.m22, p.m23});
    add(p.person);
    addAll(std::array<uint32_t, 3>{p.m28, p.m2C, p.m30});
    add(p.m34);
    for (const albw::ActorShape& s : p.shapes) {
        add(s.type);
        add(s.m02);
        addAll(s.scale);
    }
    for (const albw::ActorShadowRow& s : p.shadows) {
        add(s.shape);
        add(s.m02);
        add(s.kind);
        addAll(s.scale);
        addAll(s.offset);
    }
    for (const albw::ActorReaction& r : p.reactions) {
        addAll(std::array<int16_t, 7>{r.attack, r.life, r.targetList, r.damage, r.element, r.weapon, r.drops});
        addAll(r.taken);
        add(r.m32);
        add(r.m34);
    }
    return out;
}

void shape(BlockImage& img, const albw::Shape* s) {
    if (s)
        shapeImage(img.block(s), *s);
}

void collider(BlockImage& img, const albw::Collider* c) {
    if (!c)
        return;
    const Writer w = img.block(c);
    sound_image::disposer(w, 0x006ED880, *c);
    const auto* owned = static_cast<const Owned*>(c->fileShape);
    w.u32(0x10, owned ? a3(&owned->box) : 0);
    w.u32(0x14, c->transform ? 1 : 0);
    w.u32(0x18, a3(c->shape));
    w.u32(0x1C, c->layer);
    w.u32(0x20, c->actor);
    w.u32(0x24, c->m24);
    w.u32(0x28, c->watcher ? 1 : 0);
    w.u32(0x2C, uint16_t(c->room));
    listMember(img, w.sub(0x30), c->node, w.address());
    w.u32(0x40, c->m40);
    w.u32(0x44, c->on);
    shape(img, c->shape);
}

// An actor's sound object: one of the sound system's, which are all in one block, or one of the test's own.
uint32_t soundAt(const albw::sound::Entry109994* object) {
    const auto* const sound = albw::sound::SoundSystem::sInstance;
    for (int32_t i = 0; object && sound && sound->pool38 && i < sound->pool38->entries.size(); ++i)
        if (sound->pool38->entries.at(i) == object)
            return a3(sound->pool38->entries.work) + uint32_t(i) * albw::sound::Entry109994::k3dsSize;
    return a3(object);
}

void actor(BlockImage& img, const albw::Actor* a) {
    const Writer w = img.block(a);
    const auto* const s = dynamic_cast<const Actor006F64F4*>(a);
    const auto* const clip = dynamic_cast<const albw::ActorClip*>(a);
    const auto* const strip = dynamic_cast<const albw::AreaLoad*>(a);
    const auto* const link = dynamic_cast<const albw::player::Player*>(a);
    const auto* const enemy = dynamic_cast<const albw::enemies::Enemy*>(a);
    clear(w, enemy ? enemy->k3dsBaseSize : link ? link->k3dsSize : strip ? 0x430 : clip ? 0x424 : s ? 0x40C : 0x320);
    placementImage(w.sub(4), a->record);
    w.u32(4, profileWord(a->record.profile));
    w.u32(0, enemy ? 0x006EDB00 : link ? 0x006D1A88 : strip ? 0x006EBAC4 : dynamic_cast<const albw::AreaChangeClip*>(a) ? 0x006D6DA8 : clip ? 0x006C7E28 : s ? 0x006C7D70 : 0x006ED844);
    w.u32(0x2C8, a->heap ? a->heap->objectAddress3ds : 0);
    w.u32(0x2CC, a->m2CC);
    w.u32(0x2D0, profileWord(a->profile));
    w.u8(0x2D4, a->m2D4);
    w.u8(0x2D5, a->m2D5);
    w.u8(0x2D6, a->m2D6);
    w.u8(0x2D7, a->m2D7);
    sound_image::listNode(img, w, 0x2D8, a->node);
    w.u32(0x2E0, a->m2E0);
    const Writer t = w.sub(0x2E4);
    sound_image::disposer(t, 0x006F54BC, a->told2E4);
    listMember(img, t.sub(0x10), a->told2E4.node, t.address());
    w.u32(0x304, a->told2E4.handler == &a->told2E4.delegate ? w.address() + 0x308 : 0);
    w.u32(0x308, 0x006F7B84);
    w.u32(0x30C, a->told2E4.delegate.object == a ? w.address() : 0);
    w.u32(0x310, a->told2E4.delegate.method == &albw::Actor::told ? 0x28 : 0);   // the slot, and the bit that says it is one
    w.u32(0x314, 1);
    w.u32(0x31C, a->told2E4.connected);
    if (!s)
        return;
    w.u32(0x320, enemy ? 0x006EDB84 : link ? 0x006D1AE4 : strip ? 0x006EBB1C : clip ? (dynamic_cast<const albw::AreaChangeClip*>(a) ? 0x006D6E00 : 0x006C7E80) : 0x006C7DC4);
    const albw::ActorEffects& e = s->effects;
    const Writer x = w.sub(0x324);
    sound_image::disposer(x, 0x006E34E8, e);
    listMember(img, x.sub(0x10), e.node, x.address());
    w.u32(0x344, e.m20 == static_cast<const void*>(&gRecord) ? 1 : a3(e.m20));   // the test's own word
    w.u32(0x348, a3(e.m24));
    w.u32(0x34C, e.model ? 1 : 0);
    w.u32(0x350, a3(e.m2C));
    w.u32(0x354, a3(e.m30));
    w.u16(0x358, e.m34);
    w.u16(0x35A, e.m36);
    w.u16(0x35C, e.m38);
    const uint8_t on[4] = {e.m3A, e.playsEffects, e.playsSounds, e.m3D};
    w.bytes(0x35E, on, 4);
    w.u32(0x364, a3(s->m364));
    for (uint32_t i = 0; i < 3; ++i) {
        w.f32(0x368 + 4 * i, s->m368[i]);
        w.f32(0x374 + 4 * i, s->m374[i]);
        w.f32(0x380 + 4 * i, s->m380[i]);
        w.f32(0x3D0 + 4 * i, s->m3D0[i]);
        w.f32(0x3DC + 4 * i, s->m3DC[i]);
    }
    w.bytes(0x38C, s->m38C, 4);
    w.bytes(0x390, s->m390, 8);
    w.u32(0x398, s->m398);
    w.u32(0x39C, s->m39C);
    w.u32(0x3A0, reactionWord(*a->record.profile, s->m3A0));
    w.u32(0x3A4, reactionWord(*a->record.profile, s->m3A4));
    w.u32(0x3A8, s->m3A8);
    w.f32(0x3AC, s->m3AC);
    w.f32(0x3B0, s->m3B0);
    w.f32(0x3B4, s->m3B4);
    w.u32(0x3B8, s->m3B8);
    w.u32(0x3BC, 0x006F44C4);
    w.u32(0x3C0, s->m3BC.object == s ? w.address() : 0);
    w.u32(0x3C4, s->m3BC.method == &Actor006F64F4::metGround ? 0x001507A8 : 0);
    w.u32(0x3C8, 0);
    w.u8(0x3CC, s->m3CC);
    w.u8(0x3CD, s->m3CD);
    w.u8(0x3CE, s->m3CE);
    w.u32(0x3E8, s->m3E8);
    w.u32(0x3EC, s->m3EC == &s->m3BC ? w.address() + 0x3BC : enemy && s->m3EC == &enemy->onGround ? w.address() + 0x554 : 0);
    w.u32(0x3F0, soundAt(s->sound3F0));
    w.u32(0x3F4, soundAt(s->sound3F4));
    sound_image::offsetList(img, w, 0x3F8, s->list3F8);
    w.u32(0x408, a3(s->m408));
    if (const auto* const sounds = dynamic_cast<const albw::ActorSounds*>(s->m408)) {
        const Writer o = img.block(sounds);
        o.u32(0, 0x006DA4A4);
        sound_image::disposer(o.sub(4), 0x006DA4D4, *sounds);
        o.u32(0x14, sounds->places == s ? w.address() + 0x320 : 0);
        o.u32(0x18, sounds->actor == s ? w.address() : 0);
    }
    if (link)
        linkImage(img, w, *link);
    if (enemy)
        enemyImage(img, w, *enemy);
    if (!clip)
        return;
    w.u32(0x40C, a3(clip->collider));
    w.u32(0x410, a3(clip->second));
    w.u32(0x414, a3(clip->shape));
    w.u16(0x418, clip->flags);
    w.u32(0x41C, clip->heldBy ? 1 : 0);
    w.u32(0x420, clip->looks);
    if (strip) {
        w.u8(0x424, uint8_t(strip->to.kind));
        w.u32(0x428, uint32_t(strip->to.number));
        w.u16(0x42C, uint16_t(strip->to.m08));
        w.u8(0x42E, strip->to.m0A);
    }
    shape(img, clip->shape);
    collider(img, clip->collider);
    collider(img, clip->second);
}

void sound(BlockImage& img, const albw::sound::Entry109994& s) {
    const Writer w = img.block(&s);
    clear(w, 0x50);
    if (s.part)
        clear(img.block(s.part), 0x87);
    sound_image::entry109994(img, w, s);
}

// Every list named, those with something in them written.
void lists(BlockImage& img) {
    bool there = true;
    auto list = [&](const sead::ListImpl& l, uint32_t at) {
        if (there && l.count != 0)
            sound_image::listImpl(img, img.at(at), 0, l);
        else
            img.name(&l.startEnd, at, sound_image::kNodes);
    };
    list(gTold.slots, kTold);
    for (uint32_t i = 0; i < gTargets.size(); ++i)
        if (gTargets[i])
            img.name(&gTargets[i]->node, kTargets + 0x80 * i + 4, sound_image::kNodes);
    for (const auto& [collider, at] : gLeft)
        img.name(&collider->node, at + 0x30, sound_image::kNodes);
    collisionNodes(img);
    if (const CollisionMgr* const m = gMgr.get()) {   // one that is gone is still in what was put in it
        there = CollisionMgr::sInstance != nullptr;
        if (there) {
            const Writer t = img.at(kMgr + 0x10C);
            t.u32(0, uint32_t(m->m10C));
            t.u32(4, m->m110);
            t.ptr(8, m->node114.prev, sound_image::kNodes);
            t.ptr(0xC, m->node114.next, sound_image::kNodes);
            img.name(&m->node114, kMgr + 0x114, sound_image::kNodes);
            const uint8_t end[2] = {m->stop, m->mBF4D};
            img.at(kMgr + 0xBF4C).bytes(0, end, 2);
        }
        for (uint32_t i = 0; i < 15; ++i)
            list(m->targets[i], kMgr + 0x10 + 12 * i);
        for (uint32_t i = 0; i < 6; ++i)
            list(m->everywhere[i], kMgr + 0xC4 + 12 * i);
        for (uint32_t c = 0; c < CollisionMgr::kCells; ++c)
            for (uint32_t i = 0; i < 6; ++i)
                list(m->cells[c][i], kMgr + 0x11C + 12 * (6 * c + i));
        list(m->mBF3C, kMgr + 0xBF3C);
        img.name(&m->node114, kMgr + 0x114, sound_image::kNodes);
        there = true;
    }
    const albw::StageObject* const stage = albw::Object0070C8E0::sInstance ? albw::Object0070C8E0::sInstance->stage : nullptr;
    if (!stage)
        return;
    for (uint32_t r = 0; r < uint32_t(stage->kRooms); ++r) {
        const uint32_t at = a3(stage) + 0x183C + albw::StageRoom::k3dsSize * r;
        img.name(&stage->rooms[r].node504, at + 0x504, sound_image::kNodes);
        for (uint32_t i = 0; i < 15; ++i)
            list(stage->rooms[r].m400[i], at + 0x400 + 12 * i);
        for (uint32_t i = 0; i < 6; ++i)
            list(stage->rooms[r].m4B4[i], at + 0x4B4 + 12 * i);
        img.name(&stage->rooms[r].node504, at + 0x504, sound_image::kNodes);
    }
}

void world(BlockImage& img, const World& m, bool whole) {
    const Writer w = img.block(&m);
    sound_image::disposer(w, 0x006F8050, m.singletonDisposer);
    w.u32(0x10, 0);
    const sead::Heap* const parents[] = {m.playerHeaps, m.massUnits, m.massHeaps, m.smallHeaps, m.actorHeaps};
    for (uint32_t i = 0; i < 5; ++i)
        w.u32(0x14 + 4 * i, parents[i] ? parents[i]->objectAddress3ds : 0);
    w.u32(0x28, m.queue == m.records ? w.address() + 0x38 : 0);
    w.u32(0x2C, uint32_t(m.queueRoom));
    w.u32(0x30, uint32_t(m.queueFirst));
    w.u32(0x34, uint32_t(m.queueCount));
    if (whole)
        for (uint32_t i = 0; i < uint32_t(m.kMost); ++i)
            placementImage(w.sub(0x38 + 0x2C4 * i), m.records[i]);
    const Writer t = whole ? w.sub(0x3DB8C) : img.at(w.address() + 0x3DB8C);
    uint32_t at = 0;
    for (const sead::ListImpl* l : {&m.fresh, &m.gone, &m.living}) {
        sound_image::listImpl(img, t, at, *l);
        t.u32(at + 0xC, 0x2D8);
        at += 0x10;
    }
    t.u32(0x30, m.slotCount);
    t.u32(0x34, a3(m.begin));
    t.u32(0x38, m.firstFree);
    t.u32(0x3C, m.begin ? a3(m.begin) + 4 * uint32_t(m.end - m.begin) : 0);
    t.u32(0x40, m.serial);
    t.u32(0x44, m.serialsWrapped);
    t.u32(0x48, m.nextNumber);
    t.u32(0x4C, m.nextAtOnce);
    t.u32(0x50, profileWord(m.m3DBDC));
    t.u32(0x54, m.m3DBE0);
    t.u32(0x58, a3(m.placeFlags));
    t.u32(0x5C, a3(m.stageShared));
    t.u32(0x60, m.m3DBEC);
    if (m.begin) {
        const Writer table = img.block(m.begin);
        for (uint32_t i = 0; i < m.slotCount; ++i) {
            table.u32(4 * i, a3(m.begin[i]));
            if (m.begin[i])
                actor(img, m.begin[i]);
        }
    }
    if (m.stageShared) {
        const Writer s = img.block(m.stageShared);
        for (uint32_t i = 0; i < 4; ++i)
            s.u32(4 * i, m.stageShared->m00[i]);
        s.u32(0x10, m.stageShared->number);
        s.u32(0x14, m.stageShared->m14);   // and nothing past it
    }
    if (m.placeFlags) {
        const Writer g = img.block(m.placeFlags);
        for (uint32_t i = 0; i < 4; ++i) {
            g.u32(0xC * i, uint32_t(m.placeFlags->lists[i].m00));
            g.u32(0xC * i + 4, m.placeFlags->lists[i].count);
            g.u32(0xC * i + 8, a3(m.placeFlags->lists[i].flags));
        }
        g.u16(0x30, m.placeFlags->m30);
        g.u16(0x32, m.placeFlags->m32);
    }
}

std::string state(bool whole = false) {
    BlockImage img;
    if (gWorld)
        world(img, *gWorld, whole);
    for (const albw::Actor* a : gMade)
        if (a)
            actor(img, a);
    for (const albw::sound::Entry109994* s : gSounds)
        sound(img, *s);
    for (const std::unique_ptr<Owned>& o : gOwned)
        o->toBox();
    for (const albw::Shape* s : gShapes)
        shape(img, s);
    for (const albw::Collider* c : gColliders)
        collider(img, c);
    for (void (*const more)(BlockImage&) : gMore)
        more(img);
    lists(img);
    std::ostringstream out;
    img.print(out);
    return out.str();
}

template <class F>
void words(const std::vector<std::string>& w, size_t from, F* to, size_t n) {
    for (size_t i = 0; i < n; ++i) {
        const uint32_t v = number(w.at(from + i));
        std::memcpy(&to[i], &v, 4);
    }
}

void poke(albw::Actor& a, uint32_t off, uint32_t v) {
    auto& s = static_cast<Actor006F64F4&>(a);
    auto& clip = static_cast<albw::ActorClip&>(a);
    switch (off) {
    case 0x54: a.record.room = int16_t(v); break;
    case 0x2C4: a.record.m2C0 = v; break;
    case 0x2D0: a.profile = nullptr; break;
    case 0x2D7: a.m2D7 = uint8_t(v); break;
    case 0x2E0: a.m2E0 = v; break;
    case 0x344: s.effects.m20 = v ? reinterpret_cast<albw::EffectLink*>(&gRecord) : nullptr; break;
    case 0x34C:   // as far as its two colors
        gColors = {};
        gModel->colors = &gColors;
        s.effects.model = v ? &gModel.get() : nullptr;
        break;
    case 0x391: s.m390[1] = uint8_t(v); break;
    case 0x395: s.m390[5] = uint8_t(v); break;
    case 0x396: s.m390[6] = uint8_t(v); break;
    case 0x3AC: s.m3AC = asFloat(v); break;
    case 0x3CC: s.m3CC = uint8_t(v); break;
    case 0x420: clip.looks = uint8_t(v); break;
    default: std::abort();
    }
}

std::string act(albw::Actor* a, const std::vector<std::string>& w) {
    auto* const s = dynamic_cast<Actor006F64F4*>(a);
    auto* const clip = dynamic_cast<albw::ActorClip*>(a);
    const std::string& f = w.at(1);
    auto n = [&](size_t i) { return number(w.at(2 + i)); };
    if (f == "touches")
        return s->touches(gShapes.empty() ? clip->shape : gShapes.at(n(0)), nullptr, n(1), nullptr, nullptr) ? "1" : "0";
    if (f == "held") {
        Predicate p;
        p.answer = n(0) != 0;
        clip->heldBy = &p;
        bool got = false;
        if (w.size() > 3)
            clip->inside();
        else
            got = clip->held();
        clip->heldBy = nullptr;
        return got ? "1" : "0";
    }
    if (f == "drop") {
        if (clip)
            for (const albw::Collider* c : {clip->collider, clip->second})
                if (c)
                    gLeft.emplace_back(c, a3(c));
        a->~Actor();
        for (size_t i = 0; i < gMade.size(); ++i)
            if (gMade[i] == a) {
                gMade.erase(gMade.begin() + long(i));
                break;
            }
        return "0";
    }
    if (f == "s48")
        return std::string(s->effectsName()) + "|" + s->effectsName();
    if (f == "s8")
        a->endSetUp();
    else if (f == "s14")
        a->setUp();
    else if (f == "s18")
        return a->mayCalc() ? "1" : "0";
    else if (f == "s1c")
        a->calc();
    else if (f == "s20")
        a->afterCalc(int32_t(n(0)));
    else if (f == "s24")
        a->goAway(int32_t(n(0)), n(1));
    else if (f == "s28")
        a->told(n(0) ? reinterpret_cast<albw::Object0070B728Part44*>(uintptr_t(n(0))) : nullptr);
    else if (f == "s34")
        return s->inView() ? "1" : "0";
    else if (f == "s38")
        return s->slot38() ? "1" : "0";
    else if (f == "s3c")
        s->startEffects();
    else if (f == "s40")
        s->slot40();
    else if (f == "s44") {
        s->slot44(int32_t(n(0)), int32_t(n(1)));
        if (!s->effects.model)
            return "0";
        char two[16];
        std::snprintf(two, sizeof two, "0:%x,%x", gColors.slots[0].m01, gColors.slots[1].m01);
        return two;
    }
    else if (f == "s4c")
        clip->inside();
    else if (f == "4ecf08")
        a->Actor::endSetUp();
    else if (f == "4eceb0")
        return a->Actor::mayCalc() ? "1" : "0";
    else
        std::abort();
    return "0";
}

// A kind that may move out of view: 'lvmake k'.
struct KindOutOfView : Actor006F64F4 {
    using Actor006F64F4::Actor006F64F4;
    bool slot38() override { return true; }
};

template <class T>
albw::Actor* construct() {
    constexpr uint32_t size = std::is_same<T, albw::Actor>::value ? 0x320 : std::is_base_of<albw::ActorClip, T>::value ? 0x424 : 0x40C;
    void* const block = sead::allocFromCurrentHeap(size, sizeof(T));
    return block ? new (block) T(gRecord) : nullptr;
}

void setUpEffects(const std::vector<std::string>& w) {
    Effects& e = gEffects;
    std::memset(&e, 0, sizeof e);
    auto* const object = reinterpret_cast<albw::Object70A500*>(e.object);
    auto* const pool = reinterpret_cast<decltype(object->pool48)>(e.pool);
    auto* const list = reinterpret_cast<albw::LinkFiles*>(e.files);
    albw::Object70A500::sInstance = w[0] == "none" ? nullptr : object;
    object->pool48 = w[0] == "bare" ? nullptr : pool;
    pool->files = w[0] == "empty" ? nullptr : list;
    const bool lost = w[0] == "lost";
    list->count = lost ? 2 : std::isdigit(static_cast<unsigned char>(w[0][0])) ? int32_t(number(w[0])) : 0;
    list->files = lost ? nullptr : e.places;
    if (w.size() > 1) {
        gSoundFile.clear();
        for (size_t i = 0; i + 1 < w[2].size(); i += 2)
            gSoundFile.push_back(uint8_t(std::stoul(w[2].substr(i, 2), nullptr, 16)));
        gSoundLinks = std::make_unique<albw::LinkFile>(gSoundFile.data(), uint32_t(gSoundFile.size()));
        e.places[number(w[1])] = gSoundLinks.get();
    }
}

}  // namespace

uint32_t reactionOf(const albw::ActorProfile& p, const albw::ActorReaction* r) { return reactionWord(p, r); }

void shapeImage(const BlockImage::Writer& w, const albw::Shape& shape) {
    const albw::Shape* const s = &shape;
    for (uint32_t i = 0; i < 0x58; i += 4)
        w.u32(i, 0);
    for (uint32_t i = 0; i < 3; ++i) {
        w.f32(4 + 4 * i, s->position[i]);
        w.f32(0x10 + 4 * i, s->from[i]);
        w.f32(0x1C + 4 * i, s->last[i]);
        w.f32(0x34 + 4 * i, s->boxMin[i]);
        w.f32(0x40 + 4 * i, s->boxMax[i]);
    }
    w.u32(0x28, s->flags);
    w.u32(0x2C, s->m2C);
    w.u32(0x30, s->updated);
    w.u32(0x4C, s->m4C);
    w.u32(0x50, s->m50);
    w.u32(0x54, uint16_t(s->type));
    if (dynamic_cast<const albw::PointShape*>(s)) {
        w.u32(0, 0x006F0E90);
    } else if (const auto* p = dynamic_cast<const albw::PlaneShape*>(s)) {
        w.u32(0, 0x006F0E74);
        for (uint32_t i = 0; i < 3; ++i)
            w.f32(0x58 + 4 * i, p->normal[i]);
        w.f32(0x64, p->distance);
    } else if (const auto* b = dynamic_cast<const albw::BallShape*>(s)) {
        w.u32(0, 0x006F0EAC);
        w.f32(0x58, b->half);
    } else if (const auto* t = dynamic_cast<const albw::CylinderShape*>(s)) {
        w.u32(0, 0x006F0F20);
        for (uint32_t i = 0; i < 3; ++i)
            w.f32(0x58 + 4 * i, t->size[i]);
        w.f32(0x64, t->m64);
        w.f32(0x68, t->m68);
    } else if (const auto* x = dynamic_cast<const albw::BoxShape*>(s)) {
        w.u32(0, 0x006F0F90);
        for (uint32_t i = 0; i < 3; ++i)
            w.f32(0x58 + 4 * i, x->size[i]);
        for (uint32_t i = 0; i < 9; ++i)
            w.f32(0x64 + 4 * i, x->matrix[i]);
    } else if (const auto* c = dynamic_cast<const albw::CapsuleShape*>(s)) {
        w.u32(0, 0x006F0ECC);
        for (uint32_t i = 0; i < 6; ++i)
            w.f32(0x58 + 4 * i, c->ends[i / 3][i % 3]);
        w.f32(0x70, c->radius);
    }
}

albw::Actor* madeActor(size_t i) { return gMade.at(i); }
const albw::Placement& lifeRecord() { return gRecord; }
void addMade(albw::Actor* actor) { gMade.push_back(actor); }
void dropMade(albw::Actor* actor) { gMade.erase(std::remove(gMade.begin(), gMade.end(), actor), gMade.end()); }

void alsoImage(void (*write)(BlockImage&)) { gMore.push_back(write); }

std::string lifeState() { return state(); }

void actorsImage(BlockImage& img, const albw::Object00706E20& actors) { world(img, actors, true); }

bool lifeOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    if (text.compare(0, 2, "lv") != 0)
        return false;
    std::istringstream in(text);
    std::string op;
    in >> op;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    auto x = [&](size_t i) { return number(w.at(i)); };
    gLog.clear();
    answer = "-";
    albw::StageObject* const stage = stageMap().stage;
    bool whole = false;
    std::unique_ptr<sead::ScopedCurrentHeapSetter> current;
    if (courseHeap())
        current = std::make_unique<sead::ScopedCurrentHeapSetter>(courseHeap());

    if (op == "lvnew") {
        gOwn = x(0) ? sead::ExpHeap::create(x(0), "TestHeap", courseHeap(), 1, false) : nullptr;
        gMade.clear();
        gSounds.clear();
        gShapes.clear();
        gOwned.clear();
        gColliders.clear();
        gGroups.clear();
        gLeft.clear();
        World::sInstance = nullptr;
        for (int i = 0; i < 2; ++i)
            World::createInstance(gOwn);
        gWorld = World::sInstance;
        answer = hex(a3(gWorld)) + "," + (World::sSingletonDisposer_ ? hex(World::sSingletonDisposer_->objectAddress3ds) : "0");
        whole = true;
    } else if (op == "lvnames") {   // ours are never without
        return true;
    } else if (op == "lvprofs") {
        answer.clear();
        for (uint32_t id = 0; id < albw::kActorIds; ++id)
            answer += (id ? " " : "") + profileBytes(*albw::actorProfile(id));
        return true;
    } else if (op == "lvfile") {
        std::vector<uint8_t> file;
        for (size_t i = 0; i < w.at(1).size(); i += 2)
            file.push_back(uint8_t(number(w[1].substr(i, 2))));
        albw::readActorProfile(*albw::actorProfile(x(0)), albw::ByamlIter(file.data(), uint32_t(file.size())));
        answer = profileBytes(*albw::actorProfile(x(0)));
        return true;
    } else if (op == "lvcalled") {
        const uint32_t i = x(1);
        answer = x(0) == 0 ? albw::dropName(i) : x(0) == 1 ? albw::hitWeaponName(int32_t(i)) : x(0) == 2 ? albw::targetListName(i) : albw::personName(i);
        return true;
    } else if (op == "lvfound") {
        constexpr int32_t (*kFinders[])(const char*) = {albw::findDrop,   albw::findHitWeapon, albw::findTargetList,
                                                        albw::findDamage, albw::findElement,   albw::findPerson};
        answer = hex(uint32_t(kFinders[x(0)](w.at(2).c_str())));
        return true;
    } else if (op == "lvheaps") {
        gWorld->makeHeaps(w.at(0) == "g" ? gOwn : nullptr);
    } else if (op == "lvunits") {
        World::sInstance->smallHeaps = sead::UnitHeap::create(0x1800, x(0), "TestHeap", 4, nullptr, false);
    } else if (op == "lvkind") {
        gWorld->makeKindHeaps(x(0) != 0);
        gGroups.emplace_back(gWorld->placeFlags, a3(gWorld->placeFlags));
        answer.clear();
        const auto& all = stageMap().placeFlags;
        for (int32_t i = 0; i < all.ptrNum; ++i) {
            const auto* const at = reinterpret_cast<const char*>(all.at(i));
            for (const auto& [group, address] : gGroups) {
                const auto place = size_t(at - reinterpret_cast<const char*>(group)) / sizeof(albw::PlaceFlagList);
                if (at >= reinterpret_cast<const char*>(group) && at < reinterpret_cast<const char*>(group + 1))
                    answer += (i ? "," : "") + hex(address + 0xC * uint32_t(place));
            }
        }
    } else if (op == "lvlists") {
        auto& all = stageMap().placeFlags;
        all.ptrNum = 0;
        all.ptrNumMax = int32_t(x(0));
        all.ptrs = reinterpret_cast<decltype(all.ptrs)>(gLists);
        return true;
    } else if (op == "lvdel") {
        const std::string kept = World::sSingletonDisposer_ ? "" : hex(a3(World::sInstance));
        gOwn->destroy();
        answer = (World::sInstance ? kept : "0") + "," + (World::sSingletonDisposer_ ? "1" : "0");
        gWorld = World::sInstance = nullptr;
        gMade.clear();
    } else if (op == "lvgone") {
        if (w.at(0) == "actors")
            World::sInstance = nullptr;
        else if (w[0] == "map")
            albw::Object0070C8E0::sInstance = nullptr;
        else if (w[0] == "disposer")
            World::sSingletonDisposer_ = nullptr;
        else
            albw::ResourceRoot::sInstance = nullptr;
        return true;
    } else if (op == "lvmgr") {
        CollisionMgr::sInstance = nullptr;
        if (x(0)) {
            gMgr = std::make_unique<CollisionMgr>();
            CollisionMgr::sInstance = gMgr.get();
        }
        return true;
    } else if (op == "lvroom") {
        albw::Object00709DF8::sInstance->room.kind = int32_t(x(0));
        albw::Object00709DF8::sInstance->m6A = uint16_t(x(1));
        return true;
    } else if (op == "lvview") {
        auto* const camera = reinterpret_cast<albw::PlayCamera*>(gCamera);
        auto* const view = reinterpret_cast<albw::CameraView*>(gView);
        albw::PlayCamera::sInstance = w.at(0) == "none" ? nullptr : camera;
        camera->view = w[0] == "bare" ? nullptr : view;
        if (w.size() > 1)
            words(w, 0, view->lookAt.view, 12);
        return true;
    } else if (op == "lvfx") {
        setUpEffects(w);
        return true;
    } else if (op == "lvlink") {
        albw::Object0070FB60::sInstance = w.at(0) == "none" ? nullptr : &gLink;
        gLink.m1C = w[0] == "bare" ? nullptr : gLinkPlace;
        if (w.size() > 1) {
            for (uint32_t i = 0; i < 3; ++i)
                gLinkPlace[i] = asFloat(x(i));
        }
        return true;
    } else if (op == "lvgo") {
        gLink.m14 = w.at(0) == "none" ? nullptr : &gLinkState.renew();
        gGo = w[0] == "1";
        gLinkState.host.may = [] {
            log("g0");
            return gGo;
        };
        return true;
    } else if (op == "lvstand") {
        words(w, 1, gStands[x(0)], 3);
        gTargets.at(x(0))->stands = gStands[x(0)];
        return true;
    } else if (op == "lvexit") {
        gRecord.arg0 = uint16_t(x(0));
        gRecord.arg10 = uint16_t(x(1));
        gRecord.arg11 = uint16_t(x(2));
        return true;
    } else if (op == "lvprof") {
        albw::ActorProfile& p = *albw::actorProfile(x(0));
        p.m23 = uint8_t(x(1));
        p.m34 = asFloat(x(2));
        p.reactions[0].m34 = x(3);
        for (size_t i = 0; i < 4; ++i) {
            p.shapes[i] = {0, 1, {1.0f, 1.0f, 1.0f}};
            if (w.at(4 + i) == "-")
                continue;
            const std::vector<std::string> s = split(w[4 + i], ',');
            p.shapes[i].type = int16_t(number(s.at(0)));
            words(s, 1, p.shapes[i].scale, 3);
        }
        return true;
    } else if (op == "lvstage") {
        if (w.at(0) != "-")
            stage->roomCount = int32_t(x(0));
        stage->room = int16_t(std::stoi(w.at(1), nullptr, 16));
        return true;
    } else if (op == "lvbox") {
        albw::StageRoom& r = stage->rooms[x(0)];
        r.number = int32_t(x(1));
        r.entry.arg1 = uint16_t(x(2));
        r.state.current = int8_t(x(3));
        words(w, 4, r.boxMin, 3);
        words(w, 7, r.boxMax, 3);
        return true;
    } else if (op == "lvent") {
        albw::StageEntrance& e = stage->entrances[x(0)];
        e.unique = int16_t(x(1));
        words(w, 2, e.position, 3);
        return true;
    } else if (op == "lvrec") {
        gRecord = clearedRecord();
        gRecord.profile = w.at(0) == "none" ? nullptr : albw::actorProfile(x(0));
        gRecord.type = x(1);
        gRecord.room = int16_t(std::stoi(w.at(2), nullptr, 16));
        gRecord.m2C0 = x(3);
        gRecord.unique = int16_t(x(4));
        gRecord.serial = int16_t(std::stoi(w.at(5), nullptr, 16));
        gRecord.arg4 = uint8_t(x(6));
        gRecord.arg5 = uint8_t(x(7));
        gRecord.arg6 = uint16_t(x(8));
        gRecord.arg7 = uint16_t(x(9));
        words(w, 10, gRecord.position, 3);
        words(w, 13, gRecord.scale, 3);
        words(w, 16, gRecord.angles, 3);
        gRecord.linkCount = uint8_t(w.size() - 19);
        for (size_t i = 19; i < w.size(); ++i)
            gRecord.links[i - 19].v[0] = int16_t(std::stoi(w[i], nullptr, 16));
        return true;
    } else if (op == "lvmake") {
        albw::Actor* const a = w.at(0) == "a"   ? construct<albw::Actor>()
                               : w[0] == "s" ? construct<Actor006F64F4>()
                               : w[0] == "k" ? construct<KindOutOfView>()
                               : w[0] == "c" ? construct<albw::ActorClip>()
                               : w[0] == "l" ? albw::AreaLoad::make(gRecord)
                                             : albw::AreaChangeClip::make(gRecord);
        gMade.push_back(a);
        answer = hex(a3(a));
    } else if (op == "lvspawn") {
        const albw::Actor* const a = World::spawnActor(World::sInstance, gRecord, int32_t(x(0)));
        answer = hex(a ? a->m2CC : 0);
    } else if (op == "lvobjs") {
        const float origin[3] = {};
        albw::StageObject::readLists(stageFile(), stageFileSize(), origin);
        const int32_t n = gWorld->queueCount;
        int32_t kept = 0;
        for (int32_t i = 0; i < n; ++i)
            if (gWorld->queue[i].profile->make)
                gWorld->queue[kept++] = gWorld->queue[i];
        gWorld->queueCount = kept;
        answer = hex(uint32_t(n)) + "," + hex(uint32_t(kept));
    } else if (op == "lvframe") {
        for (uint32_t i = 0; i < x(0); ++i)
            World::frame(World::sInstance);
        gMade.clear();
    } else if (op == "lvshape" || op == "lvloose") {
        albw::Shape* const s = op == "lvshape" ? albw::makeActorShape(*gRecord.profile, gRecord, x(0)) : albw::makeShape(int32_t(x(0)));
        if (s)
            gShapes.push_back(s);
        answer = hex(a3(s));
    } else if (op == "lvupdate") {
        for (uint32_t i = 0; i < x(1); ++i)
            gShapes.at(x(0))->update();
    } else if (op == "lvput") {
        albw::Shape* const s = gShapes.at(x(0));
        words(w, 1, s->position, 3);
        if (auto* const ball = dynamic_cast<albw::BallShape*>(s)) {
            words(w, 4, &ball->half, 1);
        } else if (auto* const cylinder = dynamic_cast<albw::CylinderShape*>(s)) {
            words(w, 4, cylinder->size, 3);
            words(w, 7, &cylinder->m64, 1);
            words(w, 8, &cylinder->m68, 1);
        } else {
            auto& own = dynamic_cast<albw::BoxShape&>(*s);
            words(w, 4, own.size, 3);
            words(w, 7, own.matrix, 9);
        }
        return true;
    } else if (op == "lvcol") {
        auto* const c = albw::game_new<albw::Collider>();
        gColliders.push_back(c);
        albw::Shape* const s = w.at(1) == "none" ? nullptr : gShapes.at(x(1));
        if (x(0)) {
            gOwned.push_back(std::make_unique<Owned>(dynamic_cast<albw::BoxShape&>(*s)));
            c->fileShape = gOwned.back().get();
        } else {
            c->shape = s;
        }
        c->setActor(x(2));
        if (w.at(3) != "-")
            c->room = int16_t(std::stoi(w[3], nullptr, 16));
        c->update();
        if (x(5) != 2)
            (x(5) ? CollisionMgr::addToRoom : CollisionMgr::add)(CollisionMgr::sInstance, *c, x(4));
    } else if (op == "lvcolout") {
        CollisionMgr::remove(*gColliders.at(x(0)));
    } else if (op == "lvcoldrop") {
        gColliders.at(x(0))->~Collider();
        gColliders.erase(gColliders.begin() + long(x(0)));
    } else if (op == "lvcoladd") {
        (x(2) ? CollisionMgr::addToRoom : CollisionMgr::add)(CollisionMgr::sInstance, *gColliders.at(x(0)), x(1));
    } else if (op == "lvhalf") {
        const float half = albw::halfSize(*gRecord.profile, gRecord, x(0), int32_t(x(1)));
        uint32_t bits;
        std::memcpy(&bits, &half, 4);
        answer = hex(bits);
    } else if (op == "lvagain") {
        albw::addPlaceFlags(albw::Object0070C8E0::sInstance, gWorld->placeFlags->lists[x(0)]);
        answer = hex(uint32_t(stageMap().placeFlags.ptrNum));
    } else if (op == "lvreact") {
        answer = hex(reactionWord(*gRecord.profile, albw::actorReaction(*gRecord.profile, x(0))));
    } else if (op == "lvfind") {
        albw::StageEntrance found{};
        answer = albw::findEntrance(albw::Object0070C8E0::sInstance, x(1) ? &found : nullptr, int32_t(x(0))) ? "1" : "0";
    } else if (op == "lvask") {
        albw::CollisionQuery q;
        float push[6] = {}, place[3] = {};
        q.place = place;
        q.number = x(2);
        CollisionMgr& m = *CollisionMgr::sInstance;
        answer = (w.at(0) == "-" ? m.askEverywhere(push, x(1), q) : m.askRoom(stage->rooms[x(0)].m400, push, x(1), q)) ? "1" : "0";
        for (const float v : push) {
            uint32_t bits;
            std::memcpy(&bits, &v, 4);
            answer += "," + hex(bits);
        }
    } else if (op == "lvtable") {
        gWorld->makeTable(int32_t(x(0)));
    } else if (op == "lvtarget") {
        auto t = std::make_unique<Target>();
        t->index = x(0);
        t->number = x(3);
        t->on = uint8_t(x(4));
        t->answer = x(5) != 0;
        t->stops = x(6) != 0;
        words(w, 7, t->add, 6);
        (x(2) & 0x80000000 ? gMgr->targets[x(1)] : stage->rooms[x(2)].m400[x(1)]).pushBack(&t->node);
        gTargets.at(x(0)) = std::move(t);
        return true;
    } else if (op == "lvquery") {
        albw::CollisionQuery q;
        float place[3];
        if (w.at(2) != "none") {
            words(split(w[2], ','), 0, place, 3);
            q.place = place;
        }
        q.first = reinterpret_cast<albw::LineListener*>(uintptr_t(x(5)));
        q.number = x(0);
        q.room = int16_t(std::stoi(w.at(4), nullptr, 16));
        q.shape = w.at(3) == "none" ? nullptr : gShapes.at(x(3));
        answer = CollisionMgr::query(CollisionMgr::sInstance, q, x(1)) ? "1," : "0,";
        if (!q.place)
            answer += "-";
        else
            for (size_t i = 0; i < sizeof place; ++i) {
                char b[4];
                std::snprintf(b, sizeof b, "%02x", reinterpret_cast<const uint8_t*>(place)[i]);
                answer += b;
            }
    } else if (op == "lvsnd") {
        albw::sound::Entry109994& e = *gSounds.at(x(0));
        if (x(1) == 0x14)
            e.part = nullptr;
        else if (x(1) == 0x30)
            e.list28.count = int32_t(x(2));
        else
            (&e.m48)[x(1) - 0x48] = uint8_t(x(2));
        return true;
    } else {   // the rest are of the actor i: of those made alone, or in the table
        albw::Actor* const a = gMade.empty() ? gWorld->begin[x(0)] : gMade.at(x(0));
        auto* const s = dynamic_cast<Actor006F64F4*>(a);
        if (op == "lvset") {
            poke(*a, x(1), x(3));
            return true;
        }
        if (op == "lvsound") {
            for (uint32_t i = 0; i < x(1); ++i) {
                void* const block = sead::allocFromCurrentHeap(0x50, sizeof(albw::sound::Entry109994));
                gSounds.push_back(new (block) albw::sound::Entry109994(sead::Heap::address3ds(block)));
                s->list3F8.pushBack(&gSounds.back()->node20);
            }
        } else if (op == "lvtold") {
            if (x(1))
                gTold.connect(&a->told2E4);
            a->told2E4.connected = true;
        } else if (op == "lvsndat") {
            (x(1) == 0x3F0 ? s->sound3F0 : s->sound3F4) = w.at(2) == "none" ? nullptr : gSounds.at(x(2));
            return true;
        } else if (op == "lvdo" && w.at(1) == "place") {
            words(w, 2, s->m3D0, 3);
            return true;
        } else if (op == "lvdo") {
            answer = act(a, w);
        } else {
            std::abort();
        }
    }
    answer += ";" + gLog;
    blocks = state(whole);
    if (courseHeap())
        heaps.push_back(courseHeap());
    return true;
}

}  // namespace objtest
