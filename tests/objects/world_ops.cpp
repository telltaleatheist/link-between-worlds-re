// Our side of world_read.py's operations, run from startup_cli.cpp.
#include "world_ops.h"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <map>
#include <memory>
#include <new>
#include <sstream>
#include <utility>

#include "block_image.h"
#include "camera_ops.h"
#include "course_ops.h"
#include "crt/arm_float.h"
#include "game/app/app_framework.h"
#include "game/app/engine_singleton.h"
#include "game/app/game_input.h"
#include "game/app/main_singletons.h"
#include "game/app/resource_root.h"
#include "game/app/save_data.h"
#include "game/app/streetpass.h"
#include "game/app/game_threads.h"
#include "game/collision/collision_file.h"
#include "game/collision/collision_mgr.h"
#include "game/common/play_ui.h"
#include "game/common/actors.h"
#include "game/common/camera_area.h"
#include "game/common/layout_holder.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/object_0070a500.h"
#include "game/common/object_0070b800.h"
#include "game/common/object_0070b898.h"
#include "game/common/object_0070bb18.h"
#include "game/common/play_camera.h"
#include "game/common/stage_object.h"
#include "game/common/world_objects.h"
#include "game/common/world_stage.h"
#include "game/common/world_start.h"
#include "game/common/world_step.h"
#include "game/demo/demo.h"
#include "game/effect/effect_holder.h"
#include "game/graphics/model_instance.h"
#include "game/graphics/render_singleton.h"
#include "game/message/msg_mgr.h"
#include "game/message/talk.h"
#include "game/sead/frame_heap.h"
#include "game/sead/task_mgr.h"
#include "life_ops.h"
#include "made_player.h"
#include "play_camera_ops.h"
#include "render_ops.h"
#include "sound_image.h"
#include "stage_ops.h"
#include "tasks_image.h"

