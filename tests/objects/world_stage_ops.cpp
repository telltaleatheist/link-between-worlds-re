// Our side of world_stage_read.py's operation, run from startup_cli.cpp.
#include "world_stage_ops.h"

#include <algorithm>
#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <sstream>

#include "game/actor/actor_profile.h"
#include "game/app/app_framework.h"
#include "game/app/engine_singleton.h"
#include "game/app/game_threads.h"
#include "game/app/main_singletons.h"
#include "game/app/resource_root.h"
#include "game/app/save_data.h"
#include "game/app/streetpass.h"
#include "game/collision/file_tree.h"
#include "game/common/actors.h"
#include "game/common/camera_area.h"
#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070a500.h"
#include "game/common/object_00709df8.h"
#include "game/common/play_camera.h"
#include "game/common/world_kind.h"
#include "game/common/world_objects.h"
#include "game/common/world_stage.h"
#include "game/common/world_start.h"
#include "game/demo/demo.h"
#include "game/effect/effect_holder.h"
#include "game/effect/effect_system.h"
#include "game/graphics/asset_singleton.h"
#include "game/graphics/render_singleton.h"
#include "game/graphics/shadow_shapes.h"
#include "game/sead/exp_heap.h"
#include "game/sead/task_mgr.h"
#include "game/sound/sound_system.h"
#include "quiet_actor.h"
#include "world_kind_ops.h"

