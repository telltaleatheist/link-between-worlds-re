// Our side of the operations of tests/objects/place_request.py.
#include "place_request_ops.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <new>
#include <sstream>

#include "block_image.h"
#include "course_ops.h"
#include "crt/arm_float.h"
#include "fade_ops.h"
#include "game/app/engine_singleton.h"
#include "game/collision/collision_mgr.h"
#include "game/common/fader_set.h"
#include "game/common/fader_tasks.h"
#include "game/common/layout_holder.h"
#include "game/common/object_00709df8.h"
#include "game/common/place_request.h"
#include "game/common/world_kind.h"
#include "game/common/play_camera.h"
#include "game/common/stage_object.h"
#include "game/common/way_in_event.h"
#include "game/common/world_start.h"
#include "game/layout/pane.h"
#include "game/sdk/ctr_host.h"
#include "game/sound/sound_system.h"
#include "made_player.h"
#include "play_camera_ops.h"
#include "way_in_ops.h"

namespace objtest {

namespace {

using albw::FaderSet;
using albw::PlayCamera;
using albw::Room;
using albw::WayInEvent;
using Event = albw::Object0070B728Part44;
using Events = albw::Object0070B728;
using Link = albw::Object0070FB60;
using Map = albw::Object0070C8E0;
using World = albw::Object00709DF8;

constexpr uint32_t kEvent = 0x203F8000;   // place_request.py's EVENT
constexpr float kFlat[3] = {1.0f, 2.0f, -3.0f};
constexpr uint32_t kFlatTurn = 0x12345678;

std::string hex(uint32_t v) {
    char b[12];
    std::snprintf(b, sizeof b, "%x", unsigned(v));
    return b;
}
uint32_t bits(float f) { return albw_f32_bits(f); }

std::string gSaid;
void said(const std::string& line) { gSaid += (gSaid.empty() ? "" : " ") + line; }

Events gEvents;
Event gOther;
MadeMachine gMachine;
float gPlace[3];
bool gMay = false, gWalking = false;
alignas(WayInEvent) unsigned char gEventBytes[sizeof(WayInEvent)];
WayInEvent& event() { return *reinterpret_cast<WayInEvent*>(gEventBytes); }
sead::TaskMgr* gMgr = nullptr;
albw::TaskCourse* gCourse = nullptr;
std::vector<albw::StageState> gStates;
std::vector<albw::PlaceFlags> gFlags[8];
albw::PlaceFlagList gLists[8];
void* gListAt[16];
size_t gListCount = 0;
sead::TaskBase* gStage = nullptr;
sead::ListNode gNoRoom;
std::vector<const sead::ListNode*> gTargets;   // what the collision's list is given
const void* gTaken = nullptr;                  // the stage, that may be gone

bool may() {
    said("may1,0");
    return gMay;
}

std::string roomText(const Room& r) { return hex(uint8_t(r.kind)) + "," + hex(uint32_t(r.number)) + "," + hex(uint16_t(r.m08)) + "," + hex(r.m0A); }

std::string taskName(const sead::TaskBase* t) {
    if (!t)
        return "-";
    if (!fade_ops::gMade.empty() && t == fade_ops::gMade[0])
        return "p";
    return t == gCourse ? "c" : t == gStage ? "s" : t == gMgr->nullFader ? "n" : "?";
}

std::string faderText(const sead::Task& t) {
    std::string out = hex(t.m1E9) + "," + hex(t.m1E8) + "," + hex(t.state) + "," + hex(uint32_t(t.m1D4)) + "," + hex(bits(t.m1E4)) + "," + taskName(t.m70);
    if (!t.m1E9)
        return out;
    const sead::TaskCreateArg& a = t.createArg;
    const uint32_t factory = !a.factory ? 0u : a.factory == albw::createTaskCourse ? 0x006881E4u : a.factory == albw::createTaskStage ? 0x00688770u : 1u;
    out += "," + hex(a.m00) + "," + hex(factory) + ",";
    for (const sead::TaskCreateArgEntry& e : a.entries)
        out += hex(e.parentHeap ? e.parentHeap->objectAddress3ds : 0) + hex(e.size) + hex(e.reserve) + hex(e.adjustSize) + hex(e.adjust) + hex(e.fromTop) + hex(e.none);
    const char* const to = !a.result ? "-" : a.result == &World::sInstance->course ? "world" : gCourse && a.result == &gCourse->stage ? "course" : "?";
    out += "," + hex(uint32_t(a.heapIndex)) + "," + taskName(a.parent) + "," + hex(uint32_t(reinterpret_cast<uintptr_t>(a.parameter))) + "," +
           (a.fader ? hex(a.fader == &t) : std::string("-")) + "," + (t.m70 ? taskName(a.from) : std::string("gone")) + "," + hex(a.linked != nullptr) + "," + hex(uint32_t(a.m74)) + "," +
           hex(a.m78) + "," + hex(a.callback != nullptr) + "," + to;
    return out;
}

albw::LoadingFaderSteps& loading() { return static_cast<albw::LoadingFaderSteps&>(*FaderSet::sInstance->tasks[0]); }

std::string iconText() {
    const albw::FaderLoadIconNode* const node = loading().layout;
    if (!node)
        return "-";
    return hex(node->front->flags) + hex(node->back->flags) + hex(node->frontBack->flags) + "," + hex(node->m1C->flags & 0xFF);
}

std::string state() {
    std::string out = gSaid;
    gSaid.clear();
    const World* const world = World::sInstance;
    out += ";" + (world ? roomText(world->next) + "/" + hex(world->m63) + "," + hex(world->m64) : std::string("-"));
    out += ";" + (Map::sInstance ? hex(Map::sInstance->m7ABE) : std::string("-"));
    out += ";" + hex(gMachine->m88) + "," + hex(bits(gMachine->m8C));
    if (Events::sInstance)
        out += std::string(";") + (!gEvents.m44 ? "-" : gEvents.m44 == &event() ? "e" : "o") + "," + hex(uint32_t(gEvents.queues[0].count)) + "," +
               hex(uint32_t(gEvents.queues[1].count));
    if (gCourse) {
        out += ";" + hex(gCourse->m60) + "," + hex(gCourse->m30) + " " + (gStage ? hex(gStage->m60) + "," + hex(gStage->m30) : std::string("-"));
        out += ";" + (world ? taskName(world->course) + "," + taskName(gCourse->stage) : std::string("-"));
        if (FaderSet::sInstance) {
            for (const sead::TaskBase* t : FaderSet::sInstance->tasks)
                out += ";" + faderText(static_cast<const sead::Task&>(*t));
            out += ";" + faderText(*gMgr->nullFader) + ";" + iconText();
        }
    }
    return out;
}

template <class F>
void eachFader(F f) {
    for (sead::TaskBase* t : FaderSet::sInstance->tasks)
        f(static_cast<sead::Task&>(*t));
    f(*gMgr->nullFader);
}

void lack(const std::string& what) {
    if (what == "world")
        World::sInstance = nullptr;
    else if (what == "events")
        Events::sInstance = nullptr;
    else if (what == "map")
        Map::sInstance = nullptr;
    else if (what == "camera")
        PlayCamera::sInstance = nullptr;
    else if (what == "link")
        Link::sInstance = nullptr;
    else if (what == "faders")
        FaderSet::sInstance = nullptr;
    else if (what == "engine")
        albw::EngineSingleton::sInstance = nullptr;
    else if (what == "stage")
        Map::sInstance->stage = nullptr;
    else if (what == "scene")
        albw::EngineSingleton::sInstance->m28 = nullptr;
    else if (what == "event")
        gMachine->parts[4] = nullptr;
    else
        std::abort();
}

}  // namespace

bool placeRequestOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(text);
    std::string op;
    in >> op;
    if (op.compare(0, 2, "pq") != 0)
        return false;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    const auto f = [&](size_t i) { return albw_f32_from_bits(x(i)); };
    const auto shown = [&](const std::string& got) {
        if (gWalking) {
            BlockImage img;
            wayInEventImage(img, event(), kEvent, 0);
            if (PlayCamera::sInstance)
                playCameraImage(img);
            std::ostringstream out;
            img.print(out);
            blocks = out.str();
        }
        answer = got + ";" + state() + ";" + (WayInEvent::pace ? hex(uint32_t(WayInEvent::pace - albw::kWayInPace)) : std::string("-"));
    };
    const auto yes = [&](bool got) { shown(got ? "1" : "0"); };
    const auto entrance = [&](uint32_t angle, uint32_t room) {
        albw::StageEntrance e;
        for (size_t i = 0; i < 3; ++i)
            e.position[i] = e.position2[i] = f(i);
        e.angle = angle;
        e.arg1 = 0x11;
        e.room = int16_t(room);
        e.unique = 0x22;
        e.link = 0x33;
        return e;
    };
    World* const world = World::sInstance;
    answer = "-";
    if (op == "pqready") {
        gWalking = PlayCamera::sInstance != nullptr;
        Events::sInstance = &gEvents;
        gEvents.m10 = 1;
        sead::ScopedCurrentHeapSetter current(courseHeap());
        new (gEventBytes) WayInEvent(kEvent);
        WayInEvent::pace = nullptr;
    } else if (op == "pqparts") {
        albw::gPlaceParts = {
            [](albw::sound::SoundSystem* system, const Room& to) { said("stage" + hex(system == albw::sound::SoundSystem::sInstance) + "," + roomText(to)); },
            [](albw::sound::SoundSystem* system, const Room& to) { said("place" + hex(system == albw::sound::SoundSystem::sInstance) + "," + roomText(to)); },
            [](albw::StageObject* stage, int32_t room, int32_t how) {
                said("ready" + hex(stage == Map::sInstance->stage) + "," + hex(uint32_t(room)) + "," + hex(uint32_t(how)));
            },
            [](albw::FollowView& view, float place[3], int32_t& turn) {
                said("flat" + hex(&view == PlayCamera::sInstance->view->states->slots[0].view()) + "," + hex(uint32_t(turn)));
                std::memcpy(place, kFlat, sizeof kFlat);
                turn = int32_t(kFlatTurn);
            }};
    } else if (op == "pqlink") {
        if (w.at(0) == "none") {
            Link::sInstance = nullptr;
            return true;
        }
        albw::player::StateMachine& machine = gMachine.renew();
        Link::sInstance->m14 = w[0] == "bare" ? nullptr : &machine;
        Link::sInstance->m1C = gPlace;
        machine.parts[4] = static_cast<Event*>(&event());
        gMachine.host.may = may;
        if (w[0] != "bare") {
            machine.current = int16_t(x(0));
            gMay = x(1) != 0;
        }
    } else if (op == "pqat") {
        Link::sInstance->m1C = w.at(0) == "none" ? nullptr : gPlace;
        if (w[0] != "none")
            for (uint32_t i = 0; i < 3; ++i)
                gPlace[i] = f(i);
    } else if (op == "pqangle") {
        PlayCamera::sInstance->view->pitch = x(0);
        PlayCamera::sInstance->view->yaw = x(1);
    } else if (op == "pqevents") {
        Events::sInstance = w.at(0) == "none" ? nullptr : &gEvents;
        for (Event* e : {static_cast<Event*>(&event()), &gOther})
            for (size_t q = 0; q < 2; ++q)
                if (e->nodes[q].next || e->nodes[q].prev)
                    gEvents.queues[q].erase(&e->nodes[q]);
        gEvents.m44 = w[0] == "run" ? &event() : w[0] == "other" ? &gOther : nullptr;
        gEvents.m10 = w[0] != "shut";
        if (w.size() > 1)
            gEvents.queues[x(1)].pushBack(&event().nodes[x(1)]);
    } else if (op == "pqtasks") {
        gMgr = fade_ops::gMade.empty() ? albw::EngineSingleton::sInstance->m28->taskMgr : fade_ops::gMade[0]->taskMgr;
        albw::gWorldParts.prepareCourse = [](albw::TaskCourse&) {};
        albw::gWorldParts.enterCourse = [](albw::TaskCourse&) {};
        sead::TaskCreateArg arg = fade_ops::testArg(fade_ops::gHeap);
        arg.factory = albw::createTaskCourse;
        arg.parent = fade_ops::taskAt(w.at(0));
        arg.result = &world->course;
        gCourse = static_cast<albw::TaskCourse*>(gMgr->createTask(arg));
        if (x(1)) {
            arg.factory = albw::createTask0068828C;
            arg.parent = x(1) == 1 ? gCourse : nullptr;
            arg.result = &gCourse->stage;
            gStage = gMgr->createTask(arg);
        }
        shown(hex(gCourse->objectAddress3ds) + "," + hex(gStage ? gStage->objectAddress3ds : 0));
    } else if (op == "pqworld") {
        for (size_t i = 0; i + 1 < w.size(); i += 2) {
            const uint32_t v = x(i + 1);
            const std::string& k = w[i];
            Room* const rooms[] = {&world->room, &world->room24, &world->room30, &world->room3C, &world->room54};
            const char* const names[] = {"", "24", "30", "3c", "54"};
            for (size_t n = 0; n < std::size(rooms); ++n) {
                if (k == std::string("kind") + names[n])
                    rooms[n]->kind = int8_t(v);
                if (k == std::string("number") + names[n])
                    rooms[n]->number = int32_t(v);
            }
            if (k == "next")
                world->next.kind = int8_t(v);
            if (k == "m63")
                world->m63 = uint8_t(v);
            if (k == "m64")
                world->m64 = uint8_t(v);
        }
        if (Map::sInstance)
            Map::sInstance->m7ABE = 1;
    } else if (op == "pqask") {
        Room to;
        to.kind = int8_t(x(0));
        to.number = int32_t(x(1));
        to.m08 = 0x1234;
        to.m0A = 0x56;
        yes(world->ask(to, int32_t(x(2)), x(3) != 0));
    } else if (op == "pqto") {
        const int32_t fade = int32_t(x(1));
        yes(w[0] == "3c" ? world->askAnew3C(fade) : w[0] == "24" ? world->askAnew24(fade) : world->ask30(fade));
    } else if (op == "pqstage") {
        yes(albw::TaskCourse::changeStage(w.at(0) == "null" ? nullptr : gCourse, w[0] == "null" ? 0 : int32_t(x(0))));
    } else if (op == "pqcourse") {
        yes(albw::TaskCourse::change(w.at(0) == "null" ? nullptr : gCourse, &world->course, w[0] == "null" ? 0 : int32_t(x(0))));
    } else if (op == "pqagain") {
        for (sead::TaskBase* t : {static_cast<sead::TaskBase*>(gCourse), gStage})
            if (t) {
                t->m60 = 4;
                t->m30 &= ~1u;
            }
        eachFader([](sead::Task& t) {
            t.m1E9 = 0;
            t.state = 0;
            t.m70 = nullptr;
        });
    } else if (op == "pqfollow") {
        albw::gWorldParts.exitCourse = [](albw::TaskCourse&) {};
    } else if (op == "pqnew") {
        gCourse = static_cast<albw::TaskCourse*>(world->course);
        shown(hex(gCourse->objectAddress3ds));
    } else if (op == "pqstep") {
        gMgr->beforeCalc();
        eachFader([](sead::Task& t) {
            if (t.m1E9) {
                const sead::TaskBase* const old = t.m70;
                t.prepareDelegate.invoke();
                t.calc();
                if (old && !t.m70) {   // it went: its memory is let go of
                    gStage = nullptr;
                    gCourse = old == gCourse ? nullptr : gCourse;
                }
            }
        });
        gMgr->afterCalc();
        nn::os::SleepThread(1);   // the other threads run
        shown("-");
    } else if (op == "pqbusy") {
        static_cast<sead::Task*>(FaderSet::sInstance->tasks[x(0)])->m1E9 = uint8_t(x(1));
    } else if (op == "pqicon") {
        if (w.at(0) == "none") {
            loading().layout = nullptr;
            return true;
        }
        loading().showPlace(int8_t(x(0)), 0x77);
        shown("-");
    } else if (op == "pqpicture") {
        loading().layout->show(int32_t(x(0)));
        shown("-");
    } else if (op == "pqstates") {
        Map& map = *Map::sInstance;
        gStates.assign(8, albw::StageState());
        std::memset(static_cast<void*>(gStates.data()), 0xAA, sizeof(albw::StageState) * gStates.size());
        map.stateCount = x(0);
        map.states = gStates.data();
        gListCount = w.size() - 1;
        for (size_t i = 0; i < gListCount; ++i) {
            gFlags[i].assign(8, albw::PlaceFlags());
            std::memset(static_cast<void*>(gFlags[i].data()), 0xBB, sizeof(albw::PlaceFlags) * 8);
            gLists[i].count = x(i + 1);
            gLists[i].flags = gFlags[i].data();
            gListAt[i] = &gLists[i];
        }
        map.placeFlags.ptrNum = int32_t(gListCount);
        map.placeFlags.ptrNumMax = 0x10;
        map.placeFlags.ptrs = gListAt;
    } else if (op == "pqforget") {
        Map::sInstance->forgetStages();
        const auto bytes = [](const void* p, size_t n) {
            std::string out;
            char b[3];
            for (size_t i = 0; i < n; ++i) {
                std::snprintf(b, sizeof b, "%02x", static_cast<const uint8_t*>(p)[i]);
                out += b;
            }
            return out;
        };
        answer = bytes(gStates.data(), 0x38 * 8) + ";";
        for (size_t i = 0; i < gListCount; ++i)
            answer += (i ? "," : "") + bytes(gFlags[i].data(), 0x60);
    } else if (op == "pqway") {
        const albw::StageEntrance e = entrance(x(3), x(4));
        Map& map = *Map::sInstance;
        for (int i = 0; i < 3; ++i)
            map.m10[i] = map.m10[3 + i] = e.position[i];
        map.m28 = e.angle;
        map.m2C = 0x11;
        map.m2E[0] = e.room;
        map.m2E[1] = e.unique;
        map.m2E[2] = e.link;
    } else if (op == "pqdoor") {
        const albw::StageEntrance& e = Map::sInstance->stage->entrances[x(0)];
        Map& map = *Map::sInstance;
        for (int i = 0; i < 3; ++i) {
            map.m10[i] = e.position[i];
            map.m10[3 + i] = e.position2[i];
        }
        map.m28 = e.angle;
        map.m2C = e.arg1;
        map.m2E[0] = std::max<int16_t>(e.room, 0);
        map.m2E[1] = e.unique;
        map.m2E[2] = e.link;
        const uint16_t half[] = {uint16_t(e.arg1), uint16_t(map.m2E[0]), uint16_t(e.unique), uint16_t(e.link)};
        uint8_t bytes[0x24];
        std::memcpy(bytes, &map.m10, 0x18);
        std::memcpy(bytes + 0x18, &e.angle, 4);
        std::memcpy(bytes + 0x1C, half, 8);
        char b[3];
        answer.clear();
        for (uint8_t v : bytes) {
            std::snprintf(b, sizeof b, "%02x", v);
            answer += b;
        }
    } else if (op == "pqtold") {
        world->eventChanged(nullptr);
        shown("-");
    } else if (op == "pqwalk") {
        const float dir[3] = {f(5), f(6), f(7)};
        yes(Link::walkIn(Link::sInstance, entrance(x(3), x(4)), dir, f(8)));
    } else if (op == "pqenter") {
        const float dir[3] = {f(4), f(5), f(6)};
        yes(event().askWalk(entrance(0, x(3)), dir, x(7) != 0));
    } else if (op == "pqcrack") {
        yes(event().askCrack());
    } else if (op == "pqhold") {
        Link::holdForPlace(Link::sInstance);
        shown("-");
    } else if (op == "pqfree") {
        yes(gEvents.isFree(w.at(0) == "none" ? nullptr : w[0] == "event" ? static_cast<Event*>(&event()) : &gOther));
    } else if (op == "pqlook") {
        albw::PlacedLook look;
        std::memset(static_cast<void*>(&look), 0xAA, sizeof look);
        PlayCamera::tellLook(PlayCamera::sInstance, look);
        char b[3];
        answer.clear();
        for (size_t i = 0; i < sizeof look; ++i) {
            std::snprintf(b, sizeof b, "%02x", reinterpret_cast<const uint8_t*>(&look)[i]);
            answer += b;
        }
    } else if (op == "pqround") {
        const uint32_t start[3] = {1, 2, 3};
        float place[3];
        std::memcpy(place, start, sizeof place);
        int32_t turn = 4;
        PlayCamera::sInstance->view->flatLook(place, turn);
        uint8_t out[16];
        std::memcpy(out, place, 12);
        std::memcpy(out + 12, &turn, 4);
        char b[3];
        answer.clear();
        for (uint8_t v : out) {
            std::snprintf(b, sizeof b, "%02x", v);
            answer += b;
        }
        answer += ";" + gSaid;
        gSaid.clear();
    } else if (op == "pqput") {
        for (size_t i = 0; i + 1 < w.size(); i += 2)
            wayInField(event(), w[i], x(i + 1));
    } else if (op == "pqtargets") {
        sead::ListImpl& list = albw::CollisionMgr::sInstance->mBF3C;
        gTargets.clear();
        if (w.at(0) == "none")
            return true;
        const auto put = [&](sead::ListNode& node) {
            list.pushBack(&node);
            gTargets.push_back(&node);
        };
        put(gNoRoom);
        for (size_t i = 0; i < w.size(); ++i)
            put(Map::sInstance->stage->rooms[x(i)].node504);
    } else if (op == "pqkept") {
        world->memory[x(0)] = courseHeap();
        Map::sInstance->lastStage = Map::sInstance->stage;   // for the original's 5: never read
        gTaken = Map::sInstance->stage;
    } else if (op == "pqdown") {
        albw::StageObject* const stage = Map::sInstance->stage;
        if (!w.empty())
            Map::sInstance = nullptr;
        stage->~StageObject();
    } else if (op == "pqleft") {
        const Map* const map = Map::sInstance;
        answer = map ? hex(static_cast<const void*>(map->stage) == gTaken) + "," + hex(map->lastStage ? 5 : 0) : std::string("-");
        if (const albw::CollisionMgr* const collision = albw::CollisionMgr::sInstance) {
            const sead::ListImpl& list = collision->mBF3C;
            std::string seen;
            for (const bool forward : {true, false})
                for (const sead::ListNode* n = forward ? list.front() : list.back(); n != list.end(); n = forward ? n->next : n->prev) {
                    const auto at = std::find(gTargets.begin(), gTargets.end(), n);
                    seen += (seen.empty() ? "" : ",") + (at == gTargets.end() ? std::string("?") : hex(uint32_t(at - gTargets.begin())));
                }
            answer += ";" + hex(uint32_t(list.count)) + ":" + seen;
        }
        answer += ";" + hex(uint32_t(courseHeap()->disposers.count));
        heaps.push_back(courseHeap());
    } else if (op == "pqlack") {
        lack(w.at(0));
    } else {
        return false;
    }
    return true;
}

}  // namespace objtest