namespace objtest {

namespace {

using World = albw::Object00709DF8;
using Events = albw::Object0070B728;
using Map = albw::Object0070C8E0;
using Waits = albw::Object00706CC8;
using Pitch = albw::Object0070ADB0;
using albw::CameraValues;
using Race = albw::Object0070D858;
using albw::CollisionMgr;
using Writer = BlockImage::Writer;

constexpr uint32_t kAt = 0x203C0000, kLinks = kAt + 0x200, kPlayUi = kAt + 0x300, kTargets = kAt + 0x8000;   // world_read.py's

// An object whose constructor needs what the tests do not have: its bytes, cleared.
template <class T>
struct Cleared {
    alignas(T) unsigned char bytes[sizeof(T)];
    T* clear() {
        std::memset(bytes, 0, sizeof bytes);
        return reinterpret_cast<T*>(bytes);
    }
};

struct Scene final : albw::Object00709DF8Part14 {
    void makeScene() override;
};

struct Target final : albw::CollisionTarget {
    explicit Target(uint32_t address3ds) : CollisionTarget(address3ds) {}
    bool touchedBy(float*, albw::CollisionQuery&) override { return false; }
};

int32_t gLeft;   // the answers left
std::string gLog;
Scene gScene;
const sead::TaskBase* gSceneTask;   // the task that stands for it
albw::Object00711010 gLinks;
albw::Object007142C8 gPlayUi;
Race gRace;
bool gRaceEnded;                                       // the race the world has: until then a word of it is the heap's
uint32_t gAnswers[2];                                  // what a race's step and its over answer
// The mini-games' common text, of which the race reads the state alone: zeroed bytes, never constructed.
alignas(albw::CommonText) unsigned char gHoldsAt[sizeof(albw::CommonText)];
albw::CommonText& gHolds = *reinterpret_cast<albw::CommonText*>(gHoldsAt);
const WorldStandIns kOwn = {&gLinks, kLinks, &gPlayUi, kPlayUi};
WorldStandIns gWith = kOwn;
Cleared<albw::Object70BB18> gLight;
Cleared<albw::PlayCamera> gCamera;
Cleared<albw::CameraView> gView;
Cleared<albw::Object70B898> gLayouts;
Cleared<albw::Object70B800> gUi;
Cleared<albw::Object70A500> gObject70A500;
Cleared<albw::Pool40> gPool;
Cleared<albw::LinkFiles> gSet;
albw::LinkFile gAnyFile(nullptr, 0);
albw::LinkFile* gPlaces[16];
std::map<uint32_t, std::array<unsigned char, sizeof(Target)>> gTargetMemory;
std::map<uint32_t, Target*> gTargets;

std::string hex(uint32_t v) {
    char b[12];
    std::snprintf(b, sizeof b, "%x", unsigned(v));
    return b;
}

std::string hexBytes(const void* p, size_t n) {
    std::string out;
    char b[3];
    for (size_t i = 0; i < n; ++i) {
        std::snprintf(b, sizeof b, "%02x", static_cast<const unsigned char*>(p)[i]);
        out += b;
    }
    return out;
}

uint32_t a3(const void* p) { return p ? sead::Heap::address3dsOf(p) : 0; }

void clear(const Writer& w, uint32_t size) {
    const std::vector<uint8_t> zeros(size);
    w.bytes(0, zeros.data(), size);
}

// --- what is not ported, answered ---

void answered(uint32_t at, const std::string& more = "") {
    if (gLeft == 0)
        albw::notPorted(at);
    --gLeft;
    gLog += (gLog.empty() ? "" : " ") + hex(at) + more;
}

// Answered whenever anything is.
void logged(uint32_t at) { gLog += (gLog.empty() ? "" : " ") + hex(at); }

void Scene::makeScene() { logged(0); }

std::string given(const sead::Heap* heap) { return "," + hex(heap ? heap->objectAddress3ds : 0); }
std::string shadows() { return "," + hex(uint32_t(albw::display::ModelInstance::sShadowMode)); }

const albw::WorldParts kAnswers = {
    [] { logged(0x00271494); },
    [](sead::Heap* h) { answered(0x004C6668, given(h)); },
    [](CollisionMgr&) { answered(0x004AB3EC); },
    [](sead::Heap* h) {
        answered(0x005183CC, given(h) + shadows());
        albw::Object00711010::sInstance = gWith.links;
    },
    [](albw::Object00711010* o) { answered(0x005182D0, "," + hex(o == gWith.links ? gWith.linksAt : 0) + shadows()); },
    CameraValues::createInstance,
    [](sead::Heap* h) {
        answered(0x0051AA64, given(h));
        albw::Object007142C8::sInstance = gWith.playUi;
    },
    [](albw::Object007142C8* o) { answered(0x005191F4, "," + hex(o == gWith.playUi ? gWith.playUiAt : 0)); },
    Race::createInstance,
    [](albw::TaskCourse&) { answered(0x0014B0D0); },
    [](albw::TaskCourse&) { answered(0x0014B0C0); },
    [](albw::TaskCourse&) { logged(0x0014B08C); },
    [](albw::Object00711010* o) { answered(0x00518488, "," + hex(o == gWith.links ? gWith.linksAt : 0)); },
    [](CollisionMgr&) { logged(0x004A99E0); },
};

// A race's own functions, answered.
int32_t raceStep(Race& r) {
    logged(Race::kSteps[r.m70 < 9 ? r.m70 : 0]);
    return int32_t(gAnswers[0]);
}
int32_t raceOver(Race& r) {
    logged(Race::kOvers[r.m70 < 9 ? r.m70 : 0]);
    return int32_t(gAnswers[1]);
}
struct RaceEnd final : sead::IDelegate1<int32_t> {
    void invoke(int32_t how) override {
        logged(Race::kEnds[which]);
        gLog += "," + hex(uint32_t(how));
    }
    uint32_t which = 0;
} gRaceEnds[9];

// The answers in place of the stops for as long as it lives.
struct Answering {
    explicit Answering(int32_t left) : was(albw::gWorldParts) {
        gLeft = left;
        gWith = kOwn;
        albw::gWorldParts = kAnswers;
    }
    ~Answering() { albw::gWorldParts = was; }
    albw::WorldParts was;
};

// --- what is compared ---

template <class T>
void member(BlockImage& img, const Writer& w, const sead::TListMember<T>& n, uint32_t owner) {
    sound_image::listNode(img, w, 0, n);
    w.u32(8, owner);
    w.ptr(0xC, n.list ? static_cast<const void*>(&n.list->startEnd) : nullptr, sound_image::kNodes);
}

void room(const Writer& w, const albw::Room& r) {
    w.u8(0, uint8_t(r.kind));
    w.u32(4, uint32_t(r.number));
    w.u16(8, uint16_t(r.m08));
    w.u8(0xA, r.m0A);
}

void image(BlockImage& img, const World& o) {
    const Writer w = img.block(&o);
    clear(w, o.k3dsSize);
    sound_image::disposer(w, 0x006F80F8, o.singletonDisposer);
    w.u32(0x10, a3(o.course));
    w.u32(0x14, o.m14 == &gScene ? a3(gSceneTask) : a3(dynamic_cast<const sead::TaskBase*>(o.m14)));
    const albw::Room* const rooms[] = {&o.room, &o.room24, &o.room30, &o.room3C, &o.next, &o.room54};
    for (uint32_t i = 0; i < 6; ++i)
        room(w.sub(0x18 + 0xC * i), *rooms[i]);
    const uint8_t bytes[] = {o.m60, o.m61, o.m62, o.m63, o.m64, o.m65, o.m66, o.m67};
    w.bytes(0x60, bytes, 8);
    w.u16(0x68, o.m68);
    w.u16(0x6A, o.m6A);
    for (uint32_t i = 0; i < 2; ++i)
        w.u32(0x6C + 4 * i, o.memory[i] ? o.memory[i]->objectAddress3ds : 0);
    w.u32(0x74, o.captureHeap ? o.captureHeap->objectAddress3ds : 0);
    for (uint32_t i = 0; i < 5; ++i)
        w.u32(0x78 + 4 * i, o.m78[i]);
    const Writer l = w.sub(0x98);
    sound_image::disposer(l, 0x006F54BC, o.listener);
    member(img, l.sub(0x10), o.listener.node, l.address());
    w.u32(0xB8, o.listener.handler == &o.listener.delegate ? w.address() + 0xBC : 0);
    w.u32(0xBC, 0x006F7B90);
    w.u32(0xC0, o.listener.delegate.object == &o ? w.address() : 0);
    w.u32(0xC4, o.listener.delegate.method == &World::eventChanged ? 0x004EF2E4 : 0);
    w.u8(0xD0, o.listener.connected);
    w.u32(0xD4, a3(o.mD4));
    room(w.sub(0xD8), o.roomD8);
    w.u32(0xE4, 0x006F5BD0);
    w.u32(0xE8, w.address() + 0xF0);
    w.u32(0xEC, 0x100);
    w.bytes(0xF0, o.nameE4.cstr(), uint32_t(std::strlen(o.nameE4.cstr())));
    w.u32(0x1F0, 0x006F7B9C);
    w.u32(0x1F4, o.archiveMaker.object == &o ? w.address() : 0);
    w.u32(0x1F8, o.archiveMaker.method == &World::makeArchive ? 0x004EF628 : 0);
}

void image(BlockImage& img, const CollisionMgr& o) {
    const Writer w = img.block(&o);
    clear(w, o.k3dsSize);
    sound_image::disposer(w, 0x006F7FF0, o.singletonDisposer);
    for (uint32_t i = 0; i < o.kTargetLists; ++i)
        sound_image::listImpl(img, w, 0x10 + 0xC * i, o.targets[i]);
    for (uint32_t i = 0; i < o.kLayers; ++i)
        sound_image::listImpl(img, w, 0xC4 + 0xC * i, o.everywhere[i]);
    w.u32(0x10C, uint32_t(o.m10C));
    w.u8(0x110, o.m110);
    nameRooms(img);
    sound_image::listNode(img, w, 0x114, o.node114);
    for (uint32_t c = 0; c < o.kCells; ++c)
        for (uint32_t i = 0; i < o.kLayers; ++i)
            sound_image::listImpl(img, w, 0x11C + 0xC * (o.kLayers * c + i), o.cells[c][i]);
    sound_image::listImpl(img, w, 0xBF3C, o.mBF3C);
    w.u32(0xBF48, uint32_t(o.mBF48));
    w.u8(0xBF4C, o.stop);
    w.u8(0xBF4D, o.mBF4D);
}

void image(BlockImage& img, const Target& o, uint32_t at) {
    const Writer w = img.at(at);
    clear(w, 0x64);
    sound_image::disposer(w, 0x006ED898, o);
    w.u32(0x10, o.shape ? 1 : 0);   // none is given here
    w.u32(0x14, o.number);
    w.u16(0x18, o.room);
    w.u32(0x1C, o.listener ? 1 : 0);
    const uint8_t bytes[] = {o.hit.m0, o.hit.m1, uint8_t(o.hit.kind), o.hit.m3};
    w.bytes(0x20, bytes, 4);
    for (uint32_t i = 0; i < 3; ++i)
        w.f32(0x24 + 4 * i, o.hit.way[i]);
    w.u16(0x30, o.hit.m10);
    w.u16(0x32, o.hit.groups);
    w.f32(0x34, o.hit.m14);
    w.f32(0x38, o.m38);
    w.f32(0x3C, o.m3C);
    member(img, w.sub(0x40), o.node, at);
    member(img, w.sub(0x50), o.node50, at);
    w.u8(0x60, o.m60);
    w.u8(0x61, o.on);
}

uint32_t eventAt(const albw::Object0070B728Part44* e);   // world_step_ops.h

void image(BlockImage& img, const Events& o) {
    const Writer w = img.block(&o);
    clear(w, o.k3dsSize);
    sound_image::disposer(w, 0x006F80C8, o.singletonDisposer);
    w.u8(0x10, o.m10);
    sound_image::offsetList(img, w, 0x14, o.queues[0]);
    sound_image::offsetList(img, w, 0x24, o.queues[1]);
    w.u32(0x34, 0x006F54CC);
    for (const sead::ListNode* n = o.changed.slots.front(); n != o.changed.slots.end(); n = n->next)   // those of others than the world
        if (const auto* const slot = static_cast<const sead::TListMember<Events::Event::Slot>*>(n)->data;
            !World::sInstance || slot != &World::sInstance->listener)
            img.name(n, slot->objectAddress3ds + 0x10, sound_image::kNodes);
    sound_image::listImpl(img, w, 0x38, o.changed.slots);
    w.u32(0x44, eventAt(o.m44));
    for (uint32_t i = 0; i < 32; ++i)
        w.u32(0x48 + 4 * i, o.flags[i]);
    const albw::GameInput* const input = albw::GameInput::sInstance;
    w.u32(0xC8, !input ? 0x4D0 : o.mC8 == &input->wrapper(3)->base ? a3(input) + 0x4D0 : 0);
}

// A string's text: empty as the game's constructors leave it, or in a file.
uint32_t textAt(const sead::SafeString& s, uint32_t empty) { return s.str == sead::SafeString::cNullChar ? empty : a3(s.str); }

void text(const Writer& w, uint32_t off, const sead::SafeString& s, uint32_t empty) {
    w.u32(off, 0x006F5988);
    w.u32(off + 4, textAt(s, empty));
}

constexpr uint32_t kEmpty = 0x006C57E0;

void image(BlockImage& img, const Writer& w, const albw::MapKind& k) {
    w.u32(0, uint32_t(k.m00));
    for (uint32_t i = 0; i < 5; ++i)
        w.u16(4 + 2 * i, uint16_t(k.floors[i]));
    w.u32(0x10, k.m10 ? a3(k.rows) + 8 + 0x20 * uint32_t(k.m10 - k.rows) : 0);
    for (uint32_t i = 0; i < k.kMaiamaiNumbers; ++i)
        w.u16(0x1C + 2 * i, uint16_t(k.groups[i]));
    w.u32(0xE8, k.count);
    w.u32(0xEC, k.rows ? a3(k.rows) + 8 : 0);
    for (uint32_t i = 0; i < 20; ++i)
        w.u32(0x11C + 4 * i, k.bits11C[i]);
    if (!k.rows)
        return;
    const Writer all = img.at(a3(k.rows) + 8);
    for (uint32_t i = 0; i < k.count; ++i) {
        const Writer r = all.sub(0x20 * i);
        r.u32(0, k.rows[i].group);
        text(r, 4, k.rows[i].name, kEmpty);
        text(r, 0xC, k.rows[i].description, kEmpty);
        text(r, 0x14, k.rows[i].author, kEmpty);
        r.u32(0x1C, k.rows[i].m1C);
    }
}

void icons(const Writer& w, const Map::IconMap& m) {
    using Node = Map::IconMap::Node;
    const uint32_t nodes = w.address() + 0x14;
    auto at = [&](const Node* n) { return n ? nodes + Node::k3dsSize * uint32_t(n - m.nodes) : 0; };
    w.u32(0, at(m.root));
    w.u32(4, at(m.freeHead));
    w.u32(8, nodes);
    w.u32(0xC, uint32_t(m.count));
    w.u32(0x10, uint32_t(m.most));
    for (int32_t i = 0; i < m.most; ++i) {
        const Node& n = m.nodes[i];
        const Writer y = w.sub(0x14 + Node::k3dsSize * uint32_t(i));
        y.u32(0, n.live ? 0x006F4F70 : at(n.nextFree));
        if (!n.used)
            continue;
        y.u32(4, at(n.left));
        y.u32(8, at(n.right));
        y.u8(0xC, n.red);
        y.u32(0x10, 0x006F5988);
        y.u32(0x14, y.address() + 0x28);
        for (uint32_t k = 0; k < 3; ++k)
            y.f32(0x18 + 4 * k, n.value.v[k]);
        y.u32(0x24, w.address());
        y.bytes(0x28, n.keyBuffer, uint32_t(n.keyLength) + 1);
    }
}

void image(BlockImage& img, const Map& o) {
    const Writer w = img.block(&o);
    clear(w, o.k3dsSize);
    sound_image::disposer(w, 0x006F8010, o.singletonDisposer);
    for (uint32_t i = 0; i < 6; ++i)
        w.f32(0x10 + 4 * i, o.m10[i]);
    w.u32(0x28, o.m28);
    w.u16(0x2C, uint16_t(o.m2C));
    for (uint32_t i = 0; i < 3; ++i)
        w.u16(0x2E + 2 * i, uint16_t(o.m2E[i]));
    w.u32(0x34, a3(o.m34));
    w.u32(0x38, a3(o.stage));
    w.u32(0x3C, a3(o.lastStage));
    w.u32(0x40, o.m40 ? w.address() + 0x44 + 0x16C * uint32_t(o.m40 - o.kinds) : 0);
    for (uint32_t i = 0; i < 0x40; ++i) {
        image(img, w.sub(0x44 + 0x16C * i), o.kinds[i]);
        courseImage(img, w.sub(0x44 + 0x16C * i), o.kinds[i]);
    }
    for (uint32_t i = 0; i < 3; ++i) {
        w.f32(0x5B44 + 4 * i, o.origin[i]);
        w.f32(0x770C + 4 * i, o.keptPlace[i]);
    }
    w.u32(0x5B50, o.stageNumber);
    w.u32(0x5B54, o.m5B54);
    for (uint32_t i = 0; i < 3; ++i)
        text(w, 0x5B58 + 8 * i, o.names[i], kEmpty);
    icons(w.sub(0x5B70), o.icons);
    w.u32(0x7684, o.visited.buffer == o.visitedFloors ? w.address() + 0x7694 : 0);
    w.u32(0x7688, uint32_t(o.visited.most));
    w.u32(0x768C, uint32_t(o.visited.first));
    w.u32(0x7690, uint32_t(o.visited.count));
    for (uint32_t i = 0; i < 2; ++i)
        w.u32(0x7694 + 4 * i, uint32_t(o.visitedFloors[i]));
    w.u32(0x769C, o.stateCount);
    w.u32(0x76A0, a3(o.states));
    if (o.states)
        img.block(o.states).bytes(0, o.states, albw::StageState::k3dsSize * o.stateCount);
    w.u32(0x76AC, uint32_t(o.placeFlags.ptrNum));
    w.u32(0x76B0, uint32_t(o.placeFlags.ptrNumMax));
    w.u32(0x76B4, o.placeFlags.ptrs == o.placeFlagPtrs ? w.address() + 0x76B8 : 0);
    const auto* const actors = albw::Object00706E20::sInstance;
    for (int32_t i = 0; i < o.placeFlags.ptrNum; ++i) {   // each one of the actors' group
        const albw::PlaceFlagList& list = *o.placeFlags.at(i);
        w.u32(0x76B8 + 4 * uint32_t(i), a3(actors->placeFlags) + 0xC * uint32_t(&list - actors->placeFlags->lists));
        if (list.flags)
            img.block(list.flags).bytes(0, list.flags, albw::PlaceFlags::k3dsSize * list.count);
    }
    for (uint32_t i = 0; i < 3; ++i)
        w.u32(0x76F8 + 4 * i, o.m76F8[i]);
    w.u32(0x7704, o.mapHere);
    w.u32(0x7708, o.mapLeft);
    w.u32(0x7718, o.keptAngle);
    w.u32(0x771C, o.keptRoom);
    w.u32(0x7720, uint32_t(o.m7720));
    w.u8(0x7724, uint8_t(o.m7724));
    w.u32(0x7728, a3(o.bch7728));
    w.u32(0x772C, a3(o.bch772C));
    w.u32(0x7730, o.m7730);
    w.u32(0x7734, uint32_t(o.m7734));
    w.u32(0x7738, o.m7738 == o.m773C ? w.address() + 0x773C : 0);
    for (uint32_t i = 0; i < 0x20; ++i) {
        const Writer e = w.sub(0x773C + 0x1C * i);
        const albw::MapEntry1C& m = o.m773C[i];
        e.u32(0, m.m00);
        const float four[] = {m.m04, m.m08, m.m0C, m.m10};
        for (uint32_t k = 0; k < 4; ++k)
            e.f32(4 + 4 * k, four[k]);
        e.u32(0x14, m.m14);
        e.u8(0x18, m.m18);
    }
    const uint8_t end[] = {o.m7ABC, o.placeKept, o.m7ABE, o.m7ABF};
    w.bytes(0x7ABC, end, 4);
}

void image(BlockImage& img, const Waits& o) {
    const Writer w = img.block(&o);
    clear(w, o.k3dsSize);
    sound_image::disposer(w, 0x006EF68C, o.singletonDisposer);
    const uint32_t slots = w.address() + 0x24;
    auto at = [&](const void* p) { return p ? slots + 0x24 * uint32_t(o.entries.slotOf(p)) : 0; };
    w.u32(0x10, uint32_t(o.entries.ptrNum));
    w.u32(0x14, uint32_t(o.entries.ptrNumMax));
    w.u32(0x18, w.address() + 0x4A4);
    w.u32(0x1C, at(o.entries.freeHead));
    w.u32(0x20, o.entries.work == o.entries.slot(0) ? slots : 0);
    for (const void* f = o.entries.freeHead; f;) {
        const void* next;
        std::memcpy(&next, f, sizeof next);
        w.sub(at(f) - w.address()).u32(0, at(next));
        f = next;
    }
    for (int32_t i = 0; i < o.entries.ptrNum; ++i) {
        const Waits::Entry* const e = o.entries.at(i);
        w.u32(0x4A4 + 4 * uint32_t(i), at(e));
        w.sub(at(e) - w.address()).u32(0x1C, uint32_t(e->ending));
        w.sub(at(e) - w.address()).u32(0x20, uint32_t(e->waiting));
    }
    w.u32(0x524, uint32_t(o.ending.ptrNum));
    w.u32(0x528, uint32_t(o.ending.ptrNumMax));
    w.u32(0x52C, o.ending.ptrs == o.endingPtrs ? w.address() + 0x530 : 0);
    for (int32_t i = 0; i < o.ending.ptrNum; ++i)
        w.u32(0x530 + 4 * uint32_t(i), at(o.ending.at(i)));
}

void image(BlockImage& img, const Pitch& o) {
    const Writer w = img.block(&o);
    sound_image::disposer(w, 0x006EBEE0, o.own);
    sound_image::disposer(w.sub(0x10), 0x006F80B8, o.singletonDisposer);
    w.f32(0x20, o.pitch);
}

void row(const Writer& w, const albw::CameraRow& r) {
    const float floats[] = {r.pitch, r.m04, r.m08, r.m0C, r.m10, r.m14, r.distance, r.m1C, r.fov};
    for (uint32_t i = 0; i < 9; ++i)
        w.f32(4 * i, floats[i]);
    const uint8_t bytes[] = {r.steady, r.m25, uint8_t(r.m26), r.m27};
    w.bytes(0x24, bytes, 4);
}

void image(BlockImage& img, const CameraValues& o) {
    const Writer w = img.block(&o);
    clear(w, o.k3dsSize);
    sound_image::disposer(w, 0x006EF7CC, o.singletonDisposer);
    row(w.sub(0x10), o.now);
    row(w.sub(0x538), o.flatOwn);
    row(w.sub(0x560), o.flat);
    row(w.sub(0x588), o.flatField);
    for (uint32_t i = 0; i < 0x40; ++i)
        sound_image::objArray(img, w.sub(0x38 + 0x14 * i), o.rows[i], row);
}

void image(BlockImage& img, const Race& o) {
    const Writer w = img.block(&o);
    clear(w, o.k3dsSize);
    sound_image::disposer(w, 0x006EF61C, o.singletonDisposer);
    w.bytes(0x10, o.m10, sizeof o.m10);
    w.u8(0x70, o.m70);
    const struct { uint32_t at, vtable; const uint32_t* methods; } lists[] = {
        {0x74, 0x006F7660, o.kBegins}, {0x104, 0x006F7D34, o.kSteps}, {0x194, 0x006F7D34, o.kOvers}, {0x224, 0x006F7AD0, o.kEnds}};
    for (const auto& l : lists)
        for (uint32_t i = 0; i < 9; ++i) {
            const uint32_t d[] = {l.vtable, w.address(), l.methods[i]};
            for (uint32_t k = 0; k < 3; ++k)
                w.u32(l.at + 0x10 * i + 4 * k, d[k]);
        }
    const uint64_t most = uint64_t(o.m2C0);
    const uint32_t words[] = {o.m2B4, o.m2B8, 0, uint32_t(most), uint32_t(most >> 32), o.m2C8, o.m2CC, o.m2D0};
    for (uint32_t i = 0; i < 8; ++i)
        w.u32(0x2B4 + 4 * i, words[i]);
    w.u8(0x2D4, o.m2D4);
    w.u32(0x2D8, o.m2D8);
    if (gRaceEnded)
        w.u32(0x2DC, uint32_t(o.m2DC));
    const uint8_t bytes[] = {o.m2E0, o.m2E1, o.m2E2, o.m2E3, o.m2E4};
    w.bytes(0x2E0, bytes, 5);
    w.u16(0x2E6, o.m2E6);
    w.u16(0x2E8, o.m2E8);
    const uint8_t more[] = {o.m2EA, o.m2EB, o.m2EC, 0, o.m2EE};
    w.bytes(0x2EA, more, 5);
    w.u32(0x2F0, o.m2F0);
    w.u8(0x2F4, o.m2F4);
    w.u8(0x2F5, o.m2F5);
}

// --- each of the eight, by its name ---

template <class T>
bool is(const std::string&);
template <> bool is<World>(const std::string& n) { return n == "world"; }
template <> bool is<CollisionMgr>(const std::string& n) { return n == "mgr"; }
template <> bool is<Events>(const std::string& n) { return n == "events"; }
template <> bool is<Map>(const std::string& n) { return n == "map"; }
template <> bool is<Waits>(const std::string& n) { return n == "waits"; }
template <> bool is<Pitch>(const std::string& n) { return n == "pitch"; }
template <> bool is<CameraValues>(const std::string& n) { return n == "camera"; }
template <> bool is<Race>(const std::string& n) { return n == "race"; }

// `f` with a null pointer to each class of the name (every one for none), in world_read.py's order.
template <class F>
void each(const std::string& name, F f) {
    auto one = [&](auto* p) {
        if (name.empty() || is<std::remove_pointer_t<decltype(p)>>(name))
            f(p);
    };
    one(static_cast<World*>(nullptr));
    one(static_cast<CollisionMgr*>(nullptr));
    one(static_cast<Events*>(nullptr));
    one(static_cast<Map*>(nullptr));
    one(static_cast<Waits*>(nullptr));
    one(static_cast<Pitch*>(nullptr));
    one(static_cast<CameraValues*>(nullptr));
    one(static_cast<Race*>(nullptr));
}
#define EACH(name) each(name, [&](auto* p) { using T = std::remove_pointer_t<decltype(p)>;

template <class T>
sead::SingletonDisposer<T>*& disposerOf() { return T::sSingletonDisposer_; }

template <class T>
sead::SingletonDisposer<T>* another() { return reinterpret_cast<sead::SingletonDisposer<T>*>(uintptr_t(0x55)); }

template <class T>
std::string pointers() {
    const auto* const d = T::sSingletonDisposer_;
    return hex(a3(T::sInstance)) + "," + hex(!d ? 0 : d == another<T>() ? 0x55 : d->objectAddress3ds);
}

void pieces(BlockImage& img, const std::string& name) {
    EACH(name)
        if (T::sInstance)
            image(img, *T::sInstance);
    });
    for (const auto& [k, t] : gTargets)
        image(img, *t, kTargets + 0x80 * k);
}

