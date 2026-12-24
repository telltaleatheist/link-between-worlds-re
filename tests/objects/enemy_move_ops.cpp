// Our side of enemy_move_read.py's operation, run from startup_cli.cpp.
#include "enemy_move_ops.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>

#include "collision_ops.h"
#include "course_ops.h"
#include "crt/arm_float.h"
#include "enemy_made_ops.h"
#include "game/actor/actor_profile.h"
#include "game/collision/shape.h"
#include "game/common/actors.h"
#include "game/common/met_actors.h"
#include "game/enemies/enemy.h"
#include "game/enemies/reactions.h"
#include "life_ops.h"
#include "quiet_actor.h"

namespace objtest {

namespace {

using albw::enemies::Enemy;

std::string gLog;
std::vector<uint32_t> gSays, gHears;
size_t gTold, gHeard;
bool gLinked, gOwn;   // whether its effects have their two links, and it the listeners that are its own

std::string hex(uint32_t v) {
    char b[12];
    std::snprintf(b, sizeof b, "%x", unsigned(v));
    return b;
}
float real(uint32_t v) { return albw_f32_from_bits(v); }

std::string words(const float* v, int n) {
    std::string out;
    for (int i = 0; i < n; ++i)
        out += (i ? "." : "") + hex(albw_f32_bits(v[i]));
    return out;
}

std::string bytes(const uint8_t* v, int n) {
    std::string out;
    for (int i = 0; i < n; ++i) {
        char b[4];
        std::snprintf(b, sizeof b, "%02x", unsigned(v[i]));
        out += b;
    }
    return out;
}
std::string bytes(const float v[3]) {
    uint8_t b[12];
    for (int i = 0; i < 12; ++i)
        b[i] = uint8_t(albw_f32_bits(v[i / 4]) >> 8 * (i % 4));
    return bytes(b, 12);
}

// The others it may stand on (enemy_move_read.py's 'other'), in the actors' table while something of it runs.
albw::Actor* gOther[6];
albw::ActorProfile gOtherProfile[6];

void placeOthers(bool on) {
    for (size_t i = 2; i < 6; ++i)
        if (gOther[i])
            albw::Object00706E20::sInstance->begin[i] = on ? gOther[i] : nullptr;
}

albw::Actor* otherOf(uint32_t type, const std::vector<uint32_t>& v) {
    if (type == 0)
        return ::new QuietActor<albw::Actor006F64F4>;
    if (type == 1) {
        auto* const sand = ::new QuietActor<albw::Actor00726388>;
        for (size_t i = 0; i < 3; ++i)
            sand->m3D0[i] = real(v.at(i));
        return sand;
    }
    if (type == 2)
        return ::new QuietActor<albw::Actor00726B3C>;
    auto* const belt = ::new QuietActor<albw::ActorBelt>;
    belt->m46C[0] = real(v.at(0));
    belt->m46C[1] = real(v.at(1));
    belt->m474 = real(v.at(2));
    belt->m42C = uint8_t(v.at(3));
    belt->m47E = uint8_t(v.at(4));
    return belt;
}

// What is told of a face, `v` its nine numbers; what came of it.
std::string face(Enemy& e, uint32_t which, const uint32_t* v) {
    e.m5A0 = v[0];
    e.m39C = v[1];
    e.m398 = v[2];
    std::memset(e.m38C, 0, sizeof e.m38C);
    std::memset(e.m390, 0, sizeof e.m390);
    e.m89E = 0;
    for (float* const three : {e.m590, e.m7A8, e.m770})
        std::memset(three, 0, 12);
    albw::LineAnswer a;
    a.kind = uint16_t(v[3]);
    for (int i = 0; i < 3; ++i)
        a.normal[i] = real(v[4 + i]);
    a.place[0] = 1.0f;
    a.place[1] = 2.0f;
    a.place[2] = 3.0f;
    a.m1C = real(v[7]);
    a.number = v[8];
    const uint32_t got = which == 0 ? uint32_t(e.onGround.met(a)) : which == 1 ? uint32_t(e.m3BC.met(a)) : a.isGround(which == 3);
    return hex(got) + "." + hex(e.m5A0) + "." + hex(e.m39C) + "." + hex(e.m398) + "." + bytes(e.m38C, 4) + bytes(e.m390, 8) + "." + bytes(&e.m89E, 1) + "." + bytes(e.m590) + "." +
           bytes(e.m7A8) + "." + bytes(e.m770);
}

// Which reaction of its profile's, as life_run.py says it.
std::string reaction(const albw::ActorReaction* r) {
    if (!r)
        return "0";
    const Enemy& e = *madeEnemy();
    return hex(uint32_t(0xE8 + 0x38 * (r - e.profile->reactions)) << 16 | (e.profile->id + 1));
}

struct Listener final : albw::LineListener {
    explicit Listener(char name_) : name(name_) {}

