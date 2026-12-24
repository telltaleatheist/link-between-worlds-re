// Our side of enemy_made_read.py's operation, run from startup_cli.cpp.
#include "enemy_made_ops.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>
#include <sstream>

#include "course_ops.h"
#include "game/actor/actor_profile.h"
#include "game/actor/actor_shadow.h"
#include "game/collision/collision_mgr.h"
#include "game/collision/shape.h"
#include "game/common/object_00709df8.h"
#include "game/common/world_objects.h"
#include "game/effect/effect_links.h"
#include "game/effect/sound_links.h"
#include "game/enemies/enemy.h"
#include "game/enemies/reactions.h"
#include "game/graphics/model_instance.h"
#include "game/graphics/bch_model.h"
#include "game/player/blast.h"
#include "game/player/player_host.h"
#include "life_ops.h"
#include "link_made_ops.h"
#include "made_player.h"
#include "quiet_actor.h"
#include "reaction_ops.h"
#include "sound_image.h"

namespace objtest {

namespace {

using namespace albw::enemies;
using albw::ActorProfile;
using albw::ActorReaction;
using albw::CollisionMgr;
using albw::CollisionTarget;
using albw::Shape;
using Writer = BlockImage::Writer;

std::string gLog;
float gTimes;
EnemySpec gSpec;
Enemy* gEnemy;
Bare<albw::EffectLink> gLink;
Bare<albw::SoundLink> gSounds;
uint32_t gTell[6];
const char kUnset[] =
    "318-31b 31d-31f 362-363 38f-38f 3cf-3cf 4b6-4b7 4dd-4df 5ad-5af 5b9-5bb 5c5-5c7 5d1-5d3 5dd-5df 5e9-5eb 5f5-5f7 769-76b 76d-76f "
    "781-781 78a-797 7fd-7ff 82b-82b 83a-83b 84b-84b 883-883 8b9-8bb|1a-1b 62-63|||"
    "7-7 25-27 3b-3b 65-67 a4-a7 d3-d3 117-117 15a-15b 162-163 18f-18f 1a5-1a7 1b4-1bf 1c5-1c7 1e9-1eb 229-22b 256-257 267-267 2c0-2c3";

std::string hex(uint32_t v) {
    char b[12];
    std::snprintf(b, sizeof b, "%x", unsigned(v));
    return b;
}
uint32_t a3(const void* p) { return p ? sead::Heap::address3dsOf(p) : 0; }
void log(const std::string& text) { gLog += (gLog.empty() ? "" : " ") + text; }
float real(uint32_t v) { return albw_f32_from_bits(v); }

void floats(const Writer& w, uint32_t at, const float* from, uint32_t n) {
    for (uint32_t i = 0; i < n; ++i)
        w.f32(at + 4 * i, from[i]);
}

struct Kind final : Enemy {   // it hurts `gTimes` times as much
    using Enemy::Enemy;
    float attackScale(bool first) override {
        log(std::string("s") + (first ? "1" : "0"));
        return gTimes;
    }
    void slot60(uint32_t reaction, const Blow& blow) override { logBlow("b", reaction, blow); }
    void slot64(uint32_t reaction, const Blow& blow) override { logBlow("f", reaction, blow); }
    void logBlow(const char* which, uint32_t reaction, const Blow& blow) const {
        log(which + hex(reaction) + (&blow == &reactions->blow ? ",1" : ",0") + reactionToldBlow(blow));
    }
};

struct Pose final : sead::IDelegate {
    void invoke() override { log("p"); }
} gPose;

struct Listener final : albw::LineListener {
    bool met(const albw::LineAnswer& answer) override {
        std::string told = "t" + hex(answer.number);
        for (const float* const v : {answer.normal, answer.place})
            for (int i = 0; i < 3; ++i)
                told += "," + hex(albw_f32_bits(v[i]));
        log(told + "," + hex(albw_f32_bits(answer.m1C)));
        gEnemy->m398 = gTell[0];
        gEnemy->m38C[1] = uint8_t(gTell[1]);
        gEnemy->m38C[2] = uint8_t(gTell[2]);
        for (int i = 0; i < 3; ++i)
            gEnemy->m390[2 + i] = uint8_t(gTell[3 + i]);
        return true;
    }
} gListener;

template <class D>
void delegate(const Writer& w, uint32_t vtable, const D& d, const Enemy& e, bool named, uint32_t function) {
    w.u32(0, vtable);
    w.u32(4, d.object == &e ? a3(&e) : 0);
    w.u32(8, named ? function : 0);
    w.u32(0xC, 0);
}

void target(BlockImage& img, const CollisionTarget& t, uint32_t listener) {
    const Writer w = img.block(&t);
    for (uint32_t i = 0; i < 0x64; i += 4)
        w.u32(i, 0);
    sound_image::disposer(w, 0x006ED898, t);
    w.u32(0x10, a3(t.shape));
    w.u32(0x14, t.number);
    w.u16(0x18, t.room);
    w.u32(0x1C, listener);
    const uint8_t bytes[] = {t.hit.m0, t.hit.m1, uint8_t(t.hit.kind), t.hit.m3};
    w.bytes(0x20, bytes, 4);
    floats(w, 0x24, t.hit.way, 3);
    w.u16(0x30, t.hit.m10);
    w.u16(0x32, t.hit.groups);
    w.f32(0x34, t.hit.m14);
    w.f32(0x38, t.m38);
    w.f32(0x3C, t.m3C);
    listMember(img, w.sub(0x40), t.node, w.address());
    listMember(img, w.sub(0x50), t.node50, w.address());
    w.u8(0x60, t.m60);
    w.u8(0x61, t.on);
}

void shape(BlockImage& img, const Shape* s) {
    if (s)
        shapeImage(img.block(s), *s);
}

void hitRecord(const Writer& w, const HitRecord& h) {
    w.u32(0x00, h.m00);
    w.u32(0x04, h.number);
    floats(w, 0x08, h.m08, 3);
    floats(w, 0x14, h.place, 3);
    const uint8_t bytes[] = {h.hit.m0, h.hit.m1, uint8_t(h.hit.kind), h.hit.m3};
    w.bytes(0x20, bytes, 4);
    floats(w, 0x24, h.hit.way, 3);
    w.u16(0x30, h.hit.m10);
    w.u16(0x32, h.hit.groups);
    w.f32(0x34, h.hit.m14);
    w.u32(0x38, h.m38);
    floats(w, 0x3C, h.m3C, 3);
}

void color(const Writer& w, uint32_t at, const Color& c) {
    const uint8_t bytes[] = {c.a, c.b, c.g, c.r};
    w.bytes(at, bytes, 4);
}

// What a destroyed one leaves in the lists of what may be touched. Its listener's place is the enemy's still.
struct Gone {
    const CollisionTarget* target;
    const Shape* shape;
    uint32_t listener;
};
std::vector<Gone> gGone;

void more(BlockImage& img) {
    for (const Gone& g : gGone) {
        target(img, *g.target, g.listener);
        shape(img, g.shape);
    }
}

using sound_image::PmfName;
#define ALBW_FRAMES(name, functions, startAt, runAt, endAt) {&Reactions::start##functions, startAt}, {&Reactions::run##functions, runAt},
#define ALBW_ENDS(name, functions, startAt, runAt, endAt) {&Reactions::end##functions, endAt},
const PmfName<void (Reactions::*)()> kFrames[] = {ALBW_REACTIONS(ALBW_FRAMES)};
const PmfName<void (Reactions::*)(int32_t)> kEnds[] = {ALBW_REACTIONS(ALBW_ENDS)};
#undef ALBW_FRAMES
#undef ALBW_ENDS

void counter(const Writer& w, uint32_t at, const Counter& c) {
    w.u32(at, c.now);
    w.u32(at + 4, c.limit);
    w.f32(at + 8, c.step);
}

void blowImage(const Writer& w, const Blow& b) {
    floats(w, 0x00, b.place, 3);
    floats(w, 0x0C, b.way, 3);
    floats(w, 0x18, b.m18, 3);
    const uint8_t bytes[] = {b.weapon, b.element, b.list, b.m27, b.m28, b.m29, b.m2A};
    w.bytes(0x24, bytes, 7);
    w.f32(0x2C, b.m2C);
    w.u32(0x30, b.number);
    w.u32(0x34, b.m34);
    floats(w, 0x38, b.m38, 3);
}

void reactionsImage(BlockImage& img, const Reactions& r) {
    const Writer w = img.block(&r);
    for (uint32_t i = 0; i < Reactions::k3dsSize; i += 4)
        w.u32(i, 0);
    const Writer names = img.at(a3(r.state.names));
    for (uint32_t i = 0; i < 8 + albw::StateMgrBase::kName3dsSize * Reactions::kStates; i += 4)
        names.u32(i, 0);
    sound_image::stateMgr(img, w, r.state, kFrames, kEnds);
    w.u8(0x24, r.m24);
    counter(w, 0x28, r.m28);
    w.u32(0x34, a3(r.enemy));
    w.u16(0x38, r.m38);
    w.u8(0x3A, r.m3A);
    floats(w, 0x3C, r.m3C, 3);
    floats(w, 0x48, r.m48, 3);
    w.u32(0x54, r.m54);
    floats(w, 0x58, r.m58, 3);
    w.u8(0x64, r.m64);
    w.u32(0x68, uint32_t(r.m68));
    w.u32(0x6C, uint32_t(r.m6C));
    floats(w, 0x70, r.m70, 3);
    counter(w, 0x7C, r.m7C);
    w.f32(0x88, r.m88);
    w.u32(0x8C, r.m8C);
    w.u32(0x90, r.m90);
    floats(w, 0x94, r.m94, 3);
    w.f32(0xA0, r.mA0);
    w.u8(0xA4, r.mA4);
    blowImage(w.sub(0xA8), r.blowNow);
    blowImage(w.sub(0xEC), r.blow);
    counter(w, 0x130, r.m130);
    counter(w, 0x13C, r.m13C);
    counter(w, 0x148, r.m148);
    w.u32(0x154, r.m154);
    w.u8(0x158, r.m158);
    w.u8(0x159, r.m159);
    w.u32(0x15C, uint32_t(r.m15C));
    w.u16(0x160, r.m160);
    w.f32(0x164, r.m164);
    counter(w, 0x168, r.m168);
    w.u32(0x174, uint32_t(r.m174));
    w.f32(0x178, r.m178);
    w.f32(0x17C, r.m17C);
    counter(w, 0x180, r.m180);
    w.u16(0x18C, r.m18C);
    w.u8(0x18E, r.m18E);
    w.f32(0x190, r.m190);
    counter(w, 0x194, r.m194);
    w.u16(0x1A0, r.m1A0);
    w.u16(0x1A2, r.m1A2);
    w.u8(0x1A4, r.m1A4);
    w.f32(0x1A8, r.m1A8);
    w.u32(0x1AC, uint32_t(r.m1AC));
    w.f32(0x1B0, r.m1B0);
    floats(w, 0x1B4, r.m1B4, 3);
    w.f32(0x1C0, r.m1C0);
    w.u8(0x1C4, r.m1C4);
    counter(w, 0x1C8, r.m1C8);
    counter(w, 0x1D4, r.m1D4);
    w.u16(0x1E0, r.m1E0);
    w.u16(0x1E2, r.m1E2);
    w.f32(0x1E4, r.m1E4);
    w.u8(0x1E8, r.m1E8);
    w.u32(0x1EC, r.m1EC);
    w.f32(0x1F0, r.m1F0);
    const Writer p = w.sub(0x1F4);
    counter(p, 0x00, r.m1F4.m00);
    counter(p, 0x0C, r.m1F4.m0C);
    w.f32(0x20C, r.m1F4.m18);
    w.f32(0x210, r.m1F4.m1C);
    w.f32(0x214, r.m1F4.m20);
    w.u32(0x218, r.m1F4.m24);
    counter(p, 0x28, r.m1F4.m28);
    w.u8(0x228, r.m1F4.m34);
    counter(p, 0x38, r.m1F4.m38);
    floats(p, 0x44, r.m1F4.m44, 3);
    const uint8_t from50[] = {r.m1F4.m50, r.m1F4.m51, r.m1F4.m52, r.m1F4.m53, r.m1F4.m54, r.m1F4.m55, r.m1F4.m56, r.m1F4.m57};
    p.bytes(0x50, from50, 8);
    p.f32(0x58, r.m1F4.m58);
    p.f32(0x5C, r.m1F4.m5C);
    p.u16(0x60, r.m1F4.m60);
    floats(w, 0x258, r.m258, 3);
    const uint8_t from264[] = {r.m264, r.m265, r.m266};
    w.bytes(0x264, from264, 3);
    counter(w, 0x268, r.m268);
    w.f32(0x274, r.m274);
    w.u32(0x278, uint32_t(r.m278));
    w.u32(0x27C, uint32_t(r.m27C));
    counter(w, 0x280, r.m280);
    counter(w, 0x28C, r.m28C);
    counter(w, 0x298, r.m298);
    w.u16(0x2A4, r.m2A4);
    w.u16(0x2A6, r.m2A6);
    for (uint32_t i = 0; i < 3; ++i) {
        w.u32(0x2A8 + 8 * i, r.effects[i].entry ? 1 : 0);   // null: none is started here
        w.u32(0x2AC + 8 * i, r.effects[i].id);
    }
    w.u16(0x2C0, r.m2C0);
}

std::string modelText() {
    const albw::display::ModelInstance* const m = gEnemy ? gEnemy->model : nullptr;
    if (!m)
        return "-";
    std::string out = hex(m->flags) + "," + hex(m->bits.filled) + "," + hex(m->m134) + "," +
                      (m->colors ? hex(uint8_t(m->colors->slots[0].m01)) + "." + hex(uint8_t(m->colors->slots[1].m01)) : "-") + ",";
    for (uint32_t i = 0; m->states->states && i < m->states->count; ++i)
        out += (i ? "." : "") + hex(m->states->states[i].flags);
    return out;
}

}  // namespace

Enemy* madeEnemy() { return gEnemy; }

void linkEffects(bool on) {
    gEnemy->effects.m20 = on ? &gLink.get() : nullptr;
    gEnemy->effects.m24 = on ? &gSounds.get() : nullptr;
    if (on)
        gLink->m24 = gSounds->m1C = -1;
}

void linkAlso(albw::ActorEffects& effects) {
    effects.m20 = &gLink.get();
    effects.m24 = &gSounds.get();
}

std::string playedByEnemy() { return std::exchange(gLog, {}); }

std::string enemyModel() { return modelText(); }

std::string groundOfEffects() { return hex(uint32_t(gLink->m24)) + "," + hex(uint32_t(gSounds->m1C)); }

void enemyImage(BlockImage& img, const Writer& w, const Enemy& e) {
    w.u32(0x40C, a3(e.model));
    w.u32(0x410, a3(e.motions));
    w.u32(0x414, e.m414);
    w.u32(0x418, a3(e.materials));
    w.u32(0x41C, a3(e.shadow));
    w.u32(0x420, a3(e.body));
    w.u32(0x424, a3(e.bodyShape));
    w.u32(0x428, a3(e.body2));
    w.u32(0x42C, a3(e.bodyShape2));
    w.u32(0x430, a3(e.hittingShape));
    w.u32(0x434, a3(e.hittingShape2));
    w.u32(0x438, a3(e.sight));
    w.u32(0x43C, a3(e.hit));
    const std::pair<const Enemy::Found*, uint32_t> own[] = {{&e.onFound, 0x524}, {&e.onWeapon, 0x534}, {&e.onOther, 0x544}};
    const albw::LineListener* const asked[] = {e.m440, e.m444, e.m448};
    for (uint32_t i = 0; i < 3; ++i) {
        w.u32(0x440 + 4 * i, 0);
        for (const auto& [d, at] : own)
            if (asked[i] == d)
                w.u32(0x440 + 4 * i, w.address() + at);
    }
    floats(w, 0x44C, e.bodyMiddle, 3);
    floats(w, 0x458, e.bodySize, 3);
    floats(w, 0x464, e.hittingMiddle, 3);
    floats(w, 0x470, e.hittingSize, 3);
    floats(w, 0x47C, e.bodyMiddle2, 3);
    floats(w, 0x488, e.bodySize2, 3);
    floats(w, 0x494, e.hittingMiddle2, 3);
    floats(w, 0x4A0, e.hittingSize2, 3);
    const std::pair<const ActorReaction*, uint32_t> reactions[] = {{e.m4AC, 0x4AC}, {e.m4B0, 0x4B0}};
    for (const auto& [r, at] : reactions)
        w.u32(at, reactionOf(*e.record.profile, r));
    w.u8(0x4B4, e.m4B4);
    w.u8(0x4B5, e.m4B5);
    floats(w, 0x4B8, e.wallMiddle, 3);
    w.f32(0x4C4, e.wallRadiusWanted);
    w.f32(0x4C8, e.wallRadius);
    w.f32(0x4CC, e.m4CC);
    floats(w, 0x4D0, e.m4D0, 3);
    w.u8(0x4DC, e.m4DC);
    w.u32(0x4E0, a3(e.modelFile));
    floats(w, 0x4E4, e.m4E4, 3);
    w.f32(0x4F0, e.heightFromAbove);
    w.f32(0x4F4, e.height);
    w.f32(0x4F8, e.m4F8);
    w.u32(0x4FC, uint32_t(e.turnSpeed));
    w.u32(0x500, uint32_t(e.m500));
    w.u32(0x504, uint32_t(e.m504));
    w.u16(0x508, uint16_t(e.life));
    w.u16(0x50A, uint16_t(e.lifeMost));
    w.u16(0x50C, uint16_t(e.lifeBefore));
    w.u16(0x50E, uint16_t(e.m50E));
    w.u32(0x510, a3(e.reactions));
    delegate(w.sub(0x514), 0x006F4C98, e.onTouched, e, e.onTouched.method == &Enemy::touchedBody, 0x004F7A60);
    delegate(w.sub(0x524), 0x006F4C98, e.onFound, e, e.onFound.method == &Enemy::noteHit, 0x004F7E8C);
    delegate(w.sub(0x534), 0x006F4C98, e.onWeapon, e, e.onWeapon.method == &Enemy::mayBeHit, 0x004F8254);
    delegate(w.sub(0x544), 0x006F4C98, e.onOther, e, e.onOther.method == &Enemy::foundOther, 0x004F7BB8);
    delegate(w.sub(0x554), 0x006F4C98, e.onGround, e, e.onGround.method == &Enemy::metGround, 0x004F4A68);
    floats(w, 0x564, e.m564, 3);
    floats(w, 0x570, e.m570, 3);
    w.f32(0x57C, e.m57C);
    w.f32(0x580, e.m580);
    w.u32(0x584, e.hitLists);
    w.u32(0x588, e.m588);
    w.u32(0x58C, e.m58C);
    floats(w, 0x590, e.m590, 3);
    w.u32(0x59C, e.m59C);
    w.u32(0x5A0, e.m5A0);
    w.u32(0x5A4, e.m5A4);
    const Writer p = w.sub(0x5A8);
    for (uint32_t i = 0; i < EnemyParts::kMost; ++i) {
        p.u32(0xC * i, a3(e.parts.models[i].model));
        p.u8(0xC * i + 4, e.parts.models[i].how);
        p.f32(0xC * i + 8, e.parts.models[i].lean);
        p.u32(0x54 + 4 * i, a3(e.parts.shadows[i]));
        p.u32(0x70 + 4 * i, a3(e.parts.targets[i]));
        p.u32(0x8C + 4 * i, a3(e.parts.targets2[i]));
    }
    const uint8_t counts[] = {e.parts.modelCount, e.parts.shadowCount, e.parts.targetCount, e.parts.targetCount2};
    p.bytes(0xA8, counts, 4);
    const uint8_t from654[] = {e.m654, e.m655, e.m656, e.m657};
    w.bytes(0x654, from654, 4);
    const Counter* const counters[] = {&e.m658, &e.m664, &e.m670, &e.m67C, &e.m688, &e.m694, &e.m6A0, &e.m6AC, &e.m6B8, &e.m6C4,
                                       &e.m6D0, &e.m6DC, &e.m6E8, &e.m6F4, &e.m700, &e.m70C, &e.m718, &e.m724, &e.m730, &e.m73C};
    const auto counter = [&w](uint32_t at, const Counter& c) {
        w.u32(at, c.now);
        w.u32(at + 4, c.limit);
        w.f32(at + 8, c.step);
    };
    for (uint32_t i = 0; i < 20; ++i)
        counter(0x658 + 0xC * i, *counters[i]);
    for (uint32_t i = 0; i < 2; ++i) {
        w.f32(0x748 + 0x10 * i, e.points[i].value);
        floats(w, 0x74C + 0x10 * i, e.points[i].place, 3);
    }
    w.u8(0x768, e.pointsSet);
    w.u8(0x76C, e.m76C);
    floats(w, 0x770, e.m770, 3);
    const uint8_t from77C[] = {e.m77C, e.m77D, e.m77E, e.m77F, e.leaves};
    w.bytes(0x77C, from77C, 5);
    const int16_t from782[] = {e.m782, e.m784, e.m786, e.m788};
    for (uint32_t i = 0; i < 4; ++i)
        w.u16(0x782 + 2 * i, uint16_t(from782[i]));
    floats(w, 0x78C, e.m78C, 3);
    w.f32(0x798, e.m798);
    w.u32(0x79C, e.m79C);
    w.u32(0x7A0, e.m7A0);
    w.u32(0x7A4, e.hitBy);
    floats(w, 0x7A8, e.m7A8, 3);
    hitRecord(w.sub(0x7B4), e.lastHit);
    w.u8(0x7FC, e.mode);
    const bool called[] = {e.m800 != nullptr, e.m804 != nullptr, e.m808 != nullptr, e.m80C != nullptr, e.m810 != nullptr,
                           e.m814 != nullptr, e.m818 != nullptr, e.m81C != nullptr, e.m820 != nullptr};
    for (uint32_t i = 0; i < 9; ++i)
        w.u32(0x800 + 4 * i, called[i] ? 1 : 0);
    color(w, 0x824, e.m824);
    w.u8(0x828, e.m828);
    w.u8(0x829, e.m829);
    w.u8(0x82A, e.m82A);
    floats(w, 0x82C, e.m82C, 3);
    w.u16(0x838, e.m838);
    floats(w, 0x83C, e.noticed, 3);
    w.u8(0x848, e.m848);
    w.u8(0x849, e.m849);
    w.u8(0x84A, e.isSetUp);
    w.f32(0x84C, e.m84C);
    const uint8_t from850[] = {e.m850, e.m851, e.m852, e.m853};
    w.bytes(0x850, from850, 4);
    w.f32(0x854, e.m854);
    const uint8_t from858[] = {e.m858, e.m859, e.m85A, e.m85B};
    w.bytes(0x858, from858, 4);
    counter(0x85C, e.m85C);
    counter(0x868, e.m868);
    w.bytes(0x874, e.m874, 4);
    color(w, 0x878, e.flashColor);
    w.bytes(0x87C, e.m87C, 3);
    w.bytes(0x87F, e.m87F, 3);
    w.u8(0x882, e.m882);
    sound_image::offsetList(img, w, 0x884, e.m884);
    const uint8_t from894[] = {e.m894, e.m895, e.m896, e.m897};
    w.bytes(0x894, from894, 4);
    w.f32(0x898, e.m898);
    const uint8_t from89C[] = {e.m89C, e.m89D, e.m89E, e.m89F};
    w.bytes(0x89C, from89C, 4);
    w.u32(0x8A0, e.m8A0);
    w.u32(0x8A4, e.m8A4);
    floats(w, 0x8A8, e.m8A8, 3);
    const uint8_t from8B4[] = {e.m8B4, e.m8B5, e.m8B6, e.m8B7, e.m8B8};
    w.bytes(0x8B4, from8B4, 5);

    for (const CollisionTarget* const t : {e.body, e.body2})
        if (t)
            target(img, *t, t->listener == &e.onTouched ? w.address() + 0x514 : 0);
    for (const Shape* const s : {e.bodyShape, e.bodyShape2, e.hittingShape, e.hittingShape2})
        shape(img, s);
    if (e.reactions)
        reactionsImage(img, *e.reactions);
    if (e.sight) {
        const Writer s = img.block(e.sight);
        s.u32(0, e.sight->number);
        s.f32(4, e.sight->m04);
        s.u32(8, e.sight->m08);
    }
    if (e.hit)
        hitRecord(img.block(e.hit), *e.hit);
    if (e.shadow)
        shadowImage(img, *e.shadow, e.shadow->actor == &e ? w.address() : 0);
}

bool enemyMadeOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(text);
    std::string op, verb;
    in >> op;
    if (op != "en")
        return false;
    in >> verb;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    const auto small = [&](size_t i) { return int8_t(uint8_t(x(i))); };
    const sead::ScopedCurrentHeapSetter current(courseHeap());
    answer = "-";
    Enemy* const e = gEnemy;
    const auto targetOf = [&](uint32_t i) { return i == 0 ? e->body : i == 1 ? e->body2 : nullptr; };
    const auto reaction = [&](uint32_t i) { return i < 4 ? &e->profile->reactions[i] : nullptr; };
    if (verb == "on") {
        reactionPartsBack();
        gEnemy = nullptr;
        gGone.clear();
        gLog.clear();
        gLink.clear();
        gSounds.clear();
        albw::gEffectLinkParts.play = [](albw::EffectLink*, const char* name, int32_t frame, int32_t how) {
            log(std::string("e:") + name + "," + hex(uint32_t(frame)) + "," + hex(uint32_t(how)));
        };
        albw::gEffectLinkParts.playSounds = [](albw::SoundLink*, const char* name, int32_t frame, int32_t how) {
            log(std::string("n:") + name + "," + hex(uint32_t(frame)) + "," + hex(uint32_t(how)));
        };
        static const bool shown = (alsoImage(more), true);
        (void)shown;
        return true;
    }
    if (verb == "spec") {
        gSpec = EnemySpec();
        gSpec.flags = x(0);
        gSpec.modelFlags = x(1);
        gSpec.file = int32_t(x(2));
        gSpec.model = int32_t(x(3));
        gSpec.shapes = {small(4), small(5), small(6), small(7), small(8)};
        gSpec.how = x(9);
        gSpec.modelName.copy(sead::SafeString(w.size() > 10 ? w[10].c_str() : ""));
        return true;
    }
    if (verb == "filled") {   // what is not set, as enemy.h says it: of the enemy, its target, its sight, its hit and its reactions
        new (sead::allocFromCurrentHeap(Enemy::k3dsBaseSize, sizeof(Enemy))) Enemy(lifeRecord(), gSpec);
        answer = kUnset;
        return true;
    }
    if (verb == "left") {
        const uint32_t room = courseHeap()->getMaxAllocatableSize(4);
        if (room > x(0))
            sead::allocFromHeap(room - x(0), courseHeap(), 4, room - x(0));
        answer = hex(courseHeap()->getMaxAllocatableSize(4));
        return true;
    }
    if (verb == "gone") {
        if (w[0] == "world")
            albw::Object00709DF8::sInstance = nullptr;
        else if (w[0] == "pitch")
            albw::Object0070ADB0::sInstance = nullptr;
        else if (w[0] == "map")
            albw::Object0070C8E0::sInstance = nullptr;
        else if (w[0] == "mgr")
            CollisionMgr::sInstance = nullptr;
        else if (w[0] == "shape")
            e->body->shape = nullptr;
        else
            e->body = nullptr;
        return true;
    }
    if (verb == "set") {
        const uint32_t v = x(2);
        switch (x(0)) {
        case 0x2D0: e->profile = nullptr; break;
        case 0x2D7: e->m2D7 = uint8_t(v); break;
        case 0x3D0: e->m3D0[0] = real(v); break;
        case 0x34C: e->effects.model = nullptr; break;
        case 0x38C: std::memcpy(e->m38C, &v, 4); break;
        case 0x390: std::memcpy(e->m390, &v, 4); break;
        case 0x394: e->m390[4] = uint8_t(v); break;
        case 0x398: e->m398 = v; break;
        case 0x39C: e->m39C = v; break;
        case 0x4F0: e->heightFromAbove = real(v); break;
        case 0x508: e->life = int16_t(v); break;
        case 0x59C: e->m59C = v; break;
        case 0x5A0: e->m5A0 = v; break;
        case 0x7FC: e->mode = uint8_t(v); break;
        default: std::abort();
        }
        return true;
    }
    if (verb == "pitch") {
        albw::Object0070ADB0::sInstance->pitch = real(x(0));
        return true;
    }
    if (verb == "attack") {
        e->body->hit.m10 = uint16_t(x(0));
        return true;
    }
    if (verb == "big") {
        for (size_t i = 0; i < 3; ++i)
            e->model->scale[i] = real(x(i));
        return true;
    }
    if (verb == "how") {
        e->parts.models[x(0)].how = uint8_t(x(1));
        return true;
    }
    if (verb == "count") {
        const uint8_t n = uint8_t(x(1));
        if (w[0] == "u")
            e->parts.targets2[0] = n ? e->body : nullptr;
        (w[0] == "m" ? e->parts.modelCount : w[0] == "s" ? e->parts.shadowCount : w[0] == "t" ? e->parts.targetCount : e->parts.targetCount2) = n;
        return true;
    }