std::string print(BlockImage& img) {
    std::ostringstream out;
    img.print(out);
    return out.str();
}

std::string squares() {
    std::string out;
    for (const auto& row : albw::gMapSquares)
        for (int8_t s : row)
            out += (out.empty() ? "" : ",") + hex(albw::gMapSquaresMade ? uint8_t(s) : 0xFF);
    return out;
}

// Everything of the world that is there, wherever it was made.
void whole(const sead::TaskMgr& mgr, std::string& blocks) {
    const auto& course = static_cast<const albw::TaskCourse&>(*World::sInstance->course);
    BlockImage img;
    pieces(img, "");
    for (uint32_t i = 0; i < 6; ++i) {   // what the new task's place in its list may point at
        const sead::ListImpl& list = mgr.lists[i];
        const uint32_t at = mgr.address3ds_ + 0x2C + 0xC * i;
        img.name(&list, at);
        if (static_cast<const void*>(&list.startEnd) != &list)
            img.name(&list.startEnd, at);
        for (const sead::ListNode* n = list.front(); n && n != list.end(); n = n->next)
            if (const auto* const t = static_cast<const sead::TListMember<sead::TaskBase>*>(n)->data; t != &course && t != course.stage)
                img.name(n, a3(t) + 0x34);
    }
    clear(img.block(&course), 0xC0);
    writeSceneTask(img, course, 0x006C7C44, 0x006A48C4).u32(0xBC, a3(course.stage));
    if (course.stage) {   // with the base's slots, as world_kind_read.py makes it, or its own
        clear(img.block(course.stage), 0xBC);
        writeSceneTask(img, static_cast<const sead::Task48D088&>(*course.stage),
                       dynamic_cast<const albw::TaskStage*>(course.stage) ? 0x006EF524 : 0x006F52FC, 0x006A4C28);
    }
    actorsImage(img, *albw::Object00706E20::sInstance);
    cameraAreasImage(img);
    playCameraImage(img);
    blocks = print(img);
}

