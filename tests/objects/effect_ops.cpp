// Our side of startup_effect.py's operations (the effect system and its per-frame work), run from startup_cli.cpp.
#include "effect_ops.h"

#include <cstddef>
#include <cstdio>
#include <new>
#include <sstream>

#include "block_image.h"
#include "game/effect/effect_heap.h"
#include "game/effect/effect_holder.h"
#include "game/effect/effect_resource.h"
#include "game/effect/effect_system.h"
#include "game/effect/effect_tables.h"
#include "game/graphics/gpu_memory.h"
#include "game/sead/exp_heap.h"
#include "game/sead/task_mgr.h"
#include "sound_image.h"
#include "../../src/platform/ctr/le_bytes.h"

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
    w.u32(0x28, r.colorCommands[0]);
    w.u32(0x2C, r.colorCommands[1]);
    w.u32(0x30, adapter3ds(r.heap));
    for (uint32_t i = 0; i < 4; ++i)
        w.u8(0x34 + i, r.b34[i]);
    w.u8(0x38, r.held[0]);
    w.u8(0x39, r.held[1]);
    w.u32(0x40, uint32_t(r.colorRows[0][0]));
    w.u32(0x44, uint32_t(r.colorRows[0][1]));
    w.u32(0x48, uint32_t(r.colorRows[1][0]));
    w.u32(0x4C, uint32_t(r.colorRows[1][1]));
}

void vertexObject(const BlockImage::Writer& w, const nn::gr::Vertex& v) {
    w.u32(0, v.m000);
    w.bytes(4, v.commands, sizeof v.commands);
    for (uint32_t i = 0; i < 12; ++i) {
        w.u8(0x154 + i, v.enabled[i]);
        const nn::gr::LoadArray& a = v.arrays[i];
        const BlockImage::Writer t = w.sub(0x160 + 0x70 * i);
        t.u32(0, a.address);
        for (uint32_t k = 0; k < 12; ++k) {
            t.u8(4 + k, a.types[k]);
            t.u32(0x10 + 4 * k, a.bytes[k]);
            t.u32(0x40 + 4 * k, uint32_t(a.regs[k]));
        }
        const nn::gr::ConstAttribute& f = v.consts[i];
        const BlockImage::Writer u = w.sub(0x6A0 + 0x14 * i);
        u.u8(0, f.set);
        for (uint32_t k = 0; k < 4; ++k)
            u.f32(4 + 4 * k, f.values[k]);
    }
}

// A list the renderer keeps, and its block when it has one.
void commandCopy(BlockImage& image, const BlockImage::Writer& w, const CommandCopy& c) {
    w.u32(0, addr(c.list));
    w.u32(4, c.count);
    w.u32(8, adapter3ds(c.heap));
    if (c.list)
        image.block(c.list).bytes(0, c.list, c.count * 4);
}

void indexDraw(const BlockImage::Writer& w, const IndexDraw& d) {
    w.u32(0, d.physical);
    w.u32(4, d.count);
    w.u8(8, d.flag);
}

void renderer(BlockImage& image, const EffectRenderer& r) {
    const BlockImage::Writer w = image.block(&r);
    w.u32(0, adapter3ds(r.heap));
    w.u8(4, r.ready);
    w.u32(8, addr(r.vertices));
    w.u32(0xC, r.verticesGpu);
    for (uint32_t i = 0; i < 3; ++i)
        commandCopy(image, w.sub(0x10 + 12 * i), r.lists[i]);
    for (uint32_t i = 0; i < 30; ++i)
        for (uint32_t k = 0; k < 3; ++k)
            w.u32(0x34 + 12 * i + 4 * k, r.list[i][k]);
    for (uint32_t i = 0; i < 3; ++i) {
        const BlockImage::Writer m = w.sub(0x19C + 8 * i);
        m.u8(0, r.marks[i].m0);
        m.u8(1, r.marks[i].m1);
        m.u8(2, r.marks[i].reg);
        m.u8(3, r.marks[i].m3);
        m.u32(4, r.marks[i].m4);
    }
    vertexObject(w.sub(0x1B4), r.first);
    indexDraw(w.sub(0x944), r.quads);
    w.u32(0x950, addr(r.indices));
    w.u32(0x954, r.indicesGpu);
    for (uint32_t i = 0; i < 3; ++i)
        commandCopy(image, w.sub(0x958 + 12 * i), r.lists2[i]);
    indexDraw(w.sub(0x97C), r.sequence);
    vertexObject(w.sub(0x988), r.second);
    if (r.vertices)
        image.block(r.vertices).bytes(0, r.vertices, 0x2B0);
    if (r.indices)
        image.block(r.indices).bytes(0, r.indices, 0x24);
}