    bool met(const albw::LineAnswer& a) override {
        Enemy& e = *madeEnemy();
        gLog += (gLog.empty() ? "" : " ") + std::string(1, name) + "<" + words(a.normal, 3) + ";" + words(a.place, 3) + ";" + words(&a.m1C, 1) + ";" + hex(a.kind) + ";" +
                hex(a.m24) + ";" + hex(a.number) + ";" + (name == 'g' ? "-" : reaction(a.reaction) + "." + words(a.at, 3)) + ";" + words(e.m3D0, 3) + ";" + hex(e.m5A0) + ">";
        if (name == 'g') {
            if (gSays.empty()) {
                e.m5A0 |= a.normal[1] >= 0.5f ? 0x100 : 0x400;
                return true;
            }
            const uint32_t* const v = &gSays[6 * (gTold++ % (gSays.size() / 6))];
            e.m5A0 |= v[1];
            e.m398 = v[2];
            e.m38C[1] = uint8_t(v[3]);
            e.m38C[2] = uint8_t(v[4]);
            for (int i = 0; i < 3; ++i)
                e.m390[2 + i] = uint8_t(v[5] >> 8 * i);
            return v[0] != 0;
        }
        if (gHears.empty())
            return true;
        const uint32_t* const v = &gHears[3 * (gHeard++ % (gHears.size() / 3))];
        e.m4CC = real(v[1]);
        e.m588 = v[2];
        return v[0] != 0;
    }

