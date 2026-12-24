// Our side of link_door_read.py's operation, run from startup_cli.cpp.
#include "link_door_ops.h"

#include <cstdlib>
#include <sstream>

#include "render_ops.h"   // frame_draw_ops.h needs it before
#include "anim_ops.h"
#include "course_ops.h"
#include "game/app/resource_root.h"
#include "game/app/streetpass.h"
#include "game/common/object_00709df8.h"
#include "game/common/object_0070bb18.h"
#include "game/common/actors.h"
#include "game/common/fader_set.h"
#include "game/common/stage_lookups.h"
#include "game/common/stage_object.h"
#include "game/common/world_objects.h"
#include "game/graphics/asset_singleton.h"
#include "game/graphics/model_animator.h"
#include "game/graphics/model_instance.h"
#include "game/player/effect_slots.h"
#include "game/player/link_walk.h"
#include "game/player/player.h"
#include "game/player/player_host.h"
#include "game/player/player_model.h"
#include "game/player/player_states.h"
#include "game/player/state_machine.h"
#include "game/sound/sound_parts.h"
#include "game/sound/sound_system.h"
#include "link_made_ops.h"
#include "made_player.h"
#include "quiet_actor.h"

namespace objtest {

namespace {

using namespace albw::player;
using cull_ops::toFloat;
using cull_ops::words;
using h_ops::hx;

std::string gAsked;
int32_t gLine = 0;
Bare<albw::StreetPassPlay> gPlay;
Bare<albw::StreetPassPlay5B0> gBattle;
Bare<albw::StreetPassMarks> gMarks;

Player& him() { return *linkMade(); }
uint32_t a3(const void* p) { return p ? sead::Heap::address3dsOf(p) : 0; }
void ask(const std::string& what) { gAsked += (gAsked.empty() ? "" : " ") + what; }

// What a kind of state that is ported asks as it begins and as it ends, of what the test has not got: nothing is there.
struct DoorHost final : GameHost {
    Object70B728 events;
    Bare<albw::Object70BB18> noLights;
    albw::Object70BB18* lights = &noLights.clear();
    Object70C8E0 stage;
    ActorListEnds nobody;
    Object70B728* object70B728() override { return &events; }
    albw::Object70BB18* object70BB18() override { return lights; }
    Object70C8E0* object70C8E0() override { return &stage; }
    ActorListEnds* actorListEnds() override { return &nobody; }
    const void* call5841A8(uint32_t, const void* from) override { return from; }
    bool call581B9C() override { return albw::Object0070C8E0::sInstance && GameHost::call581B9C(); }
    FoundActor* actorById(uint32_t) override { return nullptr; }
    // The sound system: his states only give it on, and gameHost's calls take the one there is.
    SoundObject711F50* object711F50() override { return reinterpret_cast<SoundObject711F50*>(albw::sound::SoundSystem::sInstance); }
    void call4CDB2C(Object70B728*, void*) override {}
    void call2E1B70(StageHandle* handle) override {
        if (handle->m0)
            std::abort();
    }
    void call2919DC(StateMachine* machine) override { machine->m84 = 0; }
    void call28D7A4(albw::LinkModel::Motion* motion, float speed) override { motion->animator->plays0.ptr->m10 = speed; }
    void setLookAt(albw::LinkModel* model, bool on, const float* at, float pull, float keep) override { model->lookAt(on, at, pull, keep); }
    void call2D3110(void* painting, int32_t v) override { ask("2d3110," + hx(painting == him().m604->m28) + "," + hx(uint32_t(v))); }
    void call1DE378(Player*, const float* at, uint32_t way) override { ask("1de378," + words(at, 3) + "," + hx(way)); }
};
DoorHost& host() {
    static DoorHost one;
    return one;
}

// The kinds that are not ported: what each is told as it begins and ends.
struct Told final : StandInLog {
    void built(uint32_t) override {}
    void left(uint32_t at) override { ask(hx(at)); }
    void entered(uint32_t at, const StateChange& change) override {
        ask(hx(at) + "," + hx(uint16_t(change.from)) + "," + hx(uint16_t(change.to)) + "," + hx(change.fromKind) + "," + hx(change.toKind));
    }
    void framed(uint32_t at, int16_t, uint32_t) override { albw::notPorted(at); }
    void hit(uint32_t at) override { albw::notPorted(at); }
};

int32_t line(const LineQuery& q, int32_t layers) {
    ask("4a8030," + hx(q.place != nullptr) + "," + hx(q.listener != nullptr) + "," + hx(q.m08) + "," + hx(q.number) + "," + hx(q.m10) + "," + hx(q.mask) + "," + hx(q.m18) + "," + words(q.to, 3) + "," +
        words(q.from, 3) + "," + words(&q.m24, 1) + "," + hx(q.gathered) + "," + hx(q.m29) + "," + hx(uint32_t(layers)));
    return gLine;
}

void step(StateMachine& machine, HitReceiver* hits, uint32_t busy) {
    ask("2927a0," + hx(a3(&machine)) + "," + hx(a3(hits)) + "," + hx(busy) + "," + hx(uint16_t(machine.slot ? machine.action().request : 0)));
}

// One of his things that only says how shadows are made while its models are.
struct Spy final : EffectSlot {
    using EffectSlot::EffectSlot;
    void create(EffectSlotHost&) override { ask("mode" + hx(uint32_t(albw::display::ModelInstance::sShadowMode))); }
};

// Every number of his that is only kept, in link_door_read.py's order.
struct Junk {
    uint32_t x;
    uint32_t next() { return x = x * 1664525u + 1013904223u; }
    template <class... T>
    void operator()(T&... at) { (one(at), ...); }
    void one(uint8_t& at) { at = uint8_t(next() >> 24); }
    void one(uint32_t& at) { at = next(); }
    void one(int32_t& at) { at = int32_t(next()); }
    void one(float& at) { at = float(next() >> 16 & 0x3FFF) / 256.0f - 32.0f; }
    template <class T, size_t N>
    void one(T (&at)[N]) {
        for (T& v : at)
            one(v);
    }
};

void junk(uint32_t seed) {
    Player& p = him();
    StateMachine& m = *p.m614;
    albw::LinkModel& b = *p.model;
    Junk j{seed};
    j(p.m368, p.m3D0, p.m3DC, p.m3E8, p.m59C, p.m5AC.m00, p.m5AC.m08, p.m5AC.m14, p.m5AC.m18, p.m5AC.m24, p.m5AC.m30, p.m5AC.m3C, p.m620);
    j(p.m6B9, p.m6BA, p.m6BB, p.m6BC, p.m6BD, p.m6BF, p.m6C0, p.m6C2, p.m6C3, p.m6C4, p.m6C5, p.m6C6, p.m6C7, p.m6CC, p.m6D0, p.splash.id, p.m70C, p.m718, p.m71C, p.m720, p.m724);
    j(p.m5F4->m3BA4, p.m5F4->m3BA8);
    j(p.m5F8->m10, p.m5F8->m14, p.m5F8->m18, p.m5F8->m1C, p.m5F8->m20, p.m5F8->m24, p.m5F8->m28, p.m5F8->m30, p.m5F8->m38, p.m5F8->m39);
    j(p.m5FC->m18, p.m5FC->m1C, p.m5FC->m20, p.m5FC->m24, p.m5FC->m28, p.m5FC->m2C, p.m5FC->m30, p.m5FC->m34);
    j(p.m618->place, p.m618->m20, p.m618->m2C, p.m618->m2D, p.m618->m30);
    j(m.m20, m.m24, m.m28, m.m2C, m.m30, m.m34, m.m38, m.m3C, m.frames, m.m5C, m.m7E, m.m7F, m.m80, m.m84, m.m88, m.m8C, m.m9C, m.mA0, m.mA4, m.mA8, m.mAC, m.mB0, m.mB4, m.mB8, m.mBC, m.m160, m.m161,
      m.m170);
    j(b.mAC, b.mC8, b.mC9, b.mCA, b.mCB, b.mCD, b.mD0, b.mE8, b.m11C, b.upper.m06, b.upper.animator->m88, b.upper.animator->m8C, b.lower.m06, b.lower.animator->m88, b.lower.animator->m8C);
}

void set(const std::string& name, uint32_t v) {
    Player& p = him();
    StateMachine& m = *p.m614;
    const std::pair<const char*, uint8_t*> bytes[] = {{"left", &p.m598}, {"most", &p.m599}, {"down", &p.m6C8}, {"safe", &p.m6C1}, {"again", &p.m6BE}, {"m7c", &m.m7C}, {"m164", &m.m164}, {"b0", &m.mB0},
                                                      {"bc", &m.mBC[0]}, {"be", &m.mBC[2]}, {"bf", &m.mBC[3]}, {"c8", &m.mBC[0xC]}, {"kind", &p.m604->ground.kind}, {"m38", &p.m5F8->m38}};
    for (const auto& [n, at] : bytes)
        if (name == n) {
            *at = uint8_t(v);
            return;
        }
    const std::pair<const char*, uint32_t*> numbers[] = {{"m168", &m.m168}, {"flags", &p.m604->ground.m04}, {"a4", &m.mA4}, {"a8", &m.mA8}};
    for (const auto& [n, at] : numbers)
        if (name == n) {
            *at = v;
            return;
        }
    const std::pair<const char*, float*> floats[] = {{"gauge", &p.m5F8->m10}, {"near", &m.m9C}, {"speed", &m.mA0}, {"ac", &m.mAC}, {"b4", &m.mB4}, {"b8", &m.mB8},
                                                     {"goodx", &p.m604->good.at[0]}, {"goody", &p.m604->good.at[1]}, {"goodz", &p.m604->good.at[2]}};
    for (const auto& [n, at] : floats)
        if (name == n) {
            *at = toFloat(v);
            return;
        }
    if (name == "d4") m.mD4 = v ? &p : nullptr;
    else if (name == "m89") std::get<StageAction>(*m.slot).m89 = uint8_t(v);
    else if (name == "e4") std::get<StageAction>(*m.slot).mE4 = uint8_t(v);
    else if (name == "d6") std::get<StandInAction<1>>(*m.slot).mD6 = uint8_t(v);
    else if (name == "d7") std::get<StandInAction<1>>(*m.slot).mD7 = uint8_t(v);
    else std::abort();
}

void gone(const std::string& what, uint32_t k) {
    Player& p = him();
    if (what == "links") albw::Object00711010::sInstance = nullptr;
    else if (what == "him") albw::Object00711010::sInstance->m14 = nullptr;
    else if (what == "place") albw::Object00709DF8::sInstance = nullptr;
    else if (what == "root") albw::ResourceRoot::sInstance = nullptr;
    else if (what == "events") albw::Object0070B728::sInstance = nullptr;
    else if (what == "holder") albw::display::PostEffectHolder::sInstance = nullptr;
    else if (what == "sound") albw::sound::SoundSystem::sInstance = nullptr;
    else if (what == "listener") albw::sound::SoundSystem::sInstance->player = nullptr;
    else if (what == "contacts") p.m5F4 = nullptr;
    else if (what == "gauge") p.m5F8 = nullptr;
    else if (what == "buttons") p.m5FC = nullptr;
    else if (what == "model") p.model = p.m614->model = nullptr;
    else if (what == "instance") p.model->instance = nullptr;
    else if (what == "stands") p.m604 = p.m614->m1C = nullptr;
    else if (what == "hits") p.m608 = nullptr;
    else if (what == "machine") p.m614 = nullptr;
    else if (what == "camera") p.m618 = nullptr;
    else if (what == "covers") albw::FaderSet::sInstance = nullptr;
    else if (what == "looker") p.m618->part = nullptr;
    else if (what == "action") p.m614->slot = nullptr;
    else if (what == "slot") p.m630[k] = nullptr;
    else if (what == "button") p.m694[k].player = nullptr;
    else std::abort();
}

// What he holds, for a scene that has him let go of it: what it was given.
struct Held final : QuietActor<albw::Actor007260D0> {
    int32_t letGo(uint32_t by_, const float v[3]) override {
        by = by_;
        speed = words(v, 3);
        return answer;
    }
    uint32_t by = 0;
    std::string speed = "-";
    int32_t answer = 0;
};

// What a scene asks of him (player_scene.cpp), by itself. Whether the answer is all there is to compare.
bool scene(const std::string& verb, const std::vector<std::string>& w, std::string& answer, bool& whole) {
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    Player& p = him();
    whole = true;
    if (verb == "go") {
        if (RequestParams* const to = requestState(p.m614->action(), x(0)))
            for (size_t i = 1; i < w.size(); ++i)
                to->put32(int(4 * (i - 1)), x(i));
        answer = hx(uint32_t(p.m614->changeState()));
    } else if (verb == "hide") {
        p.hideForScene(gameSlotHost(), x(0) != 0);
    } else if (verb == "lit") {
        p.setLit(x(0) != 0);
    } else if (verb == "lit1") {
        p.m630[x(0)]->setLit(x(1) != 0);
    } else if (verb == "plain") {
        p.plainColor(gameSlotHost(), int32_t(x(0)));
    } else {
        whole = false;
        if (verb == "covers") {
            static Bare<albw::FaderSet> covers;
            albw::FaderSet::sInstance = &covers.clear();
            new (&covers->list) sead::ListImpl;
        } else if (verb == "bare") {
            static Bare<albw::display::BchStateSet> none;
            EffectSlot& thing = *p.m630[x(0)];
            if (w.size() > 1) {
                none.clear().count = x(1);
                thing.set->states = &none.get();
            } else {
                thing.set = nullptr;
            }
        } else if (verb == "word") {
            p.m630[x(0)]->words[x(1)] = x(2);
        } else if (verb == "let") {
            auto& held = *::new Held;
            auto& other = *::new QuietActor<>;
            auto& actors = *::new albw::Object00706E20;
            albw::Actor* table[8] = {};
            albw::Actor& there = x(1) == 2 ? other : static_cast<albw::Actor&>(held);
            there.m2CC = x(0);
            there.m2D7 = x(1) == 3;
            there.m2E0 = x(8);
            held.answer = int32_t(x(2));
            held.m4F1 = uint8_t(x(7));
            table[x(0) >> 22 & 7] = x(1) ? &there : nullptr;
            actors.slotCount = 8;
            actors.begin = table;
            actors.end = table + 8;
            p.m620 = x(0);
            const float v[3] = {toFloat(x(3)), toFloat(x(4)), toFloat(x(5))};
            albw::Object00706E20* const kept = albw::Object00706E20::sInstance;
            albw::Object00706E20::sInstance = &actors;
            const int32_t went = p.letGo(v, int32_t(x(6)));
            albw::Object00706E20::sInstance = kept;
            answer = hx(uint32_t(went)) + "," + hx(p.m620) + "," + hx(there.m2E0) + "," + hx(held.by) + "," + held.speed;
        } else if (verb == "say") {
            const bool began = albw::sound::SoundSystem::playAtLink(w.at(0) == "-" ? nullptr : albw::sound::SoundSystem::sInstance, sead::SafeString(w.at(0).c_str()), nullptr);
            answer = hx(began) + "," + hx(p.sound3F0 != nullptr) + "," + hx(p.sound3F4 != nullptr);
        } else if (verb == "allow") {
            albw::sound::SoundSystem* const s = albw::sound::SoundSystem::sInstance;
            if (s && s->ring40)
                s->ring40->m84 = s->ring40->m85 = s->ring40->m86 = 0;
            for (int32_t i = 0; s && s->pool38 && i < s->pool38->entries.size(); ++i) {
                albw::sound::Entry109994& e = *s->pool38->entries.at(i);
                e.m49 = e.m4A = 0;
                e.m4B = 1;
            }
            albw::sound::SoundSystem::allowSounds(s);
            const auto byte = [&answer](uint8_t v) { answer += (v < 16 ? "0" : "") + hx(v); };
            answer.clear();
            for (uint8_t v : {s->ring40->m84, s->ring40->m85, s->ring40->m86})
                byte(v);
            answer += ";";
            for (int32_t i = 0; i < s->pool38->entries.size(); ++i)
                for (uint8_t v : {s->pool38->entries.at(i)->m49, s->pool38->entries.at(i)->m4A, s->pool38->entries.at(i)->m4B})
                    byte(v);
        } else if (verb == "rate") {
            const float v = rateOf(w.at(0) == "u" ? p.model->upper : p.model->lower);
            answer = words(&v, 1);
        } else if (verb == "rails") {
            static Bare<albw::StageObject> stage;
            static albw::Rail* list[5] = {};
            albw::StageRails& rails = *new (&stage.clear().rails) albw::StageRails;
            if (x(0) == 2) {
                rails.ptrNum = rails.ptrNumMax = 5;
                rails.ptrs = reinterpret_cast<void**>(list);
            }
            auto& map = *::new albw::Object0070C8E0;
            map.stage = x(0) ? &stage.get() : nullptr;
            const bool has = albw::hasRails(x(0) == 3 ? nullptr : &map);
            answer = hx(has) + (has ? "," + hx(uint32_t(albw::railsOf(&map).ptrNum)) : "");
        } else {
            return false;
        }
    }
    return true;
}

}  // namespace

bool linkDoorOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(text);
    std::string op, verb;
    in >> op;
    if (op != "lz")
        return false;
    in >> verb;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    const sead::ScopedCurrentHeapSetter current(courseHeap());
    gAsked.clear();
    answer = "-";
    const auto whole = [&] {
        const albw::display::PostEffectHolder* const holder = albw::display::PostEffectHolder::sInstance;
        const albw::Object0070B728* const events = albw::Object0070B728::sInstance;
        answer += ";" + gAsked + ";" + hx(holder ? holder->m5C : 0) + "," + hx(gBattle->m34) + "," + hx(gMarks->m24[0]) + "," + hx(gMarks->m24[1]) + "," + hx(albw::display::ModelInstance::sShadowMode) +
                  "," + hx(events ? events->flags[0] : 0);
        linkMadeState(blocks, heaps);
    };
    if (verb == "on") {
        gPlayerParts.host = &host();
        return true;
    }
    if (verb == "library")
        return true;
    if (verb == "ready") {   // once he is made: the calls that are answered
        static Told told;
        g_standInLog = &told;
        gPlayerParts.stepMachine = step;
        gPlayerParts.line = line;
        gLine = 0;
        gPlay.clear();
        gBattle.clear();
        gMarks.clear();
        host().stage = {};
        if (albw::Object70BB18::sInstance)
            host().lights = albw::Object70BB18::sInstance;
        albw::StreetPassMgr::sPlay = nullptr;
        return true;
    }
    Player& p = him();
    StateMachine* const m = p.m614;
    if (verb == "set") {
        for (size_t i = 0; i + 1 < w.size(); i += 2)
            set(w[i], x(i + 1));
    } else if (verb == "junk") {
        junk(x(0));
    } else if (verb == "was") {
        m->current = int16_t(x(0));
        new (m->slot) ActionSlot;   // the one there goes without a word
        m->buildAction(m->current < 0 ? 0 : kStates[m->current].kind);
        if (auto* const scene = std::get_if<SceneAction>(m->slot))
            for (int i = 0; i < 3; ++i)
                scene->m100[i] = float(i + 1);
    } else if (verb == "world") {
        albw::Room& room = albw::Object00709DF8::sInstance->room;
        room.kind = int8_t(x(0));
        room.number = int32_t(x(1));
        room.m08 = int16_t(x(2));
    } else if (verb == "flag") {
        albw::Object0070B728::sInstance->setFlag(x(0), x(1) != 0);
    } else if (verb == "stage") {
        for (size_t i = 0; i < 3; ++i)
            host().stage.m10[i] = toFloat(x(i));
        host().stage.m28 = x(3);
    } else if (verb == "line") {
        gLine = int32_t(x(0));
    } else if (verb == "street") {
        albw::StreetPassMgr::sPlay = x(0) ? &gPlay.get() : nullptr;
        gPlay->m5B0 = x(0) > 1 ? &gBattle.get() : nullptr;
        gBattle->m7C = x(0) > 2 ? &gMarks.get() : nullptr;
    } else if (verb == "root") {
        albw::ResourceRoot::sInstance->m1950.heap = x(0) ? courseHeap() : nullptr;
    } else if (verb == "gone") {
        gone(w.at(0), w.size() > 1 ? x(1) : 0);
    } else if (verb == "door") {
        const float place[3] = {toFloat(x(0)), toFloat(x(1)), toFloat(x(2))};
        albw::Object00711010::putLink(albw::Object00711010::sInstance, place, x(3));
        whole();
    } else if (verb == "making") {
        static Spy spy(p.m630[1]->owner);
        spy.set = p.m630[1]->set;
        p.m630[1] = &spy;
        p.putAtDoor(p.m3D0, 0);
        answer = gAsked;
    } else if (verb == "arrive") {
        m->arrive();
        whole();
    } else if (verb == "hearts") {
        answer = hx(p.giveHearts(int32_t(x(0))));
        whole();
    } else if (verb == "add") {
        p.addHearts(int32_t(x(0)));
        answer = hx(p.m598);
    } else if (verb == "shine") {
        m->stepShine();
        whole();
    } else if (verb == "glint") {
        m->stepShine();
        const auto bits = [](float v) { return words(&v, 1); };
        answer = bits(m->m9C) + "," + bits(m->mA0) + "," + hx(m->mA4) + "," + hx(m->mA8) + "," + bits(m->mAC) + "," + hx(m->mB0) + "," + bits(m->mB4) + "," + bits(m->mB8) + ";" + gAsked + ";" + hx(p.m5F8->m39) +
                 "," + hx(p.sound3F4 != nullptr);
    } else if (verb == "pose") {
        if (auto* const held = std::get_if<StandInAction<1>>(m->slot))
            for (int i = 0; i < 12; ++i)
                held->mA4[i] = 0.5f * float(i) - 2.0f + float(m->current);
        m->poseAction();
        answer = words(p.model->instance->matrix80, 12) + "," + words(p.model->instance->scale, 3);
        whole();
    } else if (verb == "looks") {
        float out[3] = {};
        answer = hx(m->lookedAt(out)) + "," + words(out, 3);
    } else if (verb == "camera") {
        p.m618->enter();
        whole();
    } else if (verb == "under") {
        const float at[3] = {toFloat(x(0)), toFloat(x(1)), toFloat(x(2))};
        answer = hx(p.nothingUnder(at, toFloat(x(3)), x(4) != 0)) + ";" + gAsked;
    } else if (verb == "rs") {
        answer = hx(Player::inRsPlace());
    } else if (verb == "level") {
        answer = hx(uint32_t(p.part40C.levelOf(int8_t(x(0)))));
    } else if (verb == "button") {
        p.m694[x(0)].m05 = int8_t(x(1));
        p.m694[x(0)].check();
        whole();
    } else if (verb == "lost") {
        albw::StreetPassPlay::heartsLost(static_cast<albw::StreetPassPlay*>(albw::StreetPassMgr::sPlay), uint16_t(x(0)));
        whole();
    } else if (verb == "mark") {
        gBattle->mark(x(0));
        whole();
    } else if (verb == "long") {
        p.m5F8->setLong(x(0) != 0);
        whole();
    } else {
        bool all = false;
        if (!scene(verb, w, answer, all))
            std::abort();
        if (all)
            whole();
    }
    return true;
}

}  // namespace objtest
