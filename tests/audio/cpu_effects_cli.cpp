// The differential tests' side of the processor-side effects (src/game/sound/cpu_effects.h), for
// tests/differential/test_cpu_effects.py. Each stdin line is a call in tests/assets/leaf_cli.cpp's format
// (`name i0 i1 i2 i3 f0..f7 b0 b1 b2 b3`): b0 is the effect in the 3DS layout, b1 its parameters (a reverb's filter sizes
// 0x28 bytes in), b2 a work buffer. Each buffer's 3DS address is where tests/leaf/leaf_run.py puts it (from HEAP up, each
// 16 bytes longer and aligned to 16). The effect is read into our class, the call made, and its members written back
// over b0; the answer line is leaf_cli's, with r0 the call's answer and r2 the C library's errno after it.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "../native/quiet_faults.h"
#include "../../src/crt/arm_float.h"
#include "../../src/crt/arm_mathf.h"
#include "../../src/game/sound/cpu_effects.h"

using namespace albw::sound;

namespace {

constexpr uint32_t kHeap = 0x20000000;

struct Call {
    uint32_t i[4] = {};
    std::vector<uint8_t> b[4];
    uint32_t base[4] = {};
    uint32_t r[4] = {};
};

// The 3DS address a native pointer stands for, and back: null, the two tables, a place in one of the buffers, `self`
// (the object's own filter sizes), or else a word only carried (the pointer is the word itself).
struct Map {
    Call& c;
    const void* self;
    uint32_t selfAt;

