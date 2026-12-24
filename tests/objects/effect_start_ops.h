// Our side of startup_effect_start.py's ops: effects of the player's file started, stepped and drawn to their end.
#ifndef ALBW_TESTS_OBJECTS_EFFECT_START_OPS_H
#define ALBW_TESTS_OBJECTS_EFFECT_START_OPS_H

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <type_traits>
#include <vector>

#include "crt/arm_float.h"
#include "effect_draw_ops.h"
#include "effect_visits.h"
#include "game/effect/effect_emit.h"
#include "game/effect/effect_frame.h"
#include "game/effect/effect_heap.h"
#include "game/effect/effect_resource.h"
#include "game/sead/heap.h"
#include "platform/ctr/le_bytes.h"

namespace objtest {
namespace effect_start_ops {

using namespace albw::effect;
using effect_draw_ops::bytes;
using effect_draw_ops::hx;
using effect_draw_ops::system;

inline uint32_t crc(const void* from, size_t n) {   // zlib's
    uint32_t c = ~0u;
    for (const uint8_t* p = static_cast<const uint8_t*>(from); n--;) {
        c ^= *p++;
        for (int k = 0; k < 8; ++k)
            c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0);
    }
    return ~c;
}

struct Handle {
    Slot288* set = nullptr;
    int32_t id = 0;
};
inline Handle gHandles[9];
inline std::set<uint32_t> gSeen[4];   // sets, emitters, particles, trails
inline std::vector<std::shared_ptr<const EmitterData>> gBefore;   // data read before a poke, which something may still have

inline EffectResource& file() { return *system().resources[0]; }

template <class T> std::string numbered(const char* letter, const T* p, const T* first, int32_t n) {
    return !p ? "-" : p >= first && p < first + n ? letter + hx(uint32_t(p - first)) : "?";
}
inline std::string nameOf(const Slot288* p) { return numbered("S", p, system().slots288, system().slotsC); }
inline std::string nameOf(const EmitterSlot* p) { return numbered("E", p, system().emitters, system().emitterMax); }
inline std::string nameOf(const ParticleSlot* p) { return numbered("P", p, system().particles, system().particleMax); }
inline std::string nameOf(const SetSlot* p) { return numbered("T", p, system().sets, system().setMax); }
inline std::string nameOf(const ParticleAlpha* p) {
    return numbered("a", p, static_cast<const ParticleAlpha*>(static_cast<const void*>(system().particleTable10)), system().particleMax);
}
inline std::string nameOf(const ParticleScale* p) {
    return numbered("z", p, static_cast<const ParticleScale*>(static_cast<const void*>(system().particleTable18)), system().particleMax);
}
inline std::string nameOf(const EffectSystem* p) { return p == &system() ? "Y" : "?"; }
inline std::string nameOf(const EffectHeap* p) { return p ? "G" : "-"; }
inline std::string nameOf(const EmitterHandler* p) {
    for (uint32_t k = 0; k < 3; ++k)
        if (p && p == system().callbacks[k])
            return "H" + hx(k);
    return p ? "?" : "-";
}
inline std::string nameOf(const EmitterRate* p) {
    const Slot288* const first = system().slots288;
    for (int32_t i = 0; p && i < system().slotsC; ++i)
        if (p >= first[i].rates && p < first[i].rates + Slot288::kEmitters)
            return "R" + hx(uint32_t(i)) + "." + hx(0x50 + 0x14 * uint32_t(p - first[i].rates));
    return p ? "?" : "-";
}
inline std::string nameOf(const EmitterData* p) {
    for (const auto& e : file().emitters)
        if (p && e.second.data.get() == p)
            return hx(e.first);
    return p ? "?" : "-";
}
inline std::string inFile(const void* p) { return p ? hx(uint32_t(static_cast<const uint8_t*>(p) - file().data)) : "-"; }
inline std::string nameOf(const EffectAnimation* p) { return inFile(p); }
inline std::string nameOf(const EffectCurve* p) { return inFile(p); }
inline std::string nameOf(const EffectShader* p) {
    for (uint32_t i = 0; p && i < file().shaderCount; ++i)
        if (file().shaders[i] == p)
            return "h" + hx(i);
    return p ? "?" : "-";
}
inline std::string nameOf(const EffectPrimitive* p) {
    for (uint32_t i = 0; p && i < file().primitiveCount; ++i)
        if (file().primitives[i] == p)
            return "p" + hx(i);
    return p ? "?" : "-";
}

// Every member written out in the order of the 3DS's object.
struct Listing {
    std::map<uint32_t, std::string> all;
    const Record60* record = nullptr;
    uint32_t curves = 0;

