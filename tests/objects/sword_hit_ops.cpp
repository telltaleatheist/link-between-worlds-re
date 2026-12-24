// Our side of sword_hit_read.py's operation, run from startup_cli.cpp.
#include "sword_hit_ops.h"

#include <cstdio>
#include <cstdlib>
#include <memory>
#include <sstream>

#include "crt/arm_float.h"
#include "game/collision/collision_mgr.h"
#include "game/collision/line.h"
#include "game/common/actors.h"
#include "game/common/object_0070a500.h"
#include "game/common/object_0070bb18.h"
#include "game/effect/effect_links.h"
#include "game/effect/effect_system.h"
#include "game/graphics/light_ctrl.h"
#include "game/player/action_sword.h"
#include "game/player/player.h"
#include "game/player/state_machine.h"
#include "game/player/sword_hit.h"
#include "course_ops.h"
#include "link_made_ops.h"
#include "links_ops.h"
#include "made_player.h"
#include "quiet_actor.h"

namespace objtest {

namespace {

using namespace albw::player;
using albw::LineAnswer;
using albw::Object00706E20;
using albw::Object70BB18;
using albw::display::LightCtrl;
using albw::display::LightInstance;

constexpr uint32_t kAction = 0x203BA000;   // where sword_hit_read.py makes the original's
Bare<SwordAction> gAction;   // never constructed: what its constructor would set of what is read, make() sets
LightCtrl* gLight = nullptr;
LightInstance* gInstances = nullptr;
std::unique_ptr<albw::Actor> gHeld;

std::string hex(uint32_t v) {
    char b[12];
    std::snprintf(b, sizeof b, "%x", unsigned(v));
    return b;
}
std::string hex2(uint32_t v) {
    char b[4];
    std::snprintf(b, sizeof b, "%02x", unsigned(v & 0xFF));
    return b;
}
std::string bits(float f) { return hex(albw_f32_bits(f)); }

void make(Player& p) {
    SwordAction& a = gAction.clear();
    a.request = -2;
    new (&a.params) RequestParams;
    a.player = &p;
    a.machine = p.m614;
    a.position = p.m3D0;
    a.angle = &p.m3E8;
    a.m50 = p.m604;
    new (&a.shape) albw::CylinderShape;
    a.shape.m2C |= 8;
    new (&a.target) albw::CollisionTarget(kAction + SwordAction::kTargetAt);
    a.target.shape = &a.shape;
    a.target.setActor(p.m2CC);
    a.target.room = 0xFFFF;
    a.target.hit.m1 = 5;
    a.target.hit.kind = 0;
    a.target.hit.groups = 0;
    new (&a.told) albw::LineDelegate<SwordAction>(&a, &SwordAction::touches);
    a.target.listener = &a.told;

    gLight = ::new LightCtrl;   // never destroyed, as the next two
    gInstances = ::new LightInstance[3];
    for (int i = 0; i < 3; ++i)
        for (uint32_t off = 0; off < 0x6C; off += 4)
            gInstances[i].setWord(off, 0);
    for (int i = 0; i < 2; ++i) {
        gLight->lists[i]->items.ptrNum = 1;
        gLight->lists[i]->items.ptrs[0] = &gInstances[i];
        gInstances[i].source.instance = &gInstances[2];
    }
    Object70BB18::sInstance = ::new Object70BB18;
    Object70BB18::sInstance->lights[0] = gLight;
}

albw::PoolEntry40* entries() { return albw::Object70A500::sInstance ? albw::Object70A500::sInstance->pool40->entries : nullptr; }

std::string pair(const albw::EffectPlayed& e) { return e.entry ? hex(uint32_t(e.entry - entries())) + "," + hex(e.id) : "n,0"; }

std::string effects() {
    if (!albw::Object70A500::sInstance)
        return "-";
    std::string out;
    for (int i = 0; i < 4; ++i) {
        const albw::PoolEntry40& e = entries()[i];
        out += e.link ? hex(e.number) + "," + hex(e.m3C & 0xFF) + "," + hex(uint32_t(e.set - &linksSet(0))) + "/" : "n/";
    }
    for (uint32_t i = 0; i < 4; ++i) {
        const albw::effect::Slot288& set = linksSet(i);
        out += hex(set.fades);
        for (const float f : set.matrixScaled)
            out += "," + bits(f);
        out += "/";
    }
    const albw::EffectLink& link = *albw::Object70A500::sInstance->common->effects.m20;
    return out + hex(uint32_t(link.m24)) + "," + hex(uint32_t(link.m28));
}

std::string after(uint32_t got, const Player& p) {
    const SwordAction& a = gAction.get();
    std::string out = hex(got) + "|" + hex(a.m156) + "," + hex(uint16_t(a.request));
    out += "," + pair(a.charge) + "," + pair(a.charged) + "|" + hex(p.m390[3]) + "," + hex(p.m390[5]) + "|";
    const auto* const held = dynamic_cast<const albw::Actor006F64F4*>(gHeld.get());
    out += hex(held ? held->m390[5] : 0) + "|" + hex2(gLight->m08) + ";" + hex(gLight->state.count) + ";" + hex2(uint8_t(gLight->state.current)) +
           hex2(uint8_t(gLight->state.previous)) + "," + hex(gLight->m40) + "," + bits(gLight->m44[0]) + "," + bits(gLight->m44[1]) + "," + bits(gLight->m44[2]) + "," +
           hex2(gLight->m70) + hex2(gLight->m71) + hex2(gLight->m72) + hex2(gLight->m73) + ";";
    for (uint32_t off = 0; off < 0x6C; off += 4)
        out += (off ? "," : "") + hex(gInstances[1].word(off));
    return out + ";" + effects();
}

}  // namespace

bool swordHitOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(text);
    std::string op, verb;
    in >> op;
    if (op != "sw")
        return false;
    in >> verb;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    Player& p = *linkMade();
    SwordAction& action = gAction.get();
    const auto x = [&](size_t i) { return w.at(i) == "h" ? p.m2CC : uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    const auto three = [&](size_t i, float (&out)[3]) {
        for (size_t k = 0; k < 3; ++k)
            out[k] = albw_f32_from_bits(x(i + k));
    };
    const sead::ScopedCurrentHeapSetter current(courseHeap());
    answer = "-";
    if (verb == "make") {
        gHeld.reset();
        make(p);
    } else if (verb == "put") {
        for (size_t i = 0; i + 1 < w.size(); i += 2) {
            const std::string& n = w[i];
            const uint32_t v = x(i + 1);
            if (n == "state") p.m614->current = int16_t(v);
            else if (n == "way") p.m3E8 = v;
            else if (n == "mark") p.m390[3] = uint8_t(v);
            else if (n == "pause") p.m390[5] = uint8_t(v);
            else if (n == "on") p.m604->ground.actor = v;
            else if (n == "part") action.target.m38 = albw_f32_from_bits(v);
            else if (n == "m156") action.m156 = uint8_t(v);
            else if (n == "request") action.request = int16_t(v);
            else if (n == "effect") gLight->m08 = uint8_t(v);
            else if (n.compare(0, 2, "at") == 0) p.m3D0[n.at(2) - 'x'] = albw_f32_from_bits(v);
            else std::abort();
        }
    } else if (verb == "pair") {
        albw::PoolEntry40* const entry = w.at(1) == "n" ? nullptr : entries() + x(1);
        (w.at(0) == "c" ? action.charge : action.charged) = {entry, x(2)};
        if (entry) {
            entry->m3C = 4;
            if (entry->link && entry->set)
                entry->set->fades = 0;
        }
    } else if (verb == "actor") {
        gHeld.reset();
        if (w.at(0) == "a")
            gHeld = std::make_unique<QuietActor<albw::Actor>>();
        else if (w[0] == "m")
            gHeld = std::make_unique<QuietActor<albw::Actor006F64F4>>();
        if (gHeld) {
            gHeld->m2CC = x(1);
            gHeld->list3F8.offset = 0x20;
        }
    } else if (verb == "gone") {
        if (w.at(0) == "singleton") Object70BB18::sInstance = nullptr;
        else if (w[0] == "light") Object70BB18::sInstance->lights[0] = nullptr;
        else albw::Object70A500::sInstance = nullptr;
    } else if (verb == "shape") {
        three(0, action.shape.position);
        three(0, action.shape.from);
        three(0, action.shape.last);
        action.shape.size[0] = action.shape.size[2] = albw_f32_from_bits(x(3));
        action.shape.size[1] = albw_f32_from_bits(x(4));
        action.shape.updateBox();
    } else {
        linksLog().clear();
        linkMadeLog().clear();
        albw::Actor*& place = Object00706E20::sInstance->begin[1];
        albw::Actor* const kept = place;
        if (gHeld)
            place = gHeld.get();
        LineAnswer told;
        uint32_t got = 0;
        if (verb == "met") {
            told.number = x(0);
            told.m24 = x(1);
            told.kind = uint16_t(x(2));
            three(3, told.at);
            three(6, told.place);
            got = uint32_t(action.touches(&told));
        } else if (verb == "hits") {
            told.number = x(1);
            told.m24 = x(2);
            told.kind = uint16_t(x(3));
            three(4, told.place);
            swordTouches(told, x(0));
        } else if (verb == "rebound") {
            told.kind = uint16_t(x(1));
            three(2, told.place);
            rebound(gHeld ? dynamic_cast<albw::Actor006F64F4&>(*gHeld) : p, told, x(0));
        } else if (verb == "ask") {
            albw::BallShape ball;
            three(4, ball.position);
            three(4, ball.from);
            three(4, ball.last);
            ball.flags = uint16_t(x(2));
            ball.m2C = x(1);
            ball.half = albw_f32_from_bits(x(3));
            ball.updateBox();
            float at[3], push[6] = {};
            three(4, at);
            albw::CollisionQuery q;
            q.place = at;
            q.number = x(0);
            q.shape = &ball;
            got = action.target.touchedBy(push, q);
        } else {
            std::abort();
        }
        place = kept;
        linkMadeLog() = linksLog();
        linksLog().clear();
        answer = after(got, p);
        linkMadeAnswered(answer, blocks, heaps);
    }
    return true;
}

}  // namespace objtest
