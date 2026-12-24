// Our side of link_safe_ground_read.py's operation, run from startup_cli.cpp.
#include "link_safe_ground_ops.h"

#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <sstream>

#include "crt/arm_float.h"
#include "game/collision/line.h"
#include "game/common/actors.h"
#include "game/common/object_00709df8.h"
#include "game/common/object_0070bb18.h"
#include "game/common/stage_object.h"
#include "game/common/world_objects.h"
#include "game/player/player.h"
#include "game/player/player_host.h"
#include "game/player/player_step.h"
#include "game/player/state_machine.h"
#include "course_ops.h"
#include "link_made_ops.h"
#include "links_ops.h"

namespace objtest {

namespace {

using namespace albw::player;
using albw::LineQuery;

const auto gGameLine = gStepParts.line;   // as the game has them, before any test
const auto gGameBall = gStepParts.ball;
const auto gGameFloorLine = albw::StageObject::sLine;

std::deque<uint32_t> gBalls;
std::string gLog;
albw::Object70BB18* gLights = nullptr;
std::vector<albw::Object006E62DC*> gThings;

std::string hex(uint32_t v) {
    std::ostringstream s;
    s << std::hex << v;
    return s.str();
}
std::string bits(float f) { return hex(albw_f32_bits(f)); }
std::string three(const float* v) { return bits(v[0]) + "," + bits(v[1]) + "," + bits(v[2]); }

std::string asked(const LineQuery& q) {
    return hex(q.place ? 1 : 0) + "," + hex(q.m08) + "," + hex(q.number) + "," + hex(q.m10) + "," + hex(q.mask) + "," + hex(q.m18) + "," + three(q.to) + "," +
           three(q.from) + "," + bits(q.m24) + "," + hex(q.gathered) + "," + hex(q.m29);
}
void called(const std::string& name, const std::string& given) {
    gLog += (gLog.empty() ? "" : " ") + name + ":" + given + ":" + three(linkMade()->m3D0);
}

bool line(const LineQuery& q, uint32_t layers) {
    called("line", asked(q) + "," + hex(layers));
    return gGameLine(q, layers);
}
bool floorLine(const LineQuery& q, uint32_t layers) {
    called("line", asked(q) + "," + hex(layers));
    return gGameFloorLine(q, layers);
}
bool ball(const LineQuery& q, float least, float most) {
    called("ball", asked(q) + "," + bits(q.m2C) + "," + three(q.m30) + "," + bits(least) + "," + bits(most));
    if (gBalls.empty())
        return gGameBall(q, least, most);
    const uint32_t met = gBalls.front();
    gBalls.pop_front();
    return met != 0;
}

void gone(const std::string& what, Player& p) {
    if (what == "world") albw::Object00709DF8::sInstance = nullptr;
    else if (what == "map") albw::Object0070C8E0::sInstance = nullptr;
    else if (what == "actors") albw::Object00706E20::sInstance = nullptr;
    else if (what == "lights") albw::Object70BB18::sInstance = nullptr;
    else if (what == "stage") albw::Object0070C8E0::sInstance->stage = nullptr;
    else if (what == "moves") p.m604 = nullptr;
    else if (what == "machine") p.m614 = nullptr;
    else if (what == "action") p.m614->slot = nullptr;
    else if (what == "him") p.m604->player = nullptr;
    else std::abort();
}

// What the original's op compares after a call.
std::string after(uint32_t got, bool lit) {
    std::string out = hex(got) + "|" + gLog + "|";
    const albw::Object0070C8E0* const map = albw::Object0070C8E0::sInstance;
    if (map && map->stage)
        out += three(map->stage->highest);
    out += "|";
    if (lit)
        for (size_t i = 0; i < gThings.size(); ++i)
            out += (i ? " " : "") + three(gThings[i]->places[0]);
    return out;
}

}  // namespace

bool linkSafeGroundOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(text);
    std::string op, verb;
    in >> op;
    if (op != "lsg")
        return false;
    in >> verb;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    const auto f = [&](size_t i) { return albw_f32_from_bits(x(i)); };
    const sead::ScopedCurrentHeapSetter current(courseHeap());
    Player& p = *linkMade();
    answer = "-";
    if (verb == "on") {
        gBalls.clear();
        gStepParts.line = line;
        gStepParts.ball = ball;
        albw::StageObject::sLine = floorLine;
    } else if (verb == "ball") {
        for (size_t i = 0; i < w.size(); ++i)
            gBalls.push_back(x(i));
    } else if (verb == "highest") {
        for (size_t i = 0; i < 3; ++i)
            albw::Object0070C8E0::sInstance->stage->highest[i] = f(i);
    } else if (verb == "hearts") {
        p.m598 = uint8_t(x(0));
    } else if (verb == "count") {
        p.m614->m5C = x(0);
    } else if (verb == "nolight") {
        gLights->m98[x(0)] = nullptr;
    } else if (verb == "lights") {
        gLights = ::new albw::Object70BB18;   // never destroyed
        albw::Object70BB18::sInstance = gLights;
        const int32_t n = int32_t(x(0));
        gLights->m90 = n;
        gLights->m98 = new albw::Object70BB18Entry*[8];
        gThings.clear();
        for (int32_t i = 0; i < n; ++i) {
            albw::Object70BB18Entry* const entry = new albw::Object70BB18Entry;
            gLights->m98[i] = entry;
            for (int k = 0; k < 2; ++k) {
                if (!(x(1) >> (2 * i + k) & 1))
                    continue;
                albw::Object006E62DC* thing;
                if (k == 0) {
                    auto* const dark = ::new albw::Object006E757C;
                    entry->m20 = dark;
                    thing = dark;
                } else {
                    thing = entry->m24 = ::new albw::Object006E62DC;
                }
                thing->distance = f(2);
                for (int c = 0; c < 3; ++c) {
                    thing->way[c] = f(size_t(3 + c));
                    thing->places[0][c] = 0.0f;
                }
                gThings.push_back(thing);
            }
        }
    } else if (verb == "gone") {
        gone(w.at(0), p);
    } else {
        gLog.clear();
        uint32_t got = 0;
        const auto at = [&] { return std::vector<float>{f(0), f(1), f(2)}; };
        if (verb == "back")
            p.backToSafeGround(x(0));
        else if (verb == "put")
            p.putAt(at().data(), x(3));
        else if (verb == "host")
            gameHost().call1DE378(&p, at().data(), x(3));
        else if (verb == "above")
            p.m604->markAbove();
        else if (verb == "fit") {
            PlayerPart604& moves = *p.m604;
            const PlayerPart604::Place* const place = &moves.safePlace();
            got = place == &moves.good ? 0x68u : place == &moves.spare ? 0x130u : 0x90u + 0x28u * uint32_t(place - moves.older);
        } else if (verb == "sand") {
            albw::LineAnswer met;
            met.place[1] = f(0);
            met.number = x(1);
            got = uint32_t(p.sandUnderfoot(&met));
        } else if (verb == "floor")
            got = albw_f32_bits(albw::Object0070C8E0::sInstance->stage->floorUnder(at().data(), x(3)));
        else if (verb == "met") {
            albw::LineAnswer met;
            for (int i = 0; i < 3; ++i)
                met.place[i] = f(size_t(i));
            got = uint32_t(albw::Object0070C8E0::sInstance->stage->slot08(&met));
        } else if (verb == "tick")
            countDown(p.m614->m58, p.m614->m5C, x(0));
        else if (verb == "htick")
            gameHost().call377308(&p.m614->m54, p.m614->m58, p.m614->m5C, x(0));
        else
            std::abort();
        linksLog().clear();
        linkMadeLog().clear();
        answer = after(got, verb != "fit");
        linkMadeAnswered(answer, blocks, heaps);
    }
    return true;
}

}  // namespace objtest
