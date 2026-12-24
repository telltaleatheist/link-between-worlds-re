// Our side of startup_effect_lit.py's ops: effects and the light.
#ifndef ALBW_TESTS_OBJECTS_EFFECT_LIT_OPS_H
#define ALBW_TESTS_OBJECTS_EFFECT_LIT_OPS_H

#include <set>
#include <string>
#include <vector>

#include "effect_entry_ops.h"
#include "game/common/object_0070bb18.h"
#include "game/effect/effect_lit.h"
#include "game/graphics/render_singleton.h"

namespace objtest {
namespace effect_lit_ops {

using namespace albw;
using effect_start_ops::hx;

inline std::string floats(const float* v, int n) {
    std::string out;
    for (int i = 0; i < n; ++i)
        out += (i ? "," : "") + hx(v[i] != v[i] ? 0x7FC00000 : albw_f32_bits(v[i]));
    return out;
}

inline Object70A500* gRing = nullptr;

inline std::string state() {
    std::string out = hx(uint32_t(gRing->first)) + "," + hx(uint32_t(gRing->count));
    for (int32_t i = 0; i < gRing->count; ++i) {
        const Object70A500::Slot& s = gRing->buffer[(gRing->first + i) % 0x18];
        out += std::string(" ") + (s.effects == effect_entry_ops::pool().entries[0].link->effects ? "o" : "?") + "," + effect_start_ops::nameOf(s.set) + "," +
               floats(s.color, 4);
    }
    return out + " | " + effect_entry_ops::state();
}

template <class X> bool op(const std::string& op, const std::vector<std::string>& w, X x, std::string& answer) {
    static const std::set<std::string> kOps = {"flreal", "flword", "flset", "flemit", "flpart", "flcolor", "flalive", "fllit", "flagain", "flring", "flstep", "flview", "flglobal", "fldark", "flnumber", "flnone"};
    if (!kOps.count(op))
        return false;
    if (!gRing)
        gRing = Object70A500::sInstance;
    std::string out = "-";
    const auto real = [&](size_t i) { return albw_f32_from_bits(x(i)); };
    const auto set = [&]() -> effect::Slot288& { return *effect_entry_ops::pool().entries[x(0)].set; };
    const auto lit = [&] { return floats(set().color, 3) + "," + floats(&set().alpha, 1); };
    const auto word = [](auto& to, uint32_t v) { std::memcpy(&to, &v, 4); };
    if (op == "flreal") {
        gEffectLinkParts.colored = effect::lightStarted;
        gEffectLinkParts.stepped = effect::giveLight;
    } else if (op == "flword") {
        set().system->resources[size_t(set().resource)]->sets[set().record].m0C = x(1);
        answer = "-";
        return true;
    } else if (op == "flset") {
        const uint32_t off = x(1);
        effect::Slot288& s = set();
        if (off == 4)
            s.liveEmitters = int32_t(x(2));
        else if (off == 8)
            s.emitterCount = int32_t(x(2));
        else if (off == 0x198)
            s.group = x(2);
        else if (off < 0x1CC)
            word(s.matrixScaled[(off - 0x19C) / 4], x(2));
        else if (off < 0x238)
            word(s.color[(off - 0x22C) / 4], x(2));
        else
            word(s.alpha, x(2));
        answer = "-";
        return true;
    } else if (op == "flemit" || op == "flpart" || op == "flcolor") {
        effect::EmitterSlot& e = *set().emitters[x(1)];
        effect::ParticleSlot* const p = e.headA;
        if (op == "flcolor") {
            float to[4];
            effect::colorOf(*p, to);
            out = floats(to, 4);
        } else if (op == "flemit") {
            const uint32_t off = x(2);
            if (off == 0xDC)
                e.headA = nullptr;
            else if (off == 0xD4)
                e.handler = nullptr;
            else if (off == 0x20)
                e.m20 = int32_t(x(3));
            else
                word(off == 0x90 ? e.fade : e.animated[(off - 0x168) / 4], x(3));
        } else {
            const uint32_t off = x(2);
            if (off >= 0xB0)
                p->colors[0][(off - 0xB0) / 4] = x(3);
            else
                word(off < 0x38 ? p->worldPosition[(off - 0x2C) / 4] : off == 0x5C ? p->alpha : off < 0x6C ? p->scale[(off - 0x64) / 4] : p->mA8, x(3));
        }
    } else if (op == "flalive") {
        answer = effect_start_ops::nameOf(set().aliveEmitter(int32_t(x(1))));
        return true;
    } else if (op == "fllit") {
        effect::lightSet(set());
        out = lit();
    } else if (op == "flagain") {
        const float color[3] = {real(1), real(2), real(3)};
        effect::lightSetAgain(set(), color);
        out = lit();
    } else if (op == "flring") {
        gRing->first = int32_t(x(0));
        gRing->count = int32_t(x(1));
        const PoolEntry40& e = effect_entry_ops::pool().entries[0];
        for (uint32_t i = 0; i < x(1); ++i)
            gRing->buffer[(x(0) + i) % 0x18] = {e.link->effects, e.set, {1.0f, 0.5f, float(i) / 8, 0.25f}};
    } else if (op == "flstep") {
        gRing->m298 = 1;
        Object70A500::stepLinks(gRing);
    } else if (op == "flview") {
        const float* const view = display::RenderSingleton::sInstance->stereoSets[0]->usedCamera().view;
        for (size_t i = 0; i < 12; ++i)
            const_cast<float*>(view)[i] = real(i);
    } else if (op == "flglobal") {
        Object70BB18& lights = *Object70BB18::sInstance;
        lights.mF7C = real(0), lights.mF80 = real(1), lights.mF88 = real(2);
    } else if (op == "fldark") {
        Object006E757C& dark = *Object70BB18::sInstance->mF74->m20;
        dark.count = int32_t(x(0));
        for (size_t k = 0; k < 3; ++k)
            dark.places[0][k] = real(1 + k);
    } else if (op == "flnumber") {
        Object70BB18::sInstance->colors284[x(0)].m04 = x(1);
    } else if (op == "flnone") {
        if (w[0] == "l")
            Object70BB18::sInstance = nullptr;
        else if (w[0] == "r")
            {
                PoolEntry40& entry = effect_entry_ops::pool().entries[0];
                Object70A500::sInstance = nullptr;
                entry.giveColor();
            }
        else
            Object70BB18::sInstance->lights[x(0)] = nullptr;
        answer = "-";
        return true;
    }
    answer = out + ";" + state();
    return true;
}

}  // namespace effect_lit_ops
}  // namespace objtest

#endif