    if (verb == "rows") {   // its profile's shadows: whether each is there, its kind and its shape
        for (size_t i = 0; i < w.size(); ++i) {
            std::istringstream in(w[i]);
            std::vector<std::string> v(3);
            for (std::string& k : v)
                std::getline(in, k, '.');
            albw::ActorShadowRow& row = albw::actorProfile(0x22C)->shadows[i];
            row.shape = int16_t(std::stoul(v[0], nullptr, 16));
            row.m02 = uint8_t(std::stoul(v[1], nullptr, 16));
            row.kind = uint8_t(std::stoul(v[2], nullptr, 16));
        }
        return true;
    }
    if (verb == "goes") {   // the list a reaction puts its target in
        albw::actorProfile(0x22C)->reactions[x(0)].targetList = int16_t(x(1));
        return true;
    }
    if (verb == "colors") {   // the class's two colors of a model
        for (size_t i = 0; i < 2; ++i) {
            const uint32_t v = x(i);
            Enemy::sModelColors[i] = {uint8_t(v >> 24), uint8_t(v >> 16), uint8_t(v >> 8), uint8_t(v)};
        }
        return true;
    }
    if (verb == "states") {   // its model with no materials, or one that is not there
        e->model->states->count = x(0);
        if (x(0))
            e->model->states->states = nullptr;
        return true;
    }
    if (verb == "there") {   // it in the actors' table, with a number
        albw::Object00706E20::sInstance->begin[1] = e;
        e->m2CC = e->body->number = 0x00400001;
        e->record.room = int16_t(x(0));
        return true;
    }
    if (verb == "blast") {   // so strong, of nobody (n), its own (m) or another's (o)
        static albw::Actor& other = *::new QuietActor<>;
        other.m3D0[0] = 1000.0f;
        other.profile = albw::actorProfile(1);
        albw::Object00706E20& actors = *albw::Object00706E20::sInstance;
        actors.end = actors.begin + 2;   // up to where 'there' puts it, and first one that is no enemy
        actors.begin[0] = &other;
        albw::player::blast(albw::player::gameHost(), w[1] == "n" ? nullptr : w[1] == "m" ? e : &other, int32_t(x(0)));
        actors.begin[0] = nullptr;
        return true;
    }
    if (verb == "list") {   // a list with so many entries, one of them its own and the others none
        albw::enemies::EnemyParts& p = e->parts;
        for (uint32_t i = 0; i < p.kMost; ++i) {
            const bool own = x(2) >> i & 1;
            switch (w[0][0]) {
            case 'm': p.models[i].model = own ? e->model : nullptr; break;
            case 's': p.shadows[i] = own ? e->shadow : nullptr; break;
            case 'u': p.targets2[i] = own ? e->body : nullptr; break;
            default: p.targets[i] = !own ? nullptr : w[0] == "t" ? e->body : e->body2;
            }
        }
        (w[0] == "m" ? p.modelCount : w[0] == "s" ? p.shadowCount : w[0] == "u" ? p.targetCount2 : p.targetCount) = uint8_t(x(1));
        return true;
    }

