// Our side of startup_effect.py's operations (the effect system and its per-frame work), run from startup_cli.cpp.
#include "effect_ops.h"

#include <cstddef>
#include <cstdio>
#include <new>
#include <sstream>

#include "block_image.h"
#include "game/effect/effect_heap.h"
#include "game/effect/effect_holder.h"
#include "game/effect/effect_system.h"
#include "game/effect/effect_tables.h"
#include "game/sead/exp_heap.h"
#include "game/sead/task_mgr.h"
#include "sound_image.h"

namespace objtest {

namespace {

using namespace albw::effect;

constexpr uint32_t kAt = 0x20070000;   // arm_original.HEAP + 0x70000 (startup_effect.py's AT)
constexpr uint32_t kAdapter3ds = kAt;  // the effect heap
constexpr uint32_t kSineTable = 0x006BE07C;

std::string hex(uint64_t v) {
    char b[24];
    std::snprintf(b, sizeof b, "%llx", static_cast<unsigned long long>(v));
    return b;
}
uint32_t addr(const void* p) { return p ? sead::Heap::address3ds(p) : 0; }

sead::Heap* gHeap = nullptr;           // the heap 'eheap' made
EffectHeap gAdapter(nullptr);
EffectConfig gConfig;
EffectSystem* gSystem = nullptr;
std::vector<std::string>* gCalls = nullptr;

std::string print(BlockImage& image) {
    std::ostringstream out;
    image.print(out);
    return out.str();
}

// The effect heap's 3DS address: the test's own, or the holder's at its +0x1C.
uint32_t adapter3ds(const EffectHeap* h) {
    if (h == &gAdapter)
        return kAdapter3ds;
    const EffectHolder* holder = EffectHolder::sInstance;
    return holder && h == &holder->heap ? addr(holder) + 0x1C : 0;
}

// The 0x60 bytes of a record; the bytes 0x003F35A8 leaves are what the original's stack held, which the test clears.
void record(const BlockImage::Writer& w, const Record60& r) {
    for (uint32_t i = 0; i < 0x60; i += 4)
        w.u32(i, 0);
    w.u32(0x00, addr(r.buffers[0]));
    w.u32(0x04, addr(r.buffers[1]));
    w.u32(0x08, r.m08[0]);
    w.u32(0x0C, r.m08[1]);
    w.u32(0x10, r.m10[0]);
    w.u32(0x14, r.m10[1]);
    w.u32(0x28, r.m28);
    w.u32(0x2C, r.m2C);
    w.u32(0x30, adapter3ds(r.heap));
    for (uint32_t i = 0; i < 4; ++i)
        w.u8(0x34 + i, r.b34[i]);
    w.u8(0x38, r.held[0]);
    w.u8(0x39, r.held[1]);
    w.u32(0x40, r.m40);
    w.u32(0x44, r.m44);
    w.u32(0x48, r.m48);
    w.u32(0x4C, r.m4C);
}

void rendererHalf(const BlockImage::Writer& w, const RendererHalf& h) {
    w.u32(0, h.m000);
    w.bytes(4, h.cleared, sizeof h.cleared);
    for (uint32_t i = 0; i < 12; ++i) {
        w.u8(0x154 + i, h.bytes[i]);
        const RendererSlot70& s = h.slots70[i];
        const BlockImage::Writer t = w.sub(0x160 + 0x70 * i);
        t.u32(0, s.m00);
        for (uint32_t k = 0; k < 12; ++k) {
            t.u8(4 + k, s.b[k]);
            t.u32(0x10 + 4 * k, s.a[k]);
            t.u32(0x40 + 4 * k, uint32_t(s.c[k]));
        }
        const RendererSlot14& f = h.slots14[i];
        const BlockImage::Writer u = w.sub(0x6A0 + 0x14 * i);
        u.u8(0, f.b0);
        for (uint32_t k = 0; k < 4; ++k)
            u.f32(4 + 4 * k, f.f[k]);
    }
}

void triples(const BlockImage::Writer& w, const uint32_t (*t)[3], uint32_t n) {
    for (uint32_t i = 0; i < n; ++i)
        for (uint32_t k = 0; k < 3; ++k)
            w.u32(12 * i + 4 * k, t[i][k]);
}

void renderer(BlockImage& image, const EffectRenderer& r) {
    const BlockImage::Writer w = image.block(&r);
    w.u32(0, r.m000);
    w.u8(4, r.b004);
    w.u32(8, r.m008);
    w.u32(0xC, r.m00C);
    triples(w.sub(0x10), r.triples, 3);
    triples(w.sub(0x34), r.list, 30);
    for (uint32_t i = 0; i < 3; ++i) {
        const BlockImage::Writer m = w.sub(0x19C + 8 * i);
        m.u8(0, r.marks[i].a);
        m.u8(1, r.marks[i].b);
        m.u8(2, r.marks[i].c);
        m.u8(3, r.marks[i].d);
        m.u32(4, r.marks[i].w);
    }
    rendererHalf(w.sub(0x1B4), r.first);
    w.u32(0x944, r.m944);
    w.u32(0x948, r.m948);
    w.u8(0x94C, r.b94C);
    w.u32(0x950, r.m950);
    w.u32(0x954, r.m954);
    triples(w.sub(0x958), r.triples2, 3);
    w.u32(0x97C, r.m97C);
    w.u32(0x980, r.m980);
    w.u8(0x984, r.b984);
    rendererHalf(w.sub(0x988), r.second);
}

// The slot words' functions and the 3DS addresses the original's side gives them: the holder's (0x002E361C), and
// stand-ins the 'eword' op sets for any other address it is given.
template <int K>
void standIn() {}
constexpr int kStandIns = 8;
const EffectSystem::SlotHandler kStandIn[kStandIns] = {standIn<0>, standIn<1>, standIn<2>, standIn<3>,
                                                       standIn<4>, standIn<5>, standIn<6>, standIn<7>};
uint32_t gStandInAddress[kStandIns] = {};

EffectSystem::SlotHandler handlerFor(uint32_t address) {
    if (address == 0)
        return nullptr;
    if (address == 0x002E361C)
        return holderSlotHandler;
    for (int i = 0; i < kStandIns; ++i)
        if (gStandInAddress[i] == address || gStandInAddress[i] == 0) {
            gStandInAddress[i] = address;
            return kStandIn[i];
        }
    return nullptr;
}

uint32_t handlerAddress(EffectSystem::SlotHandler h) {
    if (!h)
        return 0;
    if (h == holderSlotHandler)
        return 0x002E361C;
    for (int i = 0; i < kStandIns; ++i)
        if (h == kStandIn[i])
            return gStandInAddress[i];
    return 0xFFFFFFFF;
}

void writeSystem(BlockImage& image, const EffectSystem& s, bool rendererMade) {
    const BlockImage::Writer w = image.block(&s);
    w.u32(0, 0x006EFE74);
    w.u8(4, s.ready);
    if (!s.heap)
        return;
    const uint32_t slots = addr(s.slots288);
    w.u32(0x008, adapter3ds(s.heap));
    w.u32(0x00C, addr(s.table));
    w.u32(0x010, uint32_t(s.words));
    w.u32(0x014, slots);
    w.u32(0x018, uint32_t(s.slotsC));
    w.u32(0x01C, s.slotsCLast);
    for (uint32_t i = 0; i < 64; ++i) {
        w.ptr(0x20 + 4 * i, s.emitterLists[i]);
        w.ptr(0x340 + 4 * i, s.setLists[i]);
    }
    w.bytes(0x120, s.block120, 0x100);
    w.bytes(0x220, s.block220, 0x100);
    w.u32(0x320, addr(s.emitters));
    w.u32(0x324, s.m324);
    w.u32(0x328, uint32_t(s.emitterCount));
    w.u32(0x32C, addr(s.particles));
    w.u32(0x330, s.m330);
    w.u32(0x334, addr(s.particleTable10));
    w.u32(0x338, addr(s.particleTable18));
    w.u32(0x33C, addr(s.sets));
    w.u32(0x440, s.m440);
    w.u32(0x444, s.m444);
    w.u32(0x448, uint32_t(s.emitterMax));
    w.u32(0x44C, uint32_t(s.particleMax));
    w.u32(0x450, uint32_t(s.setMax));
    w.u32(0x454, s.emitterLast);
    w.u32(0x458, s.particleLast);
    w.u32(0x45C, s.setLast);
    const uint32_t zeros[9][2] = {{0x460, s.m460}, {0x464, s.m464}, {0x468, s.m468}, {0x46C, s.m46C}, {0x470, s.m470},
                                  {0x474, uint32_t(s.m474)}, {0x47C, s.m47C}, {0x480, s.m480}, {0x490, s.m490}};
    for (const auto& z : zeros)
        w.u32(z[0], z[1]);
    for (uint32_t i = 0; i < 3; ++i) {
        w.u32(0x494 + 4 * i, addr(s.callbacks[i]));
        w.u32(0x4A8 + 4 * i, addr(s.callbacks[i]));
    }
    w.u32(0x4A0, addr(s.table));
    w.u32(0x4A4, slots);
    w.u32(0x4B8, uint32_t(s.m4B8));
    w.u32(0x4BC, uint32_t(s.m4BC));
    for (uint32_t i = 0; i < 8; ++i)
        w.u32(0x4C0 + 4 * i, handlerAddress(s.slotWords[i]));
    w.u32(0x4E4, s.m4E4);
    w.u32(0x4E8, s.m4E8);
    w.u32(0x4EC, s.m4EC);
    w.u32(0x4F0, s.m4F0);

    if (s.table) {
        const BlockImage::Writer t = image.block(s.table);
        for (uint32_t i = 0; i < (uint32_t(s.words) << 2) + 0x40; ++i)
            t.u8(i, s.table[i]);
    }
    if (s.slots288) {
        const BlockImage::Writer t = image.block(s.slots288);
        for (int32_t i = 0; i < s.slotsC; ++i) {
            const Slot288& e = s.slots288[i];
            const BlockImage::Writer x = t.sub(0x288 * uint32_t(i));
            x.u32(0, e.system == &s ? addr(&s) : 0);
            x.u32(4, e.m04);
            x.u32(8, e.m08);
            x.u32(0xC, e.m0C);
            for (uint32_t k = 0; k < 16; ++k)
                x.u32(0x10 + 4 * k, e.words[k]);
            x.f32(0x22C, e.m22C);
            x.f32(0x230, e.m230);
            x.f32(0x234, e.m234);
            x.f32(0x238, e.m238);
            x.f32(0x264, e.m264);
            x.f32(0x268, e.m268);
            x.f32(0x26C, e.m26C);
            x.u32(0x274, e.m274);
        }
    }
    if (s.emitters) {
        const BlockImage::Writer t = image.block(s.emitters);
        for (int32_t i = 0; i < s.emitterMax; ++i) {
            const BlockImage::Writer x = t.sub(0x2B0 * uint32_t(i));
            x.u32(0xD4, s.emitters[i].mD4);
            record(x.sub(0x23C), s.emitters[i].record);
        }
    }
    if (s.particles) {
        const BlockImage::Writer t = image.block(s.particles);
        const uint32_t t10 = addr(s.particleTable10), t18 = addr(s.particleTable18);
        for (int32_t i = 0; i < s.particleMax; ++i) {
            const BlockImage::Writer x = t.sub(0x158 * uint32_t(i));
            const ParticleSlot& p = s.particles[i];
            // A table not made: the original's offset from address 0 (docs/fixes.md); ours is null.
            x.u32(0x60, p.m60 ? t10 + uint32_t(p.m60 - s.particleTable10) : 16u * uint32_t(i));
            x.u32(0x6C, p.m6C ? t18 + uint32_t(p.m6C - s.particleTable18) : 24u * uint32_t(i));
            x.u32(0x138, p.m138);
        }
    }
    if (s.particleTable10)
        image.block(s.particleTable10);
    if (s.particleTable18)
        image.block(s.particleTable18);
    static const uint32_t kSecond = 0x006EFDD4;
    for (const Callback24* c : s.callbacks) {
        if (!c)
            continue;
        const BlockImage::Writer x = image.block(c);
        x.u32(0, c->vtable3ds);
        x.u32(4, kSecond);
        x.u32(8, c->m08);
        x.u32(0x10, c->m10);
        x.u32(0x14, c->m14);
        x.u8(0x18, c->b18);
        x.u8(0x19, c->b19);
        x.f32(0x20, c->m20);
    }
    if (s.sets) {
        const BlockImage::Writer t = image.block(s.sets);
        for (int32_t i = 0; i < s.setMax; ++i) {
            const BlockImage::Writer x = t.sub(0x5880 * uint32_t(i));
            x.u32(4, uint32_t(s.sets[i].liveEmitters));
            x.u32(8, s.sets[i].m08);
            x.u32(0x5814, s.sets[i].m5814);
            x.u32(0x587C, s.sets[i].m587C);
        }
    }
    if (gRandomVectors) {
        const BlockImage::Writer t = image.block(gRandomVectors);
        for (uint32_t i = 0; i < kRandomVectors; ++i) {
            t.f32(12 * i, gRandomVectors[i].x);
            t.f32(12 * i + 4, gRandomVectors[i].y);
            t.f32(12 * i + 8, gRandomVectors[i].z);
        }
    }
    if (gRandomDirections) {
        const BlockImage::Writer t = image.block(gRandomDirections);
        for (uint32_t i = 0; i < kRandomVectors; ++i) {
            t.f32(12 * i, gRandomDirections[i].x);
            t.f32(12 * i + 4, gRandomDirections[i].y);
            t.f32(12 * i + 8, gRandomDirections[i].z);
        }
    }
    if (gWeights) {
        const BlockImage::Writer t = image.block(gWeights);
        for (uint32_t i = 0; i < kWeights; ++i)
            t.f32(4 * i, gWeights[i]);
    }
    if (rendererMade && gRenderer)
        renderer(image, *gRenderer);
}

void globals(BlockImage& image) {
    image.at(0x00716270).u32(0, addr(gRenderer));
    image.at(0x00716288).u32(0, addr(gLastSystem));
    image.at(0x007162C0).u32(0, addr(gWeights));
    const BlockImage::Writer v = image.at(0x00716454);
    v.u32(0, addr(gRandomVectors));
    v.u32(4, addr(gRandomDirections));
}

void rendererSetUpLogged(EffectRenderer* r, EffectHeap* heap, uint32_t word, uint8_t flag) {
    gCalls->push_back("R" + hex(addr(r)) + "," + hex(adapter3ds(heap)) + "," + hex(word) + "," + hex(flag));
}

void holderStartLogged(EffectHolder* h) { gCalls->push_back("S" + hex(addr(h))); }

// The holder's bytes: those 0x002E38E0 writes, and with `setUp` those 0x002E2F78 adds (the slots' bytes +5 to +7
// are never written).
void writeHolder(BlockImage& image, const EffectHolder& h, bool setUp) {
    const BlockImage::Writer w = image.block(&h);
    sound_image::disposer(w, 0x006EF780, h.singletonDisposer);
    w.u32(0x10, addr(h.system));
    w.u32(0x14, h.m14);
    w.u32(0x18, h.m18);
    w.u32(0x1C, 0x006D1A70);
    w.u32(0x20, addr(h.heap.heap));
    w.u32(0x24, 0x006D1A70);
    w.u32(0x28, addr(h.heap2.heap));
    w.u32(0x2C, h.heapCount);
    w.u32(0x30, h.heaps ? addr(reinterpret_cast<const uint8_t*>(h.heaps) - offsetof(EffectHeapPair, heaps)) + 8u : 0);
    w.u8(0xA0, h.bA0);
    w.u8(0xA1, h.bA1);
    for (uint32_t i = 0; i < 4; ++i) {
        const EffectPool& p = h.pools[i];
        const BlockImage::Writer x = w.sub(0xA4 + 0x14 * i);
        x.u32(0, p.m00);
        x.u32(4, p.count);
        x.u32(8, addr(p.entries));
        x.u32(0xC, p.m0C);
        x.u32(0x10, p.m10);
    }
    if (!setUp)
        return;
    for (uint32_t i = 0; i < 12; ++i) {
        w.u32(0x34 + 8 * i, w.address() + 0xA4 + 0x14 * uint32_t(h.uses[i].pool - h.pools));
        w.u8(0x38 + 8 * i, h.uses[i].flag);
    }
    w.u32(0x94, addr(h.blocks[0]));
    w.u32(0x98, addr(h.blocks[1]));
    w.u32(0x9C, h.m9C);
}

}  // namespace

bool effectOp(const std::string& text, sead::GameFrameworkCtr* fw, std::vector<std::string>& calls,
              std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    std::stringstream in(text);
    std::string op;
    in >> op;
    static const char* const kOps[] = {"eheap", "efill", "ecfg", "esys", "eword", "erec", "esine", "ehold", "emake"};
    bool known = false;
    for (const char* k : kOps)
        known = known || op == k;
    if (!known)
        return false;
    std::vector<std::string> words;
    for (std::string w; in >> w;)
        words.push_back(w);
    auto x = [&](size_t i) { return i < words.size() ? uint32_t(std::stoul(words[i], nullptr, 16)) : 0u; };
    sead::TaskMgr* tm = fw ? fw->taskMgr : nullptr;
    gCalls = &calls;
    gRendererSetUp = rendererSetUpLogged;
    answer = "-";

    if (op == "eheap") {
        sead::Heap* heap = sead::ExpHeap::create(x(0), "TestHeap", tm->heaps[0], 1, false);
        answer = hex(heap ? heap->start : 0);
        gHeap = heap;
        gAdapter.heap = words.size() < 2 || x(1) ? heap : nullptr;
        heaps.push_back(tm->heaps[0]);
        return true;
    }
    if (op == "efill") {
        const uint32_t room = gHeap->getMaxAllocatableSize(4);
        if (room > x(0))
            sead::allocFromHeap(room - x(0), gHeap, 4, room - x(0));
        answer = hex(gHeap->getMaxAllocatableSize(4));
        return true;
    }
    if (op == "ecfg") {
        gConfig.emitters = int32_t(x(0));
        gConfig.particles = int32_t(x(1));
        gConfig.slotsC = int32_t(x(2));
        gConfig.words = int32_t(x(3));
        gConfig.sets = int32_t(x(4));
        gConfig.b1C = uint8_t(x(5));
        gConfig.b1D = uint8_t(x(6));
        gConfig.b1E = uint8_t(x(7));
        gConfig.m20 = x(8);
        gConfig.heap_ = words.size() < 10 || x(9) ? &gAdapter : nullptr;
        return true;
    }
    if (op == "esys") {
        const bool had = gRenderer != nullptr;
        void* block = sead::allocFromHeap(EffectSystem::k3dsSize, gHeap, 4, sizeof(EffectSystem));
        gSystem = block ? new (block) EffectSystem(gConfig) : nullptr;
        answer = hex(addr(gSystem));
        BlockImage image;
        if (gSystem)
            writeSystem(image, *gSystem, !had);
        globals(image);
        blocks = print(image);
        heaps.push_back(gHeap);
        return true;
    }
    if (op == "eword") {
        gSystem->setSlotWord(int64_t(uint64_t(x(1)) << 32 | x(0)), handlerFor(x(2)));
        BlockImage image;
        const BlockImage::Writer w = image.at(addr(gSystem) + 0x4C0);
        for (uint32_t i = 0; i < 8; ++i)
            w.u32(4 * i, handlerAddress(gSystem->slotWords[i]));
        blocks = print(image);
        return true;
    }
    if (op == "erec") {
        void* block = sead::allocFromHeap(0x60, gHeap, 4, sizeof(Record60));
        if (!block) {
            answer = "0";
            return true;
        }
        Record60* r = new (block) Record60;
        for (int i = 0; i < 2; ++i) {
            r->buffers[i] = x(i) ? gAdapter.alloc(0x40, 0x80, 0x40) : nullptr;
            r->m08[i] = 0x11u + uint32_t(i);
            r->m10[i] = 0x21u + uint32_t(i);
            r->held[i] = 1;
        }
        r->heap = x(2) ? &gAdapter : nullptr;
        r->release();
        answer = hex(gHeap->getFreeSize());
        BlockImage image;
        record(image.block(r), *r);
        blocks = print(image);
        heaps.push_back(gHeap);
        return true;
    }
    if (op == "ehold") {   // 0x002E38E0 in the test heap
        const bool had = EffectHolder::sInstance != nullptr;
        EffectHolder* h = EffectHolder::createInstance(gHeap);
        answer = hex(addr(h));
        BlockImage image;
        if (h && !had)
            writeHolder(image, *h, false);
        const BlockImage::Writer g = image.at(0x0070A518);
        g.u32(0, addr(EffectHolder::sInstance));
        g.u32(4, addr(EffectHolder::sSingletonDisposer_));
        blocks = print(image);
        heaps.push_back(gHeap);
        return true;
    }
    if (op == "emake") {   // 0x002E2F78 on the holder, its parent the test heap (or none)
        EffectHolder* h = EffectHolder::sInstance;
        EffectHolder::sStart = holderStartLogged;
        const bool had = gRenderer != nullptr;
        sead::Heap* prev = x(1) ? sead::HeapMgr::setCurrentHeap_(gHeap) : nullptr;
        h->setUp(x(0) ? gHeap : nullptr);
        if (x(1))
            sead::HeapMgr::setCurrentHeap_(prev);
        BlockImage image;
        writeHolder(image, *h, true);
        if (h->system)
            writeSystem(image, *h->system, !had);
        if (h->heaps) {
            const BlockImage::Writer t = image.block(reinterpret_cast<const uint8_t*>(h->heaps) -
                                                     offsetof(EffectHeapPair, heaps));
            t.u32(0, 8);
            t.u32(4, 2);
            for (uint32_t i = 0; i < 2; ++i) {
                t.u32(8 + 8 * i, 0x006D1A70);
                t.u32(12 + 8 * i, addr(h->heaps[i].heap));
            }
        }
        for (const EffectPool& p : h->pools)
            if (p.entries)
                image.block(p.entries);
        for (void* b : h->blocks)
            if (b)
                image.block(b);
        globals(image);
        blocks = print(image);
        heaps.push_back(gHeap);
        if (h->heap.heap)
            heaps.push_back(h->heap.heap);
        return true;
    }
    if (op == "esine") {   // the table at 0x006BE07C, computed, against the game's own
        const SineRow* rows = sineRows();
        BlockImage image;
        const BlockImage::Writer w = image.at(kSineTable);
        for (uint32_t i = 0; i < uint32_t(kSineRows); ++i) {
            w.f32(16 * i, rows[i].sin);
            w.f32(16 * i + 4, rows[i].dsin);
            w.f32(16 * i + 8, rows[i].cos);
            w.f32(16 * i + 12, rows[i].dcos);
        }
        blocks = print(image);
        return true;
    }
    return false;
}

}  // namespace objtest