    uint32_t to3ds(const void* p) const {
        if (!p)
            return 0;
        if (p == kFilterSizes007A0694)
            return 0x007A0694;
        if (p == kFilterSizes007A3A98)
            return 0x007A3A98;
        if (p == self)
            return selfAt;
        const uint8_t* q = static_cast<const uint8_t*>(p);
        for (int k = 0; k < 4; ++k)
            if (!c.b[k].empty() && q >= c.b[k].data() && q < c.b[k].data() + c.b[k].size())
                return c.base[k] + uint32_t(q - c.b[k].data());
        return uint32_t(uintptr_t(p));
    }
    void* toNative(uint32_t w) const {
        if (w == 0)
            return nullptr;
        if (w == 0x007A0694)
            return const_cast<uint32_t*>(kFilterSizes007A0694);
        if (w == 0x007A3A98)
            return const_cast<uint32_t*>(kFilterSizes007A3A98);
        if (self && w == selfAt)
            return const_cast<void*>(self);
        for (int k = 0; k < 4; ++k)
            if (!c.b[k].empty() && w >= c.base[k] && w < c.base[k] + c.b[k].size())
                return c.b[k].data() + (w - c.base[k]);
        return reinterpret_cast<void*>(uintptr_t(w));
    }
};

struct Bytes {
    uint8_t* p;
    uint32_t u32(uint32_t o) const { uint32_t v; memcpy(&v, p + o, 4); return v; }
    float f32(uint32_t o) const { return albw_f32_from_bits(u32(o)); }
    void u32(uint32_t o, uint32_t v) const { memcpy(p + o, &v, 4); }
    void f32(uint32_t o, float v) const { u32(o, albw_f32_bits(v)); }
};

void readParam(CpuReverbParameter& q, Bytes m, uint32_t o, const Map& map) {
    q.earlyMs = m.u32(o);
    q.fusedMs = m.u32(o + 4);
    q.preDelayMs = m.u32(o + 8);
    q.coloration = m.f32(o + 0xC);
    q.damping = m.f32(o + 0x10);
    q.filterSizes = static_cast<const uint32_t*>(map.toNative(m.u32(o + 0x14)));
    q.earlyGain = m.f32(o + 0x18);
    q.fusedGain = m.f32(o + 0x1C);
    q.m20 = m.p[o + 0x20];
    q.m21 = m.p[o + 0x21];
    q.m22 = m.p[o + 0x22];
    q.m23 = m.p[o + 0x23];
}

void writeParam(const CpuReverbParameter& q, Bytes m, uint32_t o, const Map& map) {
    m.u32(o, q.earlyMs);
    m.u32(o + 4, q.fusedMs);
    m.u32(o + 8, q.preDelayMs);
    m.f32(o + 0xC, q.coloration);
    m.f32(o + 0x10, q.damping);
    m.u32(o + 0x14, map.to3ds(q.filterSizes));
    m.f32(o + 0x18, q.earlyGain);
    m.f32(o + 0x1C, q.fusedGain);
    m.p[o + 0x20] = q.m20;
    m.p[o + 0x21] = q.m21;
    m.p[o + 0x22] = q.m22;
    m.p[o + 0x23] = q.m23;
}

// Every member of the core in order, read (`in`) or written: the words at their offsets from `o`.
template <bool In>
void core(CpuReverbCore& r, Bytes m, uint32_t o, const Map& map) {
    auto w = [&](uint32_t off, uint32_t& v) { if (In) v = m.u32(o + off); else m.u32(o + off, v); };
    auto s = [&](uint32_t off, int32_t& v) { uint32_t x = uint32_t(v); w(off, x); v = int32_t(x); };
    auto p = [&](uint32_t off, void*& v) { if (In) v = map.toNative(m.u32(o + off)); else m.u32(o + off, map.to3ds(v)); };
    if (In)
        readParam(r.param, m, o, map);
    else
        writeParam(r.param, m, o, map);
    p(0x24, r.buffer);
    w(0x28, r.bufferSize);
    for (uint32_t k = 0; k < 3; ++k)
        w(0x2C + 4 * k, r.sizes[k]);
    for (uint32_t k = 0; k < 4; ++k) {
        p(0x38 + 4 * k, r.m38[k]);
        p(0x48 + 4 * k, r.m48[k]);
        p(0x58 + 8 * k, r.m58[k][0]);
        p(0x5C + 8 * k, r.m58[k][1]);
        p(0x78 + 4 * k, r.m78[k]);
        p(0x88 + 4 * k, r.m88[k]);
        p(0xCC + 4 * k, r.mCC[k]);
    }
    w(0x98, r.early.length);
    w(0x9C, r.early.position);
    w(0xA0, r.preDelay.length);
    w(0xA4, r.preDelay.position);
    for (uint32_t k = 0; k < 2; ++k) {
        w(0xA8 + 4 * k, r.combLength[k]);
        w(0xB0 + 4 * k, r.combPosition[k]);
        s(0xB8 + 4 * k, r.combGain[k]);
    }
    w(0xC0, r.allPass.length);
    w(0xC4, r.allPass.position);
    s(0xC8, r.coloration);
    s(0xDC, r.earlyGain);
    s(0xE0, r.fusedGain);
    s(0xE4, r.dampingIn);
    s(0xE8, r.dampingBack);
    w(0xEC, r.earlyMax);
    w(0xF0, r.preDelayMax);
    for (uint32_t k = 0; k < 3; ++k)
        w(0xF4 + 4 * k, r.sizeMax[k]);
}

template <bool In>
void delayCore(CpuDelayCore& d, Bytes m, uint32_t o, const Map& map) {
    auto w = [&](uint32_t off, uint32_t& v) { if (In) v = m.u32(o + off); else m.u32(o + off, v); };
    auto s = [&](uint32_t off, int32_t& v) { uint32_t x = uint32_t(v); w(off, x); v = int32_t(x); };
    auto f = [&](uint32_t off, float& v) { if (In) v = m.f32(o + off); else m.f32(o + off, v); };
    auto b = [&](uint32_t off, uint8_t& v) { if (In) v = m.p[o + off]; else m.p[o + off] = v; };
    auto p = [&](uint32_t off, void*& v) { if (In) v = map.toNative(m.u32(o + off)); else m.u32(o + off, map.to3ds(v)); };
    w(0, d.param.delayMs);
    f(4, d.param.feedback);
    f(8, d.param.damping);
    b(0xC, d.param.four);
    b(0xD, d.param.m0D);
    b(0xE, d.param.m0E);
    b(0xF, d.param.m0F);
    w(0x10, d.m10);
    w(0x14, d.m14);
    for (uint32_t k = 0; k < 4; ++k) {
        p(0x18 + 4 * k, d.m18[k]);
        p(0x28 + 4 * k, d.m28[k]);
    }
    w(0x38, d.frames);
    w(0x3C, d.m3C);
    s(0x40, d.feedback);
    s(0x44, d.dampingIn);
    s(0x48, d.dampingBack);
    w(0x4C, d.delayMax);
    b(0x50, d.fourAllowed);
    b(0x51, d.channels);
    b(0x52, d.holdsBuffer);
}

CpuDelayParameter delayParam(Bytes m) {
    CpuDelayParameter q;
    q.delayMs = m.u32(0);
    q.feedback = m.f32(4);
    q.damping = m.f32(8);
    q.four = m.p[0xC];
    q.m0D = m.p[0xD];
    q.m0E = m.p[0xE];
    q.m0F = m.p[0xF];
    return q;
}

// The effect classes in their 3DS layouts: the core's offset, the members outside it.
template <class T> struct Layout;
template <> struct Layout<SndFxReverb> {
    static constexpr uint32_t kVtable = 0x006EFD80;
    static constexpr uint32_t kCore = 4;
    template <bool In> static void rest(SndFxReverb& e, Bytes m) {
        if (In) e.holdsBuffer = int8_t(m.p[0x104]); else m.p[0x104] = uint8_t(e.holdsBuffer);
        for (int k = 0; k < 3; ++k) { if (In) e.m105[k] = m.p[0x105 + k]; else m.p[0x105 + k] = e.m105[k]; }
    }
    template <bool In> static void members(SndFxReverb& e, Bytes m, const Map& map) { core<In>(e.core, m, kCore, map); rest<In>(e, m); }
};
template <> struct Layout<NwFxReverb> {
    static constexpr uint32_t kVtable = 0x006F045C;
    static constexpr uint32_t kCore = 0xC;
    template <bool In> static void members(NwFxReverb& e, Bytes m, const Map& map) {
        for (int k = 0; k < 2; ++k) { if (In) e.link[k] = map.toNative(m.u32(4 + 4 * k)); else m.u32(4 + 4 * k, map.to3ds(e.link[k])); }
        core<In>(e.core, m, kCore, map);
        uint8_t* b[4] = {&e.fourAllowed, &e.channels, &e.holdsBuffer, &e.m10F};
        for (int k = 0; k < 4; ++k) { if (In) *b[k] = m.p[0x10C + k]; else m.p[0x10C + k] = *b[k]; }
    }
};
template <> struct Layout<SndFxDelay> {
    static constexpr uint32_t kVtable = 0x006EFD70;
    static constexpr uint32_t kCore = 4;
    template <bool In> static void members(SndFxDelay& e, Bytes m, const Map& map) { delayCore<In>(e.core, m, kCore, map); }
};
template <> struct Layout<NwFxDelay> {
    static constexpr uint32_t kVtable = 0x006F043C;
    static constexpr uint32_t kCore = 0xC;
    template <bool In> static void members(NwFxDelay& e, Bytes m, const Map& map) {
        for (int k = 0; k < 2; ++k) { if (In) e.link[k] = map.toNative(m.u32(4 + 4 * k)); else m.u32(4 + 4 * k, map.to3ds(e.link[k])); }
        delayCore<In>(e.core, m, kCore, map);
    }
};

template <class T> const void* selfSizes(T& e) { return e.core.sizes; }
template <> const void* selfSizes(SndFxDelay&) { return nullptr; }
template <> const void* selfSizes(NwFxDelay&) { return nullptr; }

// The object read from b0 (its vtable word is the class's own and stays as it is), `f` run on it, written back.
template <class T, class Fn>
void onObject(Call& c, bool fresh, Fn f) {
    T* e = new T();
    Map map{c, selfSizes(*e), c.base[0] + Layout<T>::kCore + 0x2C};
    Bytes m{c.b[0].data()};
    if (!fresh)
        Layout<T>::template members<true>(*e, m, map);
    f(*e);
    if (fresh)   // the constructor's vtable word
        m.u32(0, Layout<T>::kVtable);
    Layout<T>::template members<false>(*e, m, map);
    delete e;
}

CpuReverbParameter reverbParam(Call& c) {
    CpuReverbParameter q;
    Map map{c, nullptr, 1};
    readParam(q, Bytes{c.b[1].data()}, 0, map);
    return q;
}

void run(const std::string& name, Call& c) {
    albw_crt::game_errno() = 0;
    if (name == "snd_reverb_new") onObject<SndFxReverb>(c, true, [](SndFxReverb&) {});
    else if (name == "nw_reverb_new") onObject<NwFxReverb>(c, true, [](NwFxReverb&) {});
    else if (name == "snd_delay_new") onObject<SndFxDelay>(c, true, [](SndFxDelay&) {});
    else if (name == "nw_delay_new") onObject<NwFxDelay>(c, true, [](NwFxDelay&) {});
    else if (name == "snd_reverb_set") { const CpuReverbParameter q = reverbParam(c); onObject<SndFxReverb>(c, false, [&](SndFxReverb& e) { c.r[0] = e.setParameter(q); }); }
    else if (name == "nw_reverb_set") { const CpuReverbParameter q = reverbParam(c); onObject<NwFxReverb>(c, false, [&](NwFxReverb& e) { c.r[0] = e.setParameter(q); }); }
    else if (name == "snd_delay_set") { const CpuDelayParameter q = delayParam(Bytes{c.b[1].data()}); onObject<SndFxDelay>(c, false, [&](SndFxDelay& e) { c.r[0] = e.setParameter(q); }); }
    else if (name == "nw_delay_set") { const CpuDelayParameter q = delayParam(Bytes{c.b[1].data()}); onObject<NwFxDelay>(c, false, [&](NwFxDelay& e) { c.r[0] = e.setParameter(q); }); }
    else if (name == "snd_reverb_update") onObject<SndFxReverb>(c, false, [](SndFxReverb& e) { e.update(); });
    else if (name == "nw_reverb_update") onObject<NwFxReverb>(c, false, [](NwFxReverb& e) { e.update(); });
    else if (name == "table_0694" || name == "table_3a98") {   // a start-up table's words
        const uint32_t* t = name == "table_0694" ? kFilterSizes007A0694 : kFilterSizes007A3A98;
        c.r[0] = t[0];
        c.r[1] = t[1];
        c.r[3] = t[2];
    } else {
        fprintf(stderr, "unknown entry %s\n", name.c_str());
        exit(4);
    }
    c.r[2] = uint32_t(albw_crt::game_errno());
}

std::vector<uint8_t> unhex(const std::string& s) {
    std::vector<uint8_t> v;
    if (s == "-")
        return v;
    for (size_t k = 0; k + 1 < s.size(); k += 2)
        v.push_back(uint8_t(strtoul(s.substr(k, 2).c_str(), nullptr, 16)));
    return v;
}

}  // namespace