    if (verb == "make") {
        void* const block = sead::allocFromCurrentHeap(Enemy::k3dsBaseSize, std::max(sizeof(Enemy), sizeof(Kind)));
        gEnemy = nullptr;
        if (block && w.empty()) {
            gEnemy = new (block) Enemy(lifeRecord(), gSpec);
        } else if (block) {
            gTimes = real(x(0));
            gEnemy = new (block) Kind(lifeRecord(), gSpec);
        }
        if (gEnemy)
            addMade(gEnemy);
        answer = hex(a3(gEnemy));
    } else if (verb == "setup") {
        e->m804 = w.empty() ? nullptr : &gPose;
        static_cast<albw::Actor*>(e)->setUp();
    } else if (verb == "show") {
        e->show(x(0));
    } else if (verb == "parts") {
        albw::enemies::EnemyParts& p = e->parts;
        w[0] == "m" ? p.showModels(x(1)) : w[0] == "s" ? p.showShadows(x(1)) : w[0] == "t" ? p.turnTargets(uint8_t(x(1))) : p.turnTargets2(uint8_t(x(1)));
    } else if (verb == "does") {   // what only sets its fields
        const std::string& what = w[0];
        const auto n = [&](size_t i) { return int32_t(x(i)); };
        if (what == "near")
            e->setNear(real(x(1)), uint8_t(x(2)));
        else if (what == "faces")
            e->clear4FA890();
        else if (what == "wall")
            e->setWallRadius(real(x(1)));
        else if (what == "flash")
            e->setFlashTimes(n(1), n(2), n(3));
        else if (what == "color")
            e->setFlashColor({uint8_t(x(1)), uint8_t(x(1) >> 8), uint8_t(x(1) >> 16), uint8_t(x(1) >> 24)});
        else if (what == "times")
            e->setTimes87F(n(1), n(2), n(3));
        else if (what == "798")
            e->set798(real(x(1)));
        else if (what == "cc0")
            e->set4CC4FB024();
        else if (what == "cc1")
            e->set4CC4FC178();
        else if (what == "657")
            e->set657();
        else if (what == "blend")
            e->setBlend(uint8_t(x(1)));
        else if (what == "life")
            e->setLife(int16_t(x(1)));
        else
            std::abort();
    } else if (verb == "reacts") {
        Reactions& r = *e->reactions;
        const std::string& what = w[0];
        const auto n = [&](size_t i) { return int32_t(x(i)); };
        if (what == "1e2")
            r.set2AED70(uint16_t(x(1)));
        else if (what == "18c")
            r.set2AF604(uint16_t(x(1)), n(2));
        else if (what == "2a4")
            r.set2AFECC(n(1), n(2));
        else if (what == "1f4")
            r.set2B1448(n(1), uint16_t(x(2)), uint8_t(x(3)));
        else if (what == "158")
            r.set2B1FBC(n(1), uint16_t(x(2)));
        else if (what == "159")
            r.set2B1FFC(n(1));
        else if (what == "share")
            answer = hex(albw_f32_bits(Reactions::number2B04E8()));
        else if (what == "two")
            answer = hex(Reactions::number2B2010());
        else
            std::abort();
    } else if (verb == "none") {
        Reactions& r = *e->reactions;
        e->m5A0 = x(1);
        e->m89C = 7;
        r.blow.element = 7;
        if (w[0] == "s")
            r.startNone();
        else if (w[0] == "r")
            r.runNone();
        else
            r.endNone(5);
    } else if (verb == "blow") {
        Blow& b = e->reactions->blowNow;
        std::memset(&b, 7, sizeof b);
        b.clear();
    } else if (verb == "scale") {
        e->scaleAttack(targetOf(x(0)));
    } else if (verb == "hit") {
        e->hitAs(reaction(x(0)));
    } else if (verb == "change") {
        e->changeReaction(targetOf(x(1)), reaction(x(0)));
    } else if (verb == "start") {
        answer = hex(Enemy::startTarget(e->body, e->bodyShape, reaction(x(0)), e->m2CC, int16_t(uint16_t(x(1))), &e->onTouched, -1));
    } else if (verb == "room") {
        e->body->room = uint16_t(x(1));
        CollisionMgr::addTargetToRoom(CollisionMgr::sInstance, *e->body, x(0));
    } else if (verb == "out") {
        CollisionMgr::removeTarget(*e->body);
    } else if (verb == "model") {
        answer = hex(e->parts.addModel(x(0) ? e->model : nullptr, uint8_t(x(1)), real(x(2))));
    } else if (verb == "shadow") {
        answer = hex(e->parts.addShadow(x(0) ? e->shadow : nullptr));
    } else if (verb == "shapes") {
        const auto small = [&x](size_t i) { return int8_t(x(i)); };
        e->makeShapes({small(0), small(1), small(2), small(3), small(4)});
    } else if (verb == "row") {
        const albw::ActorShadowRow* const row = e->profile->shadow(x(0));
        answer = (row ? hex(0x60 + 0x1C * uint32_t(row - e->profile->shadows)) : "-") + "," + hex(e->profile->hasShadow(x(0)));
    } else if (verb == "number") {   // the place of a model by its own name where that is, or, with none, in a file with no models
        auto& res = *static_cast<albw::display::BchResource*>(e->profile->models[0]);
        const auto& m = *static_cast<const albw::display::BchModel*>(res.models.ptrs[x(0)]);
        const char* const name = reinterpret_cast<const char*>(albw::display::bchTarget(*m.h3d, {m.model.section, m.model.offset + 0x84}, 0).host);
        const auto count = res.models.ptrNum;
        if (w.size() > 1)
            res.models.ptrNum = 0;
        answer = hex(uint32_t(albw::display::findModelNumber(res, sead::SafeString(name))));
        res.models.ptrNum = count;
    } else if (verb == "effects") {
        answer = hex(a3(e->makeModel(1, 0, 0, int32_t(x(0)), 0, 0)));
    } else if (verb == "other") {   // its target in a second list too, and out of both
        sead::ListImpl list;
        list.pushBackMember(&e->body->node50);
        CollisionMgr::removeTarget(*e->body);
        answer = hex(uint32_t(list.size())) + "," + (list.front() == list.end() ? "1" : "0");
    } else if (verb == "ground") {
        if (x(0))
            e->model->flags = (e->model->flags & ~0x4000000u) | (x(0) == 2 ? 0x4000000u : 0);
        e->m390[7] = uint8_t(x(1));
        for (size_t i = 0; i < 6; ++i)
            gTell[i] = x(2 + i);
        albw::LineListener* const kept = e->m3EC;
        e->m3EC = &gListener;
        e->effects.m20 = &gLink.get();
        e->effects.m24 = &gSounds.get();
        gLink->m24 = gSounds->m1C = -1;
        e->lookAtGround(x(0) ? e->model : nullptr);
        e->m3EC = kept;
        e->effects.m20 = nullptr;
        e->effects.m24 = nullptr;
        answer = hex(uint32_t(gLink->m24)) + "," + hex(uint32_t(gSounds->m1C));
    } else if (verb == "size") {
        float middle[3], radius;
        e->model->sphere(middle, radius);
        answer.clear();
        for (const float f : {middle[0], middle[1], middle[2], radius})
            answer += (answer.empty() ? "" : ",") + hex(albw_f32_bits(f));
    } else if (verb == "color") {
        const Color& c = Enemy::modelColor(int32_t(x(0)));
        char b[12];
        std::snprintf(b, sizeof b, "%02x%02x%02x%02x", c.a, c.b, c.g, c.r);
        answer = b;
    } else if (verb == "slot") {
        alignas(Blow) unsigned char bytes[sizeof(Blow)] = {};
        Blow& blow = *reinterpret_cast<Blow*>(bytes);
        for (int i = 0; i < 3; ++i)
            blow.way[i] = float(4 + i);
        const uint32_t a = x(1);
        uint32_t out = x(2);
        float way[3];
        switch (x(0)) {
        case 0x50: answer = hex(albw_f32_bits(e->attackScale(a != 0))); break;
        case 0x54: answer = hex(albw_f32_bits(e->damageScale())); break;
        case 0x58:
            e->blowWay(way, a, blow);
            answer = hex(albw_f32_bits(way[0])) + "," + hex(albw_f32_bits(way[1])) + "," + hex(albw_f32_bits(way[2]));
            break;
        case 0x5C: answer = hex(e->reactionFor(a, blow)); break;
        case 0x60: e->slot60(a, blow); break;
        case 0x64: e->slot64(a, blow); break;
        case 0x68:
            answer = hex(albw_f32_bits(e->slot68(a, blow, &out)));
            answer += "," + hex(out);
            break;
        case 0x6C: e->slot6C(); break;
        case 0x70: e->slot70(); break;
        case 0x74: e->slot74(); break;
        default: std::abort();
        }
    } else if (verb == "x") {
        answer = reactionVerb(e, w, [](const std::string& said) { log(said); });
    } else if (verb == "drop" && !e) {   // no room for it
    } else if (verb == "drop") {
        for (const auto& [t, s] : {std::pair<const CollisionTarget*, const Shape*>{e->body, e->bodyShape}, {e->body2, e->bodyShape2}})
            if (t)
                gGone.push_back({t, s, t->listener ? a3(e) + 0x514 : 0});
        static_cast<albw::Actor*>(e)->~Actor();
        dropMade(e);
        gEnemy = nullptr;
    } else {
        std::abort();
    }
    answer += ";" + gLog + ";" + modelText() + ";";
    gLog.clear();
    blocks = lifeState();
    heaps.push_back(courseHeap());
    return true;
}

}  // namespace objtest