// The slot words' functions and the 3DS addresses the original's side gives them: the holder's (0x002E361C), and
// stand-ins the 'eword' op sets for any other address it is given.
template <int K>
uint32_t* standIn(const EffectSystem::SlotCall&) {
    return nullptr;
}
constexpr int kStandIns = 8;
const EffectSystem::SlotHandler kStandIn[kStandIns] = {standIn<0>, standIn<1>, standIn<2>, standIn<3>,
                                                       standIn<4>, standIn<5>, standIn<6>, standIn<7>};
uint32_t gStandInAddress[kStandIns] = {};

EffectSystem::SlotHandler handlerFor(uint32_t address) {
    if (address == 0)
        return nullptr;
    if (address == 0x002E361C)
        return wrapRoundScreen;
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
    if (h == wrapRoundScreen)
        return 0x002E361C;
    for (int i = 0; i < kStandIns; ++i)
        if (h == kStandIn[i])
            return gStandInAddress[i];
    return 0xFFFFFFFF;
}

void writeSystem(BlockImage& image, const EffectSystem& s) {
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
    for (uint32_t i = 0; i < 64; ++i)
        w.ptr(0x120 + 4 * i, s.drawn[i]);
    for (uint32_t i = 0; i < 64; ++i)
        w.ptr(0x220 + 4 * i, s.drawnLast[i]);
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
    w.u32(0x4F0, s.m4F0 ? s.m4F0->address3ds : 0);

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
            x.u32(4, uint32_t(e.liveEmitters));
            x.u32(8, uint32_t(e.emitterCount));
            x.u32(0xC, uint32_t(e.generation));
            for (uint32_t k = 0; k < 16; ++k)
                x.ptr(0x10 + 4 * k, e.emitters[k]);
            x.f32(0x22C, e.color[0]);
            x.f32(0x230, e.color[1]);
            x.f32(0x234, e.color[2]);
            x.f32(0x238, e.alpha);
            x.f32(0x264, e.angle[0]);
            x.f32(0x268, e.angle[1]);
            x.f32(0x26C, e.angle[2]);
            x.u32(0x274, e.offsets ? 1 : 0);
        }
    }
    if (s.emitters) {
        const BlockImage::Writer t = image.block(s.emitters);
        for (int32_t i = 0; i < s.emitterMax; ++i) {
            const BlockImage::Writer x = t.sub(0x2B0 * uint32_t(i));
            x.u32(0xD4, s.emitters[i].handler ? 1u : 0u);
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
            const uint8_t* alpha = reinterpret_cast<const uint8_t*>(p.alphaTiming);
            const uint8_t* scale = reinterpret_cast<const uint8_t*>(p.scaleTiming);
            x.u32(0x60, alpha ? t10 + uint32_t(alpha - s.particleTable10) : 16u * uint32_t(i));
            x.u32(0x6C, scale ? t18 + uint32_t(scale - s.particleTable18) : 24u * uint32_t(i));
            x.u32(0x138, addr(p.data));
        }
    }
    if (s.particleTable10)
        image.block(s.particleTable10);
    if (s.particleTable18)
        image.block(s.particleTable18);
    static const uint32_t kSecond = 0x006EFDD4;
    for (const EmitterHandler* c : s.callbacks) {
        if (!c)
            continue;
        const BlockImage::Writer x = image.block(c);
        // the vtable by the object's kind
        x.u32(0, dynamic_cast<const Callback24A*>(c)   ? 0x006EFDE4
                 : dynamic_cast<const Callback24B*>(c) ? 0x006EFE34
                 : dynamic_cast<const Callback24C*>(c) ? 0x006EFE0C : 0x006EFDAC);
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
            x.u32(4, uint32_t(s.sets[i].oldestPoint));
            x.u32(8, uint32_t(s.sets[i].nextPoint));
            x.u32(0x5814, addr(s.sets[i].data));
            x.u32(0x587C, s.sets[i].corners);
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
    if (gRenderer)   // the original's side keeps the marks of every byte written to it since it was made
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

void holderStartLogged(EffectHolder* h) { gCalls->push_back("S" + hex(addr(h))); }

uint8_t* gFile = nullptr;   // the file 'efile' placed
uint32_t gFileSize = 0;

using albw_ctr::le32;

void writePrimitive(BlockImage& image, const EffectPrimitive& p) {
    const BlockImage::Writer w = image.block(&p);
    w.u8(0, p.ready);
    w.u32(4, p.count);
    for (uint32_t i = 0; i < 4; ++i) {
        const PrimitiveBuffer& b = p.buffers[i];
        const BlockImage::Writer t = w.sub(8 + 0x14 * i);
        t.u32(0, b.m00);
        t.u32(4, b.kind);
        t.u32(8, b.bytes);
        t.u32(0xC, addr(b.data));
        t.u32(0x10, b.vram);
        if (b.data)
            image.block(b.data).bytes(0, b.data, b.bytes);
    }
    for (uint32_t i = 0; i < 4; ++i)
        w.u32(0x58 + 4 * i, p.gpu[i]);
    vertexObject(w.sub(0x68), p.vertex);
    w.u32(0x7F8, p.m7F8);
    w.u32(0x7FC, p.m7FC);
    w.u8(0x800, p.b800);
    w.u32(0x804, p.indicesGpu);
    w.u8(0x808, p.area);
    w.u8(0x809, p.repeatColor);
    w.u32(0x80C, p.block ? p.block->address3ds : 0);
}

// The resource and every block it made, and the file as the original leaves it: its bytes with the pointer words the
// set-up wrote (kept beside the file by ours) put back in.
void writeResource(BlockImage& image, const EffectResource& r) {
    const BlockImage::Writer w = image.block(&r);
    const uint32_t setCount = le32(r.data + 8);
    w.u32(0, 0x006EFE88);
    w.u32(4, addr(r.system));
    w.u32(8, uint32_t(r.id));
    w.u32(0xC, r.data3ds);
    w.u32(0x10, r.strings.address3ds);
    w.u32(0x14, r.textureData.address3ds);
    if (setCount)
        w.u32(0x18, addr(r.sets));
    w.u32(0x1C, adapter3ds(r.heap));
    w.u32(0x20, addr(r.shaders));
    w.u32(0x24, r.shaderCount);
    w.u32(0x28, addr(r.primitives));
    w.u32(0x2C, r.primitiveCount);
    w.u8(0x30, r.textureArea);
    w.u8(0x31, r.primitiveArea);
    w.u32(0x34, r.block ? r.block->address3ds : 0);
    if (r.matcSet)
        w.u32(0x38, r.matc.address3ds);
    if (r.shaders) {
        const BlockImage::Writer t = image.block(r.shaders);
        for (uint32_t i = 0; i < r.shaderCount; ++i) {
            const EffectShader* sh = r.shaders[i];
            t.u32(4 * i, addr(sh));
            if (!sh)
                continue;
            const BlockImage::Writer o = image.block(sh);
            o.u32(0, sh->m00);
            o.u32(4, sh->binary.address3ds);
            o.u32(8, sh->size);
            o.u8(0xC, sh->set);
        }
    }
    if (r.primitives) {
        const BlockImage::Writer t = image.block(r.primitives);
        for (uint32_t i = 0; i < r.primitiveCount; ++i) {
            t.u32(4 * i, addr(r.primitives[i]));
            if (r.primitives[i])
                writePrimitive(image, *r.primitives[i]);
        }
    }
    const BlockImage::Writer f = image.at(r.data3ds);
    f.bytes(0, r.data, r.size);
    if (setCount && r.sets) {
        const BlockImage::Writer t = image.block(r.sets);
        for (int32_t s = 0; s < int32_t(setCount); ++s) {   // a count below 0 as a signed number: none written
            const EffectSetRecord& rec = r.sets[s];
            const BlockImage::Writer u = t.sub(EffectSetRecord::k3dsSize * uint32_t(s));
            u.u32(0, r.data3ds + rec.entry);
            u.u32(4, rec.list.address3ds);
            u.u32(8, uint32_t(rec.count));
            u.u32(0xC, rec.m0C);
            u.u32(0x10, r.data3ds + rec.entry2);
            u.u32(0x14, rec.list2.address3ds);
            u.u32(0x18, uint32_t(rec.count2));
            u.u32(0x1C, rec.m1C);
            u.u32(0x20, rec.name.address3ds);
            u.u8(0x24, rec.b24);
            u.u32(0x28, addr(rec.shaders));
            u.u32(0x2C, rec.shaderCount);
            u.u32(0x30, addr(rec.primitives));
            u.u32(0x34, rec.primitiveCount);
            if (rec.matcSet)
                u.u32(0x38, rec.matc.address3ds);
            f.u32(rec.entry + 0xC, rec.name.address3ds);
            if (rec.emitters)
                for (int32_t e = 0; e < rec.count; ++e) {
                    const EffectEmitter* em = rec.emitters[e];
                    f.u32(rec.list.address3ds - r.data3ds + 8 * uint32_t(e) + 4, em ? r.data3ds + em->offset : 0);
                }
        }
    }
    for (const auto& kv : r.emitters) {
        const EffectEmitter& em = kv.second;
        f.u32(em.offset + 0x3C, em.name.address3ds);
        const uint32_t results[3] = {0xB8, 0x134, 0x628};
        for (int k = 0; k < 3; ++k) {
            if (uint64_t(em.offset) + results[k] + 4 <= r.size)
                f.u32(em.offset + results[k], em.textures[k].address3ds);
            if (em.tiled[k]) {
                const uint32_t wh = k == 0 ? 0x40 : k == 1 ? 0xBC : 0x5B0;
                const uint32_t fmt = k == 0 ? 0xA0 : k == 1 ? 0x11C : 0x610;
                const uint8_t* e = r.data + em.offset;
                const uint32_t n = uint32_t(e[wh] | e[wh + 1] << 8) * uint32_t(e[wh + 2] | e[wh + 3] << 8) *
                                   (le32(e + fmt) == 2 ? 4 : 3);
                image.block(em.tiled[k]).bytes(0, em.tiled[k], n);
            }
        }
        f.u32(em.offset + 0x138, em.m138.address3ds);
    }
}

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
        x.u32(0, uint32_t(p.used));
        x.u32(4, uint32_t(p.count));
        x.u32(8, addr(p.entries));
        x.u32(0xC, addr(p.commands));
        x.u32(0x10, uint32_t(p.words));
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

EffectSystem* effectSystem() { return gSystem; }

bool effectOp(const std::string& text, sead::GameFrameworkCtr* fw, std::vector<std::string>& calls,
              std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    std::stringstream in(text);
    std::string op;
    in >> op;
    static const char* const kOps[] = {"eheap", "efill", "ecfg", "esys", "eredo", "eword", "erec", "esine", "ehold", "emake", "egpu", "evram", "efile", "eres", "eunset", "eleave", "eremove"};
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
    answer = "-";

    if (op == "efile") {   // the file's bytes in a block of the test heap, aligned to 0x80
        const std::string& h = words.empty() ? std::string() : words[0];
        gFileSize = uint32_t(h.size() / 2);
        gFile = static_cast<uint8_t*>(sead::allocFromHeap(gFileSize, gHeap, 0x80, gFileSize));
        if (gFile)
            for (uint32_t i = 0; i < gFileSize; ++i)
                gFile[i] = uint8_t(std::stoul(h.substr(2 * i, 2), nullptr, 16));
        answer = hex(addr(gFile));
        heaps.push_back(gHeap);
        return true;
    }
    if (op == "eunset") {   // resource x(1)'s shader x(0) not marked, and with x(2) its binary a block of the heap
        EffectShader* const sh = gSystem->resources[x(1)]->shaders[x(0)];
        sh->set = 0;
        if (x(2)) {
            sh->binary.host = static_cast<uint8_t*>(sead::allocFromHeap(0x40, gHeap, 0x80, 0x40));
            sh->binary.address3ds = addr(sh->binary.host);
            answer = hex(sh->binary.address3ds);
        } else {
            answer = "0";
        }
        heaps.push_back(gHeap);
        return true;
    }
    if (op == "eleave") {   // 0x002E4324 on a made-up holder (startup_effect.py)
        const uint32_t how = words.size() > 3 ? x(3) : 1;
        EffectHeap two[2] = {EffectHeap(x(1) ? gHeap : nullptr), EffectHeap(x(2) ? gHeap : nullptr)};
        alignas(EffectHolder) static unsigned char bytes[sizeof(EffectHolder)];
        std::memset(bytes, 0, sizeof bytes);
        auto* const holder = reinterpret_cast<EffectHolder*>(bytes);
        holder->system = how == 2 ? nullptr : gSystem;
        holder->heapCount = x(0);
        holder->heaps = how == 3 ? nullptr : two;
        EffectHolder::leave(how ? holder : nullptr);
        answer = std::string(two[0].heap ? "1 " : "0 ") + (two[1].heap ? "1 " : "0 ") + hex(le32(gSystem->table)) + " " +
                 hex(le32(gSystem->table + 4));
        heaps.push_back(gHeap);
        return true;
    }
    if (op == "eremove") {   // 0x003F7C78: resource x(0), from the test's effect heap (x(1) 1) or its own
        if (x(2) == 1)
            gSystem->table = nullptr;
        else if (x(2) == 2)
            gSystem->resources[x(0)]->heap = nullptr;
        removeResource(gSystem, x(1) ? &gAdapter : nullptr, int32_t(x(0)));
        answer = hex(le32(gSystem->table + 4 * x(0)));
        heaps.push_back(gHeap);
        return true;
    }
    if (op == "eres") {   // 0x003F7CC4 on the system 'esys' made, the file 'efile' placed taken in as resource x(0),
                          // the test heap current with x(1), with the option's areas x(2) and x(3) when given
        EffectResource::Option option{uint8_t(x(2)), uint8_t(x(3)), nullptr};
        sead::Heap* prev = x(1) ? sead::HeapMgr::setCurrentHeap_(gHeap) : nullptr;
        entryResource(gSystem, &gAdapter, gFile, gFileSize, int32_t(x(0)), words.size() > 2 ? &option : nullptr);
        if (x(1))
            sead::HeapMgr::setCurrentHeap_(prev);
        BlockImage image;
        if (EffectResource* r = gSystem->resources[x(0)])
            writeResource(image, *r);
        else if (gFile)   // the file as it was read: no resource wrote into it
            image.at(addr(gFile)).bytes(0, gFile, gFileSize);
        image.at(addr(gSystem->table)).bytes(0, gSystem->table, (uint32_t(gSystem->words) << 2) + 0x40);
        answer = hex(le32(gSystem->table + 4 * x(0)));
        blocks = print(image);
        heaps.push_back(gHeap);
        return true;
    }
    if (op == "eheap") {
        sead::Heap* heap = sead::ExpHeap::create(x(0), "TestHeap", tm->heaps[0], 1, false);
        answer = hex(heap ? heap->start : 0);
        gHeap = heap;
        gAdapter.heap = words.size() < 2 || x(1) ? heap : nullptr;
        heaps.push_back(tm->heaps[0]);
        return true;
    }
    if (op == "egpu") {   // the GPU manager's bytes +0x10 to +0x12, and its current block made the one it sends
        albw::gpu::State& g = albw::gpu::State::instance();
        g.started = uint8_t(x(0));
        g.m11 = uint8_t(x(1));
        g.m12 = uint8_t(x(2));
        if (x(3))
            g.listBlock = g.current;
        return true;
    }
    if (op == "evram") {
        releaseVram(x(0), x(1));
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
        // n: the first block in the GPU manager's table slot n (block n after the run), 0 none
        gConfig.m20 = x(8) ? albw::gpu::State::instance().blocks[x(8) & 31] : nullptr;
        gConfig.heap_ = words.size() < 10 || x(9) ? &gAdapter : nullptr;
        return true;
    }
    if (op == "esys") {
        void* block = sead::allocFromHeap(EffectSystem::k3dsSize, gHeap, 4, sizeof(EffectSystem));
        gSystem = block ? new (block) EffectSystem(gConfig) : nullptr;
        answer = hex(addr(gSystem));
        BlockImage image;
        if (gSystem)
            writeSystem(image, *gSystem);
        globals(image);
        blocks = print(image);
        heaps.push_back(gHeap);
        return true;
    }
    if (op == "eredo") {   // the renderer's set-up again, its done byte cleared (startup_effect.py)
        gRenderer->ready = 0;
        for (CommandCopy* lists : {gRenderer->lists, gRenderer->lists2})
            for (int i = 0; i < 3; ++i)
                if (x(0) == 1)
                    lists[i].count = 1;
                else if (x(0) == 2)
                    lists[i].list = nullptr;
        answer = hex(gRenderer->setUp(&gAdapter, gSystem->m4F0, uint8_t(gSystem->m4EC)));
        BlockImage image;
        renderer(image, *gRenderer);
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
        sead::Heap* prev = x(1) ? sead::HeapMgr::setCurrentHeap_(gHeap) : nullptr;
        h->setUp(x(0) ? gHeap : nullptr);
        if (x(1))
            sead::HeapMgr::setCurrentHeap_(prev);
        BlockImage image;
        writeHolder(image, *h, true);
        if (h->system)
            writeSystem(image, *h->system);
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
