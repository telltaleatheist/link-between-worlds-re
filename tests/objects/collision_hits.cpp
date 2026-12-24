// Our side of the verbs of collision_hits.py, run from collision_ops.cpp.
#include "collision_hits.h"

#include <array>
#include <cstdio>
#include <cstring>
#include <memory>

#include "course_ops.h"
#include "sound_image.h"
#include "game/actor/actor_profile.h"
#include "game/collision/collision_mgr.h"
#include "game/common/actors.h"
#include "game/common/stage_object.h"
#include "game/common/world_objects.h"
#include "game/player/player.h"
#include "game/player/state_machine.h"
#include "life_ops.h"
#include "quiet_actor.h"

namespace objtest {

namespace {

using albw::CollisionMgr;
using albw::CollisionTarget;

std::vector<CollisionTarget*> gTargets;
std::vector<QuietSwingDoor*> gDoors;   // whose each target is, or null
std::array<albw::ActorReaction, 16> gReactions;
std::vector<std::string> gTold;
uint32_t gReplies, gLeft;

std::string hex(uint32_t v) {
    char b[12];
    std::snprintf(b, sizeof b, "%x", unsigned(v));
    return b;
}
float real(const std::string& s) {
    const uint32_t v = uint32_t(std::stoul(s, nullptr, 16));
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}
std::string floats(const float* v, size_t n) {
    std::string out;
    for (size_t i = 0; i < n; ++i) {
        uint32_t b;
        std::memcpy(&b, v + i, 4);
        out += (i ? "." : "") + hex(b);
    }
    return out;
}
template <class T>
void add(std::string& out, const T& value) {
    unsigned char b[sizeof value];
    std::memcpy(b, &value, sizeof value);
    for (const unsigned char c : b) {
        char text[3];
        std::snprintf(text, sizeof text, "%02x", unsigned(c));
        out += text;
    }
}

std::string bytesOf(const albw::HitInfo& h) {
    std::string out;
    add(out, h.m0);
    add(out, h.m1);
    add(out, h.kind);
    add(out, h.m3);
    add(out, h.way);
    add(out, h.m10);
    add(out, h.groups);
    add(out, h.m14);
    return out;
}

std::string reactionName(const albw::ActorReaction* r) { return r ? hex(uint32_t(r - gReactions.data())) : "-"; }

struct Hearer final : albw::LineListener {
    explicit Hearer(std::string name_) : name(std::move(name_)) {}
    bool met(const albw::LineAnswer& a) override {
        gTold.push_back(name + "<" + floats(a.normal, 3) + ";" + floats(a.place, 3) + ";" + floats(&a.m1C, 1) + ";" + hex(a.kind) + ";" + hex(a.m24) + ";" + hex(a.number) + ";" +
                        (a.hit ? bytesOf(*a.hit) : "-") + ";" + hex(a.part) + ";" + reactionName(a.reaction) + ";" + hex(a.m38) + ";" + floats(a.at, 3) + ">");
        if (--gLeft == 0)
            CollisionMgr::sInstance->stop = 1;
        const bool reply = gReplies & 1;
        gReplies = gReplies >> 1 | gReplies << 31;
        return reply;
    }
    std::string name;
};
Hearer gLast("a"), gFirst("b");
std::vector<std::unique_ptr<Hearer>> gOwn;   // each target's

std::string lists() {
    const auto* const map = albw::Object0070C8E0::sInstance;
    const albw::StageObject* const stage = map ? map->stage : nullptr;
    std::string out;
    const auto list = [&](const std::string& name, const sead::ListImpl& l) {
        std::string ways[2];
        for (int back = 0; back < 2; ++back) {
            int k = 0;
            for (const sead::ListNode* n = back ? l.back() : l.front(); n != l.end() && k < 0x60; n = back ? n->prev : n->next, ++k) {
                std::string who = "?";
                for (size_t i = 0; i < gTargets.size(); ++i)
                    if (n == &gTargets[i]->node || n == &gTargets[i]->node50)
                        who = hex(uint32_t(i)) + (n == &gTargets[i]->node ? "" : "!");
                ways[back] += (k ? "." : "") + who;
            }
        }
        if (l.count || !ways[0].empty() || !ways[1].empty())
            out += (out.empty() ? "" : " ") + name + ":" + hex(uint32_t(l.count)) + "[" + ways[0] + "|" + ways[1] + "]";
    };
    for (uint32_t i = 0; CollisionMgr::sInstance && i < CollisionMgr::kTargetLists; ++i)
        list("e" + hex(i), CollisionMgr::sInstance->targets[i]);
    for (uint32_t r = 0; stage && r < 64; ++r)
        for (uint32_t i = 0; i < CollisionMgr::kTargetLists; ++i)
            list("r" + hex(r) + "." + hex(i), stage->rooms[r].m400[i]);
    return out.empty() ? "-" : out;
}

std::string whole(const CollisionTarget& t) {
    std::string bytes = bytesOf(t.hit), two;
    add(bytes, t.m38);
    add(bytes, t.m3C);
    add(two, t.m60);
    add(two, t.on);
    std::string places = "-";
    if (t.shape)
        places = floats(t.shape->position, 3) + "." + floats(t.shape->from, 3) + "." + floats(t.shape->last, 3);
    const auto flag = [](const void* p) { return std::string(p ? "1" : "0"); };
    return "[" + flag(t.shape) + ", " + flag(t.listener) + ", " + flag(t.node.list) + ", " + flag(t.node50.list) + "];" + hex(t.number) + ";" + hex(t.room) + ";" + bytes + ";" + two + ";" + places;
}

std::string hit(const std::vector<std::string>& w, albw::Shape* shape) {
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    const uint32_t how = x(2);
    float place[3] = {1.0f, 2.0f, 3.0f}, push[6] = {};
    albw::CollisionQuery q;
    q.place = how & 1 ? place : nullptr;
    q.listener = how & 2 ? &gLast : nullptr;
    q.first = how & 4 ? &gFirst : nullptr;
    q.number = x(3);
    q.reaction = w.at(5) == "-" ? nullptr : &gReactions.at(x(5));
    q.shape = shape;
    q.m20 = how >> 3 & 1;
    gTold.clear();
    gReplies = x(6);
    gLeft = x(7);
    CollisionMgr* const m = CollisionMgr::sInstance;
    const bool met = w.at(0) == "one" ? gTargets.at(x(1))->touchedBy(how & 1 ? push : nullptr, q)
        : w[0] == "here"              ? CollisionMgr::query(m, q, x(1))
        : w[0] == "rooms"             ? CollisionMgr::queryRooms(m, q, x(1))
                                      : CollisionMgr::queryAlong(m, q, x(1));
    std::string out = hex(met) + ";" + floats(place, 3) + ";" + floats(push, 6) + ";" + reactionName(q.reaction) + ";" + hex(m ? m->stop : 0) + ";";
    if (m)
        m->stop = 0;
    for (size_t i = 0; i < gTold.size(); ++i)
        out += (i ? " " : "") + gTold[i];
    return out;
}

}  // namespace

void nameTargets(BlockImage& img) {
    for (const CollisionTarget* const t : gTargets) {
        img.name(&t->node, sead::Heap::address3ds(t) + 0x40, sound_image::kNodes);
        img.name(&t->node50, sead::Heap::address3ds(t) + 0x50, sound_image::kNodes);
    }
}

bool hitVerb(const std::string& verb, const std::vector<std::string>& w, const std::vector<albw::Collider*>& colliders, std::string& answer) {
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    const auto plain = [&](size_t i) { return w.at(i) == "-" ? nullptr : colliders.at(x(i))->shape; };
    answer = "-";
    if (verb == "target" || verb == "door") {
        const sead::ScopedCurrentHeapSetter current(courseHeap());
        void* const block = sead::allocFromCurrentHeap(CollisionTarget::k3dsSize, sizeof(CollisionTarget));
        gDoors.push_back(verb == "door" ? ::new QuietSwingDoor : nullptr);
        void* place = block;
        if (gDoors.back()) {   // the door's own, made again so that it is in the heap as the original's
            gDoors.back()->target.~CollisionTarget();
            place = &gDoors.back()->target;
        }
        gTargets.push_back(::new (place) CollisionTarget(sead::Heap::address3dsOf(block)));
        gOwn.push_back(std::make_unique<Hearer>(hex(uint32_t(gOwn.size()))));
        answer = whole(*gTargets.back());
    } else if (verb == "aim") {
        CollisionTarget& t = *gTargets.at(x(0));
        t.shape = plain(1);
        t.number = x(2);
        t.on = uint8_t(x(3));
        t.listener = x(4) ? gOwn[x(0)].get() : nullptr;
        t.hit.m1 = uint8_t(x(5));
        t.hit.kind = int8_t(uint8_t(x(6)));
        t.hit.groups = uint16_t(x(7));
        t.hit.m10 = uint16_t(x(8));
        t.m38 = real(w.at(9));
        t.m3C = real(w.at(10));
        t.room = uint16_t(x(11));
        for (size_t i = 0; i < 3; ++i)
            t.hit.way[i] = real(w.at(12 + i));
        answer = whole(t);
    } else if (verb == "came") {
        for (size_t i = 0; i < 3; ++i)
            plain(0)->from[i] = real(w.at(1 + i));
    } else if (verb == "into" || verb == "every" || verb == "beside" || verb == "leave") {
        CollisionTarget& t = *gTargets.at(x(0));
        CollisionMgr* const m = CollisionMgr::sInstance;
        if (verb == "into")
            CollisionMgr::addTargetToRoom(m, t, x(1));
        else if (verb == "every")
            m->addTarget(t, x(1));
        else if (verb == "beside")
            m->targets[x(1)].pushBackMember(&t.node50);
        else
            CollisionMgr::removeTarget(t);
        answer = lists() + " " + whole(t);
    } else if (verb == "unasks") {
        QuietSwingDoor& door = *gDoors.at(x(0));
        door.m474 = uint8_t(x(1));
        albw::player::gameHost().call3249B4(&door);
        answer = hex(door.m474) + " " + lists() + " " + whole(door.target);
    } else if (verb == "react") {
        albw::ActorReaction& r = gReactions.at(x(0)) = {};
        r.targetList = int16_t(uint16_t(x(1)));
        for (size_t i = 0; i < albw::kHitWeapons; ++i)
            r.taken[i] = int16_t(uint16_t(x(2 + i)));
    } else if (verb == "reactof") {
        const albw::ActorReaction& r = gReactions.at(x(0)) = albw::actorProfile(x(1))->reactions[x(2)];
        answer.clear();
        for (const int16_t v : {r.attack, r.life, r.targetList, r.damage, r.element, r.weapon, r.drops})
            add(answer, v);
        add(answer, r.taken);
        add(answer, r.m32);
        add(answer, r.m34);
    } else if (verb == "actor") {
        auto* const actor = static_cast<albw::Actor006F64F4*>(albw::Object00706E20::find(albw::Object00706E20::sInstance, x(0)));
        actor->m3A0 = w.at(1) == "-" ? nullptr : &gReactions.at(x(1));
    } else if (verb == "instead") {
        albw::Actor* const actor = madeActor(x(1));
        actor->m2CC = x(0);
        albw::Object00706E20::sInstance->begin[x(0) >> 22] = actor;
    } else if (verb == "tube") {
        const albw::CylinderShape t;
        const float halves[] = {t.m64, t.m68};
        const uint32_t two[] = {t.m4C, t.m50};
        answer = floats(t.position, 3) + "." + floats(t.from, 3) + "." + floats(t.last, 3) + ";" + hex(t.flags) + ";" + hex(t.m2C) + ";" + hex(t.updated) + ";" + floats(t.boxMin, 3) + "." +
                 floats(t.boxMax, 3) + ";" + hex(two[0]) + "." + hex(two[1]) + ";" + hex(uint16_t(t.type)) + ";" + floats(halves, 2);
    } else if (verb == "meets") {
        albw::CollisionQuery q;
        q.shape = plain(1);
        answer = hex(gTargets.at(x(0))->meets(nullptr, q));
    } else if (verb == "hit") {
        answer = hit(w, plain(4));
    } else {
        return false;
    }
    return true;
}

}  // namespace objtest
