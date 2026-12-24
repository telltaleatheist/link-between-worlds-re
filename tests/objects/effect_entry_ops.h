// Our side of startup_effect_entry.py's ops: what an effect of a link of the player's file does.
#ifndef ALBW_TESTS_OBJECTS_EFFECT_ENTRY_OPS_H
#define ALBW_TESTS_OBJECTS_EFFECT_ENTRY_OPS_H

#include <cstdint>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "course_ops.h"
#include "effect_start_ops.h"
#include "game/common/object_0070a500.h"
#include "game/effect/effect_links.h"

namespace objtest {
namespace effect_entry_ops {

using namespace albw;
using effect_start_ops::hx;

inline float (&places())[8][16] {
    static auto* const all = new float[1][8][16]();
    return *all;
}
struct Thing final : EffectOwner {
    const float* placeOf(const char* name) override {
        uint32_t i = 0;
        for (; *name; ++name)
            i += static_cast<uint8_t>(*name);
        return i % 9 < 8 ? places()[i % 9] : nullptr;
    }
};
inline std::map<uint32_t, EffectLink*> gLinks;
inline std::map<uint32_t, const EffectLink*> gOf;   // whose each entry was last
inline std::string gLog;
inline bool gOn = false;

inline const EffectCalls& callsOf(const EffectLink& link) { return *link.user->file->calls; }
inline uint32_t numberOf(const EffectLink* link) {
    for (const auto& [k, v] : gLinks)
        if (v == link)
            return k;
    return 0xFFFF;
}
inline Pool40& pool() { return *Object70A500::sInstance->pool40; }
inline void note(const char* what, const PoolEntry40& entry) {
    gLog += (gLog.empty() ? "" : " ") + (what + hx(uint32_t(&entry - pool().entries))) + "," + hx(numberOf(entry.link)) + "," +
            hx(uint32_t(entry.what.call - callsOf(*entry.link).calls.data()));
}
inline std::string placeName(const float* p) {
    for (uint32_t i = 0; i < 8; ++i)
        if (p == places()[i])
            return hx(i);
    static constexpr float kIdentity[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
    static constexpr float kOnes[3] = {1, 1, 1};
    return !p ? "-" : std::memcmp(p, kOnes, sizeof kOnes) == 0 ? "o" : std::memcmp(p, kIdentity, sizeof kIdentity) == 0 ? "i" : "?";
}
template <class T> std::string at(const T* p, const T* first) { return p ? hx(uint32_t(p - first)) : "-"; }

inline std::string state() {
    static std::set<uint32_t> seen;
    std::string out = hx(gEffectNumber);
    for (uint32_t i = 0; i < 0x12C; ++i) {
        const PoolEntry40& e = pool().entries[i];
        if (e.link && numberOf(e.link) != 0xFFFF)
            gOf[i] = e.link;
        if (!gOf.count(i))
            continue;
        const EffectLink& link = *gOf[i];
        const EffectCalls& c = callsOf(link);
        out += " e" + hx(i) + ":" + at(e.what.group, c.groups.data()) + "," + at(e.what.call, c.calls.data()) + "," + at(e.what.value, c.values.data()) + "," +
               at<EffectLinkList>(e.what.list, link.lists) + "," + (e.link ? "l" + hx(numberOf(e.link)) : "-") + "," + hx(e.number) + "," +
               effect_start_ops::nameOf(e.set) + "," + hx(e.set ? uint32_t(e.id) : 0);
        for (const float v : e.m28)
            out += "," + hx(v != v ? 0x7FC00000 : albw_f32_bits(v));
        out += "," + hx(e.m38) + "," + hx(e.m3C);
    }
    for (const auto& [k, link] : gLinks) {
        out += " l" + hx(k) + ":" + hx(uint32_t(link->m24)) + "," + hx(uint32_t(link->m28)) + "," + hx(uint32_t(link->room)) + "," + hx(link->m34) + "," +
               hx(link->unseen) + "," + hx(uint32_t(link->playing.size()));
        for (const float* p : {link->matrix, link->ownMatrix, link->position, link->scale})
            out += "," + placeName(p);
        for (int32_t i = 0; link->places && i < callsOf(*link).callCount; ++i)
            out += "," + placeName(link->places[i].matrix) + "," + placeName(link->places[i].position);
    }
    return out + " | " + effect_start_ops::state();
}

inline void poke(EffectCall& c, uint32_t off, uint32_t v) {
    switch (off) {
    case 0x24: c.resource = int16_t(v), c.set = uint16_t(v >> 16); break;
    case 0x30: c.b30 = uint8_t(v), c.b31 = uint8_t(v >> 8), c.b32 = uint8_t(v >> 16), c.pauseGroup = uint8_t(v >> 24); break;
    case 0x34: c.endless = uint8_t(v), c.b37 = uint8_t(v >> 24); break;
    case 0x38: c.ahead = int16_t(v); break;
    case 0xC: c.material = int32_t(v); break;
    case 0x14: c.option = int32_t(v); break;
    case 0x1C: c.light = int32_t(v); break;
    case 0x3C: c.scale = albw_f32_from_bits(v); break;
    default:
        (off < 0x4C ? c.move[(off - 0x40) / 4] : off < 0x58 ? c.turn[(off - 0x4C) / 4] : off < 0x64 ? c.color[(off - 0x58) / 4] : c.alpha) = albw_f32_from_bits(v);
    }
}
inline void poke(EffectValue& c, uint32_t off, uint32_t v) {
    if (off == 0x18)
        c.flags = uint16_t(v), c.once = uint8_t(v >> 16);
    else
        (off == 0x20 ? c.scale : off < 0x30 ? c.move[(off - 0x24) / 4] : c.turn[(off - 0x30) / 4]) = albw_f32_from_bits(v);
}

template <class X> bool op(const std::string& op, const std::vector<std::string>& w, X x, std::string& answer) {
    static const std::set<std::string> kOps = {"fjread", "fjplace", "fjlink", "fjstart", "fjstep", "fjone", "fjcolor", "fjput", "fjcall", "fjvalue", "fjgroup",
                                               "fjword", "fjat", "fjval", "fjentry", "fjdeaf", "fjunmade", "fjdraw"};
    if (!kOps.count(op))
        return false;
    if (!gOn) {
        gOn = true;
        gEffectLinkParts.colored = [](PoolEntry40& entry) { note("20029c,", entry); };
        gEffectLinkParts.stepped = [](PoolEntry40& entry) { note("1ffe2c,", entry); };
        for (uint32_t i = 0; i < 8; ++i)
            effect_start_ops::matrix(places()[i], i);
    }
    gLog.clear();
    std::string out = "-";
    const auto given = [&](size_t i) -> const float* { return w[i] == "n" ? nullptr : places()[x(i)]; };
    const auto calls = [&]() -> EffectCalls& { return const_cast<EffectCalls&>(callsOf(*gLinks.at(x(0)))); };
    if (op == "fjread") {
        sead::ScopedCurrentHeapSetter current(courseHeap());
        Object70A500::readLinks(Object70A500::sInstance);
    } else if (op == "fjplace") {
        effect_start_ops::matrix(places()[x(0)], x(1));
        if (w.size() > 2)
            places()[x(0)][x(2)] = albw_f32_from_bits(x(3));
    } else if (op == "fjlink") {
        static Thing thing;
        static std::set<std::string> names;   // a user keeps where its own is
        EffectLinkArg arg(names.insert(w[1]).first->c_str(), &thing);
        arg.matrix = given(2);
        arg.position = given(3);
        arg.scale = given(4);
        arg.lists = 3;
        sead::ScopedCurrentHeapSetter current(courseHeap());
        EffectLink* const link = gLinks[x(0)] = makeEffectLink(pool(), arg, courseHeap());
        link->user->materials = Object70A500::sInstance->materials;
        link->user->options = Object70A500::sInstance->options;
        link->user->lights = Object70A500::sInstance->lights;
        link->setUp(courseHeap());
        static ActorEffects& owner = *new ActorEffects();   // with no sounds
        link->effects = &owner;
    } else if (op == "fjstart") {
        EffectLink& link = *gLinks.at(x(0));
        EffectStart what;
        what.group = &callsOf(link).groups[x(1)];
        if (w.size() > 5) {
            what.value = &callsOf(link).values[x(5)];
            what.list = link.lists;
        }
        const EffectPlayed got = link.start(what, int32_t(x(2)), int32_t(x(3)), int32_t(x(4)));
        out = got.entry ? hx(uint32_t(got.entry - pool().entries)) + "," + hx(got.id) : "none";
    } else if (op == "fjstep") {
        gLinks.at(x(0))->step();
    } else if (op == "fjone") {
        out = hx(uint32_t(pool().entries[x(0)].step()));
    } else if (op == "fjcolor") {
        pool().entries[x(0)].giveColor();
    } else if (op == "fjput") {
        float to[12];
        placeEffect(to, calls().calls[x(1)], w[2] == "n" ? nullptr : &calls().values[x(2)], *gLinks.at(x(0)));
        answer.clear();
        for (const float v : to)
            answer += (answer.empty() ? "" : ",") + hx(v != v ? 0x7FC00000 : albw_f32_bits(v));
        return true;
    } else if (op == "fjcall") {
        poke(calls().calls[x(1)], x(2), x(3));
    } else if (op == "fjvalue") {
        poke(calls().values[x(1)], x(2), x(3));
    } else if (op == "fjgroup") {
        calls().groups[x(1)].endless = uint8_t(x(3)) != 0;
    } else if (op == "fjword") {
        EffectLink& link = *gLinks.at(x(0));
        switch (x(1)) {
        case 0x14: link.matrix = nullptr; break;
        case 0x20: link.scale = nullptr; break;
        case 0x24: link.m24 = int32_t(x(2)); break;
        case 0x28: link.m28 = int32_t(x(2)); break;
        case 0x2C: link.room = int32_t(x(2)); break;
        case 0x34: link.m34 = uint8_t(x(2)); break;
        case 0x42: link.unseen = uint8_t(x(2)); break;
        case 0x54: link.places = nullptr; break;
        case 0x58: link.values = nullptr; break;
        }
    } else if (op == "fjat") {
        gLinks.at(x(0))->places[x(1)] = {given(2), given(3)};
    } else if (op == "fjval") {
        gLinks.at(x(0))->values[x(1)].value = given(2);
    } else if (op == "fjentry") {
        PoolEntry40& e = pool().entries[x(0)];
        switch (x(1)) {
        case 0x0C: e.what.call = nullptr; break;
        case 0x10: e.what.value = nullptr; break;
        case 0x18: e.link = nullptr; break;
        case 0x20: e.set = nullptr; break;
        case 0x24: e.id = int32_t(x(2)); break;
        case 0x3C: e.m3C = x(2); break;
        default: e.m28[(x(1) - 0x28) / 4] = albw_f32_from_bits(x(2));
        }
    } else if (op == "fjdeaf") {
        pool().m38 = nullptr;
    } else if (op == "fjdraw") {
        effect::Slot288* const made = pool().entries[x(0)].set;
        answer = made ? effect_start_ops::drawn(*made, x(1), 0) : "-";
        return true;
    }
    answer = out + ";" + gLog + ";" + state();
    return true;
}

}  // namespace effect_entry_ops
}  // namespace objtest

#endif