namespace objtest {

namespace {

using World = albw::Object00709DF8;
using Map = albw::Object0070C8E0;
using Actors = albw::Object00706E20;

int32_t gLeft;   // the answers left
alignas(16) unsigned char gDummy[0x40];
alignas(16) unsigned char gPlay[sizeof(albw::StreetPassMgr)], gDemo[sizeof(albw::Demo)];
albw::PoolCounters gCounters;
struct Held final : albw::PoolCounters::Told {
    void added(albw::PoolCounters::Counter&) override {}
} gHeld;

template <class T>
T* dummy() {
    return reinterpret_cast<T*>(gDummy);
}

std::string hex(uint32_t v) {
    char b[12];
    std::snprintf(b, sizeof b, "%x", unsigned(v));
    return b;
}
std::string list(std::initializer_list<uint32_t> v) {
    std::string out;
    for (uint32_t x : v)
        out += (out.empty() ? "" : ",") + hex(x);
    return out;
}
uint32_t bits(float f) {
    uint32_t u;
    std::memcpy(&u, &f, sizeof u);
    return u;
}
uint32_t at(const sead::Heap* h) { return h ? h->objectAddress3ds : 0; }

uint32_t crc(const void* p, size_t n, uint32_t from = 0) {
    uint32_t c = ~from;
    for (size_t i = 0; i < n; ++i) {
        c ^= static_cast<const uint8_t*>(p)[i];
        for (int k = 0; k < 8; ++k)
            c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0);
    }
    return ~c;
}

uint32_t flagsOf(const Map& m) {
    uint32_t c = 0;
    for (int32_t i = 0; i < m.placeFlags.size(); ++i)
        if (const albw::PlaceFlagList* const l = m.placeFlags.at(i); l && l->flags)
            c = crc(l->flags, albw::PlaceFlags::k3dsSize * l->count, c);
    return c;
}

// How what these functions write stands, in the order world_stage_read.py's _now has it.
std::string now() {
    std::string out = "(" + list({at(sead::HeapMgr::getCurrentHeap()), albw::gFissures});
    const auto add = [&](const auto* p, auto f) { out += ";" + (p ? f(*p) : std::string("-")); };
    add(World::sInstance, [](const World& o) {
        return list({o.m60, o.m61, o.m65, o.m66, uint8_t(o.room.kind), uint8_t(o.next.kind), uint8_t(o.roomD8.kind), uint32_t(o.room.number),
                     uint32_t(o.next.number), o.m78[2], o.m6A, at(o.memory[0]), at(o.memory[1]), o.mD4 != nullptr});
    });
    add(albw::ResourceRoot::sInstance, [](const albw::ResourceRoot& o) {
        return list({o.m1FA0, uint32_t(o.current), at(o.currentHeap), o.records[4] ? sead::Heap::address3dsOf(o.records[4]) : 0});
    });
    add(albw::display::AssetSingleton::sInstance, [](const auto& o) { return list({uint32_t(o.m7CB4), uint32_t(o.poolCount)}); });
    add(Actors::sInstance, [](const Actors& o) {
        return list({uint32_t(o.queueFirst), uint32_t(o.queueCount), uint32_t(o.fresh.count), uint32_t(o.gone.count), uint32_t(o.living.count),
                     o.stageShared ? sead::Heap::address3dsOf(o.stageShared) : 0, o.firstFree, uint32_t(o.end - o.begin)});
    });
    add(albw::CameraAreas::sInstance, [](const albw::CameraAreas& o) { return hex(uint32_t(o.slots.ptrNum)); });
    static_assert(sizeof(albw::CameraRow) == 40);
    add(albw::CameraValues::sInstance, [](const albw::CameraValues& o) { return hex(crc(&o.now, sizeof o.now)); });
    add(albw::PlayCamera::sInstance,
        [](const albw::PlayCamera& o) { return list({bits(o.distanceMore), bits(o.m84), o.m88, o.mE1, o.mE2}); });
    add(albw::Object0070ADB0::sInstance, [](const auto& o) { return hex(bits(o.pitch)); });
    add(albw::Object70A500::sInstance,
        [](const auto& o) { return list({o.m298, o.pool40 && o.pool40->counters && o.pool40->counters->held}); });
    add(sead::TaskRender::sInstance, [](const auto& o) { return hex(o.m211); });
    add(albw::display::ShadowShapes::sInstance, [](const auto& o) {
        uint32_t there = uint32_t(o.coneF != nullptr) << 8 | uint32_t(o.coneB != nullptr) << 9;
        for (uint32_t i = 0; i < 8; ++i)
            there |= uint32_t(o.shapes[i] != nullptr) << i;
        return list({o.m151, there});
    });
    add(albw::EngineSingleton::sInstance, [](const albw::EngineSingleton& o) {
        return list({o.m24, o.m25, o.m1C ? uint32_t(static_cast<const albw::AppFramework*>(o.m1C)->m168) : ~0u});
    });
    add(Map::sInstance, [](const Map& o) { return list({o.stage != nullptr, o.bch7728 != nullptr, o.bch772C != nullptr, flagsOf(o)}); });
    add(albw::Object00706CC8::sInstance, [](const auto& o) { return list({uint32_t(o.entries.ptrNum), uint32_t(o.ending.ptrNum)}); });
    add(albw::display::RenderSingleton::sInstance, [](const auto& o) { return hex(uint32_t(o.poolB.array.ptrNum)); });
    add(albw::Object0070B728::sInstance, [](const auto& o) { return list({uint32_t(o.queues[0].count), uint32_t(o.queues[1].count)}); });
    add(albw::effect::EffectHolder::sInstance, [](const auto& o) { return hex(o.system ? uint32_t(o.system->m474) : 0); });
    add(albw::Singleton007125B0::sInstance, [](const auto& o) { return hex(uint32_t(o.list20.count)); });
    add(albw::Singleton00712588::sInstance, [](const auto& o) { return hex(o.m14[2]); });
    uint32_t files[2] = {};
    for (uint32_t id = 0; id < albw::kActorIds; ++id)
        if (const albw::ActorProfile* const p = albw::actorProfile(id))
            for (const sead::LoadedResource* m : p->models)
                files[albw::gameTables().actorGroups[id] == 1] += m != nullptr;
    return out + ";" + list({files[0], files[1]}) + ")";
}

// --- what is answered ---

void answered(uint32_t pc, std::initializer_list<uint32_t> args) {
    if (gLeft == 0)
        albw::notPorted(pc);
    --gLeft;
    noteKind(hex(pc) + "," + list(args) + now());
}

// The same for one that is ported: with no answers left it runs. True when it was answered.
bool answeredPorted(uint32_t pc, std::initializer_list<uint32_t> args) {
    if (gLeft == 0)
        return false;
    answered(pc, args);
    return true;
}

albw::ArrivalParts gOwn;   // the game's own
template <class T>
uint32_t is(const T* o) {
    return o == T::sInstance;
}

const albw::ArrivalParts kAnswers = {
    [](albw::Object00711010* o) {
        if (!answeredPorted(0x001DCD9C, {is(o)}))
            gOwn.makeLinkModels(o);
    },
    [](albw::StreetPassMgr* o) { answered(0x004C65B8, {o == albw::StreetPassMgr::sPlay}); },
    [](Map* o) {
        if (!answeredPorted(0x004ABA98, {is(o)}))
            gOwn.makePlace(o);
    },
    [](albw::Object00711010* o, const float place[3], uint32_t way) {
        if (!answeredPorted(0x001DB8D8, {is(o), place == Map::sInstance->m10, way}))
            gOwn.putLink(o, place, way);
    },
    [](albw::StreetPassMgr* o) { answered(0x004C6838, {o == albw::StreetPassMgr::sPlay}); },
    [] { answered(0x004B1A6C, {0}); },
    [](albw::Demo* o) { answered(0x004B0A0C, {is(o)}); },
    [](albw::Object007142C8* o) { answered(0x00519594, {is(o)}); },
    [](albw::SaveData* o) { answered(0x004C40E8, {is(o)}); },
    [](const albw::Room& r) {
        if (!answeredPorted(0x004E9C00, {1, uint8_t(r.kind), uint32_t(r.number)}))
            gOwn.makeSound(r);
    },
    [] {
        if (!answeredPorted(0x004E9584, {1}))
            gOwn.enterSound();
    },
    [](albw::StreetPassMgr* o) { answered(0x004C77C8, {o == albw::StreetPassMgr::sPlay}); },
    [] {
        if (!answeredPorted(0x004EC784, {1}))
            gOwn.dropSound();
    },
    [](albw::Object007142C8* o) { answered(0x0051C900, {is(o)}); },
    [](albw::Demo* o) { answered(0x00122DC0, {is(o)}); },
    [](albw::GameThread* t) {
        const albw::EngineSingleton& e = *albw::EngineSingleton::sInstance;
        const albw::GameThread* const threads[] = {e.backgroundLoad, e.save, e.gameCoin};
        uint32_t i = 0;
        while (i < 3 && threads[i] != t)
            ++i;
        answered(0x0025D4F4, {i});
    },
};

// --- the actors ---

struct StageActor final : QuietActor<> {
    explicit StageActor(uint32_t place_) : place(place_) {}
    ~StageActor() override { noteKind("d" + hex(place) + now()); }
    void goAway(int32_t how, uint32_t number) override { noteKind("g" + list({place, uint32_t(how), number})); }
    uint32_t place;
};
uint32_t gMade;

void addActor(bool living, bool gone, sead::Heap* heap) {
    Actors& actors = *Actors::sInstance;
    const uint32_t i = gMade++;
    StageActor& a = *::new StageActor(i);   // told of its end by its list
    {
        sead::ScopedCurrentHeapSetter current(heap);
        a.heap = sead::ExpHeap::create(0x100, "", nullptr, 1, false);
    }
    a.m2CC = i << 22 | (i + 1);
    a.m2D7 = gone;
    actors.begin[i] = &a;
    actors.end = actors.begin + i + 1;
    actors.firstFree = i + 1;
    (living ? actors.living : actors.fresh).pushBack(&a.node);
}

// `show` with the test's actors out of their table and lists.
template <class F>
void withoutActors(F show) {
    Actors* const o = Actors::sInstance;
    if (!o || !gMade)
        return show();
    const std::vector<albw::Actor*> table(o->begin, o->begin + gMade);
    unsigned char lists[2][sizeof o->fresh];
    std::memcpy(lists[0], static_cast<void*>(&o->fresh), sizeof lists[0]);
    std::memcpy(lists[1], static_cast<void*>(&o->living), sizeof lists[1]);
    const auto end = o->end;
    const auto firstFree = o->firstFree;
    std::fill_n(o->begin, gMade, nullptr);
    o->end = o->begin;
    o->firstFree = 0;
    for (auto* const l : {&o->fresh, &o->living})
        new (static_cast<void*>(l)) sead::ListImpl;
    show();
    std::copy(table.begin(), table.end(), o->begin);
    std::memcpy(static_cast<void*>(&o->fresh), lists[0], sizeof lists[0]);
    std::memcpy(static_cast<void*>(&o->living), lists[1], sizeof lists[1]);
    o->end = end;
    o->firstFree = firstFree;
}

// Everything a stage that is dropped lets go of there, each its own value.
void dirty() {
    World& world = *World::sInstance;
    world.m66 = 1;
    world.mD4 = dummy<albw::ArchiveRecord>();
    world.roomD8.kind = 3;
    albw::display::ShadowShapes& shapes = *albw::display::ShadowShapes::sInstance;
    for (uint32_t i = 5; i < 8; ++i)
        shapes.shapes[i] = dummy<albw::display::BchModel>();
    shapes.m151 = 1;
    albw::Object70A500::sInstance->m298 = 1;
    albw::display::RenderSingleton::sInstance->poolB.array.ptrNum = 5;
    Actors& actors = *Actors::sInstance;
    actors.queueFirst = 3;
    actors.queueCount = 2;
    Map& m = *Map::sInstance;
    m.stage = dummy<albw::StageObject>();
    m.bch7728 = dummy<albw::display::BchResource>();
    m.bch772C = dummy<albw::display::BchResource>();
    for (int32_t i = 0; i < m.placeFlags.size(); ++i)
        for (uint32_t k = 0; k < m.placeFlags.at(i)->count; ++k) {
            const uint32_t v[3] = {uint32_t(i) + 1, k + 1, 7};
            std::memcpy(m.placeFlags.at(i)->flags[k].bits, v, sizeof v);
        }
    sead::TaskRender::sInstance->m211 = 1;
    albw::Object0070ADB0::sInstance->pitch = 0.5f;
    albw::PlayCamera::sInstance->distanceMore = 1.0f;
    albw::effect::EffectHolder::sInstance->system->m474 = 9;
    albw::Singleton00712588::sInstance->m14[2] = 1;
    for (uint32_t id = 0; id < albw::kActorIds; ++id)
        if (albw::ActorProfile* const p = albw::actorProfile(id))
            for (uint32_t i : {0, 1, 30, 31})
                p->models[i] = dummy<sead::LoadedResource>();
}

bool gone(const std::string& what) {
    const auto null = [&](const char* name, auto*& p) {
        if (what != name)
            return false;
        p = nullptr;
        return true;
    };
    if (what == "pool")
        return null("pool", albw::Object70A500::sInstance->pool40);
    if (what == "framework")
        return null("framework", albw::EngineSingleton::sInstance->m1C);
    if (what == "list")
        return null("list", Map::sInstance->placeFlags.ptrs[0]);
    return null("shapes", albw::display::ShadowShapes::sInstance) || null("links70", albw::Object70A500::sInstance) ||
           null("renderer", sead::TaskRender::sInstance) || null("values", albw::CameraValues::sInstance) ||
           null("areas", albw::CameraAreas::sInstance) || null("pitch", albw::Object0070ADB0::sInstance) ||
           null("events", albw::Object0070B728::sInstance);
}

void run(const std::string& f, uint32_t x) {
    if (f == "open")
        albw::ResourceRoot::sInstance->openStages(x != 0);
    else if (f == "threads")
        albw::Singleton007125B0::sInstance->endThreads();
    else if (f == "bottom")
        albw::EngineSingleton::sInstance->clearBottom(x != 0);
    else if (f == "screens")
        albw::EngineSingleton::sInstance->clearScreens(x != 0);
    else if (f == "shapes")
        albw::display::ShadowShapes::sInstance->dropStage();
    else if (f == "group")
        albw::dropActorGroup(int32_t(x));
    else if (f == "values")
        albw::CameraValues::takeStage(albw::CameraValues::sInstance);
    else if (f == "map")
        Map::sInstance->dropStage();
    else if (f == "shared")
        Actors::makeStageShared(Actors::sInstance);
    else if (f == "marked")
        Actors::sInstance->deleteMarked();
    else if (f == "actors")
        Actors::sInstance->dropStage();
    else if (f == "start")
        albw::Object70A500::startLinks(albw::Object70A500::sInstance, x != 0);
    else if (f == "stop")
        albw::Object70A500::stopLinks(albw::Object70A500::sInstance);
}

}  // namespace

