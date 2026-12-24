// Our side of link_corner_read.py's operation, run from startup_cli.cpp.
#include "link_corner_ops.h"

#include <cstdlib>
#include <cstring>
#include <map>
#include <sstream>

#include "crt/arm_float.h"
#include "crt/arm_mathf.h"
#include "game/collision/line.h"
#include "game/common/way_math.h"
#include "game/player/player.h"
#include "game/player/player_host.h"
#include "game/sound/ground_sound.h"
#include "game/sound/sound_library.h"
#include "link_made_ops.h"
#include "link_move_ops.h"

namespace objtest {

namespace {

using namespace albw::player;

struct Field {
    void* at;
    uint32_t size;
};
std::map<uint32_t, Field> fieldsOf(PlayerPart604& m) {
    std::map<uint32_t, Field> f;
    const auto add = [&f](uint32_t at, auto* first, uint32_t n = 1) {
        for (uint32_t i = 0; i < n; ++i)
            f[at + uint32_t(sizeof *first) * i] = {first + i, sizeof *first};
    };
    add(0x164, &m.m164);
    add(0x165, &m.m165);
    add(0x168, &m.m168);
    add(0x16B, &m.m16B);
    add(0x170, m.m170, 3);
    add(0x1D4, m.m1D4, 3);
    add(0x1E0, &m.m1E0);
    add(0x1F4, &m.touchedActors.count);
    add(0x1F8, &m.touchedActors.room);
    add(0x200, m.touchedActors.items, m.touchedActors.kMost);
    add(0x324, &m.ground.flags);
    add(0x325, &m.ground.m01);
    add(0x328, &m.ground.m04);
    add(0x32C, m.ground.normal, 3);
    add(0x338, &m.ground.actor);
    add(0x33C, &m.ground.kind);
    add(0x340, &m.ground.m1C);
    add(0x344, &m.ground.m20);
    add(0x348, m.touches.normals[0], 3 * m.touches.kMost);
    add(0x3C0, m.touches.walls, m.touches.kMost);
    add(0x3CC, &m.touches.count);
    add(0x3D0, m.touches.actors, m.touches.kMost);
    add(0x3F8, &m.touches.actorCount);
    add(0x3FC, &m.touches.mB4);
    add(0x4B8, &m.m4B8);
    add(0x4B9, m.m4B9, 4);
    add(0x4C0, m.m4C0, 3);
    add(0x4CC, &m.m4CC);
    add(0x534, &m.m534);
    add(0x538, &m.m538);
    add(0x16C, &m.m16C);
    add(0x16D, &m.m16D);
    return f;
}

std::string hex(uint32_t v) {
    std::ostringstream s;
    s << std::hex << v;
    return s.str();
}
uint32_t bits(float f) { return albw_f32_bits(f); }
std::string three(const float* v) { return hex(bits(v[0])) + "," + hex(bits(v[1])) + "," + hex(bits(v[2])); }

// The line's answers, and what was asked.
struct Scripted {
    uint32_t hit, asks, way[3];
};
std::vector<Scripted> gLines;
std::string gLog, gSaid;
void note(const std::string& text) { gLog += (gLog.empty() ? "" : " ") + text; }

int32_t scriptedLine(const albw::LineQuery& q, int32_t layers) {
    // The 3DS's query: nothing to move back, +0x08 0, +0x10 0xFFFF, +0x18 0, +0x24 0.
    note("ln:" + hex(q.place ? 1 : 0) + "," + hex(q.m08) + "," + hex(q.number) + "," + hex(q.m10) + "," + hex(q.mask) + "," +
         hex(q.m18 != nullptr) + "," + three(q.to) + "," + three(q.from) + "," + hex(bits(q.m24)) + "," + hex(q.gathered) + "," + hex(q.m29) +
         "," + hex(bits(q.m2C)) + "," + three(q.m30) + "," + hex(uint32_t(layers)));
    Scripted s = {};
    if (!gLines.empty()) {
        s = gLines.front();
        gLines.erase(gLines.begin());
    }
    if (s.asks) {
        albw::LineAnswer answer;
        answer.kind = 0;
        for (int i = 0; i < 3; ++i)
            answer.normal[i] = albw_f32_from_bits(s.way[i]);
        gSaid += (gSaid.empty() ? "" : ",") + hex(q.listener->met(answer) ? 1 : 0);
    }
    return int32_t(s.hit);
}

struct Sound final : albw::sound::NotPortedLibrary {
    void writeGlobalVariable(int32_t variable, int32_t value) override { note("so:" + hex(uint32_t(variable)) + "," + hex(uint32_t(value))); }
};

}  // namespace

bool linkCornerOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(text);
    std::string op, verb;
    in >> op;
    if (op != "ls")
        return false;
    in >> verb;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    const auto f = [&](size_t i) { return albw_f32_from_bits(x(i)); };
    answer = "-";
    heaps.clear();
    if (verb == "on") {
        static Sound sound;
        albw::sound::setSoundLibrary(&sound);
        gPlayerParts.line = scriptedLine;
        gLines.clear();
        gLog.clear();
    } else if (verb == "put") {
        const auto fields = fieldsOf(*linkMade()->m604);
        for (size_t i = 0; i < w.size(); i += 2) {
            const uint32_t v = x(i + 1);
            std::memcpy(fields.at(x(i)).at, &v, fields.at(x(i)).size);
        }
    } else if (verb == "him") {
        Player& p = *linkMade();
        const std::string& what = w.at(0);
        float* const to = what == "place" ? p.m3D0 : what == "speed" ? p.m3DC : what == "pair" ? p.m59C : nullptr;
        if (to)
            for (size_t i = 1; i < w.size(); ++i)
                to[i - 1] = f(i);
        else if (what == "angle")
            p.m3E8 = x(1);
        else if (what == "number")
            p.m2CC = x(1);
        else
            std::abort();
    } else if (verb == "lines") {
        gLines.clear();
        for (size_t i = 0; i < w.size(); i += 5)
            gLines.push_back({x(i), x(i + 1), {x(i + 2), x(i + 3), x(i + 4)}});
    } else if (verb == "corner" || verb == "line") {
        Player& p = *linkMade();
        gLog.clear();
        gSaid.clear();
        uint32_t got = 0;
        if (verb == "corner") {
            p.m604->roundCorner();
        } else {
            const float from[3] = {f(0), f(1), f(2)}, to[3] = {f(3), f(4), f(5)};
            got = p.m604->wayBlocked(from, to, int32_t(x(6)));
        }
        BlockImage image;
        linkMoveImage(image, *p.m604, p, {sead::Heap::address3dsOf(&p), sead::Heap::address3dsOf(p.m5F4), sead::Heap::address3dsOf(p.m5FC)});
        std::ostringstream out;
        image.print(out);
        blocks = out.str();
        answer = hex(got) + ";" + gLog + ";" + gSaid + ";" + three(p.m3DC);
    } else if (verb == "between") {
        const float a[3] = {f(0), f(1), f(2)}, b[3] = {f(3), f(4), f(5)};
        answer = hex(bits(albw::way_between(a, b)));
    } else if (verb == "turned" || verb == "held" || verb == "hook") {
        const float a[3] = {f(0), f(1), f(2)}, b[3] = {f(3), f(4), f(5)};
        float out[3];
        if (verb == "turned") {
            const float axis[3] = {f(8), f(9), f(10)};
            albw::way_turned(out, a, b, x(7) ? axis : nullptr, f(6));
        } else if (verb == "held") {
            const float axis[3] = {f(9), f(10), f(11)};
            albw::way_held(out, a, b, x(8) ? axis : nullptr, f(6), f(7));
        } else {
            gPlayerParts.holdWay(out, a, b, f(6), f(7), 0);
        }
        answer = three(out);
    } else if (verb == "acos" || verb == "sqrt") {
        albw_crt::game_errno() = 0;
        const float got = verb == "acos" ? albw_crt::acosf(f(0)) : albw_crt::sqrtf_edom(f(0));
        answer = hex(bits(got)) + "," + hex(uint32_t(albw_crt::game_errno()));
    } else if (verb == "ground" || verb == "side") {
        gLog.clear();
        if (verb == "ground")
            albw::sound::groundSound(int32_t(x(0)));
        else
            gameHost().call4102BC(4, int32_t(x(0)) ^ 1);
        answer = gLog.empty() ? "-" : gLog;
    } else {
        std::abort();
    }
    return true;
}

}  // namespace objtest
