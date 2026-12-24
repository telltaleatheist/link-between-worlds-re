// Our side of test_effect_frame.py: the effect system's per-frame functions (src/game/effect/effect_frame.cpp) run on a
// made-up scene of objects at 3DS addresses, the scene printed after in the 3DS layout (tests/objects/block_image.h).
//
// Each input line is one case:
//   <function> <address> <object>... [last=<address>] [pool=<address>,...]
//     function   release (a particle), unlinkset (a set, on the system at last=), kill, animate, jitter, distance,
//                update (an emitter; kill and update on the system at last=), take (a system, arg= the kind), link,
//                start and simple (an emitter, arg= the particle: 0x003E8698, 0x003E728C and 0x003E8730), shape (an
//                emitter, arg= the shape: the shape called itself, its answer logged as "P<address>"; the game's
//                tables, for shapes 5 and 6, from ALBW_CODE_BIN)
//                step (a particle, arg= the number of the 19), color (a particle, arg= which), field (an emitter, arg= the
//                particle, block= its numbers, n= which of the six), begin (an emitter, arg= the handler, cmds= where its
//                commands go, n= 0 its particles or 1 their children), write (a particle, n= the writer), end (a handler); field, begin and end log what they answer as "A<it>"
//                draw (an emitter, arg= the handler, cmds= where, n= bit 0 held, bit 1 the third handler's, bit 2 the second's, neither
//                the first's), simplestep (an emitter: 0x003F4A48), frame (the step of the kind n= says, then its draw, and after the
//                second's its child particles' where the first ended, when its data has them); each draw's answer is logged
//                trails (an emitter, arg= the handler, cmds= where, n= 0 each particle's own, 1 one through all: 0x003F1AB8, 0x003F23C4),
//                corners and state (an emitter; arg= a set or 0, cmds= where; a particle or 0, n= bit 0 the ribbon's, bit 1 across:
//                0x003F2234 with the first place, and 0x003F2E98 or 0x003F31AC in white), their answers logged
//                move (an emitter, arg= the handler, n= as draw's, 1 its child particles: the handlers' slots +0x18 and +0x1C)
//                ahead (a set, arg= the frames: 0x003E6F60, the handlers' virtual tables the game's), ended (a set: 0x003F7FA0)
//                place (a set, cmds= the matrix it is given, or n=1 its own +0x1CC: 0x003E6DD4)
//                leave (an emitter, arg= the particle: 0x003F4E98), children (an emitter, arg= the handler, cmds= where, n= 1 held:
//                0x003F5734, its answer logged)
//     object     <kind>@<address>=<offset>:<bytes in hex>/..., kind one of sys, set, own, emi, dat, rate, crv, off, par,
//                pa, ps, anim, heap, hnd (an emitter's +0xD4 object: its +4 the particle kind it gives), shd, prm, rnd (a
//                shader, a primitive, the renderer, its +0x10 and +0x958 lists), cmd and raw (words as they are; cmd's are in the answer); the bytes
//                not given are 0. The particles lie one after another in our memory as in the scene (0x158 bytes
//                apart), and the sets likewise (0x5880 apart), so a system's +0x32C and +0x33C can index them.
//     last=      the system at 0x00716288
//     pool=      the free particles the shape stand-ins take, in order
//     times=     the function run up to this many times, stopping once the emitter is stopped (+0x20 is -1)
//     sum=1      after each run, "C<the CRC-32 of the room for commands at cmds=>", unless it ended the emitter
//     draw=      the 14 words at 0x00716238, the renderer at renderer=; the first seven after and the two at +0x30 are logged as
//                "D<...>". A system's eight functions are then stand-ins by number, 1 or 2 (0 none): each logs
//                "K<number>,<emitter>" and writes the word 0x51070000 + its number.
//     erand=     the effect random's state (0x007A3548), four words; its state after is logged as "R<a>,<b>,<c>,<d>"
// The answer, one line: the calls the scene's stand-ins logged (or -), the errno at 0x007A9140, then the image of
// every sys, set, own, emi, par, pa, ps, hnd and cmd. "layout" prints, for each of those kinds, the bytes the image writes
// ("<kind>:<marks>"). "tables <hex> <hex> [<hex>]" sets the two tables of 0x200 random vectors (0x00716454, 0x00716458) and the 128
// weights (0x007162C0) for the lines after it. take logs the particle it returns as "P<address>".
//
// The shapes (gEmitShapes) stand in until a line "shapes" puts the game's back for the lines after it. Each stand-in
// logs "S<index>,<emitter>,<x>,<y>,<z>" (the bits of the emitter's +0x30, +0x40, +0x50) and takes the next (calls so far
// mod 3) particles of the pool, each put at the head of the emitter's first list: links, count, emitter, kind 0, no set,
// the emitter's data, its position the emitter's. The heap object's free (slot +0xC) logs "F<block>".
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>

