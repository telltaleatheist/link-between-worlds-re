// Our side of world_kind_read.py's operation, run from startup_cli.cpp.
#include "made_player.h"
#include "world_kind_ops.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <sstream>

#include "game/app/app_framework.h"
#include "game/app/engine_singleton.h"
#include "game/app/game_threads.h"
#include "game/app/main_singletons.h"
#include "game/app/resource_root.h"
#include "game/app/save_data.h"
#include "game/common/actors.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/object_0070b800.h"
#include "game/common/play_camera.h"
#include "game/common/world_kind.h"
#include "game/common/world_objects.h"
#include "game/common/world_start.h"
#include "game/effect/effect_holder.h"
#include "game/graphics/asset_singleton.h"
#include "game/graphics/render_singleton.h"
#include "game/message/msg_mgr.h"
#include "game/message/talk.h"
#include "game/sead/exp_heap.h"
#include "game/sead/task_mgr.h"
#include "game/sdk/ctr_host.h"
#include "quiet_actor.h"
#include "world_ops.h"

namespace objtest {

namespace {

using World = albw::Object00709DF8;

int32_t gLeft;   // the answers left
albw::KindParts gOwn;   // the game's own
std::string gLog;
albw::player::Player& gPart14 = *::new albw::player::Player;   // never taken out: his end tells the sound system
MadeMachine gPart614;
alignas(albw::Talk) unsigned char gOpenBytes[sizeof(albw::Talk)];
albw::Talk& gOpen = *reinterpret_cast<albw::Talk*>(gOpenBytes);   // the message open

struct Told final : QuietActor<> {
    uint32_t place = 0;
    void goAway(int32_t how, uint32_t number) override;
};
std::unique_ptr<Told> gTold[2];
albw::Actor* gWasThere[3];
albw::Actor** gEndWas;
bool gToldThere;
albw::Room gBcWas;
bool gBcSet;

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

uint32_t a3(const void* p) { return p ? sead::Heap::address3dsOf(p) : 0; }

void note(const std::string& text) { gLog += (gLog.empty() ? "" : " ") + text; }

void Told::goAway(int32_t how, uint32_t number) { note("a" + list({place, uint32_t(how), number})); }

void answered(uint32_t at, std::initializer_list<uint32_t> args = {}) {
    if (gLeft == 0)
        albw::notPorted(at);
    --gLeft;
    const std::string more = list(args);
    note(hex(at) + (more.empty() ? "" : "," + more));
}

const albw::KindParts kAnswers = {
    [](albw::Object00711010* o) { answered(0x005183A4, {o == albw::Object00711010::sInstance}); },
    [](albw::Object007142C8* o) { answered(0x0051A350, {o == albw::Object007142C8::sInstance}); },
    [](const albw::Room& r) { answered(0x004EA08C, {uint8_t(r.kind), uint32_t(r.number)}); },
    [] { answered(0x004E985C); },
    [](albw::Object00706E20& o) { answered(0x004C45C4, {&o == albw::Object00706E20::sInstance}); },
    [] { answered(0x004E977C); },
    [](albw::Object007142C8* o) { answered(0x00518D08, {o == albw::Object007142C8::sInstance}); },
    [](void* owner, int32_t i) {
        if (owner != &gPart14)
            i = -1000;
        answered(0x002D455C, {uint32_t(i), 0x11, 0, 1});
    },
    [](void* block, const sead::TaskFactoryArg& arg) -> sead::TaskBase* {
        answered(0x00518CCC, {sead::Heap::address3ds(block)});
        return new (block) sead::Task48D088(arg, "TaskStage", sead::Heap::address3ds(block));
    },
};

// What the loading thread is asked: told, and 10 ms gone.
struct Loader final : sead::IDelegate1<const sead::ResourceLoadArg*> {
    void invoke(const sead::ResourceLoadArg*) override {
        note(hex(0x003AE758));
        nn::os::SleepThread(10'000'000);
    }
} gLoader;

void begin() {
    gPart14.m614 = &gPart614.renew();
    gPart14.part40C.m00 = &gPart14;
    albw::Object00711010::sInstance->m14 = &gPart14;
    gLeft = INT32_MAX;
    gOwn = albw::gKindParts;
    albw::gKindParts = kAnswers;
    albw::gWorldParts.prepareCourse = [](albw::TaskCourse& t) { albw::prepareCourse(t); };
    albw::gWorldParts.enterCourse = [](albw::TaskCourse&) { albw::enterCourse(); };
    albw::gWorldParts.exitCourse = [](albw::TaskCourse&) { albw::exitCourse(); };
    albw::display::AssetSingleton& a = *albw::display::AssetSingleton::sInstance;
    for (uint32_t i = 1; i < 0x2A; ++i) {
        if ((i >= 3 && i < 0x10) || (i >= 0x1A && i < 0x20))
            continue;
        albw::display::SceneEnv& e = i < 0x10 ? *a.environments[i]
                                              : static_cast<albw::display::SceneEnv&>(i < 0x20 ? a.pool[int(i & 0xF)] : a.switches[int(i & 0xF)]);
        e.SceneEnv::reset();
        e.kind = 0;
        e.kindSet = true;
    }
}

// --- the state ---

std::string found(const albw::MessageTexts::Node* n) {
    return n ? found(n->left) + "/" + n->key + ":" + hex(a3(n->value)) + found(n->right) : std::string();
}

uint32_t crc(const void* p, size_t n) {
    uint32_t c = ~0u;
    for (size_t i = 0; i < n; ++i) {
        c ^= static_cast<const uint8_t*>(p)[i];
        for (int k = 0; k < 8; ++k)
            c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0);
    }
    return ~c;
}

std::string playerPart() {
    const albw::player::PlayerItems& p = gPart14.part40C;
    uint8_t all[0x18C] = {};
    const auto word = [&](uint32_t off, uint32_t v) {
        for (uint32_t i = 0; i < 4; ++i)
            all[off + i] = uint8_t(v >> 8 * i);
    };
    word(0, p.m00 == &gPart14 ? 0x2D070000 : 0);
    for (uint32_t i = 0; i < 5; ++i) {
        word(4 + 4 * i, p.m04[i]);
        word(0xDC + 4 * i, p.mDC[i]);
    }
    word(0x18, p.m18);
    all[0x1C] = uint8_t(p.m1C);
    all[0x20] = p.m20;
    all[0x24] = p.m24;
    all[0x25] = p.m25;
    for (uint32_t i = 0; i < 0x2D; ++i)
        word(0x28 + 4 * i, uint32_t(p.m28[i]));
    std::memcpy(all + 0x10C, p.m10C, sizeof p.m10C);
    std::memcpy(all + 0x14C, p.m14C, sizeof p.m14C);
    std::string out;
    char b[3];
    for (uint8_t v : all) {
        std::snprintf(b, sizeof b, "%02x", v);
        out += b;
    }
    std::snprintf(b, sizeof b, "%02x", gPart614->m7C);
    return out + b;
}

std::string line() {
    std::string out;
    out.swap(gLog);
    if (const albw::MsgMgr* m = albw::MsgMgr::sInstance) {
        out += "|m" + list({a3(m->m60), a3(m->m64)}) + found(m->courseTexts.root);
        if (const albw::MsgMgr::Shown* s = m->m64)
            out += "|s" + list({s->heap ? s->heap->objectAddress3ds : 0, s->open != nullptr, s->m18});
    }
    if (const albw::effect::EffectHolder* h = albw::effect::EffectHolder::sInstance) {
        out += "|h" + list({h->m14, h->m18});
        for (uint32_t i = 0; i < h->heapCount; ++i)
            out += "," + hex(h->heaps && h->heaps[i].heap ? h->heaps[i].heap->objectAddress3ds : 0);
        for (uint32_t i = 0; h->system && i < 2; ++i)
            out += "," + hex(a3(h->system->resources[i]));
    }
    if (const albw::EngineSingleton* e = albw::EngineSingleton::sInstance)
        out += "|e" + list({e->m25, e->m1138, e->m113C, e->m1140, e->m1142});
    if (const albw::ResourceRoot* r = albw::ResourceRoot::sInstance)
        out += "|r" + list({a3(r->records[3]), r->currentHeap->objectAddress3ds});
    if (const albw::display::RenderSingleton* r = albw::display::RenderSingleton::sInstance)
        out += "|d" + list({r->m2C18[2], uint32_t(r->poolB.array.ptrNum)});
    if (const albw::Singleton00712588* b = albw::Singleton00712588::sInstance)
        out += "|b" + list({b->m14[2]});
    if (const albw::SaveData* s = albw::SaveData::sInstance)
        out += "|c" + list({crc(s->entries, sizeof s->entries)});
    return out + "|p" + playerPart();
}

void gone(const std::string& what) {
    const auto null = [&](const char* name, auto*& p) {
        if (what == name)
            p = nullptr;
    };
    if (what == "scene")
        World::sInstance->m14 = nullptr;
    if (what == "current")
        albw::SaveData::sInstance->current = nullptr;
    if (what == "system")
        albw::effect::EffectHolder::sInstance->system = nullptr;
    if (what == "heaps")
        albw::effect::EffectHolder::sInstance->heaps = nullptr;
    if (what == "kind")
        albw::Object0070C8E0::sInstance->m40 = nullptr;
    if (what == "player")
        albw::Object00711010::sInstance->m14 = nullptr;
    if (what == "flags")
        albw::Object0070C8E0::sInstance->placeFlags.at(0)->flags = nullptr;
    if (what == "texts")
        albw::MsgMgr::sInstance->courseTexts.root = nullptr;
    null("p614", gPart14.m614);
    null("engine", albw::EngineSingleton::sInstance);
    null("map", albw::Object0070C8E0::sInstance);
    null("root", albw::ResourceRoot::sInstance);
    null("assets", albw::display::AssetSingleton::sInstance);
    null("actors", albw::Object00706E20::sInstance);
    null("links", albw::Object00711010::sInstance);
    null("messages", albw::MsgMgr::sInstance);
    null("effects", albw::effect::EffectHolder::sInstance);
    null("waits", albw::Object00706CC8::sInstance);
    null("render", albw::display::RenderSingleton::sInstance);
    null("busy", albw::Singleton00712588::sInstance);
    null("camera", albw::PlayCamera::sInstance);
    null("save", albw::SaveData::sInstance);
    null("world", World::sInstance);
    null("sleepers", albw::Singleton007125B0::sInstance);
}

albw::Room roomOf(uint32_t kind, uint32_t number, uint32_t m08 = 0, uint32_t m0A = 0) {
    albw::Room r;
    r.kind = int8_t(kind);
    r.number = int32_t(number);
    r.m08 = int16_t(m08);
    r.m0A = uint8_t(m0A);
    return r;
}

}  // namespace