void start(const albw::AppFramework* framework, int32_t answers, std::string& answer, std::string& blocks,
           std::vector<const sead::Heap*>& heaps) {
    sead::TaskMgr& mgr = *framework->taskMgr;
    gSceneTask = renderTask();
    EACH("")
        T::sInstance = nullptr;
        T::sSingletonDisposer_ = nullptr;
    });
    albw::Object00706E20::sInstance = nullptr;
    albw::PlayCamera::sInstance = nullptr;
    albw::CameraAreas::sInstance = nullptr;
    albw::Object00711010::sInstance = nullptr;
    albw::Object007142C8::sInstance = nullptr;
    {
        Answering answering(answers);
        sead::ScopedCurrentHeapSetter current(courseHeap());
        World::createInstance(nullptr);
        World::sInstance->make(mgr, *renderTask(), gScene);
    }
    whole(mgr, blocks);
    answer = hex(uint32_t(albw::display::ModelInstance::sShadowMode)) + "," + squares() + ";" + gLog;
    heaps = {courseHeap(), World::sInstance->course->made.heaps[0]};
}

std::string archives() {
    const auto& o = *reinterpret_cast<const albw::Object70B898*>(gLayouts.bytes);
    uint32_t there = 0, entries = 0;
    for (uint32_t i = 0; i < 0x11; ++i) {
        there |= uint32_t(o.archives[i] != nullptr) << i;
        entries |= uint32_t(o.ring.entries[i] != nullptr) << i;
    }
    uint32_t words[20] = {uint32_t(o.ring.ringSize), uint32_t(o.ring.ringHead), uint32_t(o.ring.ringCount)};
    std::memcpy(words + 3, o.ring.ring, 4 * 0x11);
    return hex(there) + "," + hex(entries) + "," + hexBytes(words, sizeof words) + "," +
           hex(reinterpret_cast<const albw::Object70B800*>(gUi.bytes)->m1848 ? 1 : 0);
}

