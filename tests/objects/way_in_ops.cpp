// Our side of the operations of tests/objects/way_in.py.
#include "way_in_ops.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <deque>
#include <iterator>
#include <map>
#include <new>
#include <sstream>

#include "block_image.h"
#include "course_ops.h"
#include "made_player.h"
#include "crt/arm_float.h"
#include "game/app/game_input.h"
#include "game/common/actors.h"
#include "game/common/object_00709df8.h"
#include "game/common/object_0070bb18.h"
#include "game/common/play_camera.h"
#include "game/common/stage_object.h"
#include "game/common/way_in_event.h"
#include "game/graphics/render_singleton.h"
#include "game/sead/controller_mgr.h"
#include "game/sead/exp_heap.h"
#include "game/sound/sound_system.h"
#include "play_camera_ops.h"
#include "sound_image.h"

namespace objtest {

namespace {

using albw::WayInEvent;
using Event = albw::Object0070B728Part44;
using Events = albw::Object0070B728;
using Link = albw::Object0070FB60;
using Map = albw::Object0070C8E0;
using Ui = albw::Object007142C8;
using World = albw::Object00709DF8;
using Writer = BlockImage::Writer;

// way_in.py's addresses.
constexpr uint32_t kEvent = 0x203F0000, kTold = kEvent + 0xCC0;

// An object whose constructor needs what the tests do not have: its bytes, cleared.
template <class T>
struct Cleared {
    alignas(T) unsigned char bytes[sizeof(T)];
    T* clear() {
        std::memset(bytes, 0, sizeof bytes);
        return get();
    }
    T* get() { return reinterpret_cast<T*>(bytes); }
};

std::string hex(uint32_t v) {
    char b[12];
    std::snprintf(b, sizeof b, "%x", unsigned(v));
    return b;
}

std::string gSaid;
void said(const std::string& line) { gSaid += (gSaid.empty() ? "" : " ") + line; }

struct Told final : sead::IDelegate {
    explicit Told(const char* name_) : name(name_) {}
    void invoke() override;
    const char* name;
};
Told gStart("start"), gOver("over");
std::map<std::string, uint8_t> gActs;

// The interface's part whose two machines tell of each change.
struct TestPart : Ui::Part158 {
    void inCC() { said("incc"); }
    void outCC(int32_t next) { said("outcc," + hex(uint32_t(next))); }
    void inF0() { said("inf0"); }
    void outF0(int32_t next) { said("outf0," + hex(uint32_t(next))); }
};
Ui::Part158::State gStateA, gStateB;
TestPart gPart158;
Ui::Part80 gPart80;
Ui gUi;
using Machine = albw::StateMgr<Ui::Part158>;
Machine::Func gEnters[2][12];
Machine::ExitFunc gExits[2][12];

Events gEvents;
Event gOthers[2];
alignas(WayInEvent) unsigned char gEventBytes[sizeof(WayInEvent)];
WayInEvent* gEvent = nullptr;
float gPlace[3];
Cleared<albw::Object00706E20> gActors;
std::deque<albw::Actor> gEach;
std::vector<albw::Actor*> gSlots;
Cleared<albw::sound::Pool1078C0> gPool;
std::deque<Cleared<albw::sound::Entry109994>> gEntries;
std::vector<void*> gEntryPointers;
Cleared<albw::Object70BB18> gLights;
std::vector<sead::Heap*> gHeaps;

WayInEvent& event() { return *reinterpret_cast<WayInEvent*>(gEventBytes); }

void Told::invoke() {
    said(std::string(name) + ":" + hex(event().m7C));
    const auto at = gActs.find(name);
    if (at != gActs.end())
        event().m7C = at->second;
}

std::string placeName(const sead::ListNode* node, int q) {
    if (!node)
        return "0";
    if (node == &gEvents.queues[q].startEnd)
        return "-";
    if (node == &event().nodes[q])
        return "e";
    for (int i = 0; i < 2; ++i)
        if (node == &gOthers[i].nodes[q])
            return "o" + hex(uint32_t(i));
    return "?";
}

std::string state() {
    std::string out = gSaid;
    if (Events::sInstance == &gEvents) {
        out += ";";
        for (int q = 0; q < 2; ++q) {
            const sead::ListNode& head = gEvents.queues[q].startEnd;
            out += hex(uint32_t(gEvents.queues[q].count)) + "," + placeName(head.next, q) + "," + placeName(head.prev, q) + "/";
        }
        out += !gEvents.m44 ? "-" : gEvents.m44 == &event() ? "e" : "o";
    }
    const World* const world = World::sInstance;
    out += ";" + (world ? hex(world->m67) + "," + hex(world->m78[2]) : std::string("-"));
    const Link* const link = Link::sInstance;
    out += ";" + (link && link->m10 ? hex(link->m10->m2E0) : std::string("-"));
    out += ";" + hex(gUi.m33E);
    for (const Machine* m : {&gPart158.stateCC, &gPart158.stateF0})
        out += "," + hex(m->count) + "," + hex(uint8_t(m->current)) + "," + hex(uint8_t(m->previous));
    if (const albw::GameInput* const input = albw::GameInput::sInstance)
        for (int i = 0; i < 4; ++i) {
            const sead::ControllerWrapperBase& w = *input->wrapper(i);
            const sead::ControllerBase& b = w.base;
            out += ";" + hex(w.controller != nullptr) + "," + hex(w.isEnable) + "," + hex(uint32_t(b.idleFrame));
            for (uint32_t v : {b.padTrig, b.padRelease, b.padRepeat, b.pointerFlag, b.padHold, albw_f32_bits(b.pointer[0]), albw_f32_bits(b.pointer[1]),
                               albw_f32_bits(b.leftStick[0]), albw_f32_bits(b.leftStick[1])})
                out += "," + hex(v);
        }
    out += ";";
    for (const albw::Actor& a : gEach)
        out += hex(a.m2D7);
    out += "," + hex(gActors.get()->m3DBEC) + ";";
    for (size_t i = 0; i < gEntries.size(); ++i) {
        const albw::sound::Entry109994& e = *gEntries[i].get();
        char b[12];
        std::snprintf(b, sizeof b, "%02x%02x%02x%02x", e.m48, e.m49, e.m4A, e.m4B);
        out += (i ? " " : "") + std::string(b);
    }
    return out;
}

}  // namespace

void wayInEventImage(BlockImage& img, const WayInEvent& e, uint32_t at_, uint32_t told) {
    const Writer w = img.at(at_);
    std::vector<uint8_t> left(0x84, 0xAA);   // what the constructor leaves as it was
    w.bytes(0, left.data(), 0x84);
    sound_image::disposer(w, 0x006DE7F0, e);
    w.u8(0x10, e.m10);
    w.u8(0x11, e.m11);
    w.u8(0x12, e.m12);
    w.u8(0x13, uint8_t(e.m13));
    w.u32(0x14, e.onStart ? told : 0);
    w.u32(0x18, e.onEnd ? told + 8 : 0);
    for (uint32_t at = 0x1C; at < 0x30; at += 4)
        w.u32(at, 0);
    w.u32(0x30, uint32_t(e.view.id));
    w.u16(0x36, e.view.frames);
    for (uint32_t i = 0; i < 3; ++i)
        w.f32(0x38 + 4 * i, e.place[i]);
    static_assert(sizeof(albw::PlacedLook) == 0x2C);
    w.bytes(0x44, &e.look, sizeof e.look);
    w.u32(0x70, uint32_t(e.room));
    w.u32(0x74, uint32_t(e.roomBefore));
    w.u32(0x78, uint32_t(e.frames));
    w.u8(0x7C, e.m7C);
    w.u8(0x7D, e.ending);
    w.u8(0x7E, e.letViewGo);
    w.u8(0x7F, e.eyeViewsMade);
    w.u8(0x80, e.m80);
}

void wayInField(WayInEvent& e, const std::string& k, uint32_t v) {
    const std::map<std::string, float*> floats = {
        {"x", &e.place[0]}, {"y", &e.place[1]}, {"z", &e.place[2]}, {"fov", &e.look.fov}, {"distance", &e.look.distance},
        {"depth", &e.look.stereo.depth}, {"strength", &e.look.stereo.strength}, {"offset0", &e.look.offset[0]},
        {"offset1", &e.look.offset[1]}, {"offset2", &e.look.offset[2]}};
    const std::map<std::string, uint8_t*> bytes = {{"m12", &e.m12}, {"kind", &e.m7C}, {"ending", &e.ending}, {"letgo", &e.letViewGo},
                                                   {"eyes", &e.eyeViewsMade}, {"flat", &e.m80}};
    const std::map<std::string, int32_t*> words = {{"id", &e.view.id}, {"m08", &e.look.stereo.m08}, {"room", &e.room},
                                                   {"before", &e.roomBefore}, {"frames", &e.frames}};
    if (floats.count(k))
        *floats.at(k) = albw_f32_from_bits(v);
    else if (bytes.count(k))
        *bytes.at(k) = uint8_t(v);
    else if (words.count(k))
        *words.at(k) = int32_t(v);
    else if (k == "start")
        e.onStart = v ? &gStart : nullptr;
    else if (k == "over")
        e.onEnd = v ? &gOver : nullptr;
    else if (k == "back")
        e.view.frames = uint16_t(v);
    else if (k == "pitch")
        e.look.pitch = v;
    else if (k == "yaw")
        e.look.yaw = v;
    else if (k == "more")
        std::memcpy(reinterpret_cast<unsigned char*>(&e.look) + 0x28, &v, 4);
    else
        std::abort();
}

namespace {

void lack(const std::string& what) {
    if (what == "world")
        World::sInstance = nullptr;
    else if (what == "events")
        Events::sInstance = nullptr;
    else if (what == "map")
        Map::sInstance = nullptr;
    else if (what == "stage")
        Map::sInstance->stage = nullptr;
    else if (what == "camera")
        albw::PlayCamera::sInstance = nullptr;
    else if (what == "link")
        Link::sInstance = nullptr;
    else if (what == "player")
        Link::sInstance->m10 = nullptr;
    else if (what == "ui")
        Ui::sInstance = nullptr;
    else if (what == "input")
        albw::GameInput::sInstance = nullptr;
    else if (what == "sound")
        albw::sound::SoundSystem::sInstance = nullptr;
    else if (what == "actors")
        albw::Object00706E20::sInstance = nullptr;
    else if (what == "render")
        albw::display::RenderSingleton::sInstance = nullptr;
    else if (what == "lights")
        albw::Object70BB18::sInstance = nullptr;
    else if (what == "controllers")
        sead::ControllerMgr::sInstance = nullptr;
    else
        std::abort();
}

}  // namespace

WayInEvent& wayInEvent() { return event(); }
Ui::Part80& wayInPart80() { return gPart80; }
void wayInSaid(const std::string& line) { said(line); }

uint32_t wayInActor(const albw::Actor* actor) {
    uint32_t i = 0;
    while (&gEach.at(i) != actor)
        ++i;
    return i;
}

void wayInRun(const std::function<std::string()>& call, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    gSaid.clear();
    {
        sead::ScopedCurrentHeapSetter current(courseHeap());
        answer = call();
    }
    BlockImage img;
    if (gEvent)
        wayInEventImage(img, *gEvent, kEvent, kTold);
    playCameraImage(img);
    std::ostringstream out;
    img.print(out);
    blocks = out.str();
    answer += ";" + state();
    if (courseHeap())
        heaps.push_back(courseHeap());
    heaps.insert(heaps.end(), gHeaps.begin(), gHeaps.end());
}

bool wayInOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(text);
    std::string op;
    in >> op;
    if (op.compare(0, 2, "wi") != 0)
        return false;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    const auto f = [&](size_t i) { return albw_f32_from_bits(x(i)); };
    const auto run = [&](auto call) { wayInRun(call, answer, blocks, heaps); };
    const auto plain = [&](auto call) {
        run([&] {
            call();
            return std::string("-");
        });
    };
    answer = "-";
    if (op == "wiready") {
        Events::sInstance = &gEvents;
        Ui::sInstance = &gUi;
        gUi.m80 = &gPart80;
        gPart80.m158 = &gPart158;
        gPart158.m1F4 = &gStateA;
        gPart158.m1F8 = &gStateB;
        std::fill(std::begin(gEnters[0]), std::end(gEnters[0]), static_cast<Machine::Func>(&TestPart::inCC));
        std::fill(std::begin(gEnters[1]), std::end(gEnters[1]), static_cast<Machine::Func>(&TestPart::inF0));
        std::fill(std::begin(gExits[0]), std::end(gExits[0]), static_cast<Machine::ExitFunc>(&TestPart::outCC));
        std::fill(std::begin(gExits[1]), std::end(gExits[1]), static_cast<Machine::ExitFunc>(&TestPart::outF0));
        Machine* const machines[] = {&gPart158.stateCC, &gPart158.stateF0};
        for (int i = 0; i < 2; ++i) {
            machines[i]->current = machines[i]->previous = 0;
            machines[i]->owner = &gPart158;
            machines[i]->enter = gEnters[i];
            machines[i]->exit = gExits[i];
        }
        albw::Object70BB18::sInstance = gLights.clear();
    } else if (op == "wimake") {
        plain([] { gEvent = new (gEventBytes) WayInEvent(kEvent); });
    } else if (op == "wiput") {
        for (size_t i = 0; i + 1 < w.size(); i += 2)
            wayInField(event(), w[i], x(i + 1));
    } else if (op == "wiact") {
        gActs[w.at(0)] = uint8_t(x(1));
    } else if (op == "wipace") {
        WayInEvent::pace = w.at(0) == "none" ? nullptr : &albw::kWayInPace[x(0)];
    } else if (op == "wievents") {
        Events::sInstance = w.at(0) == "none" ? nullptr : &gEvents;
        gEvents.m44 = w[0] == "run" ? static_cast<Event*>(&event()) : w[0] == "other" ? &gOthers[0] : nullptr;
        if (w[0] == "wait" || w[0] == "ask") {
            gEvents.m10 = 1;
            run([] { return std::string(gEvents.ask(&event()) ? "1" : "0"); });
        }
    } else if (op == "wiother") {
        gOthers[x(0)].m11 = uint8_t(x(1));
        gEvents.queues[x(0)].pushBack(&gOthers[x(0)].nodes[x(0)]);
    } else if (op == "wilink") {
        Link::sInstance->m1C = w.at(0) == "none" ? nullptr : gPlace;
        if (w[0] != "none")
            for (uint32_t i = 0; i < 3; ++i)
                gPlace[i] = f(i);
    } else if (op == "wiui") {
        if (w.at(0) == "none") {
            gUi.m80 = nullptr;
        } else if (w[0] == "bare") {
            gPart80.m158 = nullptr;
        } else if (w[0] == "half") {
            (w.at(1) == "a" ? gPart158.m1F4 : gPart158.m1F8) = nullptr;
        } else {
            gUi.m80 = &gPart80;
            gPart80.m158 = &gPart158;
            Machine* const machines[] = {&gPart158.stateCC, &gPart158.stateF0};
            for (uint32_t i = 0; i < 2; ++i) {
                machines[i]->count = 5 + i;
                machines[i]->current = int8_t(uint8_t(x(i)));
                machines[i]->previous = 0x77;
            }
            gStateA.m3C = int8_t(uint8_t(x(2)));
            gStateB.m3C = int8_t(uint8_t(x(3)));
        }
    } else if (op == "wiworld") {
        World::sInstance->m6A = uint16_t(x(0));
        World::sInstance->m78[2] = 0x1234;
        World::sInstance->m67 = 0;
    } else if (op == "wiheap") {
        if (w.at(1) == "none") {
            World::sInstance->memory[x(0)] = nullptr;
            return true;
        }
        sead::Heap* const heap = sead::ExpHeap::create(x(1), "TestHeap", courseHeap(), 1, false);
        void *first = nullptr, *last = nullptr;
        {
            sead::ScopedCurrentHeapSetter current(heap);
            for (uint32_t i = 0; i < x(2); ++i) {
                last = sead::allocFromCurrentHeap(0x10 + 0x10 * i, sizeof(sead::IDisposer) + 0x10 * i);
                first = first ? first : last;
            }
            new (first) sead::IDisposer(nullptr, sead::IDisposer::HeapNullOption::CurrentHeap, sead::Heap::address3ds(first));
        }
        World::sInstance->memory[x(0)] = heap;
        gHeaps.push_back(heap);
        answer = hex(heap->objectAddress3ds) + "," + hex(sead::Heap::address3ds(last));
        heaps.insert(heaps.end(), gHeaps.begin(), gHeaps.end());
    } else if (op == "wiactors") {
        albw::Object00706E20* const actors = gActors.clear();
        albw::Object00706E20::sInstance = actors;
        gEach.clear();
        gSlots.clear();
        for (const std::string& e : w) {
            gEach.emplace_back();
            gSlots.push_back(e == "-" ? nullptr : &gEach.back());
            if (e == "-")
                continue;
            unsigned d4, d7, c0;
            std::sscanf(e.c_str(), "%x,%x,%x", &d4, &d7, &c0);
            gEach.back().m2D4 = uint8_t(d4);
            gEach.back().m2D7 = uint8_t(d7);
            gEach.back().record.m2C0 = c0;
        }
        actors->slotCount = uint32_t(w.size());
        actors->begin = gSlots.data();
        actors->end = gSlots.data() + gSlots.size();
    } else if (op == "wipool") {
        albw::sound::SoundSystem& sound = *albw::sound::SoundSystem::sInstance;
        if (w.at(0) == "none") {
            sound.pool38 = nullptr;
            return true;
        }
        sound.pool38 = gPool.clear();
        gEntries.clear();
        gEntryPointers.clear();
        for (uint32_t i = 0; i < x(0); ++i) {
            gEntries.emplace_back();
            albw::sound::Entry109994* const e = gEntries.back().clear();
            e->m48 = e->m49 = e->m4A = e->m4B = 0x55;
            gEntryPointers.push_back(e);
        }
        sound.pool38->entries.ptrNum = int32_t(x(0));
        sound.pool38->entries.ptrs = gEntryPointers.data();
    } else if (op == "wiplayer") {
        Link::sInstance->m10->m598 = uint8_t(x(0));
    } else if (op == "wicontrollers") {
        sead::ControllerMgr::sInstance->controllers.ptrNum = int32_t(x(0));
    } else if (op == "wieyes") {
        albw::gWayInParts.dropEyeViews = [](albw::display::RenderSingleton* render) {
            said(std::string("eyes,") + (render == albw::display::RenderSingleton::sInstance ? "1" : "0"));
        };
    } else if (op == "wilack") {
        lack(w.at(0));
    } else if (op == "wistart") {
        plain([] { event().start(); });
    } else if (op == "wistep") {
        run([] { return std::string(event().step() ? "1" : "0"); });
    } else if (op == "wiend") {
        plain([] { event().end(); });
    } else if (op == "wiwithdraw") {
        plain([] { event().withdrawn(); });
    } else if (op == "wiforget") {
        plain([] { event().forgotten(); });
    } else if (op == "wigone") {
        plain([] {
            gEvent = nullptr;
            event().~WayInEvent();
        });
    } else if (op == "wiaim") {
        plain([] { event().aim(); });
    } else if (op == "wipart") {
        static albw::Actor actor;
        if (w.at(0) != "none")
            actor.m2E0 = x(0);
        run([&] { return std::string((w[0] == "none" ? event().hasPart(nullptr) : static_cast<Event&>(event()).checkActor(actor)) ? "1" : "0"); });
    } else if (op == "wifind") {
        const float at[3] = {w[0] == "none" ? 0.0f : f(0), w[0] == "none" ? 0.0f : f(1), w[0] == "none" ? 0.0f : f(2)};
        int32_t found = 0x7777;
        const bool other = Map::sInstance->stage->findRoom(found, w[0] == "none" ? nullptr : at);
        answer = std::string(other ? "1," : "0,") + hex(uint32_t(found));
    } else if (op == "winamed") {
        answer = Map::sInstance->stage->namedBy(int32_t(x(0)), int32_t(x(1))) ? "1" : "0";
    } else if (op == "wiagain") {
        plain([&] { albw::GameInput::followAgain(int32_t(x(0))); });
    } else if (op == "wicrack") {
        plain([] { Ui::sInstance->leavePart80(); });
    } else if (op == "wiclear") {
        plain([] { albw::PlayCamera::sInstance->view->clearStates108(); });
    } else if (op == "wiask") {
        gEvents.m10 = 1;
        run([] { return hex(uint32_t(albw::player::gameHost().call2FDB08(&event(), 0))); });
    } else if (op == "witurn") {
        plain([] { albw::player::gameHost().call1E8A70(albw::PlayCamera::sInstance->view); });
    } else if (op == "widrop") {
        plain([] { World::sInstance->dropOldField(); });
    } else {
        return false;
    }
    return true;
}

}  // namespace objtest