void noteKind(const std::string& text) { note(text); }

void makeRealStages() {
    albw::gKindParts.makeTaskStage = gOwn.makeTaskStage;
    albw::gKindParts.dropActors = gOwn.dropActors;
}

bool worldKindOp(const std::string& text, const albw::AppFramework* framework, std::string& answer, std::string& blocks,
                 std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(text);
    std::string op, verb;
    in >> op;
    if (op != "wk")
        return false;
    in >> verb;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    answer = "-";
    if (verb == "on") {
        begin();
        World::sInstance->m62 = 0;
        return true;
    }
    World* const world = World::sInstance;
    static albw::TaskCourse* course = nullptr;   // once the world is gone, still there
    if (world)
        course = static_cast<albw::TaskCourse*>(world->course);
    sead::Heap* const heap = course ? course->made.heaps[0] : nullptr;
    const auto state = [&](const std::string& got = "") {
        std::string shown;
        const std::string mine = line();
        // The actors told and the scene's room were the test's own: what was there is back before the world is compared.
        for (uint32_t i = 0; gToldThere && i < 3; ++i)
            albw::Object00706E20::sInstance->begin[i] = gWasThere[i];
        if (gToldThere)
            albw::Object00706E20::sInstance->end = gEndWas;
        gToldThere = false;
        if (gBcSet)
            world->m14->roomBC = gBcWas;
        gBcSet = false;
        wholeWorld(framework, shown, blocks);
        answer = got + mine + "|" + shown;
        heaps = {dynamic_cast<const sead::TaskBase&>(*world->m14).made.heaps[0], albw::ResourceRoot::sInstance->currentHeap};
    };
    if (verb == "go") {
        sead::TaskMgr& mgr = *framework->taskMgr;
        mgr.killTask(course);
        note("-");
        world->next = roomOf(x(0), x(1));
        albw::RunArg arg(2, albw::createTaskCourse);
        arg.parent = dynamic_cast<sead::TaskBase*>(world->m14);
        world->course = mgr.createTask(arg);
        state();
    } else if (verb == "make" || verb == "drop" || verb == "prepare" || verb == "enter" || verb == "exit") {
        {
            sead::ScopedCurrentHeapSetter current(heap);
            if (verb == "make")
                world->prepareKind();
            else if (verb == "drop")
                world->dropKind();
            else if (verb == "prepare")
                albw::prepareCourse(*course);
            else if (verb == "enter")
                albw::enterCourse();
            else
                albw::exitCourse();
        }
        state();
    } else if (verb == "see") {
        state();
    } else if (verb == "effects") {
        {
            sead::ScopedCurrentHeapSetter current(heap);
            albw::effect::EffectHolder::prepareKind(albw::effect::EffectHolder::sInstance, int32_t(x(0)));
        }
        answer = line();
        heaps = {albw::ResourceRoot::sInstance->currentHeap};
    } else if (verb == "link") {
        albw::Object00711010::dropKind(albw::Object00711010::sInstance);
        answer = line();
    } else if (verb == "stage") {
        sead::TaskBase::MakeArg made = {};
        made.heaps[0] = heap;
        const sead::TaskFactoryArg arg = {&made, framework->taskMgr, nullptr};
        void* task;
        {
            sead::ScopedCurrentHeapSetter current(heap);
            task = albw::createTaskStage(const_cast<sead::TaskFactoryArg*>(&arg));
        }
        state(hex(a3(task)) + " ");
    } else if (verb == "see") {
        state();
    } else if (verb == "sleep") {
        albw::Singleton007125B0::sleepFor(int32_t(x(0)), x(1) != 0);
    } else if (verb == "left") {
        gLeft = int32_t(x(0));
    } else if (verb == "next") {
        world->next = roomOf(x(0), x(1));
    } else if (verb == "asked") {
        world->m62 = 1;
        albw::EngineSingleton& e = *albw::EngineSingleton::sInstance;
        e.m1138 = uint8_t(x(0));
        e.m113C = x(1);
        e.m1140 = uint16_t(x(2));
        e.m1142 = uint8_t(x(3));
    } else if (verb == "bc") {
        gBcWas = world->m14->roomBC;
        gBcSet = true;
        world->m14->roomBC = roomOf(x(0), x(1));
    } else if (verb == "room") {
        world->room.kind = int8_t(x(0));
    } else if (verb == "hold") {
        albw::player::PlayerItems& p = gPart14.part40C;
        p.m20 = uint8_t(x(0));
        p.m24 = uint8_t(x(1));
        p.m25 = uint8_t(x(1) + 1);
        p.m1C = int8_t(x(2));
        for (uint32_t i = 0; i < 5; ++i)
            p.m04[i] = 0x101 + i;
        p.m18 = 0x106;
    } else if (verb == "told") {
        albw::Object00706E20& actors = *albw::Object00706E20::sInstance;
        for (uint32_t i = 0; i < 2; ++i) {
            gTold[i] = std::make_unique<Told>();
            gTold[i]->place = i;
            gTold[i]->m2D7 = uint8_t(x(i));
            gWasThere[i] = actors.begin[i];
            actors.begin[i] = gTold[i].get();
        }
        gWasThere[2] = actors.begin[2];
        actors.begin[2] = nullptr;
        gEndWas = actors.end;
        actors.end = actors.begin + 3;
        gToldThere = true;
    } else if (verb == "count") {
        albw::effect::EffectHolder::sInstance->heapCount = x(0);
    } else if (verb == "state") {
        albw::SaveData::sInstance->current->bytes()[0x1600] = uint8_t(x(0));
    } else if (verb == "flow") {
        static std::vector<uint8_t> bytes;
        bytes.clear();
        for (size_t i = 0; i + 1 < w.at(0).size(); i += 2)
            bytes.push_back(uint8_t(std::stoul(w[0].substr(i, 2), nullptr, 16)));
        albw::MsgMgr::sInstance->flowChart->data = bytes.data();
        albw::MsgMgr::sInstance->flowChart->dataSize = uint32_t(bytes.size());
    } else if (verb == "wait") {
        albw::Object00706CC8& o = *albw::Object00706CC8::sInstance;
        void* const free = o.entries.freeHead;
        o.entries.freeHead = o.entries.freeHead->next;
        auto* const e = new (free) albw::Object00706CC8::Entry();
        e->ending = int32_t(x(0));
        e->waiting = int32_t(x(1));
        o.entries.pushBack(e);
        if (w.size() > 2)
            o.ending.pushBack(e);
    } else if (verb == "busy") {
        albw::BackgroundLoadThread& t = *albw::EngineSingleton::sInstance->backgroundLoad;
        albw::Singleton007125B0::sInstance->wakeAll();
        t.sendMessage(1, sead::MessageQueue::BlockType::NoBlocking);
        t.asked.loader = &gLoader;
        t.requestState = 1;
        t.resume();
    } else if (verb == "open") {
        gOpen.ownsFile = 1;
        albw::MsgMgr::sInstance->m64->open = &gOpen;
    } else if (verb == "closed") {
        answer = hex(gOpen.ownsFile);
    } else if (verb == "gone") {
        gone(w.at(0));
    } else if (verb == "full") {
        sead::Heap* const at = w[0] == "t" ? heap : albw::ResourceRoot::sInstance->currentHeap;
        answer.clear();
        while (at->getMaxAllocatableSize(4) > x(1)) {
            const uint32_t size = std::max(1u, uint32_t(at->getMaxAllocatableSize(4) - x(1)));
            answer += (answer.empty() ? "" : " ") + hex(a3(sead::allocFromHeap(size, at, 4, size)));
        }
    }
    return true;
}

}  // namespace objtest