#include "../../src/crt/arm_float.h"
#include "../../src/crt/arm_int.h"
#include "../../src/crt/arm_mathf.h"
#include "../../src/game/common/not_ported.h"
#include "../../src/game/effect/effect_children.h"
#include "../../src/game/effect/effect_emit.h"
#include "../objects/game_tables_env.h"
#include "../../src/game/effect/effect_frame.h"
#include "../../src/game/effect/effect_heap.h"
#include "../../src/game/effect/effect_motion.h"
#include "../../src/game/effect/effect_particles.h"
#include "../../src/game/effect/effect_resource.h"
#include "../../src/game/effect/effect_shapes.h"
#include "../../src/game/effect/effect_system.h"
#include "../../src/game/effect/effect_tables.h"
#include "../../src/game/effect/effect_trails.h"
#include "../../src/platform/system/float_mode.h"
#include "../objects/block_image.h"
#include "../objects/effect_visits.h"

using namespace albw::effect;
using objtest::BlockImage;
using namespace objtest::effect_visits;

namespace {

struct LoggingHeap : EffectHeap {
    LoggingHeap() : EffectHeap(nullptr) {}
    void free(void* block) override;
};

struct TestHandler : EmitterHandler {
    int32_t kind = 0;   // +4
    void step(EmitterSlot*) override {}
    int32_t particleKind() override { return kind; }
    uint32_t* draw(uint32_t* commands, EmitterSlot*, bool) override { return commands; }
    uint32_t* drawChildren(uint32_t* commands, EmitterSlot*, bool) override { return commands; }
};

struct Object {
    std::string kind;
    uint32_t at;
    std::vector<uint8_t> bytes;
    void* host;
};

std::map<uint32_t, Object> gScene;
std::vector<std::string> gCalls;
std::vector<ParticleSlot*> gPool;
size_t gPoolNext = 0;
int gShapeCalls = 0;
uint32_t gLast = 0;
ParticleSlot gParticles[64];   // the scene's particles, in address order from the lowest
uint32_t gFirstParticle = 0;
SetSlot gSets[4];              // the scene's particles' own sets, likewise
uint32_t gFirstSet = 0;
std::vector<Vec3> gVectors(kRandomVectors), gDirections(kRandomVectors);

std::string hex(uint32_t v) {
    char b[12];
    std::snprintf(b, sizeof b, "%x", v);
    return b;
}

[[noreturn]] void fail(const std::string& why) {
    std::fprintf(stderr, "effect_frame_cli: %s\n", why.c_str());
    std::exit(2);
}

// The words of a cmd or raw: where a 3DS address in one is for us, and back.
bool isWords(const Object& o) { return o.kind == "cmd" || o.kind == "raw"; }
uint8_t* wordsAt(uint32_t a) {
    for (auto& o : gScene)
        if (isWords(o.second) && a >= o.first && a - o.first < o.second.bytes.size())
            return static_cast<uint8_t*>(o.second.host) + (a - o.first);
    return nullptr;
}
uint32_t wordsAddress(const void* p) {
    for (auto& o : gScene) {
        const uint8_t* const from = static_cast<const uint8_t*>(o.second.host);
        if (isWords(o.second) && p >= from && p <= from + o.second.bytes.size())
            return o.first + uint32_t(static_cast<const uint8_t*>(p) - from);
    }
    return p ? 0xBAD : 0;
}

uint32_t addressOf(const void* host) {
    if (!host)
        return 0;
    for (auto& o : gScene)
        if (o.second.host == host)
            return o.first;
    fail("a pointer to nothing in the scene");
}

void LoggingHeap::free(void* block) { gCalls.push_back("F" + hex(uint32_t(reinterpret_cast<uintptr_t>(block)))); }

template <class T> const char* kindOf();
template <> const char* kindOf<EffectSystem>() { return "sys"; }
template <> const char* kindOf<SetSlot>() { return "set"; }
template <> const char* kindOf<Slot288>() { return "own"; }
template <> const char* kindOf<EmitterSlot>() { return "emi"; }
template <> const char* kindOf<EmitterData>() { return "dat"; }
template <> const char* kindOf<EmitterRate>() { return "rate"; }
template <> const char* kindOf<EffectCurve>() { return "crv"; }
template <> const char* kindOf<ParticleSlot>() { return "par"; }
template <> const char* kindOf<EffectHeap>() { return "heap"; }
template <> const char* kindOf<ParticleAlpha>() { return "pa"; }
template <> const char* kindOf<ParticleScale>() { return "ps"; }
template <> const char* kindOf<EffectAnimation>() { return "anim"; }
template <> const char* kindOf<EmitterHandler>() { return "hnd"; }
template <> const char* kindOf<EffectShader>() { return "shd"; }
template <> const char* kindOf<EffectPrimitive>() { return "prm"; }

template <uint32_t N> uint32_t* slotStandIn(const EffectSystem::SlotCall& call) {
    gCalls.push_back("K" + hex(N) + "," + hex(addressOf(call.emitter)));
    *call.commands = 0x51070000 | N;
    return call.commands + 1;
}

// A pointer to one of the matrices an emitter or a particle holds (an emitter's +0x24 or +0x54, a particle's +0xD0 or
// +0x100), as the 3DS address and as ours.
const float* matrixAt(uint32_t a) {
    for (auto& o : gScene) {
        if (o.second.kind == "emi") {
            auto* e = static_cast<EmitterSlot*>(o.second.host);
            if (a == o.first + 0x24)
                return e->world;
            if (a == o.first + 0x54)
                return e->worldScaled;
        } else if (o.second.kind == "par") {
            auto* p = static_cast<ParticleSlot*>(o.second.host);
            if (a == o.first + 0xD0)
                return p->ownWorld;
            if (a == o.first + 0x100)
                return p->ownWorldScaled;
        }
    }
    fail("a matrix pointer to nothing in the scene: " + hex(a));
}
uint32_t matrixAddress(const float* m) {
    if (!m)
        return 0;
    for (auto& o : gScene) {
        if (o.second.kind == "emi") {
            auto* e = static_cast<EmitterSlot*>(o.second.host);
            if (m == e->world)
                return o.first + 0x24;
            if (m == e->worldScaled)
                return o.first + 0x54;
        } else if (o.second.kind == "par") {
            auto* p = static_cast<ParticleSlot*>(o.second.host);
            if (m == p->ownWorld)
                return o.first + 0xD0;
            if (m == p->ownWorldScaled)
                return o.first + 0x100;
        }
    }
    fail("a matrix pointer to nothing in the scene");
}

// Reads the members from an object's bytes.
struct Loader {
    const Object& o;
    uint32_t word(uint32_t off) const {
        uint32_t w;
        std::memcpy(&w, &o.bytes.at(off + 3) - 3, 4);
        return w;
    }
    void u8(uint32_t off, uint8_t& x) { x = o.bytes.at(off); }
    void s8(uint32_t off, int8_t& x) { x = int8_t(o.bytes.at(off)); }
    void u16(uint32_t off, uint16_t& x) { x = uint16_t(o.bytes.at(off) | o.bytes.at(off + 1) << 8); }
    void u32(uint32_t off, uint32_t& x) { x = word(off); }
    void u32s(uint32_t off, uint32_t* x, int n) {
        for (int i = 0; i < n; ++i)
            u32(off + 4 * uint32_t(i), x[i]);
    }
    void matrix(uint32_t off, const float*& m) {
        const uint32_t a = word(off);
        m = a ? matrixAt(a) : nullptr;
    }
    void s32(uint32_t off, int32_t& x) { x = int32_t(word(off)); }
    void f32(uint32_t off, float& x) { x = albw_f32_from_bits(word(off)); }
    void f32s(uint32_t off, float* x, int n) {
        for (int i = 0; i < n; ++i)
            f32(off + 4 * uint32_t(i), x[i]);
    }
    // A buffer's address, or the words of the scene there.
    void raw(uint32_t off, void*& p) {
        void* const words = wordsAt(word(off));
        p = words ? words : reinterpret_cast<void*>(uintptr_t(word(off)));
    }
    void words(uint32_t off, const uint32_t*& p) { p = reinterpret_cast<const uint32_t*>(wordsAt(word(off))); }
    // What a halfword of the object says how far on it is.
    template <class T> void on(uint32_t off, const T*& p) {
        uint16_t far;
        u16(off, far);
        p = far < o.bytes.size() ? reinterpret_cast<const T*>(o.bytes.data() + far) : nullptr;
    }
    void pulse(uint32_t off, const PulseData*& p) {
        uint16_t far;
        u16(off, far);
        if (far + 0xCu > o.bytes.size())
            return;
        p = new PulseData{albw_f32_from_bits(word(far)), albw_f32_from_bits(word(far + 4u)), int32_t(word(far + 8u))};
    }
    void trail(uint32_t off, const TrailData*& p) {
        uint16_t far;
        u16(off, far);
        if (far + 0x28u > o.bytes.size())
            return;
        const auto whole = [&](uint32_t at) { return int32_t(word(far + at)); };
        const auto real = [&](uint32_t at) { return albw_f32_from_bits(word(far + at)); };
        p = new TrailData{whole(0), whole(4), whole(8), whole(0xC), whole(0x10), real(0x14), real(0x18), whole(0x1C), real(0x20), real(0x24)};
    }
    void s16(uint32_t off, int16_t& x) { x = int16_t(o.bytes.at(off) | o.bytes.at(off + 1) << 8); }
    template <class T> void ptr(uint32_t off, T*& p) {
        const uint32_t a = word(off);
        if (!a) {
            p = nullptr;
            return;
        }
        auto it = gScene.find(a);
        if (it == gScene.end() || it->second.kind != kindOf<typename std::remove_const<T>::type>())
            fail("the pointer at +0x" + hex(off) + " of " + hex(o.at) + " is to no " +
                 kindOf<typename std::remove_const<T>::type>() + " in the scene");
        p = static_cast<T*>(it->second.host);
    }
    void offsets(uint32_t off, const float (*&p)[3]) {
        const uint32_t a = word(off);
        auto it = gScene.find(a);
        p = a && it != gScene.end() && it->second.kind == "off" ? static_cast<const float(*)[3]>(it->second.host)
                                                                : nullptr;
        if (a && !p)
            fail("the set's offsets are nothing in the scene");
    }
};

// Writes the members into the image.
struct Writer {
    BlockImage::Writer w;
    void u8(uint32_t off, uint8_t& x) { w.u8(off, x); }
    void s8(uint32_t off, int8_t& x) { w.u8(off, uint8_t(x)); }
    void u16(uint32_t off, uint16_t& x) {
        w.u8(off, uint8_t(x));
        w.u8(off + 1, uint8_t(x >> 8));
    }
    void u32(uint32_t off, uint32_t& x) { w.u32(off, x); }
    void u32s(uint32_t off, uint32_t* x, int n) {
        for (int i = 0; i < n; ++i)
            w.u32(off + 4 * uint32_t(i), x[i]);
    }
    void matrix(uint32_t off, const float*& m) { w.u32(off, matrixAddress(m)); }
    void s32(uint32_t off, int32_t& x) { w.u32(off, uint32_t(x)); }
    void f32(uint32_t off, float& x) { w.f32(off, x); }
    void f32s(uint32_t off, float* x, int n) {
        for (int i = 0; i < n; ++i)
            w.f32(off + 4 * uint32_t(i), x[i]);
    }
    void raw(uint32_t off, void*& p) {
        const uint32_t words = wordsAddress(p);
        w.u32(off, words == 0xBAD ? uint32_t(reinterpret_cast<uintptr_t>(p)) : words);
    }
    void words(uint32_t off, const uint32_t*& p) { w.u32(off, wordsAddress(p)); }
    template <class T> void ptr(uint32_t off, T*& p) { w.u32(off, addressOf(p)); }
    void offsets(uint32_t off, const float (*&p)[3]) { w.u32(off, addressOf(p)); }
};

// The shape stand-ins.
template <int I> ParticleSlot* shape(EmitterSlot* e) {
    gCalls.push_back("S" + hex(I) + "," + hex(addressOf(e)) + "," + hex(albw_f32_bits(e->world[3])) + "," +
                     hex(albw_f32_bits(e->world[7])) + "," + hex(albw_f32_bits(e->world[11])));
    const int n = gShapeCalls++ % 3;
    for (int k = 0; k < n && gPoolNext < gPool.size(); ++k) {
        ParticleSlot* p = gPool[gPoolNext++];
        p->prev = nullptr;
        p->next = e->headA;
        if (e->headA)
            e->headA->prev = p;
        else
            e->tailA = p;
        e->headA = p;
        e->countA = albw_s32_add(e->countA, 1);
        p->emitter = e;
        p->kind = 0;
        p->childSet = nullptr;
        p->data = e->data;
        p->position[0] = e->world[3];
        p->position[1] = e->world[7];
        p->position[2] = e->world[11];
    }
    return nullptr;
}
template <int I> void installShapes() {
    gEmitShapes[I] = shape<I>;
    installShapes<I + 1>();
}
template <> void installShapes<kEmitShapes>() {}

// The bytes each kind's object takes (curves and offsets: as many as given).
size_t sizeOf(const std::string& k) {
    static const std::map<std::string, size_t> kSizes = {{"sys", 0x4F8}, {"set", 0x5880}, {"own", 0x288}, {"emi", 0x2B0},
                                                        {"dat", 0x900}, {"rate", 0x10},   {"par", 0x158},
                                                        {"pa", 0x10},   {"ps", 0x18},    {"heap", 4},
                                                        {"hnd", 0x24},  {"shd", 0x10},
                                                        {"prm", 4},     {"rnd", 0x97C}};
    auto it = kSizes.find(k);
    return it == kSizes.end() ? 0 : it->second;
}

void* make(Object& o) {
    const std::string& k = o.kind;
    if (k == "sys")
        return new EffectSystem(EffectConfig());
    if (k == "set") {
        if (o.at < gFirstSet || (o.at - gFirstSet) % 0x5880 || (o.at - gFirstSet) / 0x5880 >= 4)
            fail("a set out of line with the others: " + hex(o.at));
        SetSlot* s = &gSets[(o.at - gFirstSet) / 0x5880];
        *s = SetSlot();
        return s;
    }
    if (k == "own")
        return new Slot288;
    if (k == "hnd")
        switch (Loader{o}.word(0)) {   // the game's own three, or the scene's
        case 0x006EFDE4: return static_cast<EmitterHandler*>(new Callback24A);
        case 0x006EFE34: return static_cast<EmitterHandler*>(new Callback24B);
        case 0x006EFE0C: return static_cast<EmitterHandler*>(new Callback24C);
        default: return static_cast<EmitterHandler*>(new TestHandler);
        }
    if (k == "emi")
        return new EmitterSlot;
    if (k == "dat")
        return new EmitterData;
    if (k == "rate")
        return new EmitterRate;
    if (k == "par") {
        if (o.at < gFirstParticle || (o.at - gFirstParticle) % 0x158 || (o.at - gFirstParticle) / 0x158 >= 64)
            fail("a particle out of line with the others: " + hex(o.at));
        ParticleSlot* p = &gParticles[(o.at - gFirstParticle) / 0x158];
        *p = ParticleSlot();
        return p;
    }
    if (k == "pa")
        return new ParticleAlpha;
    if (k == "ps")
        return new ParticleScale;
    if (k == "heap")
        return new LoggingHeap;
    if (k == "shd")
        return new EffectShader;
    if (k == "prm")
        return new EffectPrimitive;
    if (k == "rnd")
        return new EffectRenderer;
    if (k == "crv" || isWords(o) || k == "off" || k == "anim") {   // the bytes as they are in a 0x100-byte slot of zeros, as the scene places them
        void* p = std::calloc(o.bytes.size() / 4 + 0x40, 4);
        std::memcpy(p, o.bytes.data(), o.bytes.size());
        return p;
    }
    fail("no kind " + k);
}

template <class T> void load(Object& o) {
    Loader l{o};
    visit(l, *static_cast<T*>(o.host));
}

void loadScene() {
    for (auto& e : gScene) {
        Object& o = e.second;
        if (o.kind == "sys")
            load<EffectSystem>(o);
        else if (o.kind == "set")
            load<SetSlot>(o);
        else if (o.kind == "own")
            load<Slot288>(o);
        else if (o.kind == "emi")
            load<EmitterSlot>(o);
        else if (o.kind == "dat")
            load<EmitterData>(o);
        else if (o.kind == "rate")
            load<EmitterRate>(o);
        else if (o.kind == "par")
            load<ParticleSlot>(o);
        else if (o.kind == "pa")
            load<ParticleAlpha>(o);
        else if (o.kind == "ps")
            load<ParticleScale>(o);
        else if (o.kind == "shd") {
            EffectShader& s = *static_cast<EffectShader*>(o.host);
            const Loader l{o};
            s.binary.address3ds = l.word(4);
            s.binary.host = wordsAt(l.word(4));
            s.size = l.word(8);
        } else if (o.kind == "rnd") {
            const Loader l{o};
            for (uint32_t i = 0; i < 6; ++i) {
                EffectRenderer& r = *static_cast<EffectRenderer*>(o.host);
                CommandCopy& c = i < 3 ? r.lists[i] : r.lists2[i - 3];
                const uint32_t at = i < 3 ? 0x10 + 12 * i : 0x958 + 12 * (i - 3);
                c.list = reinterpret_cast<uint32_t*>(wordsAt(l.word(at)));
                c.count = l.word(at + 4);
            }
        } else if (o.kind == "hnd") {
            load<EmitterHandler>(o);
            if (auto* const h = dynamic_cast<TestHandler*>(static_cast<EmitterHandler*>(o.host)))
                h->kind = int32_t(Loader{o}.word(4));
        }
    }
}

template <class T> void write(BlockImage& image, Object& o) {
    Writer w{image.at(o.at)};
    visit(w, *static_cast<T*>(o.host));
}

std::string image() {
    BlockImage image;
    for (auto& e : gScene) {
        Object& o = e.second;
        if (o.kind == "sys")
            write<EffectSystem>(image, o);
        else if (o.kind == "set")
            write<SetSlot>(image, o);
        else if (o.kind == "own")
            write<Slot288>(image, o);
        else if (o.kind == "emi")
            write<EmitterSlot>(image, o);
        else if (o.kind == "par")
            write<ParticleSlot>(image, o);
        else if (o.kind == "pa")
            write<ParticleAlpha>(image, o);
        else if (o.kind == "ps")
            write<ParticleScale>(image, o);
        else if (o.kind == "hnd")
            write<EmitterHandler>(image, o);
        else if (o.kind == "cmd")
            image.at(o.at).bytes(0, static_cast<uint8_t*>(o.host), o.bytes.size());
    }
    std::ostringstream out;
    image.print(out);
    return out.str();
}

template <class T> std::string marks(uint32_t size) {
    Object o{kindOf<T>(), 0x10000, std::vector<uint8_t>(size), nullptr};
    gScene.clear();
    gFirstParticle = gFirstSet = 0x10000;
    T* t = static_cast<T*>(make(o));
    o.host = t;
    gScene[o.at] = o;
    Loader l{o};
    visit(l, *t);
    BlockImage image;
    Writer w{image.at(0x10000)};
    visit(w, *t);
    std::ostringstream out;
    image.print(out);
    const std::string s = out.str();
    return std::string(kindOf<T>()) + ":" + s.substr(s.rfind(':') + 1);
}

}  // namespace

