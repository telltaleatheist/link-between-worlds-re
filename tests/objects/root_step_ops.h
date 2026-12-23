// Our side of startup_root_step.py's ops: the root task's step each frame.
#ifndef ALBW_TESTS_OBJECTS_ROOT_STEP_OPS_H
#define ALBW_TESTS_OBJECTS_ROOT_STEP_OPS_H

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "first_ops.h"
#include "game/app/game_threads.h"
#include "game/common/layout_holder.h"
#include "game/common/object_0070b800.h"
#include "game/common/world_objects.h"
#include "game/sead/task_scene.h"
#include "game/sound/audio_mgr.h"
#include "game/sound/music_machines.h"
#include "game/sound/sound_effects.h"
#include "game/sound/sound_parts.h"
#include "game/sound/sound_system.h"
#include "renew.h"

namespace objtest {
namespace root_step_ops {

namespace snd = albw::sound;
using h_ops::hx;

inline uint32_t bitsOf(float v) { return albw_f32_bits(v); }

inline std::string soundState() {
    const snd::SoundSystem* s = snd::SoundSystem::sInstance;
    if (!s)
        return "-";
    std::string out = hx(s->m5C[1]) + "," + hx(s->m78[9]);
    if (s->part24)
        out += ";p" + hx(s->part24->m148);
    if (s->pool3C) {
        out += ";t" + hx(s->pool3C->m34);
        for (sead::ListNode* n = s->pool3C->list24.front(); n != s->pool3C->list24.end(); n = n->next)
            out += "," + hx(snd::Entry109A64::entryOf(n)->m10C);
    }
    const snd::EffectHolder* holders[] = {s->machine1->reverb, s->machine1->delay};
    if (s->part30 && s->part30->buses) {
        for (int i = 0; i < 2; ++i) {
            const snd::EffectBus* bus = s->part30->buses[i];
            if (!bus)
                continue;
            out += ";b" + hx(bus->m3C);
            for (const sead::OffsetList* l : {&bus->waiting, &bus->running, &bus->leaving}) {
                out += "," + hx(uint32_t(l->count)) + ":";
                for (const sead::ListNode* n = l->front(); n != l->end() && n; n = n->next)
                    out += n == &holders[0]->node ? "0" : "1";
            }
        }
    }
    out += ";";
    for (const snd::EffectHolder* h : holders)
        out += hx(h && h->buffer);
    if (const snd::Part1064F8* p = s->part34) {
        out += ";d" + hx(p->mA0);
        if (p->part18)
            out += hx(p->part18->m48);
        if (const snd::Params10C5EC* q = p->params)
            for (uint32_t v : {bitsOf(q->m48), bitsOf(q->m4C), bitsOf(q->m50), q->m54, bitsOf(q->m58), bitsOf(q->m5C)})
                out += "," + hx(v);
    }
    return out;
}

inline std::string raceState() {
    const albw::Object0070D858* r = albw::Object0070D858::sInstance;
    if (!r)
        return "-";
    const uint64_t whole = uint64_t(r->m2C0);
    std::string out = hx(r->m70);
    for (uint32_t v : {uint32_t(whole), uint32_t(whole >> 32), uint32_t(r->m2D4), r->m2C8, r->m2B4, r->m2D8, uint32_t(r->m2DC)})
        out += "," + hx(v);
    return out;
}

inline std::string state() {
    const albw::EngineSingleton* e = albw::EngineSingleton::sInstance;
    return (e ? hx(e->m10) : std::string("-")) + "|" + soundState() + "|" + raceState();
}

// What a race runs as it ends, noted.
struct RaceEnd : sead::IDelegate1<int32_t> {
    void invoke(int32_t how) override { calls->push_back("race:" + hx(which) + "," + hx(uint32_t(how))); }
    uint32_t which = 0;
    std::vector<std::string>* calls = nullptr;
};

inline bool nullOut(const std::string& what) {
    snd::SoundSystem* s = snd::SoundSystem::sInstance;
    if (what == "engine") albw::EngineSingleton::sInstance = nullptr;
    else if (what == "sound") snd::SoundSystem::sInstance = nullptr;
    else if (what == "save") albw::SaveData::sInstance = nullptr;
    else if (what == "input") albw::GameInput::sInstance = nullptr;
    else if (what == "small") albw::Singleton00712588::sInstance = nullptr;
    else if (what == "screens") albw::Object70B800::sInstance = nullptr;
    else if (what == "link") albw::Object0070FB60::sInstance = nullptr;
    else if (what == "race") albw::Object0070D858::sInstance = nullptr;
    else if (what == "thread") albw::EngineSingleton::sInstance->save = nullptr;
    else if (what == "home") albw::Object70B800::sInstance->m1844 = nullptr;
    else if (what == "players") s->part24->players = nullptr;
    else if (what == "handle") snd::Entry109A64::entryOf(s->pool3C->list24.front())->handle = nullptr;
    else if (what == "buses") s->part30->buses = nullptr;
    else if (what == "bus0" || what == "bus1") s->part30->buses[what[3] - '0'] = nullptr;
    else if (what == "owner0") s->part30->buses[0]->owner = nullptr;
    else if (what == "frame0") s->part30->buses[0]->owner->framework = nullptr;
    else if (what == "engine3d") s->part34->part18 = nullptr;
    else if (what == "listener") s->part34->params = nullptr;
    else if (what == "first") s->part34->floats1C = nullptr;
    else if (what == "second") s->part34->floats20 = nullptr;
    else return false;
    return true;
}

template <class X>
bool op(const std::string& op, const std::vector<std::string>& words, X&& x, sead::Heap* heap, sead::TaskMgr* tm,
        std::vector<std::string>& calls, std::string& answer) {
    snd::SoundSystem* s = snd::SoundSystem::sInstance;
    if (op == "rkput") {
        const std::string& what = words.at(0);
        const uint32_t v = x(1);
        if (what == "trig") albw::GameInput::sInstance->wrapper(3)->base.padTrig = v;
        else if (what == "s10") albw::Singleton00712588::sInstance->m10 = v;
        else if (what == "e25") albw::EngineSingleton::sInstance->m25 = uint8_t(v);
        else if (what == "busy") albw::EngineSingleton::sInstance->save->state = v;
        else if (what == "home") {
            albw::Object70B800::sInstance->m1844->state = int8_t(v);
            albw::Object70B800::sInstance->m1844->next = int8_t(x(2));
        } else if (what == "pool") s->pool3C->m34 = uint8_t(v);
        else if (what == "players") s->part24->playerCount = v;
        else if (what == "buses") s->part30->busCount = int32_t(v);
        else if (what == "count") {
            sead::ListImpl* const lists[] = {&s->pool3C->list24, &s->pool38->list24,
                                             v == 2 ? &snd::Entry109994::objectOf(s->pool38->list24.front())->list28 : nullptr,
                                             &s->machine2->lists[0]};
            lists[v]->count = int32_t(x(2));
        } else return false;
        return true;
    }
    if (op == "rknull") {
        if (!nullOut(words.at(0))) {
            std::fprintf(stderr, "root_step_ops: nothing called %s\n", words.at(0).c_str());
            std::exit(2);
        }
        return true;
    }
    if (op == "rkrace") {
        static albw::Object0070D858 race;
        static RaceEnd ends[9];
        renew(race);
        race.m2DC = 0;
        race.m70 = uint8_t(x(0));
        race.m2C0 = int64_t(uint64_t(x(2)) << 32 | x(1));
        race.m2C8 = x(3);
        race.m2B4 = 6;
        for (uint32_t i = 0; x(4) && i < 9; ++i) {
            ends[i].which = i;
            ends[i].calls = &calls;
            race.ends[i] = &ends[i];
        }
        albw::Object0070D858::sInstance = &race;
        return true;
    }
    if (op == "rkstep") {
        if (x(0) == 1) {
            s->step();
            answer = state();
            return true;
        }
        sead::ScopedCurrentHeapSetter during(heap);
        first_ops::gStopState = tm;
        if (x(0) == 2)
            h_ops::gRoots.at(0)->slot58();
        else
            albw::EngineSingleton::sInstance->step();
        first_ops::gStopState = nullptr;
        answer = state() + "|" + first_ops::state(tm);
        return true;
    }
    if (op == "rkrend") {
        albw::Object0070D858::sInstance->end(int32_t(x(0)));
        answer = state();
        return true;
    }
    if (op == "rkmove") {
        snd::EffectBus* bus = s->part30->buses[0];
        snd::EffectBus::moveHolders(bus->waiting, bus->running, x(0) != 0);
        answer = state();
        return true;
    }
    return false;
}

}  // namespace root_step_ops
}  // namespace objtest

#endif