int main() {
    albw_test::installQuietFaults();
    static char line[1 << 16];
    while (fgets(line, sizeof line, stdin)) {
        std::vector<std::string> tok;
        for (char* p = strtok(line, " \n"); p; p = strtok(nullptr, " \n"))
            tok.push_back(p);
        if (tok.size() < 17)
            continue;
        Call c;
        for (int k = 0; k < 4; ++k)
            c.i[k] = uint32_t(strtoul(tok[1 + k].c_str(), nullptr, 16));
        uint32_t at = kHeap;
        for (int k = 0; k < 4; ++k) {
            c.b[k] = unhex(tok[13 + k]);
            if (!c.b[k].empty()) {   // leaf_run.py's placing: alloc(len + 16), aligned to 16
                at = (at + 15) / 16 * 16;
                c.base[k] = at;
                at += uint32_t(c.b[k].size()) + 16;
            }
        }
        {
            const uint64_t mode = albw_float_mode_set();
            run(tok[0], c);
            albw_float_mode_put(mode);
        }
        printf("%x %x %x %x 0", c.r[0], c.r[1], c.r[2], c.r[3]);
        for (int k = 0; k < 4; ++k) {
            printf(" ");
            if (c.b[k].empty())
                printf("-");
            for (uint8_t x : c.b[k])
                printf("%02x", x);
        }
        printf("\n");
    }
    return 0;
}