#include "world_step_ops.h"

}  // namespace

void wholeWorld(const albw::AppFramework* framework, std::string& answer, std::string& blocks) {
    whole(*framework->taskMgr, blocks);
    answer = hex(uint32_t(albw::display::ModelInstance::sShadowMode)) + "," + squares();
}

void answerWorld(const WorldStandIns& with) {
    gWith = with;
    gLeft = INT32_MAX;
    gLog.clear();
    albw::gWorldParts = kAnswers;
}

std::string takeWorldLog() { return std::exchange(gLog, ""); }

bool worldOp(const std::string& op_, const albw::AppFramework* framework, std::string& answer, std::string& blocks,
             std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(op_);
    std::string op;
    in >> op;
    if (op.compare(0, 2, "wo") != 0)
        return false;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    const std::string first = w.empty() ? "" : w[0];
    gLog.clear();
    answer = "-";
    auto shown = [&](const std::string& name) {
        BlockImage img;
        pieces(img, name);
        blocks = print(img);
        answer += ";" + gLog;
        heaps.push_back(courseHeap());
    };

    if (worldStepOp(op, w, answer, blocks, heaps))
        return true;
    if (op == "womake") {
        gRaceEnded = false;
        Answering answering(0x100);
        EACH(first)
            T::sInstance = nullptr;
            T::sSingletonDisposer_ = another<T>();
            sead::ScopedCurrentHeapSetter current(courseHeap());
            for (int i = 0; i < 2; ++i)
                T::createInstance(w.size() > 1 ? nullptr : courseHeap());
            answer = pointers<T>();
        });
        shown(first);
    } else if (op == "worace") {
        Race& r = *Race::sInstance;
        r.m70 = uint8_t(x(0));
        r.m2C0 = int64_t(uint64_t(x(2)) << 32 | x(1));
        r.m2C8 = x(3);
        r.m2B4 = x(4);
        gHolds.state = int8_t(w.at(5) == "1");
        gHolds.next = int8_t(w.at(5) == "2");
        gPlayUi.m110 = w[5] == "bare" ? nullptr : &gHolds;
        albw::Object007142C8::sInstance = w[5] == "none" ? nullptr : &gPlayUi;
        for (uint32_t i = 0; i < 9; ++i) {
            r.steps[i] = w.at(6) == "-" ? nullptr : raceStep;
            r.overs[i] = w.at(7) == "-" ? nullptr : raceOver;
            gRaceEnds[i].which = i;
            r.ends[i] = w.at(8) == "-" ? nullptr : &gRaceEnds[i];
        }
        gAnswers[0] = w[6] == "-" ? 0 : x(6);
        gAnswers[1] = w[7] == "-" ? 0 : x(7);
    } else if (op == "worstep") {
        const uint8_t on = Race::sInstance ? Race::sInstance->m70 : 9;
        Race::step(first == "x" ? nullptr : Race::sInstance);
        gRaceEnded = gRaceEnded || on != Race::sInstance->m70;
        shown("race");
    } else if (op == "wostart") {
        start(framework, int32_t(x(0)), answer, blocks, heaps);
    } else if (op == "wowhole") {
        wholeWorld(framework, answer, blocks);
        heaps = {World::sInstance->course->made.heaps[0]};
    } else if (op == "woleave") {
        Answering answering(int32_t(x(0)));
        albw::Object70BB18::sInstance = gLight.clear();
        std::memset(static_cast<void*>(gRace.m10), 0x11, sizeof gRace.m10);
        gRace.m2B4 = 0x11111111;
        albw::Object0070D858::sInstance = &gRace;
        for (size_t i = 1; i < w.size(); ++i) {
            if (w[i] == "engine")
                albw::EngineSingleton::sInstance = nullptr;
            else if (w[i] == "light")
                albw::Object70BB18::sInstance = nullptr;
            else if (w[i] == "race")
                albw::Object0070D858::sInstance = nullptr;
            else if (w[i] == "layouts")
                albw::Object70B898::sInstance = nullptr;
            else
                std::abort();
        }
        World::sInstance->leave();
        answer = gLog + ";" + hex(albw::Object70BB18::sInstance->mFA7) + ";" + hexBytes(gRace.m10, sizeof gRace.m10) +
                 hexBytes(&gRace.m2B4, 4);
    } else if (op == "wodel") {
        Answering answering(0);
        courseHeap()->destroy();
        answer.clear();
        EACH("")
            answer += (answer.empty() ? "" : " ") + pointers<T>();
        });
        answer += ";" + gLog + ";" + hex(a3(albw::Object00706E20::sInstance)) + "," + hex(a3(albw::PlayCamera::sInstance)) + "," +
                  hex(a3(albw::CameraAreas::sInstance));
    } else if (op == "wodrop") {
        Answering answering(0);
        EACH(first)
            auto* const d = &T::sInstance->singletonDisposer;
            if (w.size() > 1)
                T::sSingletonDisposer_ = another<T>();
            d->~SingletonDisposer();
            answer = pointers<T>() + ";" + gLog;
        });
        heaps.push_back(courseHeap());
    } else if (op == "wogone") {
        if (first == "engine")
            albw::EngineSingleton::sInstance = nullptr;
        else if (first == "save")
            albw::SaveData::sInstance = nullptr;
        else if (first == "root")
            albw::ResourceRoot::sInstance = nullptr;
        else if (first == "busy")
            albw::Singleton00712588::sInstance = nullptr;
        else if (first == "input")
            albw::GameInput::sInstance = nullptr;
        else
            std::abort();
    } else if (op == "woengine") {
        albw::EngineSingleton::sInstance->m25 = uint8_t(x(0));
    } else if (op == "wolisten") {
        World::Listener& slot = World::sInstance->listener;
        Events::listen(first == "x" ? nullptr : Events::sInstance, slot);
        BlockImage img;
        image(img, *World::sInstance);
        image(img, *Events::sInstance);
        blocks = print(img);
        answer += ";";
        heaps.push_back(courseHeap());
    } else if (op == "womark") {
        World::Listener& slot = World::sInstance->listener;
        if (first == "l")
            slot.connected = false;
        else if (first == "c")
            slot.connected = true;
        else
            slot.node.list = nullptr;
    } else if (op == "wofactory") {
        sead::TaskBase::MakeArg make;
        make.heaps[0] = courseHeap();
        const sead::TaskFactoryArg arg{&make, framework->taskMgr, reinterpret_cast<const void*>(uintptr_t(0x1234))};
        sead::ScopedCurrentHeapSetter current(courseHeap());
        const auto* const made = static_cast<const albw::TaskCourse*>(albw::createTaskCourse(const_cast<sead::TaskFactoryArg*>(&arg)));
        BlockImage img;
        if (made) {
            clear(img.block(made), 0xC0);
            writeSceneTask(img, *made, 0x006C7C44, 0x006A48C4).u32(0xBC, a3(made->stage));
        }
        answer = hex(a3(made)) + ";";
        blocks = print(img);
        heaps.push_back(courseHeap());
    } else if (op == "wowalk") {
        albw::Room r;
        if (first != "none") {
            r.kind = int8_t(x(0));
            r.number = int32_t(x(1));
        }
        answer = World::walkedBetween(first == "none" ? nullptr : &r) ? "1" : "0";
    } else if (op == "wosquares") {
        if (w.empty())
            answer = squares();
        else
            albw::gMapSquaresMade = false;
    } else if (op == "wowait") {
        Waits& o = *Waits::sInstance;
        if (first == "add") {
            void* const free = o.entries.freeHead;
            o.entries.freeHead = o.entries.freeHead->next;
            auto* const e = new (free) Waits::Entry();
            e->ending = int32_t(x(1));
            e->waiting = int32_t(x(2));
            o.entries.pushBack(e);
        } else if (first == "again") {
            o.ending.pushBack(o.entries.at(int32_t(x(1))));
        } else if (first == "lose") {
            o.entries.erase(int32_t(x(1)), 1);
        } else {
            o.step();
        }
        shown("waits");
    } else if (op == "wopitch") {
        albw::PlayCamera* const c = gCamera.clear();
        albw::PlayCamera::sInstance = first == "none" ? nullptr : c;
        if (first != "none" && first != "bare") {
            c->view = gView.clear();
            c->view->pitch = x(0);
        }
        Pitch::sInstance->step();
        answer = hex(albw_f32_bits(Pitch::sInstance->pitch));
    } else if (op == "wotarget") {
        const uint32_t k = x(1);
        CollisionMgr& mgr = *CollisionMgr::sInstance;
        if (first == "new") {
            sead::ScopedCurrentHeapSetter current(courseHeap());
            gTargets[k] = new (gTargetMemory[k].data()) Target(kTargets + 0x80 * k);
        } else if (first == "drop") {
            gTargets.at(k)->~Target();
            gTargets.erase(k);
        } else if (first == "put") {
            mgr.addTarget(*gTargets.at(k), x(2));
        } else {
            mgr.mBF3C.pushBackMember(&gTargets.at(k)->node50);
        }
        shown("mgr");
    } else if (op == "woarch") {
        albw::Object70B898* const o = gLayouts.clear();
        albw::Object70B898::sInstance = first == "none" ? nullptr : o;
        if (first == "none")
            return true;
        auto* const archive = reinterpret_cast<sead::NamedResource*>(gUi.bytes);   // any that is there
        for (uint32_t i = 0; i < 0x11; ++i)
            o->archives[i] = o->ring.entries[i] = x(0) >> i & 1 ? archive : nullptr;
        o->ring.ringBuffer = o->ring.ring;
        o->ring.ringSize = 0x11;
        o->ring.ringHead = int32_t(x(1));
        o->ring.ringCount = int32_t(x(2));
        for (uint32_t i = 0; i < x(2); ++i)
            o->ring.ring[(x(1) + i) % 0x11] = int32_t(x(3 + i));
    } else if (op == "wodroparch") {
        albw::Object70B898::dropArchive(albw::Object70B898::sInstance, x(0));
        answer = archives();
    } else if (op == "woicon") {
        albw::Object70B800* const ui = gUi.clear();
        ui->m1848 = x(0) ? reinterpret_cast<albw::LoadIconNode*>(gLayouts.bytes) : nullptr;
        albw::Object70B800::dropLoadIcon(ui);
        answer = archives();
    } else if (op == "wowords" || op == "woword") {
        const size_t from = op == "woword" ? 1 : 0;
        const std::string how = w.size() > from ? w[from] : "";
        const bool numbers = how != "none" && how != "pool" && how != "words";
        std::vector<uint32_t> words;   // each stands for a file there
        for (size_t i = from; numbers && i < w.size(); ++i)
            words.push_back(x(i));
        const int32_t n = int32_t(words.size());
        words.push_back(0x77);
        for (size_t i = 0; i < words.size(); ++i)
            gPlaces[i] = words[i] ? &gAnyFile : nullptr;
        albw::LinkFiles* const set = gSet.clear();
        set->count = n;
        set->files = gPlaces;
        albw::Object70A500* const o = gObject70A500.clear();
        albw::Pool40* const pool = gPool.clear();
        o->pool40 = how == "pool" ? nullptr : pool;
        pool->files = how == "words" ? nullptr : set;
        if (op == "wowords")
            albw::Object70A500::leave(how == "none" ? nullptr : o);
        else
            set->clear(int32_t(x(0)));
        for (size_t i = 0; i < words.size(); ++i)
            words[i] = gPlaces[i] ? words[i] : 0;
        answer = hexBytes(words.data(), 4 * words.size());
    } else {
        return false;
    }
    return true;
}

}  // namespace objtest