bool worldStageOp(const std::string& text, const albw::AppFramework* framework, std::string& answer, std::string& blocks,
                  std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(text);
    std::string op, verb;
    in >> op;
    if (op != "ws")
        return false;
    in >> verb;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    answer = "-";
    const auto state = [&](const std::string& how) {
        // How things stand is told first, and what is only the test's own put back before the world is compared.
        std::string shown;
        if (how != "see")
            worldKindOp("wk " + how, framework, shown, blocks, heaps);
        const std::string stands = now();
        if (how == "see")
            withoutActors([&] { worldKindOp("wk see", framework, shown, blocks, heaps); });
        answer = stands + shown;
        if (albw::ResourceRoot* const root = albw::ResourceRoot::sInstance)
            heaps[1] = root->slots[2].heap;
    };
    World* const world = World::sInstance;
    static albw::TaskCourse* course = nullptr;   // once the world is gone, still there
    if (world)
        course = static_cast<albw::TaskCourse*>(world->course);
    if (verb == "on") {
        makeRealStages();
        gOwn = albw::gArrivalParts;
        albw::gArrivalParts = kAnswers;
        gLeft = INT32_MAX;
    } else if (verb == "go") {
        state(text.substr(text.find("go")));
    } else if (verb == "left") {
        gLeft = int32_t(x(0));
    } else if (verb == "again") {
        sead::TaskMgr& mgr = *framework->taskMgr;
        mgr.killTask(course->stage);
        noteKind("-");
        world->next = albw::Room();
        world->next.kind = int8_t(x(0));
        world->next.number = int32_t(x(1));
        albw::RunArg arg(2, albw::createTaskStage);
        arg.parent = course;
        course->stage = mgr.createTask(arg);
        state("see");
    } else if (verb == "prepare" || verb == "enter" || verb == "calc" || verb == "exit" || verb == "make" || verb == "drop" || verb == "do") {
        {
            auto* const task = static_cast<albw::TaskStage*>(course->stage);
            const sead::ScopedCurrentHeapSetter current(task ? task->made.heaps[0] : course->made.heaps[0]);
            if (verb == "prepare")
                task->prepare();
            else if (verb == "enter")
                task->enter();
            else if (verb == "calc")
                task->slot58();
            else if (verb == "exit")
                task->exit();
            else if (verb == "make" && !w.empty()) {
                sead::HeapMgr::setCurrentHeap_(nullptr);
                world->prepareStage();
            } else if (verb == "make")
                world->prepareStage();
            else if (verb == "drop")
                world->dropStage();
            else
                run(w.at(0), w.size() > 1 ? x(1) : 0);
        }
        state("see");
    } else if (verb == "room" || verb == "next") {
        albw::Room& r = verb == "room" ? world->room : world->next;
        r.kind = int8_t(x(0));
        r.number = int32_t(x(1));
        if (verb == "next") {
            r.m08 = int16_t(x(2));
            r.m0A = uint8_t(x(3));
        }
    } else if (verb == "fissures") {
        uint32_t& word = albw::Object0070B728::sInstance->flags[0x1FE >> 5];
        word = (word & ~(1u << (0x1FE & 31))) | x(0) << (0x1FE & 31);
    } else if (verb == "play") {
        albw::StreetPassMgr::sPlay = x(0) ? reinterpret_cast<albw::StreetPassMgr*>(gPlay) : nullptr;
    } else if (verb == "demo") {
        albw::Demo::sInstance = x(0) ? reinterpret_cast<albw::Demo*>(gDemo) : nullptr;
    } else if (verb == "counters") {
        albw::Object70A500::sInstance->pool40->counters = &gCounters;
        gCounters.held = x(0) ? &gHeld : nullptr;
    } else if (verb == "busy") {
        albw::Singleton00712588::sInstance->m14[2] = uint8_t(x(0));
    } else if (verb == "dirty") {
        dirty();
    } else if (verb == "actor") {
        addActor(x(0) != 0, x(1) != 0, world->memory[0]);
    } else if (verb == "threads") {
        albw::EngineSingleton& e = *albw::EngineSingleton::sInstance;
        albw::GameThread* const threads[] = {e.backgroundLoad, e.save, e.gameCoin};
        for (uint32_t i = 0; i < x(0); ++i)
            albw::Singleton007125B0::sInstance->list20.pushBack(&threads[i]->node98);
    } else if (verb == "lists") {
        Map::sInstance->placeFlags.ptrNum = int32_t(x(0));
    } else if (verb == "empty") {
        Map::sInstance->placeFlags.at(0)->count = 0;
    } else if (verb == "rows") {
        albw::CameraValues::sInstance->rows[x(0)].ptrNum = int32_t(x(1));
    } else if (verb == "root") {
        albw::ResourceRoot& r = *albw::ResourceRoot::sInstance;
        if (x(0) == 0)
            r.m1FA0 = x(1);
        else if (x(0) == 4)
            r.current = int32_t(x(1));
        else
            r.currentHeap = course->stage->made.heaps[0];
    } else if (verb == "past") {
        // ours stops before it reads that
    } else if (verb == "full") {
        sead::Heap* const at = course->stage->made.heaps[0];
        answer.clear();
        while (at->getMaxAllocatableSize(4) > x(0)) {
            const uint32_t size = std::max(1u, uint32_t(at->getMaxAllocatableSize(4) - x(0)));
            answer += (answer.empty() ? "" : " ") + hex(sead::Heap::address3dsOf(sead::allocFromHeap(size, at, 4, size)));
        }
    } else if (verb == "gone") {
        if (!gone(w.at(0)))
            worldKindOp("wk gone " + w[0], framework, answer, blocks, heaps);
    }
    return true;
}

}  // namespace objtest