    void put(uint32_t off, std::string text) { all[off] = std::move(text); }
    void u8(uint32_t off, uint8_t& x) { put(off, hx(x)); }
    void s8(uint32_t off, int8_t& x) { put(off, hx(uint8_t(x))); }
    void u16(uint32_t off, uint16_t& x) { put(off, hx(x)); }
    void u32(uint32_t off, uint32_t& x) { put(off, hx(x)); }
    void s32(uint32_t off, int32_t& x) { put(off, hx(uint32_t(x))); }
    void f32(uint32_t off, float& x) { put(off, hx(x != x ? 0x7FC00000 : albw_f32_bits(x))); }
    void u32s(uint32_t off, uint32_t* x, int n) {
        for (int i = 0; i < n; ++i)
            u32(off + 4 * uint32_t(i), x[i]);
    }
    void f32s(uint32_t off, float* x, int n) {
        for (int i = 0; i < n; ++i)
            f32(off + 4 * uint32_t(i), x[i]);
    }
    void raw(uint32_t off, void*& p) { put(off, p ? "B" + bytes(p, 4 * size_t(record->m08[(off - 0x23C) / 4])) : "-"); }
    void words(uint32_t off, const uint32_t*& p) { put(off, inFile(p)); }
    void offsets(uint32_t off, const float (*&p)[3]) { put(off, p ? "?" : "-"); }
    void matrix(uint32_t off, const float*& m) {
        const EffectSystem& s = system();
        const uint8_t* const at = static_cast<const uint8_t*>(static_cast<const void*>(m));
        const auto in = [&](const auto* first, int32_t n) {
            return at >= static_cast<const void*>(first) && at < static_cast<const void*>(first + n);
        };
        std::string name = m ? "?" : "-";
        if (m && in(s.emitters, s.emitterMax)) {
            const uint32_t i = uint32_t(size_t(at - static_cast<const uint8_t*>(static_cast<const void*>(s.emitters))) / sizeof(EmitterSlot));
            name = m == s.emitters[i].world ? "ME" + hx(i) + ".24" : m == s.emitters[i].worldScaled ? "ME" + hx(i) + ".54" : "?";
        } else if (m && in(s.particles, s.particleMax)) {
            const uint32_t i = uint32_t(size_t(at - static_cast<const uint8_t*>(static_cast<const void*>(s.particles))) / sizeof(ParticleSlot));
            name = m == s.particles[i].ownWorld ? "MP" + hx(i) + ".d0" : m == s.particles[i].ownWorldScaled ? "MP" + hx(i) + ".100" : "?";
        }
        put(off, name);
    }
    template <class T> void ptr(uint32_t off, T*& p) {
        if constexpr (std::is_same<T, const EffectCurve>::value) {
            if ((off - 0x104) / 4 >= curves) {
                put(off, ".");
                return;
            }
        }
        put(off, nameOf(p));
    }
    std::string text() const {
        std::string out;
        for (const auto& e : all)
            out += (out.empty() ? "" : ",") + (std::getenv("ALBW_GO_FULL") ? hx(e.first) + "=" : "") + e.second;
        return out;
    }
};

inline std::string listed(Slot288& s) {
    Listing v;
    effect_visits::visit(v, s);
    return v.text();
}
inline std::string listed(EmitterSlot& e) {
    Listing v;
    v.record = &e.record;
    v.curves = e.curveCount;
    effect_visits::visit(v, e);
    std::string out = v.text();
    for (const EffectPrimitive* p : e.primitives)
        if (p) {
            const uint32_t count[2] = {p->m7F8, p->m7FC};
            uint8_t vertex[sizeof p->vertex];
            std::memcpy(vertex, &p->vertex, sizeof vertex);
            for (size_t i = 0; i < 12; ++i)   // what is between a constant's flag and its values is nobody's
                std::memset(vertex + 0x6A1 + 0x14 * i, 0, 3);
            out += "," + bytes(vertex, sizeof vertex) + bytes(count, 8) + bytes(&p->b800, 1);
        }
    return out;
}
template <class T> std::string listed(T& x) {
    Listing v;
    effect_visits::visit(v, x);
    return v.text();
}

inline std::string state() {
    EffectSystem& s = system();
    const bool full = std::getenv("ALBW_GO_FULL") != nullptr;
    std::string out;
    for (const uint32_t w : effectRandom().state)
        out += (out.empty() ? "" : " ") + hx(w);
    for (const uint32_t w : {uint32_t(s.emitterCount), s.m324, s.m330, s.m440, s.m444, uint32_t(s.m474), uint32_t(s.particlesTaken), s.m490})
        out += " " + hx(w);
    const auto ends = [&](uint32_t from, const auto& list) {
        for (uint32_t i = 0; i < 64; ++i)
            if (list[i])
                out += " " + hx(from + i) + "=" + nameOf(list[i]);
    };
    ends(0, s.emitterLists);
    ends(64, s.drawn);
    ends(128, s.drawnLast);
    ends(192, s.setLists);
    const auto all = [&](const char* letter, std::set<uint32_t>& seen, auto* first, int32_t n, auto live) {
        for (int32_t i = 0; i < n; ++i)
            if (live(first[i]))
                seen.insert(uint32_t(i));
        for (const uint32_t i : seen) {
            const std::string text = listed(first[i]);
            out += " " + (letter + hx(i)) + ":" + (full ? text : hx(crc(text.data(), text.size())));
        }
    };
    all("S", gSeen[0], s.slots288, s.slotsC, [](const Slot288& x) { return x.liveEmitters != 0; });
    all("E", gSeen[1], s.emitters, s.emitterMax, [](const EmitterSlot& x) { return x.handler != nullptr; });
    all("P", gSeen[2], s.particles, s.particleMax, [](const ParticleSlot& x) { return x.data != nullptr; });
    all("T", gSeen[3], s.sets, s.setMax, [](const SetSlot& x) { return x.data != nullptr; });
    return out;
}

// A set drawn up to so many times.
inline std::string drawn(Slot288& set, uint32_t times, int32_t held) {
    std::string out;
    for (uint32_t i = 0; i < times; ++i) {
        uint32_t* const to = static_cast<uint32_t*>(EffectHolder::sInstance->blocks[0]);
        const uint32_t* const end = system().drawSet(to, &set, held);
        out += hx(uint32_t(end - to)) + "," + hx(crc(to, size_t(end - to) * 4)) + " " + state() + "/";
        if (set.liveEmitters == 0)
            break;
    }
    return out;
}

// Everything but what startup_effect_start.py keeps.
struct Filler {
    uint32_t from = 0, to = 0;   // left as they are
    template <class T> void fill(uint32_t off, T& x) {
        if (off < from || off >= to)
            std::memset(&x, 0xA5, sizeof x);
    }
    void u8(uint32_t off, uint8_t& x) { fill(off, x); }
    void s8(uint32_t off, int8_t& x) { fill(off, x); }
    void u16(uint32_t off, uint16_t& x) { fill(off, x); }
    void u32(uint32_t off, uint32_t& x) { fill(off, x); }
    void s32(uint32_t off, int32_t& x) { fill(off, x); }
    void f32(uint32_t off, float& x) { fill(off, x); }
    void u32s(uint32_t off, uint32_t* x, int n) {
        for (int i = 0; i < n; ++i)
            fill(off, x[i]);
    }
    void f32s(uint32_t off, float* x, int n) {
        for (int i = 0; i < n; ++i)
            fill(off, x[i]);
    }
    template <class T> void none(uint32_t off, T*& p) {
        if (off < from || off >= to)
            p = nullptr;
    }
    void raw(uint32_t off, void*& p) { none(off, p); }
    void words(uint32_t off, const uint32_t*& p) { none(off, p); }
    void offsets(uint32_t off, const float (*&p)[3]) { none(off, p); }
    void matrix(uint32_t off, const float*& p) { none(off, p); }
    template <class T> void ptr(uint32_t off, T*& p) { none(off, p); }
};
template <class T> void fillAll(T* first, int32_t n, uint32_t from, uint32_t to) {
    for (int32_t i = 0; i < n; ++i) {
        Filler v{from, to};
        effect_visits::visit(v, first[i]);
    }
}

inline void matrix(float out[12], uint32_t seed) {
    static constexpr float kIdentity[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
    for (uint32_t i = 0; i < 12; ++i) {
        const uint32_t v = (seed * 0x01000193u + i * 0x9E3779B1u) ^ seed << 7;
        out[i] = !seed ? kIdentity[i] : float((double(v >> 12) / 1048576.0 - 0.5) * (i % 4 == 3 ? 400.0 : 3.0));
    }
}

template <class X> bool op(const std::string& op, const std::vector<std::string>& words, X x, std::string& answer) {
    static const std::set<std::string> kOps = {"fgfill", "fgrand", "fgset", "fgdraw", "fgat", "fgfade", "fgend", "fgahead", "fgpoke", "fgpokes", "fgfile",
                                               "fgcount", "fgshape", "fgnofile", "fgfree", "fgtries", "fgcursors", "fgbusy", "fgheap", "fgfull", "fgemit", "fgshapes", "fgpart", "fgmake", "fgguard", "fgroom", "fgwas"};
    if (!kOps.count(op))
        return false;
    EffectSystem& s = system();
    std::string out;
    const auto set = [&]() -> Slot288& { return *gHandles[x(0)].set; };
    if (op == "fgfill") {
        std::memset(EffectHolder::sInstance->blocks[0], 0xA5, 0x40000);
        effectRandom().init(1, 0x6C078967, 0x714ACB41, 0x48077044);
        fillAll(s.slots288, s.slotsC, 0, 0x10);
        fillAll(s.emitters, s.emitterMax, 0x23C, 0x274);
        for (int32_t i = 0; i < s.emitterMax; ++i) {
            Record60& r = s.emitters[i].record;
            r.textureWords[0] = r.textureWords[1] = nullptr;
            for (int k = 0; k < 2; ++k)
                r.textureCount[k] = r.colorCommands[k] = 0xA5A5A5A5;
        }
        fillAll(s.particles, s.particleMax, 0x60, 0x70);
        fillAll(s.sets, s.setMax, 0x5818, 0x581C);
        for (std::set<uint32_t>& seen : gSeen)
            seen.clear();
    } else if (op == "fgrand") {
        for (size_t i = 0; i < 4; ++i)
            effectRandom().state[i] = x(i);
    } else if (op == "fgset") {
        float at[12];
        matrix(at, x(4));
        Handle& h = gHandles[x(0)];
        const bool made = s.startSet(h.set, h.id, at, int32_t(x(1)), words.size() > 5 ? int32_t(x(5)) : 0, x(2), x(3));
        out = hx(made) + "," + nameOf(h.set) + "," + hx(uint32_t(h.id));
    } else if (op == "fgdraw") {
        answer = drawn(set(), x(1), words.size() > 2 ? int32_t(x(2)) : 0);
        return true;
    } else if (op == "fgat") {
        float at[12];
        matrix(at, x(1));
        set().setMatrix(at);
    } else if (op == "fgfade") {
        set().fades = 1;
    } else if (op == "fgend") {
        s.endSet(set());
    } else if (op == "fgahead") {
        set().runAhead(int32_t(x(1)));
    } else if (op == "fgpoke" || op == "fgpokes") {
        EffectEmitter& e = *file().sets[x(0)].emitters[x(1)];
        for (size_t i = 3; i < words.size(); ++i)
            albw_ctr::putLe32(file().data + uint32_t(e.offset + x(2)) + 4 * (i - 3), x(i));
        gBefore.push_back(std::move(e.data));
        e.data = nullptr;
    } else if (op == "fgfile") {
        albw_ctr::putLe32(file().data + 8, x(0));
    } else if (op == "fgcount") {
        file().sets[x(0)].count = int32_t(x(1));
    } else if (op == "fgshape") {
        file().sets[x(0)].primitives[x(1)] = nullptr;
    } else if (op == "fgshapes") {
        file().sets[x(0)].primitiveCount = x(1);
    } else if (op == "fgpart") {
        EffectPrimitive& shape = *file().sets[x(0)].primitives[x(1)];
        if (x(2) < 3)
            shape.gpu[x(2)] = 0;
        else
            shape.indicesGpu = 0;
    } else if (op == "fgmake") {
        set().emitters[x(1)]->record.makeBuffer(x(2), int(x(3)));
    } else if (op == "fgwas") {
        for (size_t k = 0; k < 3; ++k)
            s.emitters[x(0)].world[4 * k + 3] = float(k + 1);
    } else if (op == "fgroom") {
        out = hx(s.heap->heap->getMaxAllocatableSize(0x80));
    } else if (op == "fgnofile") {
        s.resources[x(0)] = nullptr;
    } else if (op == "fgfree") {
        s.emitterCount = int32_t(x(0));
    } else if (op == "fgtries") {
        s.emitterMax = int32_t(x(0));
        s.slotsC = int32_t(x(1));
    } else if (op == "fgcursors") {
        s.m324 = x(0);
        s.m440 = x(1);
    } else if (op == "fgbusy") {
        for (uint32_t i = x(1); i <= x(2); ++i) {
            if (words[0] == "e")
                s.emitters[i].handler = s.callbacks[0];
            else
                s.slots288[i].liveEmitters = 1;
        }
    } else if (op == "fgheap") {
        s.heap = nullptr;
    } else if (op == "fgfull") {
        sead::Heap* const heap = s.heap->heap;
        for (uint32_t room = 0x100000; room >= 0x10;)
            if (!sead::allocFromHeap(room, heap, 0x10, room))
                room >>= 1;
    } else if (op == "fgemit") {
        EffectResource& from = *s.resources[x(4)];
        s.startEmitter(set().emitters[x(1)], from, from.sets[x(2)].emitters[x(3)], int32_t(x(2)), x(6), x(5) != 0);
    }
    answer = out + " " + state();
    return true;
}

}  // namespace effect_start_ops
}  // namespace objtest

#endif
