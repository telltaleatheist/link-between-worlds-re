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
#include "game/effect/effect_links.h"
#include "game/enemies/enemy.h"
#include "game/enemies/reactions.h"
#include "life_ops.h"
#include "made_player.h"
#include "quiet_actor.h"

namespace objtest {

namespace {

using albw::enemies::Enemy;

std::string gLog;
void note(const std::string& what) { gLog += (gLog.empty() ? "" : " ") + what; }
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

Bare<albw::EffectLink> gFireLink;   // a ball of fire's
Bare<albw::EffectUser> gFireUser;
Bare<albw::EffectUserFile> gFireFile;

// A hook with a machine of the test's.
struct Hook : QuietActor<albw::ActorHookshot> {
    using Mgr = albw::StateMgr<albw::ActorHookshot>;
    void starts() { note("starts"); }
    void ends(int32_t next) { note("ends" + hex(uint32_t(next))); }
    void has(uint32_t which) {
        state.owner = this;
        if (which & 1)
            start[1] = static_cast<Mgr::Func>(&Hook::starts);
        if (which & 2)
            for (Mgr::ExitFunc& e : end)
                e = static_cast<Mgr::ExitFunc>(&Hook::ends);
        state.enter = start;
        state.exit = end;
    }
    Mgr::Func start[8] = {};
    Mgr::ExitFunc end[8] = {};
};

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
    if (type == 4) {
        auto* const icicle = ::new QuietActor<albw::ActorIcicle>;
        linkAlso(icicle->effects);
        return icicle;
    }
    if (type == 5) {
        auto* const hook = ::new Hook;
        hook->state.current = int8_t(v.at(0));
        hook->state.previous = 0;
        hook->state.count = v.at(1);
        hook->m55D = uint8_t(v.at(2));
        hook->m55E = uint8_t(v.at(3));
        hook->m3E8 = v.at(4);
        hook->has(v.at(5));
        return hook;
    }
    if (type == 6) {
        auto* const fire = ::new QuietActor<albw::ActorFireBall>;
        fire->m4EC = uint8_t(v.at(0));
        fire->m50C = v.at(1);
        for (size_t i = 0; i < 3; ++i) {
            fire->from[i] = real(v.at(2 + i));
            fire->m3D0[i] = real(v.at(7 + i));
        }
        fire->m53A = uint8_t(v.at(5));
        fire->m2E0 = v.at(6);
        fire->record.arg13 = real(v.at(10));
        if (v.size() > 11 && v[11]) {
            gFireUser->file = &gFireFile.get();
            gFireLink->user = &gFireUser.get();
            fire->effects.m20 = &gFireLink.get();
            albw::gEffectLinkParts.findGroup = [](albw::EffectUserFile*, const char* name) {
                note(std::string("effect:") + name);
                return static_cast<const albw::EffectCallGroup*>(nullptr);
            };
            albw::gEffectLinkParts.start = [](albw::EffectLink&, const albw::EffectStart&, int32_t, int32_t, int32_t) { return albw::EffectPlayed(); };
        }
        return fire;
    }
    auto* const belt = ::new QuietActor<albw::ActorBelt>;
    belt->m46C[0] = real(v.at(0));
    belt->m46C[1] = real(v.at(1));
    belt->m474 = real(v.at(2));
    belt->m42C = uint8_t(v.at(3));
    belt->m47E = uint8_t(v.at(4));
    return belt;
}

albw::enemies::HitPart gPart;
albw::enemies::HitRecord gPartRecord;

std::string record(const albw::enemies::HitRecord& r) {
    const albw::HitInfo& h = r.hit;
    std::string out = hex(r.m00) + "." + hex(r.number) + "." + words(r.m08, 3) + "." + words(r.place, 3);
    out += "." + hex(h.m0 | uint32_t(h.m1) << 8 | uint32_t(uint8_t(h.kind)) << 16 | uint32_t(h.m3) << 24) + "." + words(h.way, 3);
    return out + "." + hex(h.m10 | uint32_t(h.groups) << 16) + "." + words(&h.m14, 1) + "." + hex(r.m38) + "." + words(r.m3C, 3);
}

void setRecord(albw::enemies::HitRecord& r, const uint32_t* v) {
    r.m00 = v[0];
    r.number = v[1];
    for (int i = 0; i < 3; ++i) {
        r.m08[i] = real(v[2 + i]);
        r.place[i] = real(v[5 + i]);
        r.hit.way[i] = real(v[9 + i]);
        r.m3C[i] = real(v[15 + i]);
    }
    r.hit.m0 = uint8_t(v[8]);
    r.hit.m1 = uint8_t(v[8] >> 8);
    r.hit.kind = int8_t(uint8_t(v[8] >> 16));
    r.hit.m3 = uint8_t(v[8] >> 24);
    r.hit.m10 = uint16_t(v[12]);
    r.hit.groups = uint16_t(v[12] >> 16);
    r.hit.m14 = real(v[13]);
    r.m38 = v[14];
}

// It is told of a touch, `v` its four numbers; what came of it.
std::string touch(Enemy& e, uint32_t which, const uint32_t* v) {
    const uint32_t who = which & 0xF;
    albw::enemies::HitRecord* const r = who == 0 ? &e.lastHit : who == 1 ? e.hit : who == 2 ? &gPartRecord : nullptr;
    if ((which & 0x10 || which == 2) && r)
        r->clear();
    albw::HitInfo by;
    by.m0 = 2;
    by.m1 = uint8_t(v[0]);
    by.kind = 1;
    by.m3 = uint8_t(v[1]);
    by.m10 = 7;
    by.groups = 0x55;
    by.m14 = 2.5f;
    albw::LineAnswer a;
    const float normal[3] = {0.5f, 0.25f, -1.0f};
    for (int i = 0; i < 3; ++i) {
        by.way[i] = float(1 + i);
        a.normal[i] = normal[i];
        a.place[i] = float(4 + i);
        a.at[i] = float(7 + i);
    }
    a.m1C = 0.125f;
    a.kind = 9;
    a.number = v[3];
    a.hit = v[0] == 0x100 ? nullptr : &by;
    a.part = v[2];
    gPart.hit = r;
    gPart.reaction = e.m4B0;
    const int32_t got = who == 0 ? e.onWeapon.met(a) : who == 1 ? e.onFound.met(a) : gPart.noteHit(&a);
    std::string out = hex(uint32_t(got)) + "<" + (r ? record(*r) : "-") + ";" + hex(e.m70C.now) + "." + hex(e.m70C.limit) + "." + words(&e.m70C.step, 1) + ";" + hex(e.m79C) + "." + hex(e.m7A0) + "." +
                      hex(e.hitBy) + ";" + hex(e.m4B5);
    for (size_t i = 2; i < 6; ++i) {
        if (!gOther[i])
            continue;
        out += ";" + hex(gOther[i]->m2D7);
        if (const auto* const hook = dynamic_cast<const albw::ActorHookshot*>(gOther[i]))
            out += "." + words(hook->m3DC, 3) + "." + hex(hook->state.count) + "." + hex(uint8_t(hook->state.current)) + "." + hex(uint8_t(hook->state.previous)) + "." + hex(hook->m55D);
        else if (const auto* const icicle = dynamic_cast<const albw::ActorIcicle*>(gOther[i]))
            out += icicle->sound3F0 ? ".1" : ".0";
        else if (const auto* const fire = dynamic_cast<const albw::ActorFireBall*>(gOther[i]))
            out += "." + hex(fire->overWater) + "." + hex(fire->m539);
    }
    return out + ">";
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
    if (off >= 0x670 && off < 0x748) {
        albw::enemies::Counter* const counts[] = {&e.m670, &e.m67C, &e.m688, &e.m694, &e.m6A0, &e.m6AC, &e.m6B8, &e.m6C4, &e.m6D0,
                                                  &e.m6DC, &e.m6E8, &e.m6F4, &e.m700, &e.m70C, &e.m718, &e.m724, &e.m730, &e.m73C};
        albw::enemies::Counter& c = *counts[(off - 0x670) / 0xC];
        const uint32_t k = (off - 0x670) % 0xC;
        k == 0 ? void(c.now = v) : k == 4 ? void(c.limit = v) : void(c.step = real(v));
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
    case 0x4B4: e.m4B4 = uint8_t(v); return;
    case 0x4B5: e.m4B5 = uint8_t(v); return;
    case 0x79C: e.m79C = v; return;
    case 0x7A0: e.m7A0 = v; return;
    case 0x7A4: e.hitBy = v; return;
    case 0x852: e.m852 = uint8_t(v); return;
    case 0x8A0: e.m8A0 = v; return;
    case 0x8A4: e.m8A4 = v; return;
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
    if (verb == "asks") {
        e.m4B0 = x(0) < 4 ? &e.profile->reactions[x(0)] : nullptr;
        return true;
    }
    if (verb == "taken") {
        const_cast<albw::ActorProfile*>(e.profile)->reactions[x(0)].taken[x(1)] = int16_t(x(2));
        return true;
    }
    if (verb == "record") {
        uint32_t v[18];
        for (size_t i = 0; i < 18; ++i)
            v[i] = x(1 + i);
        setRecord(x(0) ? e.lastHit : *e.hit, v);
        return true;
    }
    if (verb == "pillar") {
        albw::actorProfile(0x2E)->make = x(0) ? albw::actorProfile(360)->make : +[](const albw::Placement&) { return static_cast<albw::Actor*>(nullptr); };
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
        else if (w[0] == "hit")
            e.hit = nullptr;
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
    } else if (verb == "touch") {
        albw::Object00706E20& actors = *albw::Object00706E20::sInstance;
        const std::vector<albw::Actor*> there(actors.begin, actors.begin + actors.slotCount);
        for (size_t i = 1; i < w.size(); i += 4) {
            const uint32_t v[4] = {x(i), x(i + 1), x(i + 2), x(i + 3)};
            note(touch(e, x(0), v));
        }
        for (size_t i = 0; i < there.size(); ++i)   // what was made stays
            if (actors.begin[i] && actors.begin[i] != there[i])
                addMade(actors.begin[i]);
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
