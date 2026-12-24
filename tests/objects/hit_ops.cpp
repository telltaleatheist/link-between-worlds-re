// Our side of hit_run.py's operations, run from startup_cli.cpp.
#include "hit_ops.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>
#include <sstream>

#include "block_image.h"
#include "course_ops.h"
#include "game/graphics/model_instance.h"
#include "game/player/effect_slots.h"
#include "game/player/hit_receiver.h"
#include "game/sdk/h3d_model.h"
#include "life_ops.h"
#include "made_player.h"
#include "sound_image.h"

namespace objtest {

namespace {

using albw::CollisionTarget;
using albw::player::HitNode;
using albw::player::HitReceiver;

constexpr uint32_t kPlayer = 0x203B0000;   // hit_run.py's

// The Player and what the object reads of him.
struct Him {
    albw::player::Player player;
    Bare<albw::LinkModel> model;
    albw::player::PlayerPart604 wall;
    MayHost host;
    Kept<albw::player::ActionSlot> room;
    Kept<albw::player::StateMachine> machine;
    alignas(albw::display::ModelInstance) unsigned char instance[sizeof(albw::display::ModelInstance)] = {};
    albw::display::ModelInstance* shown() { return reinterpret_cast<albw::display::ModelInstance*>(instance); }
    albw::display::BchSkeleton skeleton;
    float joints[64][12] = {};
};
std::unique_ptr<Him> gHim;
HitReceiver* gMade;

std::string hex(uint32_t v) {
    char b[12];
    std::snprintf(b, sizeof b, "%x", unsigned(v));
    return b;
}
float asFloat(uint32_t bits) {
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}

const sound_image::PmfName<HitReceiver::Found::Method> kFound[] = {{&HitReceiver::foundHit, 0x00361B04},
                                                                  {&HitReceiver::foundAhead, 0x00361FA4},
                                                                  {&HitReceiver::foundAround, 0x003623E8},
                                                                  {&HitReceiver::foundGuarded, 0x00361BEC},
                                                                  {&HitReceiver::found362198, 0x00362198}};

void image(BlockImage& img) {
    if (gMade)
        hitReceiverImage(img, *gMade, gHim->player, kPlayer);
}

void link(uint32_t number) {
    static const bool shown = (alsoImage(image), true);
    (void)shown;
    gMade = nullptr;
    gHim = std::make_unique<Him>();
    Him& h = *gHim;
    h.player.m2CC = number;
    h.player.model = &h.model.get();
    h.player.m604 = &h.wall;
    h.player.m614 = &h.machine.renew(h.host, h.room.renew());
    h.model->instance = h.shown();
    h.shown()->skeleton = &h.skeleton;
    h.skeleton.inverses = h.joints;
    h.machine->m4C = &h.player;
    QuietActions::use();
    h.machine->buildAction(9);
}

void gone(const std::string& what) {
    Him& h = *gHim;
    if (what == "model")
        h.player.model = nullptr;
    else if (what == "instance")
        h.model->instance = nullptr;
    else if (what == "skeleton")
        h.shown()->skeleton = nullptr;
    else if (what == "joints")
        h.skeleton.inverses = nullptr;
    else if (what == "machine")
        h.player.m614 = nullptr;
    else if (what == "action")
        h.machine->slot->emplace<std::monostate>();
    else if (what == "feet")
        h.machine->action().position = nullptr;
    else if (what == "wall")
        h.player.m604 = nullptr;
    else
        std::abort();
}

}  // namespace

void hitReceiverImage(BlockImage& img, const HitReceiver& r, const albw::player::Player& player, uint32_t playerAt) {
    const BlockImage::Writer w = img.block(&r);
    for (uint32_t i = 0; i < r.k3dsSize; i += 4)
        w.u32(i, 0);
    sound_image::disposer(w, 0x006E492C, r);
    w.u32(0x10, r.player == &player ? playerAt : 0);
    w.u32(0x14, r.place == player.m3D0 ? playerAt + 0x3D0 : 0);
    w.u32(0x18, r.angle == &player.m3E8 ? playerAt + 0x3E8 : 0);
    const std::pair<const albw::Shape*, uint32_t> shapes[] = {{&r.body, 0x1C},    {&r.head, 0x78},   {&r.ahead, 0xD4},
                                                              {&r.around, 0x130}, {&r.guard, 0x18C}, {&r.painting, 0x1F8}};
    for (const auto& [s, at] : shapes)
        shapeImage(w.sub(at), *s);
    for (const auto& [t, at] : {std::pair<const CollisionTarget*, uint32_t>{&r.target, 0x264}, {&r.paintingTarget, 0x2C8}}) {
        const BlockImage::Writer o = w.sub(at);
        sound_image::disposer(o, 0x006ED898, *t);
        for (const auto& [s, place] : shapes)
            if (t->shape == s)
                o.u32(0x10, w.address() + place);
        o.u32(0x14, t->number);
        o.u16(0x18, t->room);
        o.u32(0x1C, t->listener ? 1 : 0);
        const uint8_t bytes[] = {t->hit.m0, t->hit.m1, uint8_t(t->hit.kind), t->hit.m3};
        o.bytes(0x20, bytes, 4);
        for (uint32_t i = 0; i < 3; ++i)
            o.f32(0x24 + 4 * i, t->hit.way[i]);
        o.u16(0x30, t->hit.m10);
        o.u16(0x32, t->hit.groups);
        o.f32(0x34, t->hit.m14);
        o.f32(0x38, t->m38);
        o.f32(0x3C, t->m3C);
        listMember(img, o.sub(0x40), t->node, o.address());
        listMember(img, o.sub(0x50), t->node50, o.address());
        o.u8(0x60, t->m60);
        o.u8(0x61, t->on);
    }
    const std::pair<const HitReceiver::Found*, uint32_t> finds[] = {
        {&r.onHit, 0x32C}, {&r.onAhead, 0x374}, {&r.onAround, 0x384}, {&r.onGuarded, 0x5A8}, {&r.on362198, 0x5B8}};
    for (const auto& [d, at] : finds)
        sound_image::delegate(img, w.sub(at), 0x006F4B3C, *d, kFound);
    w.u8(0x33F, r.m33F);
    for (uint32_t i = 0; i < 3; ++i) {
        w.f32(0x340 + 4 * i, r.m340[i]);
        w.f32(0x354 + 4 * i, r.m354[i]);
        w.f32(0x360 + 4 * i, r.m360[i]);
    }
    w.u32(0x34C, r.m34C);
    w.u32(0x350, r.m350 ? 1 : 0);
    w.u16(0x36C, r.m36C);
    w.u32(0x370, r.m370);
    w.u32(0x394, uint32_t(r.m394));
    w.u32(0x398, uint32_t(r.m398));
    w.u32(0x39C, r.m39C == r.pointers ? w.address() + 0x528 : 0);
    const auto node = [&](const HitNode* n) { return n ? w.address() + 0x3A8 + HitNode::k3dsSize * uint32_t(n - r.nodes) : 0; };
    w.u32(0x3A0, node(r.m3A0));
    w.u32(0x3A4, node(r.m3A4));
    for (uint32_t i = 0; i < uint32_t(r.kFound); ++i) {
        w.u32(0x3A8 + HitNode::k3dsSize * i, node(r.nodes[i].next));
        w.u32(0x528 + 4 * i, node(r.pointers[i]));
    }
    w.u32(0x5C8, r.m5C8[0] ? 1 : 0);
    w.u32(0x5CC, r.m5C8[1] ? 1 : 0);
    w.u8(0x5D0, r.m5D0);
    w.u8(0x5D1, r.m5D1);
    w.u8(0x5D2, uint8_t(r.m5D2));
}

bool hitOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    if (text.compare(0, 2, "ht") != 0)
        return false;
    std::istringstream in(text);
    std::string op;
    in >> op;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    const auto f = [&](size_t i) { return asFloat(x(i)); };
    const sead::ScopedCurrentHeapSetter current(courseHeap());
    answer = "-";
    if (op == "htwho") {
        link(x(0));
        return true;
    }
    Him& h = *gHim;
    if (op == "htat") {
        for (size_t i = 0; i < 3; ++i)
            h.player.m3D0[i] = f(i);
        h.player.m3E8 = x(3);
    } else if (op == "htstate") {
        h.machine->current = int16_t(x(0));
        h.machine->frames = x(1);
        h.player.m5AC.m04 = f(2);
    } else if (op == "htdash") {
        auto& action = std::get<albw::player::StandInAction<9>>(*h.machine->slot);
        action.m78 = f(0);
        action.m80 = f(1);
    } else if (op == "htwall") {
        h.wall.m54 = f(0);
    } else if (op == "hthearts") {
        h.player.m598 = uint8_t(x(0));
        h.player.m599 = uint8_t(x(1));
    } else if (op == "htjoint") {
        (w.at(0) == "c" ? h.model->joints.center : h.model->joints.head) = x(1);
        for (size_t i = 0; i < 3; ++i)
            h.joints[x(1)][3 + 4 * i] = f(2 + i);
    } else if (op == "htgone") {
        gone(w.at(0));
    } else if (op == "htlow") {
        answer = albw::player::heartsLow(h.player) ? "1" : "0";
    } else if (op == "htmove") {
        float place[3] = {f(0), f(1), f(2)};
        albw::moveAlong(place, x(3), f(4));
        answer.clear();
        for (const float v : place)
            for (size_t i = 0; i < 4; ++i) {
                char b[4];
                std::snprintf(b, sizeof b, "%02x", reinterpret_cast<const unsigned char*>(&v)[i]);
                answer += b;
            }
    } else {
        if (op == "htmake") {
            void* const block = sead::allocFromCurrentHeap(HitReceiver::k3dsSize, sizeof(HitReceiver));
            const uint32_t at = sead::Heap::address3dsOf(block);
            gMade = new (block) HitReceiver(w.empty() ? &h.player : nullptr, at);
            answer = hex(at);
        } else if (op == "htstep") {
            gMade->step();
        } else if (op == "htfound") {
            answer = hex(gMade->onAround.met(albw::LineAnswer{}));
        } else if (op == "htdrop") {
            gMade->~HitReceiver();
            gMade = nullptr;
        } else {
            std::abort();
        }
        answer += ";";   // what the test's own targets were asked: nothing here
        blocks = lifeState();
        heaps.push_back(courseHeap());
    }
    return true;
}

}  // namespace objtest