// The handlers' own steps and draws, on the scene's handler object.
template <class H> void stepAndDrawAs(EmitterSlot* e, EmitterHandler& scene, bool step, bool held, uint32_t* commands) {
    H h;
    static_cast<EmitterHandler&>(h) = scene;
    if (step)
        h.step(e);
    if (e->m20 != -1 || !step) {
        commands = h.draw(commands, e, held);
        gCalls.push_back("A" + hex(wordsAddress(commands)));
        if (step && std::is_same<H, Callback24B>::value && e->data->kind == 1 && (e->data->childFlags & kHasChildren))
            gCalls.push_back("A" + hex(wordsAddress(h.drawChildren(commands, e, held))));
    }
    scene = h;
}
void stepAndDraw(EmitterSlot* e, EmitterHandler& scene, uint32_t kind, bool step, bool held, uint32_t cmds) {
    uint32_t* const commands = reinterpret_cast<uint32_t*>(wordsAt(cmds));
    if (kind & 4)
        stepAndDrawAs<Callback24B>(e, scene, step, held, commands);
    else if (kind & 2)
        stepAndDrawAs<Callback24C>(e, scene, step, held, commands);
    else
        stepAndDrawAs<Callback24A>(e, scene, step, held, commands);
}

// The handlers' slots +0x18 and +0x1C.
template <class H> void moveAs(EmitterSlot* e, EmitterHandler& scene, bool children) {
    H h;
    static_cast<EmitterHandler&>(h) = scene;
    children ? h.moveChildren(e) : h.moveParticles(e);
    scene = h;
}

