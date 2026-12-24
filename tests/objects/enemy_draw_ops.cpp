// Our side of enemy_draw_read.py's operation, run from startup_cli.cpp.
#include "enemy_draw_ops.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <map>
#include <sstream>

#include "anim_ops.h"
#include "area_ops.h"
#include "course_ops.h"
#include "enemy_made_ops.h"
#include "game/actor/actor_profile.h"
#include "game/actor/actor_shadow.h"
#include "game/app/engine_singleton.h"
#include "game/collision/shape.h"
#include "game/common/world_objects.h"
#include "game/enemies/enemy.h"
#include "game/enemies/extra_model.h"
#include "game/enemies/reactions.h"
#include "game/graphics/model_animator.h"
#include "game/graphics/model_instance.h"
#include "game/graphics/render_mgr.h"
#include "game/graphics/shadow_shapes.h"
#include "life_ops.h"
#include "made_player.h"

namespace objtest {

namespace {

using namespace albw::enemies;
using albw::Object0070ADB0;
using albw::Object0070B728;
using albw::Object0070FB60;
using albw::display::ModelAnimator;
using albw::display::ModelInstance;

constexpr int kCalled = 9;
constexpr int kExtras = 4;

std::string gLog;
std::map<uint32_t, ModelInstance*> gOthers;
std::map<uint32_t, ModelAnimator*> gAnimators;
Kept<ExtraModel> gExtras[kExtras];
bool gExtra[kExtras];
uint32_t gListed;
bool gHarmless;
bool gModelless;
int16_t gOdd;   // the type of the shape others touch while something is called; 0: its own
float gSize;
Bare<Object0070FB60> gLink;
Bare<Object0070B728> gEvents;
Bare<albw::Object0070B728Part44> gEvent;
Bare<albw::player::Player> gHim;
Bare<albw::player::StateMachine> gMachine;
// What the calls find at each of the four objects' places: what is there, or this.
template <class T>
struct Instead {
    bool set = false;
    T* with = nullptr;
};
Instead<albw::EngineSingleton> gEngineIs;
Instead<Object0070B728> gEventsAre;
Instead<Object0070FB60> gLinkIs;
Instead<Object0070ADB0> gPitchIs;

std::string hex(uint32_t v) {
    char b[12];
    std::snprintf(b, sizeof b, "%x", unsigned(v));
    return b;
}
float real(uint32_t v) { return albw_f32_from_bits(v); }

std::string words(const void* from, uint32_t n) {
    std::string out;
    for (uint32_t i = 0; i < n; ++i) {
        uint32_t v;
        std::memcpy(&v, static_cast<const char*>(from) + 4 * i, 4);
        out += (i ? "," : "") + hex(v);
    }
    return out;
}

std::string placed(const ModelInstance& m) { return words(m.scale, 3) + "," + words(m.matrix80, 12); }

// How it all stands as something of the kind's own is called.
void called(int i, const float* place) {
    const Enemy& e = *madeEnemy();
    std::string out = "c" + hex(uint32_t(i)) + (place ? ":" + words(place, 3) : "") + "@" + hex(e.m414) + "," + hex(e.m59C) + "@";
    if (const ModelInstance* const m = e.model)
        out += hex(m->flags) + "," + placed(*m) + "," + (m->skeleton ? words(m->skeleton->inverses[0], 12) : "-");
    for (const albw::Shape* const s : {e.bodyShape, e.bodyShape2, e.hittingShape, e.hittingShape2})
        out += "@" + (s ? words(s->position, 3) + "," + words(s->from, 3) + "," + words(s->last, 3) + "," + words(s->boxMin, 3) + "," + words(s->boxMax, 3)
                        : std::string("-"));
    out += "@";
    if (const albw::display::Shadow* const s = e.shadow ? e.shadow->shadow : nullptr)
        out += words(s->rotation, 9) + "," + words(s->position, 3) + "," + words(s->scale, 3) + "," + hex(s->moved);
    else
        out += "-";
    gLog += (gLog.empty() ? "" : " ") + out;
}

struct Own final : sead::IDelegate {
    int number = 0;
    void invoke() override { called(number, nullptr); }
} gOwn[kCalled];
struct OwnPlace final : sead::IDelegate1<float*> {
    void invoke(float* place) override { called(2, place); }
} gOwnPlace;

struct Field {
    uint32_t at;
    void* to;
    uint32_t size;
};

// Those among an enemy's fields the test changes, by where each begins.
std::vector<Field> fieldsOf(Enemy& e) {
    return {{0x014, &e.record.scale, 12}, {0x3D0, &e.m3D0, 12},   {0x3E8, &e.m3E8, 4},           {0x44C, &e.bodyMiddle, 12},     {0x458, &e.bodySize, 12},
            {0x464, &e.hittingMiddle, 12}, {0x470, &e.hittingSize, 12}, {0x47C, &e.bodyMiddle2, 12}, {0x488, &e.bodySize2, 12}, {0x494, &e.hittingMiddle2, 12},
            {0x4A0, &e.hittingSize2, 12}, {0x4E4, &e.m4E4, 12},   {0x4F0, &e.heightFromAbove, 4}, {0x4F4, &e.height, 4},          {0x4F8, &e.m4F8, 4},
            {0x500, &e.m500, 4},          {0x508, &e.life, 2},    {0x564, &e.m564, 12},           {0x570, &e.m570, 12},           {0x57C, &e.m57C, 4},
            {0x59C, &e.m59C, 4},          {0x5A0, &e.m5A0, 4},    {0x77C, &e.m77C, 1},            {0x7FC, &e.mode, 1},            {0x824, &e.m824, 4},
            {0x828, &e.m828, 1},          {0x848, &e.m848, 1},    {0x84C, &e.m84C, 4},            {0x850, &e.m850, 1},            {0x851, &e.m851, 1},
            {0x859, &e.m859, 1},          {0x85A, &e.m85A, 1},    {0x85B, &e.m85B, 1},            {0x85C, &e.m85C, 12},           {0x868, &e.m868, 12},
            {0x874, &e.m874, 4},          {0x878, &e.flashColor, 4}, {0x87C, &e.m87C, 3},         {0x87F, &e.m87F, 3},            {0x89F, &e.m89F, 1},
            {0x8B6, &e.m8B6, 1}};
}

std::vector<Field> fieldsOf(Reactions& r) {
    return {{0x04, &r.state.current, 1},  {0x38, &r.m38, 2}, {0x48, &r.m48, 12},   {0x54, &r.m54, 4},   {0x58, &r.m58, 12},
            {0x64, &r.m64, 1},  {0x68, &r.m68, 4}, {0x70, &r.m70, 12},   {0x268, &r.m268, 12}, {0x278, &r.m278, 4},
            {0x27C, &r.m27C, 4}};
}

void set(const std::vector<Field>& fields, const std::string& item) {
    std::istringstream in(item);
    std::string part[3];
    for (std::string& p : part)
        std::getline(in, p, '.');
    const uint32_t at = uint32_t(std::stoul(part[0], nullptr, 16)), n = uint32_t(std::stoul(part[1], nullptr, 16)),
                   v = uint32_t(std::stoul(part[2], nullptr, 16));
    for (const Field& f : fields)
        if (at >= f.at && at + n <= f.at + f.size) {
            std::memcpy(static_cast<char*>(f.to) + (at - f.at), &v, n);
            return;
        }
    std::abort();
}

ModelInstance* newInstance() { return madeEnemy()->makeModel(1, 0, 0, 0, 0, 0); }

void animate(uint32_t k, uint32_t number) {
    Enemy& e = *madeEnemy();
    ModelInstance* const model = k < 2 ? e.model : gExtras[(k - 2) / 2]->model;
    void* const block = sead::allocFromCurrentHeap(ModelAnimator::k3dsSize, sizeof(ModelAnimator));
    ModelAnimator* const a = new (block) ModelAnimator(1, nullptr, 1);
    a->address3ds = sead::Heap::address3ds(block);
    a->set(0, static_cast<albw::display::BchAnimation*>(e.modelFile->animations.ptrs[number]));
    a->setUp(-1, -1, model);
    a->playAgain(albw::display::AnimatorRequest(0, 0, 0));
    gAnimators[k] = a;
    if (k < 2)
        (k == 0 ? e.motions : e.materials) = a;
    else
        (k % 2 == 0 ? gExtras[(k - 2) / 2]->motions : gExtras[(k - 2) / 2]->materials) = a;
}

std::string model(const ModelInstance* m) {
    if (!m)
        return "-";
    std::string lit = "-";
    if (m->colors) {
        const auto& s = m->colors->slots;
        lit = hex(s[0].m00) + "." + hex(s[0].m01) + "." + hex(s[1].m00) + "." + hex(s[1].m01);
    }
    return hex(m->flags) + "," + lit + "," + placed(*m) + "," + anim_ops::model(*m);
}

// What is there while `f` is called, and the extra models in the enemy's list.
template <class F>
void with(F f) {
    const auto change = [](auto& instance, auto& instead) {
        if (instead.set)
            std::swap(instance, instead.with);
    };
    const auto all = [&] {
        change(albw::EngineSingleton::sInstance, gEngineIs);
        change(Object0070B728::sInstance, gEventsAre);
        change(Object0070FB60::sInstance, gLinkIs);
        change(Object0070ADB0::sInstance, gPitchIs);
    };
    all();
    Enemy& e = *madeEnemy();
    for (uint32_t i = 0; i < gListed; ++i)
        e.m884.pushBack(&gExtras[i]->node);
    auto* const body = e.body;
    auto* const body2 = e.body2;
    ModelInstance* const own = e.model;
    if (gModelless)
        e.model = nullptr;
    if (gHarmless)
        e.body = e.body2 = nullptr;
    if (gOdd != 0)
        std::swap(e.bodyShape->type, gOdd);
    f();
    if (gOdd != 0)
        std::swap(e.bodyShape->type, gOdd);
    e.model = own;
    e.body = body;
    e.body2 = body2;
    for (uint32_t i = 0; i < gListed; ++i)
        e.m884.erase(&gExtras[i]->node);
    all();
}

}  // namespace

bool enemyDrawOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(text);
    std::string op, verb;
    in >> op;
    if (op != "ep")
        return false;
    in >> verb;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    const sead::ScopedCurrentHeapSetter current(courseHeap());
    Enemy* const e = madeEnemy();
    EnemyParts& parts = e->parts;
    answer = "-";
    if (verb == "on") {
        gLog.clear();
        gOthers.clear();
        gAnimators.clear();
        std::fill(gExtra, gExtra + kExtras, false);
        gListed = 0;
        gHarmless = false;
        gModelless = false;
        gOdd = 0;
        gEngineIs = {};
        gEventsAre = {};
        gLinkIs = {};
        gPitchIs = {};
        for (int i = 0; i < kCalled; ++i)
            gOwn[i].number = i;
        gEvents.clear();
        gLink.clear();
        gLink->m10 = &gHim.clear();
        gLink->m1C = gHim->m3D0;
        gHim->m614 = &gMachine.clear();
        return true;
    }
    if (verb == "set" || verb == "react") {
        const std::vector<Field> fields = verb == "set" ? fieldsOf(*e) : fieldsOf(*e->reactions);
        for (const std::string& item : w)
            set(fields, item);
        return true;
    }
    if (verb == "own") {
        const auto own = [&](int i) -> sead::IDelegate* { return x(0) >> i & 1 ? &gOwn[i] : nullptr; };
        e->m800 = own(0);
        e->m804 = own(1);
        e->m808 = x(0) & 4 ? &gOwnPlace : nullptr;
        e->m80C = own(3);
        e->m810 = own(4);
        e->m814 = own(5);
        e->m818 = own(6);
        e->m820 = own(8);
        return true;
    }
    if (verb == "model") {
        if (w.size() == 2)
            gOthers[x(0)] = newInstance();
        parts.models[x(0)].model = w.size() > 2 ? nullptr : gOthers[x(0)];
        parts.models[x(0)].how = uint8_t(x(1));
        parts.modelCount = std::max(parts.modelCount, uint8_t(x(0) + 1));
        return true;
    }
    if (verb == "bare") {
        ModelInstance& m = *parts.models[x(0)].model;
        if (w.size() > 1)
            m.states = nullptr;
        else
            m.states->states = nullptr;
        return true;
    }
    if (verb == "dull") {
        parts.models[x(0)].model->colors = nullptr;
        return true;
    }
    if (verb == "limp") {
        parts.models[x(0)].model->skeleton = nullptr;
        return true;
    }
    if (verb == "lit") {
        auto& slots = parts.models[x(0)].model->colors->slots;
        slots[0].m00 = uint8_t(x(1));
        slots[1].m00 = uint8_t(x(2));
        return true;
    }
    if (verb == "under") {
        if (w[0] == "none") {
            e->shadow->shadow = nullptr;
        } else {
            e->shadow->scale[0] = real(x(0));
            e->shadow->scale[2] = real(x(1));
        }
        return true;
    }
    if (verb == "blind") {
        e->sight = nullptr;
        return true;
    }
    if (verb == "harmless") {
        gHarmless = true;
        return true;
    }
    if (verb == "modelless") {
        gModelless = true;
        return true;
    }
    if (verb == "odd") {
        gOdd = int16_t(x(0));
        return true;
    }
    if (verb == "calm") {
        e->reactions = nullptr;
        return true;
    }
    if (verb == "anim") {
        animate(x(0), x(1));
        return true;
    }
    if (verb == "size") {
        gSize = real(x(0));
        e->profile->modelSize = &gSize;
        return true;
    }
    if (verb == "sizes") {
        answer.clear();
        for (uint32_t i = 0; i < albw::kActorIds; ++i)
            answer += (i ? "," : "") + hex(albw_f32_bits(*albw::actorProfile(i)->modelSize));
        return true;
    }
    if (verb == "engine") {
        if (w[0] == "none")
            gEngineIs.set = true;
        else
            albw::EngineSingleton::sInstance->m10 = x(0);
        return true;
    }
    if (verb == "event") {
        gEventsAre = {true, w[0] == "none" ? nullptr : &gEvents.get()};
        gEvents->m44 = w[0] == "1" ? &gEvent.get() : nullptr;
        return true;
    }
    if (verb == "pitch") {
        gPitchIs.set = true;
        return true;
    }
    if (verb == "link") {
        gLinkIs = {true, w[0] == "none" ? nullptr : &gLink.get()};
        gLink->m10 = w[0] == "nobody" ? nullptr : &gHim.get();
        gLink->m1C = w[0] == "nowhere" ? nullptr : gHim->m3D0;
        return true;
    }
    if (verb == "him") {
        for (size_t i = 0; i < 3; ++i) {
            gHim->m3D0[i] = real(x(i));
            gHim->m70C[i] = real(x(9 + i));
        }
        gHim->m3E8 = x(3);
        gHim->m598 = uint8_t(x(4));
        gHim->m599 = uint8_t(x(5));
        gMachine->current = int16_t(uint16_t(x(6)));
        gMachine->frames = x(7);
        gHim->m6BF = uint8_t(x(8));
        gHim->m718 = real(x(12));
        return true;
    }
    if (verb == "mindless") {
        gHim->m614 = nullptr;
        return true;
    }
    if (verb == "extra") {
        ExtraModel& m = gExtras[x(0)].renew();
        m.enemy = e;
        m.joint = int32_t(x(1));
        m.moves = uint8_t(x(2));
        m.asBig = uint8_t(x(3));
        m.model = x(4) ? newInstance() : nullptr;
        gExtra[x(0)] = true;
        return true;
    }
    if (verb == "lost") {
        gExtras[x(0)]->enemy = nullptr;
        return true;
    }
    if (verb == "strip") {
        gExtras[x(0)]->model = nullptr;
        return true;
    }
    if (verb == "list") {
        gListed = x(0);
        return true;
    }

