// Our side of link_good_place_read.py's operation, run from startup_cli.cpp.
#include "link_good_place_ops.h"

#include <cstdlib>
#include <cstring>
#include <deque>
#include <map>
#include <sstream>

#include "crt/arm_float.h"
#include "game/collision/line.h"
#include "game/common/object_00709df8.h"
#include "game/common/stage_object.h"
#include "game/common/world_objects.h"
#include "game/player/player.h"
#include "game/player/player_host.h"
#include "game/player/player_states.h"
#include "game/player/player_step.h"
#include "game/player/state_machine.h"
#include "course_ops.h"
#include "link_frame_ops.h"
#include "link_made_ops.h"
#include "link_move_ops.h"
#include "links_ops.h"

namespace objtest {

namespace {

using namespace albw::player;
using albw::LineQuery;

const auto gGameLine = gStepParts.line;   // as the game has them, before any test
const auto gGameEdge = gStepParts.ballsAndEdge;

struct Answer {
    uint32_t met = 0;
    std::vector<albw::LineAnswer> told;
};
std::deque<std::vector<std::string>> gBalls;
std::deque<Answer> gLines, gMoved;
std::string gLog, gSaid;
bool gReal = false;

std::string hex(uint32_t v) {
    std::ostringstream s;
    s << std::hex << v;
    return s.str();
}
std::string bits(float f) { return hex(albw_f32_bits(f)); }
std::string three(const float* v) { return bits(v[0]) + "," + bits(v[1]) + "," + bits(v[2]); }
uint32_t number(const std::string& s) { return uint32_t(std::stoul(s, nullptr, 16)); }

void put(const std::string& name, uint32_t v) {
    Player& p = *linkMade();
    if (name.compare(0, 4, "last") == 0)
        std::memcpy(&p.m368[name[4] - 'x'], &v, 4);
    else if (name == "frames")
        p.m614->frames = v;
    else if (name == "keeps")
        p.m614->mBC[0xD0 - 0xBC] = uint8_t(v);
    else if (name == "a160")
        std::get<SwordAction>(*p.m614->slot).m160 = int32_t(v);
    else if (name == "a144")
        std::get<StandInAction<6>>(*p.m614->slot).m144 = int32_t(v);
    else if (name[0] == 'm' && name != "mcd" && name != "most" && linkMovePut(*p.m604, number(name.substr(1)), v))
        return;
    else
        linkFramePut(name, p, v);
}

void called(const std::string& name, const std::string& given) {
    const Player& p = *linkMade();
    gLog += (gLog.empty() ? "" : " ") + name + ":" + given + ":" + three(p.m3D0) + "," + three(p.m3DC);
}

std::string asked(const LineQuery& q, uint32_t layers) {
    return hex(q.place ? 1 : 0) + "," + hex(q.m08) + "," + hex(q.number) + "," + hex(q.m10) + "," + hex(q.mask) + "," + hex(q.m18 != nullptr) + "," + three(q.to) + "," +
           three(q.from) + "," + bits(q.m24) + "," + hex(q.gathered) + "," + hex(q.m29) + "," + hex(layers);
}

uint32_t answered(std::deque<Answer>& from, const LineQuery& q) {
    if (from.empty())
        return 0;
    const Answer a = from.front();
    from.pop_front();
    for (const albw::LineAnswer& t : a.told)
        gSaid += q.listener->met(t) ? "1" : "0";
    return a.met;
}

bool line(const LineQuery& q, uint32_t layers) {
    called("line", asked(q, layers));
    return gReal ? gGameLine(q, layers) : answered(gLines, q);
}
bool ball(const LineQuery& q, float least, float most) {
    called("ball", asked(q, 0xFF) + "," + bits(q.m2C) + "," + three(q.m30) + "," + bits(least) + "," + bits(most));
    return answered(gMoved, q) != 0;
}
void balls(PlayerPart604&, int32_t tells, int32_t pushed) {
    called("balls", hex(uint32_t(tells)) + "," + hex(uint32_t(pushed)));
    if (gBalls.empty())
        return;
    const std::vector<std::string> w = gBalls.front();
    gBalls.pop_front();
    for (size_t i = 0; i + 1 < w.size(); i += 2)
        put(w[i], number(w[i + 1]));
}

void quiet() {
    gBalls.clear();
    gLines.clear();
    gMoved.clear();
    gReal = false;
}

void gone(const std::string& what, Player& p) {
    if (what == "world") albw::Object00709DF8::sInstance = nullptr;
    else if (what == "map") albw::Object0070C8E0::sInstance = nullptr;
    else if (what == "him") p.m604->player = nullptr;
    else if (what == "machine") p.m614 = nullptr;
    else if (what == "place") p.m604->place = nullptr;
    else if (what == "last") p.m604->lastPlace = nullptr;
    else if (what == "speed") p.m604->speed = nullptr;
    else if (what == "pair") p.m604->m60 = nullptr;
    else if (what == "action") p.m614->slot = nullptr;
    else if (what == "moves") p.m604 = nullptr;
    else std::abort();
}

}  // namespace

bool linkGoodPlaceOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(text);
    std::string op, verb;
    in >> op;
    if (op != "lgp")
        return false;
    in >> verb;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    const auto x = [&](size_t i) { return number(w.at(i)); };
    const sead::ScopedCurrentHeapSetter current(courseHeap());
    Player& p = *linkMade();
    answer = "-";
    if (verb == "on") {
        quiet();
        gStepParts.line = line;
        gStepParts.balls = balls;
        gStepParts.ball = ball;
    } else if (verb == "put") {
        for (size_t i = 0; i + 1 < w.size(); i += 2)
            put(w[i], x(i + 1));
    } else if (verb == "was") {
        p.m614->current = int16_t(x(0));
        if (kStates[x(0)].kind != 2 || !std::holds_alternative<SwordAction>(*p.m614->slot)) {   // the sword's only once: its target joins the heap
            new (p.m614->slot) ActionSlot;   // the one there goes without a word
            p.m614->buildAction(kStates[x(0)].kind);
        }
    } else if (verb == "number") {
        albw::StageObject& stage = *albw::Object0070C8E0::sInstance->stage;
        stage.rooms[stage.room].number = int32_t(x(0));
    } else if (verb == "quiet") {
        quiet();
    } else if (verb == "balls") {
        gBalls.push_back(w);
    } else if (verb == "line" || verb == "ball") {
        Answer a;
        a.met = x(0);
        for (size_t i = 1; i < w.size(); i += 10) {
            albw::LineAnswer t;
            for (size_t k = 0; k < 3; ++k) {
                t.normal[k] = albw_f32_from_bits(x(i + k));
                t.place[k] = albw_f32_from_bits(x(i + 3 + k));
            }
            t.m1C = albw_f32_from_bits(x(i + 6));
            t.kind = uint16_t(x(i + 7));
            t.m24 = x(i + 8);
            t.number = x(i + 9);
            a.told.push_back(t);
        }
        (verb == "line" ? gLines : gMoved).push_back(a);
    } else if (verb == "real") {
        gReal = true;
    } else if (verb == "gone") {
        gone(w.at(0), p);
    } else {
        gLog.clear();
        gSaid.clear();
        const auto at = [&] { return std::vector<float>{albw_f32_from_bits(x(0)), albw_f32_from_bits(x(1)), albw_f32_from_bits(x(2))}; };
        uint32_t got = 0;
        if (verb == "edge")
            gGameEdge(*p.m604);
        else if (verb == "keep")
            got = p.m604->keepPlace(at().data(), x(3) != 0, x(4) != 0);
        else if (verb == "by")
            gameHost().call341A34(p.m604, at().data(), int32_t(x(3)), int32_t(x(4)));
        else if (verb == "fits")
            got = p.m604->ballMeets(at().data(), x(3) != 0);
        else if (verb == "none")
            got = p.m614->keepsNoPlace();
        else if (verb == "stays")
            got = p.m614->staysPut();
        else
            std::abort();
        linksLog().clear();
        linkMadeLog().clear();
        answer = hex(got) + "|" + gLog + "|" + gSaid;
        linkMadeAnswered(answer, blocks, heaps);
    }
    return true;
}

}  // namespace objtest