    char name;
} gGround('g'), gOthers('o'), gFirst('f');

void set(Enemy& e, uint32_t off, uint32_t v) {
    const auto three = [&](float (&at)[3], uint32_t first) { at[(off - first) / 4] = real(v); };
    if (off >= 0x748 && off < 0x768) {
        albw::enemies::PointSlot& p = e.points[(off - 0x748) / 0x10];
        const uint32_t k = (off - 0x748) % 0x10 / 4;
        (k ? p.place[k - 1] : p.value) = real(v);
        return;
    }
    switch (off) {
    case 0x54: e.record.room = int16_t(uint16_t(v)); return;
    case 0x2CC: e.m2CC = v; return;
    case 0x368: case 0x36C: case 0x370: three(e.m368, 0x368); return;
    case 0x38D: case 0x38E: e.m38C[off - 0x38C] = uint8_t(v); return;
    case 0x391: case 0x392: case 0x393: case 0x394: case 0x395: case 0x396: case 0x397: e.m390[off - 0x390] = uint8_t(v); return;
    case 0x398: e.m398 = v; return;
    case 0x39C: e.m39C = v; return;
    case 0x3B8: e.m3B8 = v; return;
    case 0x3CE: e.m3CE = uint8_t(v); return;
    case 0x3D0: case 0x3D4: case 0x3D8: three(e.m3D0, 0x3D0); return;
    case 0x3DC: case 0x3E0: case 0x3E4: three(e.m3DC, 0x3DC); return;
    case 0x3E8: e.m3E8 = v; return;
    case 0x4B8: case 0x4BC: case 0x4C0: three(e.wallMiddle, 0x4B8); return;
    case 0x4C4: e.wallRadiusWanted = real(v); return;
    case 0x4C8: e.wallRadius = real(v); return;
    case 0x4CC: e.m4CC = real(v); return;
    case 0x4D0: case 0x4D4: case 0x4D8: three(e.m4D0, 0x4D0); return;
    case 0x4FC: e.turnSpeed = int32_t(v); return;
    case 0x500: e.m500 = int32_t(v); return;
    case 0x504: e.m504 = int32_t(v); return;
    case 0x57C: e.m57C = real(v); return;
    case 0x580: e.m580 = real(v); return;
    case 0x588: e.m588 = v; return;
    case 0x58C: e.m58C = v; return;
    case 0x590: case 0x594: case 0x598: three(e.m590, 0x590); return;
    case 0x59C: e.m59C = v; return;
    case 0x5A0: e.m5A0 = v; return;
    case 0x5A4: e.m5A4 = v; return;
    case 0x656: e.m656 = uint8_t(v); return;
    case 0x657: e.m657 = uint8_t(v); return;
    case 0x768: e.pointsSet = uint8_t(v); return;
    case 0x76C: e.m76C = uint8_t(v); return;
    case 0x79C: case 0x7A0: case 0x7A4: three(e.m79C, 0x79C); return;
    case 0x7A8: case 0x7AC: case 0x7B0: three(e.m7A8, 0x7A8); return;
    case 0x7FC: e.mode = uint8_t(v); return;
    case 0x848: e.m848 = uint8_t(v); return;
    case 0x849: e.m849 = uint8_t(v); return;
    case 0x89E: e.m89E = uint8_t(v); return;
    case 0x8A8: case 0x8AC: case 0x8B0: three(e.m8A8, 0x8A8); return;
    case 0x8B4: e.m8B4 = uint8_t(v); return;
    case 0x8B6: e.m8B6 = uint8_t(v); return;
    default: std::abort();
    }
}

}  // namespace

bool enemyMoveOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(text);
    std::string op, verb;
    in >> op;
    if (op != "em")
        return false;
    in >> verb;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    const sead::ScopedCurrentHeapSetter current(courseHeap());
    Enemy& e = *madeEnemy();
    answer = "-";
    const auto given = [&](std::vector<uint32_t>& to, size_t& from) {
        to.clear();
        from = 0;
        for (size_t i = 0; i < w.size(); ++i)
            to.push_back(x(i));
    };
    if (verb == "on") {
        static const bool named = (alsoImage(nameColliders), true);
        (void)named;
        gSays.clear();
        gHears.clear();
        gTold = gHeard = 0;
        gLog.clear();
        gLinked = true;
        gOwn = false;
        for (albw::Actor*& other : gOther)
            other = nullptr;
        albw::Actor006F64F4::s706E38[0] = albw::Actor006F64F4::s706E38[1] = 0.0f;
        return true;
    }
    if (verb == "other") {
        std::vector<uint32_t> v;
        for (size_t i = 4; i < w.size(); ++i)
            v.push_back(x(i));
        albw::Actor* const other = otherOf(x(1), v);
        other->m2CC = x(0) << 22 | 0x15;
        other->m2D7 = uint8_t(x(3));
        gOtherProfile[x(0)].id = x(2);
        other->profile = x(2) != 0xFFFF ? &gOtherProfile[x(0)] : nullptr;
        gOther[x(0)] = other;
        return true;
    }
    if (verb == "least") {
        for (size_t i = 0; i < 2; ++i)
            albw::Actor006F64F4::s706E38[i] = real(x(i));
        return true;
    }
    if (verb == "put") {
        for (size_t i = 0; i < w.size(); i += 2)
            set(e, x(i), x(i + 1));
        return true;
    }
    if (verb == "own") {
        gOwn = true;
        return true;
    }
    if (verb == "says") {
        given(gSays, gTold);
        return true;
    }
    if (verb == "hears") {
        given(gHears, gHeard);
        return true;
    }
    if (verb == "reacts") {
        e.reactions->state.current = uint8_t(x(0));
        for (size_t i = 0; i < 3; ++i)
            e.reactions->m3C[i] = real(x(1 + i));
        return true;
    }
    const auto shapeOf = [&](uint32_t i) { return i ? e.hittingShape2 : e.hittingShape; };
    if (verb == "takes") {
        e.m3A0 = x(0) < 4 ? &e.profile->reactions[x(0)] : nullptr;
        return true;
    }
    if (verb == "shape") {
        auto& ball = dynamic_cast<albw::BallShape&>(*shapeOf(x(0)));
        for (size_t i = 0; i < 3; ++i)
            ball.position[i] = real(x(1 + i));
        ball.half = real(x(4));
        ball.update();
        return true;
    }
    if (verb == "gone") {
        if (w[0] == "reactions")
            e.reactions = nullptr;
        else if (w[0] == "shape")
            e.hittingShape = nullptr;
        else if (w[0] == "effects")
            gLinked = false;
        else
            e.profile = nullptr;
        return true;
    }
    linkEffects(gLinked);
    placeOthers(true);
    if (!gOwn) {
        e.m3EC = &gGround;
        e.m448 = &gOthers;
    }
    if (verb == "move") {
        e.moveBySpeed();
    } else if (verb == "stand") {
        e.standOnGround();
    } else if (verb == "ease") {
        e.easeWall();
    } else if (verb == "frame") {
        for (uint32_t i = 0; i < x(0); ++i) {
            std::memcpy(e.m368, e.m3D0, sizeof e.m368);
            e.moveBySpeed();
            e.standOnGround();
        }
    } else if (verb == "ball") {
        using Ball = bool (Enemy::*)(float, float[3], const float[3], uint32_t);
        const Ball balls[] = {&Enemy::moveBall14EEC8, &Enemy::moveBall14F5A8, &Enemy::moveBall14FFEC, &Enemy::moveBall1503F4};
        float push[3] = {};
        const float middle[3] = {real(x(3)), real(x(4)), real(x(5))};
        const bool met = (e.*balls[x(0)])(real(x(1)), push, middle, x(2));
        answer = std::string(met ? "1," : "0,") + bytes(push);
    } else if (verb == "out") {
        float push[3] = {1.0f, 2.0f, 3.0f};
        const bool met = e.pushOut(x(4) ? push : nullptr, shapeOf(x(0)), &gOthers, x(1), x(2) ? &gFirst : nullptr, x(3) < 4 ? &e.profile->reactions[x(3)] : nullptr);
        answer = std::string(met ? "1," : "0,") + bytes(push);
    } else if (verb == "face") {
        for (size_t i = 1; i < w.size(); i += 9) {
            uint32_t v[9];
            for (size_t k = 0; k < 9; ++k)
                v[k] = x(i + k);
            const std::string what = face(e, x(0), v), ground = groundOfEffects();
            gLog += (gLog.empty() ? "" : " ") + what + "." + ground.substr(0, ground.find(','));
        }
    } else if (verb == "below") {
        e.m3D0[1] = real(x(0));
        answer = e.isBelowWorld() ? "1" : "0";
    } else {
        std::abort();
    }
    linkEffects(false);
    placeOthers(false);
    e.m3EC = &e.onGround;
    e.m448 = &e.onOther;
    answer += ";" + gLog + ";" + playedByEnemy() + ";" + groundOfEffects() + ";" + enemyModel() + ";";
    gLog.clear();
    blocks = lifeState();
    heaps.push_back(courseHeap());
    return true;
}

}  // namespace objtest