uint32_t crc32(const uint8_t* p, size_t n) {
    uint32_t c = 0xFFFFFFFF;
    for (size_t i = 0; i < n; ++i) {
        c ^= p[i];
        for (int k = 0; k < 8; ++k)
            c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0);
    }
    return ~c;
}

void drawChildrenOf(EmitterSlot* e, EmitterHandler& scene, bool held, uint32_t cmds) {
    Callback24B h;
    static_cast<EmitterHandler&>(h) = scene;
    gCalls.push_back("A" + hex(wordsAddress(h.drawChildren(reinterpret_cast<uint32_t*>(wordsAt(cmds)), e, held))));
    scene = h;
}

int main() {
    std::string why;
    if (!albw::enter_game_float_mode(&why))
        fail(why);
    ParticleSlot* (*realShapes[kEmitShapes])(EmitterSlot*);
    std::memcpy(realShapes, gEmitShapes, sizeof realShapes);
    installShapes<0>();
    albw_test::loadGameTablesFromEnv();   // shapes 5 and 6's point lists; without them those shapes stop
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream in(line);
        std::string fn, word;
        in >> fn;
        if (fn == "layout") {
            std::cout << marks<EffectSystem>(0x4F8) << ' ' << marks<SetSlot>(0x5880) << ' '
                      << marks<Slot288>(0x288) << ' '
                      << marks<EmitterSlot>(0x2B0) << ' ' << marks<ParticleSlot>(0x158) << ' '
                      << marks<ParticleAlpha>(0x10) << ' ' << marks<ParticleScale>(0x18) << ' '
                      << marks<EmitterHandler>(0x24) << '\n';
            continue;
        }
        if (fn == "shapes") {
            std::memcpy(gEmitShapes, realShapes, sizeof realShapes);
            continue;
        }
        if (fn == "tables") {
            std::string h;
            static float weights[kWeights];
            const struct {
                float* to;
                uint32_t count;
            } tables[3] = {{&gVectors[0].x, kRandomVectors * 3}, {&gDirections[0].x, kRandomVectors * 3}, {weights, kWeights}};
            for (int k = 0; k < 3; ++k) {
                if (!(in >> h) && k == 2)
                    break;
                if (h.size() != tables[k].count * 8)
                    fail("a table of the wrong size");
                std::vector<uint8_t> bytes(h.size() / 2);
                for (size_t i = 0; i < bytes.size(); ++i)
                    bytes[i] = uint8_t(std::stoul(h.substr(2 * i, 2), nullptr, 16));
                for (uint32_t i = 0; i < tables[k].count; ++i) {
                    uint32_t w;
                    std::memcpy(&w, &bytes[4 * i], 4);   // little-endian, as the hosts we build on are
                    tables[k].to[i] = albw_f32_from_bits(w);
                }
                if (k == 2)
                    gWeights = weights;
            }
            gRandomVectors = gVectors.data();
            gRandomDirections = gDirections.data();
            continue;
        }
        uint32_t target = 0;
        in >> std::hex >> target >> std::dec;
        gScene.clear();
        gCalls.clear();
        gPool.clear();
        gPoolNext = 0;
        gShapeCalls = 0;
        gLast = 0;
        std::vector<uint32_t> pool;
        int times = 1;
        uint32_t arg = 0;
        uint32_t number = 0, block = 0, cmds = 0, rendererAt = 0;
        std::vector<uint32_t> drawWords;
        bool erand = false, sum = false;
        std::vector<Object> objects;
        while (in >> word) {
            if (word.compare(0, 5, "last=") == 0) {
                gLast = uint32_t(std::stoul(word.substr(5), nullptr, 16));
                continue;
            }
            if (word.compare(0, 4, "arg=") == 0) {
                arg = uint32_t(std::stoul(word.substr(4), nullptr, 16));
                continue;
            }
            if (word.compare(0, 6, "erand=") == 0) {
                std::istringstream r(word.substr(6));
                std::string a;
                for (uint32_t& w : effectRandom().state) {
                    std::getline(r, a, ',');
                    w = uint32_t(std::stoul(a, nullptr, 16));
                }
                erand = true;
                continue;
            }
            const size_t is = word.find('=');
            const std::string name = word.substr(0, is);
            if (name == "n" || name == "block" || name == "cmds" || name == "renderer") {
                (name == "n" ? number : name == "block" ? block : name == "cmds" ? cmds : rendererAt) =
                    uint32_t(std::stoul(word.substr(is + 1), nullptr, 16));
                continue;
            }
            if (name == "sum") {
                sum = true;
                continue;
            }
            if (name == "draw") {
                std::istringstream r(word.substr(is + 1));
                for (std::string a; std::getline(r, a, ',');)
                    drawWords.push_back(uint32_t(std::stoul(a, nullptr, 16)));
                continue;
            }
            if (word.compare(0, 6, "times=") == 0) {
                times = std::stoi(word.substr(6));
                continue;
            }
            if (word.compare(0, 5, "pool=") == 0) {
                std::istringstream p(word.substr(5));
                for (std::string a; std::getline(p, a, ',');)
                    if (!a.empty())
                        pool.push_back(uint32_t(std::stoul(a, nullptr, 16)));
                continue;
            }
            const size_t at = word.find('@'), eq = word.find('=');
            Object o;
            o.kind = word.substr(0, at);
            o.at = uint32_t(std::stoul(word.substr(at + 1, eq - at - 1), nullptr, 16));
            o.bytes.assign(sizeOf(o.kind), 0);
            std::istringstream chunks(word.substr(eq + 1));
            for (std::string c; std::getline(chunks, c, '/');) {
                const size_t colon = c.find(':');
                if (colon == std::string::npos)
                    continue;
                const uint32_t off = uint32_t(std::stoul(c.substr(0, colon), nullptr, 16));
                const std::string h = c.substr(colon + 1);
                if (o.bytes.size() < off + h.size() / 2)
                    o.bytes.resize(off + h.size() / 2, 0);
                for (size_t i = 0; i + 1 < h.size(); i += 2)
                    o.bytes[off + i / 2] = uint8_t(std::stoul(h.substr(i, 2), nullptr, 16));
            }
            objects.push_back(o);
        }
        gFirstParticle = 0xFFFFFFFFu;
        gFirstSet = 0xFFFFFFFFu;
        for (const Object& o : objects) {
            if (o.kind == "par" && o.at < gFirstParticle)
                gFirstParticle = o.at;
            if (o.kind == "set" && o.at < gFirstSet)
                gFirstSet = o.at;
        }
        for (Object& o : objects) {
            gScene[o.at] = o;
            gScene[o.at].host = make(gScene[o.at]);
        }
        loadScene();
        gRenderer = rendererAt ? static_cast<EffectRenderer*>(gScene.at(rendererAt).host) : nullptr;
        ParticleDraw& draw = gParticleDraw;
        if (!drawWords.empty()) {
            draw.at = reinterpret_cast<uint32_t*>(wordsAt(drawWords[0]));
            draw.waiting = drawWords[1];
            draw.drawn = drawWords[2];
            draw.m0C = drawWords[3];
            draw.constantColor = int32_t(drawWords[4]);
            draw.color = int32_t(drawWords[5]);
            draw.which = int32_t(drawWords[6]);
            draw.m30[0] = albw_f32_from_bits(drawWords[12]);
            draw.m30[1] = albw_f32_from_bits(drawWords[13]);
            for (auto& o : gScene)
                if (o.second.kind == "sys") {
                    EffectSystem& s = *static_cast<EffectSystem*>(o.second.host);
                    static const EffectSystem::SlotHandler kSlots[3] = {nullptr, slotStandIn<1>, slotStandIn<2>};
                    const Loader l{o.second};
                    s.m4B8 = int32_t(l.word(0x4B8));
                    s.m4BC = int32_t(l.word(0x4BC));
                    for (uint32_t i = 0; i < 8; ++i)
                        s.slotWords[i] = kSlots[l.word(0x4C0 + 4 * i)];
                }
        }
        for (uint32_t a : pool)
            gPool.push_back(static_cast<ParticleSlot*>(gScene.at(a).host));
        gLastSystem = gLast ? static_cast<EffectSystem*>(gScene.at(gLast).host) : nullptr;
        albw_crt::game_errno() = 0;
        void* t = gScene.at(target).host;
        for (int n = 0; n < times; ++n) {
            if (n && static_cast<EmitterSlot*>(t)->m20 == -1)
                break;
            if (fn == "release")
                releaseParticle(static_cast<ParticleSlot*>(t));
            else if (fn == "unlinkset")
                unlinkSet(gLastSystem, static_cast<SetSlot*>(t));
            else if (fn == "kill")
                killEmitter(gLastSystem, static_cast<EmitterSlot*>(t));
            else if (fn == "animate")
                animateEmitter(nullptr, static_cast<EmitterSlot*>(t));
            else if (fn == "jitter")
                jitterEmitter(static_cast<EmitterSlot*>(t));
            else if (fn == "distance")
                emitOverDistance(nullptr, static_cast<EmitterSlot*>(t)->data, static_cast<EmitterSlot*>(t));
            else if (fn == "update")
                updateEmitter(gLastSystem, static_cast<EmitterSlot*>(t));
            else if (fn == "take")
                gCalls.push_back("P" + hex(addressOf(takeParticle(static_cast<EffectSystem*>(t), int32_t(arg)))));
            else if (fn == "link")
                linkParticle(static_cast<EmitterSlot*>(t), static_cast<ParticleSlot*>(gScene.at(arg).host));
            else if (fn == "start")
                startParticle(static_cast<EmitterSlot*>(t), static_cast<ParticleSlot*>(gScene.at(arg).host));
            else if (fn == "simple")
                startSimpleParticle(static_cast<EmitterSlot*>(t), static_cast<ParticleSlot*>(gScene.at(arg).host));
            else if (fn == "step")
                gParticleSteps[arg](static_cast<ParticleSlot*>(t));
            else if (fn == "color")
                colorOverLife(static_cast<ParticleSlot*>(t), int(arg));
            else if (fn == "field")
                gCalls.push_back("A" + hex(wordsAddress(gParticleFields[number](
                                           static_cast<EmitterSlot*>(t), static_cast<ParticleSlot*>(gScene.at(arg).host), wordsAt(block)))));
            else if (fn == "begin")
                gCalls.push_back("A" + hex(uint32_t(beginParticles(static_cast<EmitterHandler*>(gScene.at(arg).host),
                                                                   reinterpret_cast<uint32_t*>(wordsAt(cmds)),
                                                                   static_cast<EmitterSlot*>(t), int32_t(number)))));
            else if (fn == "simplestep")
                updateSimpleEmitter(gLastSystem, static_cast<EmitterSlot*>(t));
            else if (fn == "draw" || fn == "frame")
                stepAndDraw(static_cast<EmitterSlot*>(t), *static_cast<EmitterHandler*>(gScene.at(arg).host), number & 6, fn == "frame",
                            number & 1, cmds);
            else if (fn == "trails") {
                EmitterHandler& h = *static_cast<EmitterHandler*>(gScene.at(arg).host);
                gCalls.push_back("A" + hex(wordsAddress((number ? drawRibbon : drawTrails)(
                                           &h, reinterpret_cast<uint32_t*>(wordsAt(cmds)), static_cast<EmitterSlot*>(t)))));
            } else if (fn == "corners")
                gCalls.push_back("A" + hex(wordsAddress(putTrailCorners(reinterpret_cast<uint32_t*>(wordsAt(cmds)),
                                                                        arg ? static_cast<SetSlot*>(gScene.at(arg).host) : nullptr, 0, 1.0f,
                                                                        0.0f))));
            else if (fn == "state") {
                const int32_t colors[2] = {0, 1};
                gCalls.push_back("A" + hex(wordsAddress((number & 1 ? putRibbonState : putTrailState)(
                                           reinterpret_cast<uint32_t*>(wordsAt(cmds)),
                                           arg ? static_cast<ParticleSlot*>(gScene.at(arg).host) : nullptr, {{1.0f, 1.0f, 1.0f}, colors},
                                           number >> 1 & 1))));
            } else if (fn == "move") {
                EmitterHandler& h = *static_cast<EmitterHandler*>(gScene.at(arg).host);
                (number & 4 ? moveAs<Callback24B> : number & 2 ? moveAs<Callback24C> : moveAs<Callback24A>)(static_cast<EmitterSlot*>(t), h,
                                                                                                           number & 1);
            } else if (fn == "ahead")
                static_cast<Slot288*>(t)->runAhead(int32_t(arg));
            else if (fn == "ended")
                static_cast<Slot288*>(t)->system->endSet(*static_cast<Slot288*>(t));
            else if (fn == "place") {
                Slot288& s = *static_cast<Slot288*>(t);
                float m[12];
                if (!number)
                    std::memcpy(m, wordsAt(cmds), sizeof m);
                s.setMatrix(number ? s.matrix : m);
            } else if (fn == "leave")
                leaveBehind(static_cast<EmitterSlot*>(t), static_cast<ParticleSlot*>(gScene.at(arg).host));
            else if (fn == "children")
                drawChildrenOf(static_cast<EmitterSlot*>(t), *static_cast<EmitterHandler*>(gScene.at(arg).host), number & 1, cmds);
            else if (fn == "write")
                gParticleWriters[number](static_cast<ParticleSlot*>(t));
            else if (fn == "end")
                gCalls.push_back("A" + hex(wordsAddress(endParticles(static_cast<EmitterHandler*>(t)))));
            else if (fn == "shape") {
                static ParticleSlot* (*const kShapes[kEmitShapes])(EmitterSlot*) = {
                    emitPoint,    emitCircle, emitSpacedCircle, emitDisc, emitSphere, emitSolid,      emitSpread,
                    emitBall,     emitCylinder, emitTube,       emitBoxFaces, emitBox, emitLine,      emitSpacedLine,
                    emitRectangle};
                if (arg >= uint32_t(kEmitShapes))
                    fail("no shape " + hex(arg));
                gCalls.push_back("P" + hex(addressOf(kShapes[arg](static_cast<EmitterSlot*>(t)))));
            }
            else
                fail("no function " + fn);
            if (sum && static_cast<EmitterSlot*>(t)->m20 != -1) {   // not after a step that ended it
                const Object& room = std::prev(gScene.upper_bound(cmds))->second;
                gCalls.push_back("C" + hex(crc32(static_cast<uint8_t*>(room.host), room.bytes.size())));
            }
        }
        if (!drawWords.empty()) {
            std::string d = "D" + hex(wordsAddress(draw.at));
            for (uint32_t w : {draw.waiting, draw.drawn, draw.m0C, uint32_t(draw.constantColor), uint32_t(draw.color),
                               uint32_t(draw.which), albw_f32_bits(draw.m30[0]), albw_f32_bits(draw.m30[1])})
                d += "," + hex(w);
            gCalls.push_back(d);
        }
        if (erand) {
            const uint32_t* r = effectRandom().state;
            gCalls.push_back("R" + hex(r[0]) + "," + hex(r[1]) + "," + hex(r[2]) + "," + hex(r[3]));
        }
        std::string calls;
        for (const std::string& c : gCalls)
            calls += (calls.empty() ? "" : ";") + c;
        std::cout << (calls.empty() ? "-" : calls) << ' ' << albw_crt::game_errno() << ' ' << image() << '\n';
        std::cout.flush();
    }
    return 0;
}
