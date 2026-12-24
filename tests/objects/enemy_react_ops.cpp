// Our side of enemy_react_read.py's operation, run from startup_cli.cpp.
#include "enemy_react_ops.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>

#include "course_ops.h"
#include "crt/arm_float.h"
#include "enemy_made_ops.h"
#include "game/collision/shape.h"
#include "game/common/object_0070bb18.h"
#include "game/common/world_objects.h"
#include "game/enemies/enemy.h"
#include "game/enemies/enemy_react.h"
#include "game/enemies/reactions.h"
#include "game/graphics/light_ctrl.h"
#include "game/graphics/render_singleton.h"
#include "life_ops.h"
#include "made_player.h"

namespace objtest {

namespace {

using namespace albw::enemies;
using albw::Object0070FB60;
using albw::Object70BB18;
using albw::display::LightCtrl;
using albw::display::LightInstance;
using albw::display::RenderSingleton;

std::string gLog;
Bare<Object0070FB60> gLink;
Bare<RenderSingleton> gRender;
float gPlace[3];
uint32_t gAngle;
HitRecord gOther;
LightCtrl* gLight;
int32_t gTurns;   // below 0: it stays
uint8_t gStrikes;
const ReactParts gOwnParts = gReactParts;
const Counter Enemy::*const kCounters[] = {&Enemy::m658, &Enemy::m664, &Enemy::m670, &Enemy::m67C, &Enemy::m688, &Enemy::m694, &Enemy::m6A0,
                                           &Enemy::m6AC, &Enemy::m6B8, &Enemy::m6C4, &Enemy::m6D0, &Enemy::m6DC, &Enemy::m6E8, &Enemy::m6F4,
                                           &Enemy::m700, &Enemy::m70C, &Enemy::m718, &Enemy::m724, &Enemy::m730, &Enemy::m73C};

std::string hex(uint32_t v) {
    char b[12];
    std::snprintf(b, sizeof b, "%x", unsigned(v));
    return b;
}
float real(uint32_t v) { return albw_f32_from_bits(v); }
std::string floats(const float* v, int n) {
    std::string out;
    for (int i = 0; i < n; ++i)
        out += (i ? "," : "") + hex(albw_f32_bits(v[i]));
    return out;
}
std::string bytes(const void* from, size_t n) {
    std::string out;
    for (size_t i = 0; i < n; ++i) {
        char b[4];
        std::snprintf(b, sizeof b, "%02x", static_cast<const unsigned char*>(from)[i]);
        out += b;
    }
    return out;
}

std::string counter(const Counter& c) { return hex(c.now) + "," + hex(c.limit) + "," + hex(albw_f32_bits(c.step)); }
std::string counts() { return counter(madeEnemy()->m658) + "," + counter(madeEnemy()->m664); }
void log(const std::string& text) { gLog += (gLog.empty() ? "" : " ") + text; }
std::string whose(const HitRecord* hit) { return hit == madeEnemy()->hit ? "h" : hit == &gOther ? "o" : "?"; }

// Its fields as the 3DS lays them out, without the byte at +0x2B.
std::string blowText(const Blow& b) {
    const uint8_t small[] = {b.weapon, b.element, b.list, b.m27, b.m28, b.m29, b.m2A};
    return bytes(b.place, 12) + bytes(b.way, 12) + bytes(b.m18, 12) + bytes(small, 7) + "." + bytes(&b.m2C, 4) + bytes(&b.number, 4) + bytes(&b.m34, 4) + bytes(b.m38, 12);
}

std::string mine(bool it) { return it ? "1," : "0,"; }

void answerAll() {
    gReactParts.showGuarded = [](Enemy& enemy, const float place[3], int32_t weapon) {
        Enemy& e = *madeEnemy();
        log("g" + mine(&enemy == &e) + floats(place, 3) + "," + hex(uint32_t(weapon)));
        if (gTurns >= 0)
            e.hit->hit.m1 = uint8_t(gTurns);
    };
    gReactParts.stopEffects = [](Reactions& reactions) { log("e" + mine(&reactions == madeEnemy()->reactions) + counts()); };
    gReactParts.take = [](Blow& blow, float m2C, const HitRecord& hit, const float way[3], uint8_t m27, uint32_t m34) {
        log("t" + blowText(blow) + "," + hex(albw_f32_bits(m2C)) + "," + whose(&hit) + "," + floats(way, 3) + "," + hex(m27) + "," + hex(m34));
        blow.element = gStrikes;
        for (int i = 0; i < 3; ++i)
            blow.place[i] = float(7 + i);
    };
    gReactParts.takeBlow = [](Reactions& reactions, const Blow& blow, int32_t a, int32_t b) {
        log("b" + mine(&reactions == madeEnemy()->reactions) + blowText(blow) + "," + hex(uint32_t(a)) + "," + hex(uint32_t(b)) + "," + counts());
    };
    gReactParts.stopHurting = [](Enemy& enemy) { log("h" + mine(&enemy == madeEnemy()) + counts()); };
    gReactParts.sound = [](albw::Actor006F64F4& actor, const char* name, const float place[3]) {
        log("s" + mine(&actor == madeEnemy()) + name + "," + floats(place, 3) + ",0," + counts());
    };
}

void plain(uint32_t at) {
    switch (at) {
    case 0x002AF530: gReactParts.showGuarded = gOwnParts.showGuarded; break;
    case 0x002AC2D4: gReactParts.stopEffects = gOwnParts.stopEffects; break;
    case 0x004F5390: gReactParts.take = gOwnParts.take; break;
    case 0x002AFA70: gReactParts.takeBlow = gOwnParts.takeBlow; break;
    case 0x004FAD90: gReactParts.stopHurting = gOwnParts.stopHurting; break;
    default: std::abort();
    }
}

void makeLight() {
    gLight = ::new LightCtrl;   // never destroyed, as the next two
    auto* const instances = ::new LightInstance[3];
    for (int i = 0; i < 3; ++i)
        for (uint32_t off = 0; off < 0x6C; off += 4)
            instances[i].setWord(off, 0);
    for (int i = 0; i < 2; ++i) {
        gLight->lists[i]->items.ptrNum = 1;
        gLight->lists[i]->items.ptrs[0] = &instances[i];
        instances[i].source.instance = &instances[2];
    }
    Object70BB18::sInstance = ::new Object70BB18;
    Object70BB18::sInstance->lights[0] = gLight;
}

struct Field {
    uint32_t at;
    void* to;
    uint32_t size;
};

void set(std::initializer_list<Field> fields, const std::string& item) {
    std::istringstream in(item);
    std::string part[3];
    for (std::string& p : part)
        std::getline(in, p, '.');
    const uint32_t at = uint32_t(std::stoul(part[0], nullptr, 16)), n = uint32_t(std::stoul(part[1], nullptr, 16)), v = uint32_t(std::stoul(part[2], nullptr, 16));
    for (const Field& f : fields)
        if (at >= f.at && at + n <= f.at + f.size) {
            std::memcpy(static_cast<char*>(f.to) + (at - f.at), &v, n);
            return;
        }
    std::abort();
}

std::vector<uint32_t> split(const std::string& item) {
    std::istringstream in(item);
    std::vector<uint32_t> out;
    for (std::string s; std::getline(in, s, '.');)
        out.push_back(uint32_t(std::stoul(s, nullptr, 16)));
    return out;
}

Counter kept(uint32_t i) {
    Counter c;
    c.now = 0x70 + i;
    c.limit = 0x90 + i;
    c.step = real(0x3F000000 + i);
    return c;
}

void keepCounters(Enemy& e) {
    for (uint32_t i = 0; i < 20; ++i)
        const_cast<Counter&>(e.*kCounters[i]) = kept(i);
}

std::string asked(Enemy& e, const std::string& item) {
    const std::vector<uint32_t> v = split(item);
    HitRecord& hit = *e.hit;
    hit.hit.m1 = uint8_t(v.at(0));
    hit.hit.m3 = uint8_t(v.at(1));
    hit.hit.m10 = uint16_t(v.at(2));
    hit.m38 = v.at(3);
    e.life = int16_t(v.at(4));
    e.lifeMost = int16_t(v.at(5));
    e.lifeBefore = int16_t(v.at(6));
    e.m59C = v.at(7);
    e.m5A0 = v.at(8);
    e.mode = uint8_t(v.at(9));
    e.m848 = uint8_t(v.at(10));
    e.m894 = uint8_t(v.at(11));
    e.m895 = uint8_t(v.at(12));
    e.m4B5 = uint8_t(v.at(13));
    if (e.reactions)
        e.reactions->state.current = uint8_t(v.at(14));
    keepCounters(e);
    gLog.clear();
    std::string out = hex(e.reactionTo(hit, 1)) + "[" + gLog + "][";
    gLog.clear();
    bool first = true;
    for (uint32_t i = 0; i < 20; ++i)
        if (counter(e.*kCounters[i]) != counter(kept(i))) {
            out += (first ? "" : " ") + hex(i) + ":" + counter(e.*kCounters[i]);
            first = false;
        }
    return out + "]";
}

std::string way(HitRecord* hit, const std::string& item) {
    const std::vector<uint32_t> v = split(item);
    float at[4][3];   // the place, where it was hit from, the way, Link
    for (size_t i = 0; i < 12; ++i)
        at[i / 3][i % 3] = real(v.at(4 + i));
    if (hit)
        std::memcpy(hit->hit.way, at[2], 12);
    std::memcpy(gPlace, at[3], 12);
    gAngle = v.at(16);
    float out[3];
    Enemy::wayOf(out, at[0], hit, v[0], v[1], at[1], int32_t(v[2]), v[3]);
    return floats(out, 3);
}

}  // namespace

bool enemyReactOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(text);
    std::string op, verb;
    in >> op;
    if (op != "er")
        return false;
    in >> verb;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    const auto three = [&](size_t i, float out[3]) {
        for (size_t k = 0; k < 3; ++k)
            out[k] = real(x(i + k));
    };
    const auto record = [&](HitRecord& h) {
        h.hit.m1 = uint8_t(x(0));
        h.hit.m0 = uint8_t(x(1));
        h.hit.m3 = uint8_t(x(2));
        h.hit.m10 = uint16_t(x(3));
        h.m38 = x(4);
        three(5, h.place);
        three(8, h.hit.way);
        h.m00 = x(11);
    };
    const sead::ScopedCurrentHeapSetter current(courseHeap());
    Enemy& e = *madeEnemy();
    answer = "-";
    if (verb == "on") {
        gLog.clear();
        answerAll();
        gTurns = -1;
        gStrikes = 0;
        gOther = HitRecord();
        gLink.clear();
        std::memset(gPlace, 0, sizeof gPlace);
        gAngle = 0;
        gLink->m1C = gPlace;
        gLink->m24 = &gAngle;
        Object0070FB60::sInstance = &gLink.get();
        gRender.clear();
        RenderSingleton::sInstance = &gRender.get();
        makeLight();
        return true;
    }
    if (verb == "plain") {
        plain(x(0));
        return true;
    }
    if (verb == "set") {
        for (const std::string& item : w)
            set({{0x3D0, e.m3D0, 12}, {0x4C4, &e.wallRadiusWanted, 4}, {0x508, &e.life, 2}, {0x50A, &e.lifeMost, 2}, {0x50C, &e.lifeBefore, 2}, {0x59C, &e.m59C, 4}, {0x5A0, &e.m5A0, 4}, {0x798, &e.m798, 4}, {0x7FC, &e.mode, 1}}, item);
        return true;
    }
    if (verb == "link") {
        if (w.size() > 1) {
            three(0, gPlace);
            gAngle = x(3);
        } else if (w[0] == "none") {
            Object0070FB60::sInstance = nullptr;
        } else if (w[0] == "nowhere") {
            gLink->m1C = nullptr;
        } else {
            gLink->m24 = nullptr;
        }
        return true;
    }
    if (verb == "view") {
        if (w[0] == "none") {
            RenderSingleton::sInstance = nullptr;
            return true;
        }
        gRender->views[0].planeCount = uint8_t(x(0));
        for (size_t i = 1; i < w.size(); ++i)
            gRender->views[0].planes[(i - 1) / 4][(i - 1) % 4] = real(x(i));
        return true;
    }
    if (verb == "light") {
        if (w[0] == "none")
            Object70BB18::sInstance->lights[0] = nullptr;
        else if (w[0] == "out")
            Object70BB18::sInstance = nullptr;
        else
            gLight->m08 = uint8_t(x(0));
        return true;
    }
    if (verb == "hit" || verb == "other") {
        record(verb == "hit" ? *e.hit : gOther);
        return true;
    }
    if (verb == "unhit") {
        e.hit = nullptr;
        return true;
    }
    if (verb == "calm") {
        e.reactions = nullptr;
        return true;
    }
    if (verb == "turns") {
        gTurns = w[0] == "-" ? -1 : int32_t(x(0));
        return true;
    }
    if (verb == "strikes") {
        gStrikes = uint8_t(x(0));
        return true;
    }
    if (verb == "surfaces") {
        for (size_t i = 0; i < w.size(); ++i) {
            albw::Shape*& shape = i ? e.hittingShape2 : e.hittingShape;
            if (w[i] == "-")
                shape = nullptr;
            else
                shape->flags = uint16_t(x(i));
        }
        return true;
    }
    float at[3];
    if (verb == "ask") {
        e.hit->m00 = 1;
        answer.clear();
        for (const std::string& item : w)
            answer += (answer.empty() ? "" : " ") + asked(e, item);
    } else if (verb == "way") {
        answer.clear();
        for (const std::string& item : w)
            answer += (answer.empty() ? "" : " ") + way(e.hit, item);
    } else if (verb == "waywith") {
        answer = way(x(0) ? e.hit : nullptr, w.at(1));
    } else if (verb == "wait") {
        keepCounters(e);
        e.m786 = int16_t(x(2));
        e.m788 = int16_t(x(3));
        e.waitAfter(int32_t(x(0)), int32_t(x(1)));
    } else if (verb == "coming") {
        three(2, at);
        Enemy::reflectSound(int32_t(x(0)), &e, at, int32_t(x(1)));
    } else if (verb == "flash") {
        three(1, at);
        Object70BB18::flashSword(at, x(0));
    } else if (verb == "seen") {
        three(0, at);
        answer = RenderSingleton::ballInView(RenderSingleton::sInstance, at, real(x(3))) ? "1" : "0";
    } else if (verb == "take") {
        keepCounters(e);
        e.takeHit(w.at(0) == "h" ? *e.hit : gOther, x(1), x(2), int32_t(x(3)));
    } else if (verb == "own") {
        keepCounters(e);
        e.call4FBF58();
    } else {
        std::abort();
    }
    const uint8_t state[] = {uint8_t(gLight->state.current), uint8_t(gLight->state.previous)};
    answer += ";" + gLog + ";" + bytes(&gLight->m08, 1) + "," + bytes(state, 2) + "," + hex(gLight->m40) + "," + floats(gLight->m44, 3) + ";";
    gLog.clear();
    blocks = lifeState();
    heaps.push_back(courseHeap());
    return true;
}

}  // namespace objtest