    if (verb == "pose") {
        const uint32_t yaw = w[0] == "-" ? 0 : x(0);
        with([&] { e->poseModel(w[0] == "-" ? nullptr : &yaw, int32_t(x(1))); });
    } else if (verb == "after") {
        with([&] { static_cast<albw::Actor*>(e)->afterCalc(int32_t(x(0))); });
    } else if (verb == "color") {
        with([&] { e->colorModels(int32_t(x(0))); });
    } else if (verb == "first") {
        const Color c = parts.firstColor(int32_t(x(0)));
        char b[12];
        std::snprintf(b, sizeof b, "%02x%02x%02x%02x", c.a, c.b, c.g, c.r);
        answer = b;
    } else if (verb == "put") {
        const std::string &pitchText = w[w.size() - 2], &yawText = w.back();
        const uint32_t pitch = pitchText == "-" ? 0 : x(w.size() - 2), yaw = yawText == "-" ? 0 : x(w.size() - 1);
        const bool somewhere = w[1] != "-";
        const float place[3] = {somewhere ? real(x(1)) : 0, somewhere ? real(x(2)) : 0, somewhere ? real(x(3)) : 0};
        with([&] { gExtras[x(0)]->pose(somewhere ? place : nullptr, yawText == "-" ? nullptr : &yaw, pitchText == "-" ? nullptr : &pitch); });
    } else if (verb == "look") {
        const float place[3] = {real(x(0)), real(x(1)), real(x(2))};
        gHim->offerLook(place, x(3), real(x(4)));
        answer = "0";
    } else {
        std::abort();
    }
    answer += ";" + gLog + ";" + model(e->model);
    gLog.clear();
    for (const auto& [i, m] : gOthers)
        answer += ";" + model(m);
    for (int i = 0; i < kExtras; ++i)
        if (gExtra[i])
            answer += ";" + model(gExtras[i]->model);
    for (const auto& [k, a] : gAnimators)
        answer += ";" + area_ops::animator(*a);
    answer += ";" + words(gHim->m70C, 3) + "," + hex(albw_f32_bits(gHim->m718)) + "," + hex(gHim->m6BF) + ";";
    blocks = lifeState();
    heaps.push_back(courseHeap());
    return true;
}

}  // namespace objtest
