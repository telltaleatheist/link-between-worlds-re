// Our side of the operation of tests/objects/link_frame_read.py: Link's own frame, its parts and its answers.
#include "link_frame_ops.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <sstream>
#include <utility>

#include "crt/arm_float.h"
#include "game/app/game_input.h"
#include "game/common/actors.h"
#include "game/common/object_0070a500.h"
#include "game/common/object_00709df8.h"
#include "game/common/play_camera.h"
#include "game/common/way_math.h"
#include "game/common/world_objects.h"
#include "game/effect/effect_system.h"
#include "game/globals/globals.h"
#include "game/player/hit_receiver.h"
#include "game/player/player.h"
#include "game/player/player_host.h"
#include "game/player/player_model.h"
#include "game/player/player_parts.h"
#include "game/player/state_machine.h"
#include "game/sound/sound_system.h"
#include "course_ops.h"
#include "life_ops.h"
#include "link_made_ops.h"
#include "links_ops.h"
#include "made_player.h"
#include "quiet_actor.h"

namespace objtest {

namespace {

using namespace albw::player;
using albw::Object00706E20;
using albw::Object00709DF8;
using albw::Object0070B728;

const PlayerParts gGame = gPlayerParts;   // as the game has them, before any test
Bare<albw::PlayCamera> gCamera;
Bare<albw::CameraView> gView;
Bare<albw::Object0070B728Part44> gOther;
std::unique_ptr<albw::Actor> gHeld;
bool gInTable;
int32_t gKind;
std::vector<uint32_t> gWalls, gPlace, gWay;
float gWalks;   // above 0: how far a frame he goes where the stick says

std::string hex(uint32_t v) {
    char b[12];
    std::snprintf(b, sizeof b, "%x", unsigned(v));
    return b;
}
uint32_t a3(const void* p) { return p ? sead::Heap::address3dsOf(p) : 0; }
void note(const std::string& text) { linksLog() += (linksLog().empty() ? "" : " ") + text; }
std::string three(const float* v) { return hex(albw_f32_bits(v[0])) + "," + hex(albw_f32_bits(v[1])) + "," + hex(albw_f32_bits(v[2])); }
void put(float* to, const std::vector<uint32_t>& from, size_t at) {
    for (size_t i = 0; i < 3; ++i)
        to[i] = albw_f32_from_bits(from.at(at + i));
}

void answers() {
    gPlayerParts.stepMachine = [](StateMachine& machine, HitReceiver* hits, uint32_t busy) {
        note("2927a0," + hex(a3(&machine)) + "," + hex(a3(hits)) + "," + hex(busy) + "," + hex(uint16_t(machine.slot ? machine.action().request : 0)));
        Player& p = *linkMade();
        if (gWalks != 0.0f && p.m5FC->m24 != 0.0f) {
            p.m3E8 = p.m5FC->m2C;
            albw::way_along(p.m59C, p.m5FC->m2C, p.m5FC->m24 * gWalks);
        }
    };
    gPlayerParts.updateCE = [](StateMachine& machine) { note("2904f8," + hex(a3(&machine))); };
    gPlayerParts.stateKind = [](StateMachine& machine) {
        note("53f5e0," + hex(a3(&machine)));
        return gKind;
    };
    gPlayerParts.placeAsked = [](StateMachine& machine, float place[3]) {
        note("53f758," + hex(a3(&machine)) + "," + hex(place == linkMade()->m618->place ? a3(linkMade()->m618) + 0x14 : 1));
        put(place, gPlace, 1);
        return uint8_t(gPlace.at(0));
    };
    gPlayerParts.step = [](PlayerPart604& moves, bool flag2, bool is8) { note("342c24," + hex(a3(&moves)) + "," + hex(flag2) + "," + hex(is8)); };
    gPlayerParts.show = [](Player& player) { note("1dc9c8," + hex(a3(&player))); };
    gPlayerParts.holdWay = [](float out[3], const float way[3], const float to[3], float a, float b, int32_t c) {
        note("4d891c," + three(way) + "," + three(to) + "," + hex(albw_f32_bits(a)) + "," + hex(albw_f32_bits(b)) + "," + hex(uint32_t(c)));
        put(out, gWay, 0);
    };
    gPlayerParts.nothingUnder = [](Player& player, const float place[3], float radius, int32_t one) {
        note("52e454," + hex(a3(&player)) + "," + three(place) + "," + hex(albw_f32_bits(radius)) + "," + hex(uint32_t(one)));
        const bool is = gWalls.at(0) != 0;
        if (gWalls.size() > 1)
            gWalls.erase(gWalls.begin());
        return is;
    };
}

template <class T>
std::pair<void*, size_t> at(T& field) {
    return {&field, sizeof field};
}

// link_frame_read.py's FIELDS.
std::pair<void*, size_t> field(const std::string& n, Player& p) {
    if (n.size() > 2 && n[0] == 'b' && n[1] >= '0' && n[1] <= '2') {
        ButtonSlot& b = p.m694[n[1] - '0'];
        const std::string is = n.substr(2);
        return is == "n" ? at(b.number) : is == "has" ? at(b.m05) : is == "ask" ? at(b.m06) : is == "a" ? at(b.m08) : at(b.m09);
    }
    const std::pair<const char*, float*> threes[] = {{"at", p.m3D0},        {"speed", p.m3DC}, {"look", p.m70C}, {"pair", p.m59C},
                                                     {"wallat", p.m5F4 ? p.m5F4->m3B40 : nullptr}, {"wallway", p.m5F4 ? p.m5F4->m3B64 : nullptr},
                                                     {"place", p.m618 ? p.m618->place : nullptr}};
    for (const auto& [name, v] : threes)
        if (n.size() == std::strlen(name) + 1 && n.compare(0, n.size() - 1, name) == 0 && n.back() >= 'x' && n.back() <= 'z')
            return at(v[n.back() - 'x']);
    if (n == "quiet") return at(p.m6BB);
    if (n == "way") return at(p.m3E8);
    if (n == "held") return at(p.m620);
    if (n == "free") return at(p.m5AC.m04);
    if (n == "tofree") return at(p.m59C[3]);
    if (n == "wallnow") return at(p.m5AC.m00[1]);
    if (n == "wallx") return at(p.m5AC.m08[0]);
    if (n == "wallz") return at(p.m5AC.m08[2]);
    if (n == "hearts") return at(p.m598);
    if (n == "most") return at(p.m599);
    if (n == "looks") return at(p.m6BF);
    if (n == "taken") return at(p.m6C2);
    if (n == "calm") return at(p.m6C3);
    if (n == "nowall") return at(p.m6C5);
    if (n == "nowall2") return at(p.m6C7);
    if (n == "pull") return at(p.m718);
    if (n == "item26") return at(p.part40C.m28[0x26]);
    if (n == "left") return at(p.m5F8->m10);
    if (n == "use") return at(p.m5F8->m14);
    if (n == "warned") return at(p.m5F8->m18);
    if (n == "wait") return at(p.m5F8->m1C);
    if (n == "filling") return at(p.m5F8->m20);
    if (n == "fillto") return at(p.m5F8->m28);
    if (n == "fillnow") return at(p.m5F8->m2C);
    if (n == "big") return at(p.m5F8->m38);
    if (n == "used") return at(p.m5F8->m39);
    if (n == "dead") return at(p.m5FC->m18);
    if (n == "slow") return at(p.m5FC->m1C);
    if (n == "slowof") return at(p.m5FC->m20);
    if (n == "far") return at(p.m5FC->m24);
    if (n == "side") return at(p.m5FC->m28);
    if (n == "stickway") return at(p.m5FC->m2C);
    if (n == "addx") return at(p.m5FC->m30);
    if (n == "addy") return at(p.m5FC->m34);
    if (n == "ground") return at(p.m604->ground.flags);
    if (n == "groundis") return at(p.m604->ground.m04);
    if (n == "groundkind") return at(p.m604->ground.kind);
    if (n == "weight") return at(p.m604->m158[1]);
    if (n == "stood") return at(p.m604->m168);
    if (n == "state") return at(p.m614->current);
    if (n == "m20") return at(p.m614->m20);
    if (n == "m7c") return at(p.m614->m7C);
    if (n == "mcd") return at(p.m614->mBC[0xCD - 0xBC]);
    if (n == "request") return at(p.m614->action().request);
    if (n == "frames") return at(p.m614->frames);
    if (n == "keeps") return at(p.m614->mBC[0xD0 - 0xBC]);
    if (n == "found") return at(p.m5F4->m3BAE);
    if (n == "foundword") return at(p.m5F4->m3BA4);
    if (n == "nohow") return at(p.m618->m30);
    if (n == "isplace") return at(p.m618->m2C);
    std::abort();
}

void gone(const std::string& what, Player& p) {
    if (what == "machine") p.m614 = nullptr;
    else if (what == "gauge") p.m5F8 = nullptr;
    else if (what == "stick") p.m5FC = nullptr;
    else if (what == "moves") p.m604 = nullptr;
    else if (what == "hits") p.m608 = nullptr;
    else if (what == "place") p.m618 = nullptr;
    else if (what == "contacts") p.m5F4 = nullptr;
    else if (what == "model") p.model = nullptr;
    else if (what == "effects") p.effects.m20 = nullptr;
    else if (what == "events") Object0070B728::sInstance = nullptr;
    else if (what == "world") Object00709DF8::sInstance = nullptr;
    else if (what == "sound") albw::sound::SoundSystem::sInstance = nullptr;
    else if (what == "camera") albw::PlayCamera::sInstance = nullptr;
    else if (what == "view") gCamera->view = nullptr;
    else if (what == "actors") Object00706E20::sInstance = nullptr;
    else if (what == "input") p.m5FC->input = nullptr;
    else if (what == "part") p.m618->part = nullptr;
    else if (what == "action") p.m614->slot = nullptr;
    else std::abort();
}

albw::PoolEntry40& entry(uint32_t i) { return albw::Object70A500::sInstance->pool40->entries[i]; }

}  // namespace

void linkFramePut(const std::string& name, Player& player, uint32_t v) {
    const auto [to, size] = field(name, player);
    std::memcpy(to, &v, size);
}

bool linkFrameOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(text);
    std::string op, verb;
    in >> op;
    if (op != "lf")
        return false;
    in >> verb;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    const sead::ScopedCurrentHeapSetter current(courseHeap());
    Player& p = *linkMade();
    answer = "-";
    if (verb == "on") {
        gKind = 0;
        gWalks = 0.0f;
        gWalls = {0};
        gPlace = {0, 0, 0, 0};
        gWay = {0, 0, 0};
        gInTable = false;
        answers();
        albw::init_globals_005E32F8();
        auto& sound = *albw::sound::SoundSystem::sInstance;
        while (sound.takeEntry()) {
        }
        sound.ring40->m84 = 0;
        sound.ring40->m85 = 0;
        albw::PlayCamera::sInstance = &gCamera.clear();
        gCamera->view = &gView.clear();
    } else if (verb == "put") {
        for (size_t i = 0; i + 1 < w.size(); i += 2)
            linkFramePut(w[i], p, x(i + 1));
    } else if (verb == "gone") {
        gone(w.at(0), p);
    } else if (verb == "button") {
        p.m694[x(0)].player = x(1) ? &p : nullptr;
    } else if (verb == "whole") {
        const PlayerParts answered = gPlayerParts;
        gPlayerParts = gGame;
        gPlayerParts.stepMachine = answered.stepMachine;
        gPlayerParts.updateCE = answered.updateCE;
        gPlayerParts.show = answered.show;
    } else if (verb == "walks") {
        gWalks = albw_f32_from_bits(x(0));
    } else if (verb == "stick") {
        auto& pad = *static_cast<sead::ControllerBase*>(p.m5FC->input);
        for (size_t i = 0; i < 2; ++i)
            pad.leftStick[i] = albw_f32_from_bits(x(i));
    } else if (verb == "corners") {
        const uint32_t angles[] = {x(0), x(1)};
        std::memcpy(albw::g_00710DA8 + 0xC, angles, sizeof angles);
    } else if (verb == "yaw") {
        gView->yaw = x(0);
    } else if (verb == "head") {
        auto* const m = const_cast<float*>(reinterpret_cast<const float*>(gameSlotHost().jointMatrix88(p.model)));
        for (size_t i = 0; i < 3; ++i)
            m[3 + 4 * i] = albw_f32_from_bits(x(i));
    } else if (verb == "event") {
        Object0070B728::sInstance->m44 = w.at(0) == "n"   ? nullptr
                                         : w[0] == "o" ? &gOther.get()
                                                       : static_cast<albw::Object0070B728Part44*>(p.m614->parts[x(0)]);
    } else if (verb == "flag") {
        Object0070B728::sInstance->setFlag(x(0), x(1) != 0);
    } else if (verb == "room") {
        Object00709DF8::sInstance->room.kind = int8_t(x(0));
        Object00709DF8::sInstance->room.number = int32_t(x(1));
    } else if (verb == "held") {
        gHeld.reset();
        if (w.at(0) == "a")
            gHeld = std::make_unique<QuietActor<albw::Actor>>();
        else if (w[0] == "m")
            gHeld = std::make_unique<QuietActor<albw::Actor006F64F4>>();
        else if (w[0] == "h")
            gHeld = std::make_unique<QuietActor<albw::Actor007260D0>>();
        gInTable = gHeld != nullptr;
        if (gHeld)
            gHeld->m2CC = x(1);
        if (auto* const held = dynamic_cast<albw::Actor007260D0*>(gHeld.get()))
            held->m4F1 = uint8_t(x(2));
    } else if (verb == "run") {
        p.run = {w.at(0) == "n" ? nullptr : &entry(x(0)), x(1)};
    } else if (verb == "entry") {
        albw::PoolEntry40& e = entry(x(0));
        e.number = x(1);
        e.m3C = x(2);
        e.set = w.at(3) == "n" ? nullptr : &linksSet(x(3));
        e.id = int32_t(x(4));
    } else if (verb == "say") {
        std::vector<uint32_t> v;
        for (size_t i = 1; i < w.size(); ++i)
            v.push_back(x(i));
        if (w[0] == "kind")
            gKind = int32_t(v.at(0));
        else
            (w[0] == "wall" ? gWalls : w[0] == "place" ? gPlace : gWay) = v;
    } else if (verb == "slot") {
        const ButtonSlot* const s = p.slotOf(int32_t(x(0)));
        answer = hex(s ? uint32_t(s - p.m694) : 0xFF);
    } else {
        linksLog().clear();
        auto* const actors = Object00706E20::sInstance;
        albw::Actor* const kept = actors ? actors->begin[1] : nullptr;
        if (actors && gInTable)
            actors->begin[1] = gHeld.get();
        if (verb == "calc") {
            p.calc();
            answer = "0;";
        } else if (verb == "play") {
            uint32_t moved = 0;
            for (uint32_t i = 0; i < x(0); ++i)
                if (p.mayCalc()) {
                    p.calc();
                    ++moved;
                }
            answer = hex(moved) + ";";
        } else if (verb == "ask") {
            answer = hex(p.askWall(x(0) != 0, int32_t(x(1)))) + ";";
        } else if (verb == "ahead") {
            answer = hex(p.wallAhead(int32_t(x(0)))) + ";";
        } else {
            std::abort();
        }
        if (actors)
            actors->begin[1] = kept;
        for (uint32_t i = 0; i < 4; ++i)
            answer += (i ? " " : "") + hex(entry(i).link != nullptr) + "," + hex(entry(i).number) + "," + hex(entry(i).m3C);
        linkMadeLog() = linksLog();
        linksLog().clear();
        linkMadeAnswered(answer, blocks, heaps);
    }
    return true;
}

}  // namespace objtest
