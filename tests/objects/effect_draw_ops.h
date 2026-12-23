// Our side of startup_effect_draw.py's ops: the effects' drawing on made-up sets, emitters and pools.
#ifndef ALBW_TESTS_OBJECTS_EFFECT_DRAW_OPS_H
#define ALBW_TESTS_OBJECTS_EFFECT_DRAW_OPS_H

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/app/engine_singleton.h"
#include "game/common/object_0070b800.h"
#include "game/common/object_0070bb18.h"
#include "game/effect/effect_holder.h"
#include "game/effect/effect_system.h"
#include "game/graphics/gpu_memory.h"
#include "game/graphics/render_singleton.h"

namespace objtest {
namespace effect_draw_ops {

using namespace albw::effect;

inline std::string hx(uint32_t v) {
    char b[16];
    std::snprintf(b, sizeof b, "%x", v);
    return b;
}

inline std::string bytes(const void* from, size_t n) {
    static const char kDigits[] = "0123456789abcdef";
    const uint8_t* const p = static_cast<const uint8_t*>(from);
    std::string out;
    for (size_t i = 0; i < n; ++i) {
        out += kDigits[p[i] >> 4];
        out += kDigits[p[i] & 15];
    }
    return out;
}

inline uint32_t noise(uint32_t seed, uint32_t which, uint32_t i) { return seed * 0x01000193u + which * 0x00A511E9u + i * 0x9E3779B1u; }
inline void fill(float* to, uint32_t seed, uint32_t which, uint32_t from, uint32_t n) {
    for (uint32_t i = 0; i < n; ++i) {
        const uint32_t v = noise(seed, which, from + i);
        std::memcpy(to + i, &v, 4);
    }
}

inline std::string gLog;
inline std::set<uint32_t> gEnds;
inline uint32_t gSpent[2] = {~0u, 0};   // an emitter, and the set its step leaves with none alive
inline std::set<uint32_t> gMade;   // the sets the test has filled: the others' links are as the heap's memory was
inline const uint32_t* gOrigin = nullptr;
inline bool gStandIns = false;
inline EmitterData gData[16];
inline EmitterRate gRates[16];

inline EffectSystem& system() { return *EffectHolder::sInstance->system; }
inline uint32_t numberOf(const EmitterSlot* e) { return uint32_t(e - system().emitters); }

// A handler that notes each call instead of drawing.
struct Noted : EmitterHandler {
    char letter = '?';
    void step(EmitterSlot* e) override {
        gLog += std::string(";S") + letter + "," + hx(numberOf(e));
        if (gEnds.count(numberOf(e)))
            e->handler = nullptr;
        if (gSpent[0] == numberOf(e))
            system().slots288[gSpent[1]].liveEmitters = 0;
    }
    int32_t particleKind() override { return 0; }
    uint32_t* note(char what, uint32_t* at, EmitterSlot* e, bool held) {
        const uint32_t number = numberOf(e);
        gLog += std::string(";") + what + letter + "," + hx(number) + "," + hx(held) + "," + hx(uint32_t(at - gOrigin));
        for (uint32_t i = 0; i < number % 3 + 1; ++i)
            *at++ = (what == 'C' ? 0xC0u : 0xD0u) << 8 | number;
        return at;
    }
    uint32_t* draw(uint32_t* at, EmitterSlot* e, bool held) override { return note('D', at, e, held); }
    uint32_t* drawChildren(uint32_t* at, EmitterSlot* e, bool held) override { return note('C', at, e, held); }
};
inline Noted gNoted[3];

inline EmitterHandler* handler(uint32_t h) { return !h ? nullptr : gStandIns ? &gNoted[h - 1] : system().callbacks[h - 1]; }
inline std::string name(const Slot288* s) { return s ? hx(uint32_t(s - system().slots288)) : "-"; }

// The set-up leaves an emitter's slot as the heap's memory was, but for its handler and its record: 0xA5 in all the rest, so what
// is read before it is set reads the same wrong value every time.
inline void fillUnset(EmitterSlot& e) {
    uint8_t* const begin = reinterpret_cast<uint8_t*>(&e);
    uint8_t* const record = reinterpret_cast<uint8_t*>(&e.record);
    std::memset(begin, 0xA5, size_t(record - begin));
    std::memset(record + sizeof e.record, 0xA5, sizeof e - size_t(record - begin) - sizeof e.record);
}

inline std::string state() {
    const EffectSystem& s = system();
    std::string out = gLog;
    gLog.clear();
    char sep = '/';
    for (uint32_t v : {s.m460, s.m464, s.m468, s.m46C, s.m470, uint32_t(s.particlesTaken), s.m47C, s.m480, s.m488, s.m48C, s.m4E0,
                       uint32_t(s.emitterCount), uint32_t(s.m474)}) {
        out += sep + hx(v);
        sep = ',';
    }
    sep = '/';
    for (int g : {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 63}) {
        out += sep + name(s.drawn[g]) + "." + name(s.drawnLast[g]);
        sep = ',';
    }
    sep = '/';
    if (gMade.empty())
        out += sep;
    for (uint32_t i : gMade) {
        const Slot288& e = s.slots288[i];
        out += sep + name(e.next) + "." + name(e.prev) + "." + hx(uint32_t(e.liveEmitters));
        sep = ',';
    }
    return out;
}

template <class X>
void eye(const std::vector<std::string>& words, X x) {
    using namespace albw::display;
    RenderSingleton& r = *RenderSingleton::sInstance;
    StereoCameraSet& first = *r.stereoSets[0];
    const auto put = [&](float& to, size_t i) {
        const uint32_t v = x(2 + i);
        std::memcpy(&to, &v, 4);
    };
    Projection* p;
    r.drawnSet = &first;
    first.m2C8 = x(0) == 2 ? 3 : 0;
    if (x(0) == 0) {
        p = &r.frustum;
        r.drawnCamera = &first.cameras[0];
        float* const to[6] = {&r.frustum.nearZ, &r.frustum.farZ, &r.frustum.top, &r.frustum.bottom, &r.frustum.left, &r.frustum.right};
        for (size_t i = 0; i + 2 < words.size(); ++i)
            put(*to[i], i);
    } else if (x(0) == 1) {
        p = &first.perspective;
        r.drawnCamera = &first.lookAt;
        float* const to[2] = {&first.perspective.nearZ, &first.perspective.farZ};
        for (size_t i = 0; i + 2 < words.size(); ++i)
            put(*to[i], i);
    } else {
        p = &first.directProjection;
        r.drawnCamera = &first.direct;
        for (size_t i = 0; i + 2 < words.size(); ++i)
            put(first.directProjection.matrix[i], i);
    }
    r.drawnProjection = p;
    p->dirty = x(1) & 1;
    p->m05 = uint8_t(x(1) >> 1);
}

template <class X>
std::string play(X x) {
    using namespace albw;
    EffectHolder& h = *EffectHolder::sInstance;
    gpu::State& g = gpu::State::instance();
    const gpu::BlockNode& b = *g.current;
    if (EngineSingleton::sInstance)
        EngineSingleton::sInstance->m22 = uint8_t(x(2));
    h.bA0 = uint8_t(x(3));
    h.bA1 = uint8_t(x(4));
    EffectHolder::sHold = x(5);
    const uint32_t begin = g.cursor, records = b.recordCount;
    const uint8_t* const at = b.memory.data() + (begin - b.base);
    gOrigin = reinterpret_cast<const uint32_t*>(at);
    EffectHolder::draw(x(6) ? nullptr : &h, int(x(0)), x(1) != 0);
    if (EngineSingleton::sInstance)
        EngineSingleton::sInstance->m22 = 0;
    h.bA0 = h.bA1 = 0;
    EffectHolder::sHold = 0;
    std::string out = hx(g.cursor - begin) + "," + hx(b.used) + "," + hx(b.m14) + "," + hx(records) + "," + hx(b.recordCount) + state();
    out += "/" + bytes(at, g.cursor - begin + 0x40) + ":" + bytes(b.memory.data() + b.size + 28 * records, 28 * (b.recordCount - records)) + "/";
    for (const EffectPoolUse& use : h.uses)
        out += bytes(&use.flag, 1);
    for (const EffectPool& p : h.pools) {
        out += "/" + hx(uint32_t(p.used)) + "," + hx(uint32_t(p.words));
        for (int32_t i = 0; p.entries && p.used < 0x20 && i < p.used; ++i) {
            uint32_t depth;
            std::memcpy(&depth, &p.entries[i].depth, 4);
            out += "," + name(p.entries[i].set) + "." + hx(depth);
        }
    }
    const display::RenderSingleton& r = *display::RenderSingleton::sInstance;
    const display::Projection* const made[3] = {&r.frustum, &r.stereoSets[0]->perspective, &r.stereoSets[0]->directProjection};
    for (const display::Projection* p : made)
        out += "/" + bytes(&p->dirty, 1) + bytes(&p->m05, 1);
    return out;
}

template <class X>
bool op(const std::string& op, const std::vector<std::string>& words, X x, std::string& answer) {
    if (op.compare(0, 2, "fx") != 0)
        return false;
    if (op == "fxhold") {   // with no holder too
        EffectHolder::sHold = x(0);
        return true;
    }
    EffectHolder& h = *EffectHolder::sInstance;
    EffectSystem& s = system();
    using albw::display::RenderSingleton;
    if (op == "fxon") {
        gStandIns = true;
        for (int i = 0; i < 3; ++i)
            gNoted[i].letter = char('a' + i);
    } else if (op == "fxset") {
        gMade.insert(x(0));
        Slot288& e = s.slots288[x(0)];
        e.group = x(1);
        e.liveEmitters = int32_t(x(2));
        e.emitterCount = int32_t(x(3));
        e.generation = int32_t(x(4));
        e.held = int8_t(x(5));
        e.b283 = uint8_t(x(6));
        e.next = e.prev = nullptr;
        for (EmitterSlot*& p : e.emitters)
            p = nullptr;
    } else if (op == "fxlink") {
        const size_t n = words.size() - 1;
        const auto at = [&](size_t i) { return &s.slots288[x(1 + i)]; };
        s.drawn[x(0)] = n ? at(0) : nullptr;
        s.drawnLast[x(0)] = n ? at(n - 1) : nullptr;
        for (size_t i = 0; i < n; ++i) {
            at(i)->next = i + 1 < n ? at(i + 1) : nullptr;
            at(i)->prev = i ? at(i - 1) : nullptr;
        }
    } else if (op == "fxemit") {
        const uint32_t e = x(2);
        s.slots288[x(0)].emitters[x(1)] = e == 0xFF ? nullptr : &s.emitters[e];
        if (e != 0xFF) {
            EmitterSlot& to = s.emitters[e];
            fillUnset(to);
            gRates[e] = {0.0f, 0.0f, 0.0f, x(5)};
            gData[e] = EmitterData();
            gData[e].kind = int32_t(x(6));
            gData[e].childFlags = x(7);
            to.handler = handler(x(3));
            to.m20 = int32_t(x(4));
            to.rate = &gRates[e];
            to.data = &gData[e];
            to.countA = to.countB = 0;   // as 0x001130F4 makes one: no particles, and lists with neither end
            to.headA = to.headB = to.tailA = to.tailB = nullptr;
        }
    } else if (op == "fxcount") {
        EmitterHandler& to = *handler(x(0));
        to.m08 = x(1);
        to.m10 = x(2);
        to.m14 = x(3);
    } else if (op == "fxends") {
        gEnds.clear();
        for (size_t i = 0; i < words.size(); ++i)
            gEnds.insert(x(i));
    } else if (op == "fxspent") {
        gSpent[0] = x(0);
        gSpent[1] = x(1);
    } else if (op == "fxstencil") {
        albw::gpu::State& g = albw::gpu::State::instance();
        const uint32_t at = g.cursor;
        g.cursor = putStencilOff(at, x(0) != 0);
        answer = bytes(g.current->memory.data() + (at - g.current->base), g.cursor - at + 0x20);
    } else if (op == "fxlack") {
        if (x(1))
            s.emitters[x(0)].data = nullptr;
        else
            s.emitters[x(0)].rate = nullptr;
    } else if (op == "fxstate") {
        s.m460 = s.m464 = s.m468 = s.m46C = s.m470 = s.m47C = s.m480 = s.m488 = s.m48C = s.m4E0 = x(0);
        s.particlesTaken = int32_t(x(0));
    } else if (op == "fxdraw") {
        uint32_t* const to = static_cast<uint32_t*>(h.blocks[0]);
        std::memset(to, 0xCD, 0x100);
        gOrigin = to;
        const uint32_t* const end = s.drawSet(to, &s.slots288[x(0)], int32_t(x(1)));
        answer = hx(uint32_t(end - to)) + state() + "/" + bytes(to, 0x100);
    } else if (op == "fxunlink") {
        const std::string next = name(s.unlinkDrawn(&s.slots288[x(0)]));
        answer = next + state();
    } else if (op == "fxcall") {
        EmitterHandler& to = *handler(x(0));
        EmitterSlot* const e = &s.emitters[0];
        uint32_t* const at = static_cast<uint32_t*>(h.blocks[0]);
        if (x(1) == 8) {
            to.step(e);
            answer = hx(e->handler != nullptr) + "," + hx(uint32_t(e->m20)) + state();
        } else if (x(1) == 0xC) {
            answer = hx(uint32_t(to.particleKind()));
        } else {
            answer = hx(uint32_t((x(1) == 0x10 ? to.draw(at, e, x(2) != 0) : to.drawChildren(at, e, x(2) != 0)) - at));
        }
    } else if (op == "fxkill") {
        EmitterSlot& e = s.emitters[x(0)];
        Slot288& owner = s.slots288[x(1)];
        owner.liveEmitters = 1;
        owner.fades = 1;
        e.set = &owner;
        e.group = 0;
        e.fade = 0.0f;
        e.prev = e.next = nullptr;
        e.headA = e.headB = nullptr;
        e.record.heap = nullptr;
        s.emitterLists[0] = &e;
        s.emitterCount = 5;
        s.m474 = 5;
    } else if (op == "fxpool") {
        EffectPool& p = h.pools[x(0)];
        p.used = int32_t(x(1));
        p.words = int32_t(x(2));
        p.commands = words[3] == "-" ? nullptr : static_cast<uint32_t*>(h.blocks[0]) + x(3);
        for (size_t i = 4; i + 1 < words.size(); i += 2) {
            EffectEntry& e = p.entries[(i - 4) / 2];
            const uint32_t depth = x(i + 1);
            e.set = &s.slots288[x(i)];
            std::memcpy(&e.depth, &depth, 4);
        }
        for (int32_t i = int32_t(words.size() - 4) / 2; p.used < 0x20 && i < p.used; ++i)
            p.entries[i] = {};
    } else if (op == "fxfill") {
        albw::display::StereoCameraSet& first = *RenderSingleton::sInstance->stereoSets[0];
        albw::Object70B800& ui = *albw::Object70B800::sInstance;
        const uint32_t seed = x(0);
        fill(first.inverseView, seed, 0, 0, 12);
        fill(first.cameras[0].view, seed, 1, 0, 12);
        fill(first.lookAt.view, seed, 2, 0, 12);
        fill(first.direct.view, seed, 3, 0, 12);
        fill(ui.view143C, seed, 4, 0, 12);
        fill(ui.view146C, seed, 4, 12, 12);
        fill(ui.proj151C, seed, 5, 0, 16);
        for (uint32_t i = 0; i < 2; ++i) {
            fill(ui.eyes.view[i], seed, 6, 12 * i, 12);
            fill(ui.eyes.projection[i], seed, 7, 16 * i, 16);
        }
    } else if (op == "fxeye") {
        eye(words, x);
    } else if (op == "fxview") {
        albw::display::StereoCameraSet& first = *RenderSingleton::sInstance->stereoSets[0];
        float* const to[4] = {first.lookAt.view, first.direct.view, first.inverseView, first.inverseProjection};
        for (size_t i = 0; i + 1 < words.size(); ++i) {
            const uint32_t v = x(1 + i);
            std::memcpy(to[x(0)] + i, &v, 4);
        }
    } else if (op == "fxwrap") {
        EmitterSlot& e = s.emitters[0];
        std::vector<ParticleSlot> list((words.size() - 1) / 3);
        const uint32_t size = x(0);
        gData[0] = EmitterData();
        std::memcpy(&gData[0].size14, &size, 4);
        e.data = &gData[0];
        e.headA = list.data();
        for (size_t i = 0; i < list.size(); ++i) {
            for (size_t k = 0; k < 3; ++k) {
                const uint32_t v = x(1 + 3 * i + k);
                std::memcpy(&list[i].worldPosition[k], &v, 4);
            }
            list[i].next = i + 1 < list.size() ? &list[i + 1] : nullptr;
        }
        uint32_t commands[4] = {};
        answer = hx(uint32_t(s.slotWords[0]({&e, commands}) - commands));
        e.headA = nullptr;
        for (const ParticleSlot& p : list)
            for (size_t k = 0; k < 3; ++k)
                answer += (k ? "," : "/") + hx(albw_f32_bits(albw_f32_canon(p.worldPosition[k])));
    } else if (op == "fxfog") {
        uint8_t* const env = albw::Object70BB18::sInstance->buffers.envs;
        for (size_t i = 0; i < 5; ++i)
            env[i] = uint8_t(x(i));
        env[5] = 0xEE;
        env[6] = env[7] = 0;
        for (uint32_t i = 0; i < 132; ++i) {
            const uint32_t v = noise(x(5), 9, i);
            std::memcpy(env + 8 + 4 * i, &v, 4);
        }
    } else if (op == "fxuse") {
        h.uses[x(0)].flag = uint8_t(x(1));
    } else if (op == "fxfrom") {
        const albw::gpu::State& g = albw::gpu::State::instance();
        gOrigin = reinterpret_cast<const uint32_t*>(g.current->memory.data() + (g.cursor - g.current->base));
    } else if (op == "fxnone") {
        RenderSingleton* const r = RenderSingleton::sInstance;
        switch (x(0)) {
        case 0: RenderSingleton::sInstance = nullptr; break;
        case 1: r->stereoSets[0] = nullptr; break;
        case 2: r->drawnProjection = nullptr; break;
        case 3: r->drawnCamera = nullptr; break;
        case 4: albw::Object70B800::sInstance = nullptr; break;
        case 5: albw::Object70BB18::sInstance->buffers.envs = nullptr; break;
        case 6: albw::Object70BB18::sInstance = nullptr; break;
        case 7: albw::EngineSingleton::sInstance = nullptr; break;
        default: h.pools[3].entries = nullptr; break;
        }
    } else if (op == "fxplay") {
        answer = play(x);
    } else {
        return false;
    }
    return true;
}

}  // namespace effect_draw_ops
}  // namespace objtest

#endif
