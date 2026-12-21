// What 0x002C2D00 makes and changes for a model instance (src/game/graphics/model_instance.h; docs/bch.md, "A model's
// instances") written out in the 3DS layout (tests/objects/block_image.h), for startup_resload.py's 'minst': the
// instance, the blocks it made (its states, skeleton, bits, meshes and their lists, colors, world pair and weights)
// and the words it wrote in its model, the render singleton and the render holder.
#ifndef ALBW_TESTS_OBJECTS_INSTANCE_IMAGE_H
#define ALBW_TESTS_OBJECTS_INSTANCE_IMAGE_H

#include <cstdint>
#include <vector>

#include "bch_image.h"
#include "game/common/actors.h"
#include "block_image.h"
#include "game/graphics/holder_2330f8.h"
#include "game/graphics/model_instance.h"
#include "game/graphics/render_singleton.h"
#include "game/sead/heap.h"

namespace objtest {

// What the lists and pools an instance joins held before it was made, so only the words it wrote are written.
struct InstanceBefore {
    int32_t modelCount = 0;
    int32_t singletonCount = 0;
    int32_t poolNum = 0;
    albw::display::PoolSlot* freeHead = nullptr;
    uint32_t holderCount2[2] = {};
    bool builtStates = true;     // the call builds the states and the skeleton (neither given nor shared)
    bool builtSkeleton = true;

    static InstanceBefore take(const albw::display::BchModel* m) {
        using namespace albw::display;
        InstanceBefore b;
        b.modelCount = m ? m->instances.count : 0;
        if (const RenderSingleton* s = RenderSingleton::sInstance) {
            b.singletonCount = s->list50.count;
            b.poolNum = s->poolA.array.ptrNum;
            b.freeHead = s->poolA.freeHead;
        }
        if (const Holder2330F8* h = Holder2330F8::sInstance)
            for (int i = 0; i < 2; ++i)
                b.holderCount2[i] = h->halves[i].count2;
        return b;
    }
};

// The render singleton's second lock (+0x2BC8) taken and let go: nn::os's critical section's three words, as it
// leaves them.
inline void lockTaken(const BlockImage::Writer& rs) {
    rs.u32(0x2BD8, 1);
    rs.u32(0x2BDC, 0);
    rs.u32(0x2BE0, 0);
}

// 'mworld': the object the world object's +0x3DBDC names, and its 3DS address (startup_resload.py's MWORLD + 0x40)
inline const albw::Object3DBDC*& worldObject() {
    static const albw::Object3DBDC* p = nullptr;
    return p;
}
constexpr uint32_t kWorldObject3ds = 0x20186340;

inline uint32_t instanceAddress(const albw::display::ModelInstance* i) {
    return i ? sead::Heap::address3dsOf(dynamic_cast<const void*>(i)) : 0;
}

// A list's head after a node went at its end (0x0010F1DC): its prev, its next when the list was empty, its count.
inline void pushedHead(const BlockImage::Writer& w, uint32_t node3ds, int32_t countBefore, int32_t count) {
    w.u32(0, node3ds);
    if (countBefore == 0)
        w.u32(4, node3ds);
    w.u32(8, uint32_t(count));
}

// A list member's node at `w` (prev, next, data, list), the list's head at `head3ds` with the node at its end.
inline void memberAtEnd(const BlockImage::Writer& w, uint32_t node3ds, uint32_t data3ds, uint32_t head3ds,
                        uint32_t prev3ds) {
    w.u32(0, prev3ds);
    w.u32(4, head3ds);
    w.u32(8, data3ds);
    w.u32(0xC, head3ds);
    (void)node3ds;
}

inline void writeMeshDraw(BlockImage& image, const albw::display::MeshDraw& d) {
    using namespace albw::display;
    const BlockImage::Writer w = image.block(&d);
    const uint32_t at = w.address();
    w.u32(0, 0x006C8AF4);
    for (uint32_t k = 0; k < 7; ++k) {
        const BlockImage::Writer x = w.sub(4 + 0x10 * k);
        x.u32(0, d.slots[k].m00);
        x.u32(4, d.slots[k].m04);
        x.u32(8, at);
        x.u32(0xC, d.slots[k].m0C);
    }
    w.u32(0x78, d.keyLow);
    w.u32(0x7C, d.keyHigh);
    w.u32(0x80, d.materialWord);
    w.u8(0x84, d.state20);
    w.u8(0x85, d.uniform);
    w.u8(0x86, d.mesh06);
    w.u8(0x87, d.layer);
    w.u8(0x88, d.m88);
    w.u8(0x89, d.mesh07);
    w.u32(0x8C, instanceAddress(d.instance));
    w.u32(0x90, d.meshFile->sections[d.mesh.section].address3ds + d.mesh.offset);
    w.u32(0x94, d.materialFile->sections[d.material.section].address3ds + d.material.offset);
    w.u32(0x98, d.uniformRecord ? sead::Heap::address3ds(d.uniformRecord) : 0);
    w.u8(0x9C, d.m9C);
    w.u8(0x9D, d.m9D);
    w.u32(0xA0, uint32_t(d.index));
    w.u16(0xA4, d.mA4);
    w.u16(0xA6, d.mA6);
    w.u32(0xA8, d.links ? sead::Heap::address3ds(d.links) : 0);
    if (const MeshLinks* l = d.links) {
        const BlockImage::Writer x = image.block(l);
        const uint32_t head = x.address() + 4;
        x.u32(0, 0x006F553C);
        x.u32(4, head);   // an empty list: its head both ways
        x.u32(8, head);
        x.u32(0xC, uint32_t(l->list.count));
        x.u8(0x10, l->m10);
    }
}

// The instance (type 1) and what it made, and the words it wrote elsewhere.
inline void writeModelInstance(BlockImage& image, const albw::display::ModelInstance& inst, const InstanceBefore& b) {
    using namespace albw::display;
    const BlockImage::Writer w = image.block(dynamic_cast<const void*>(&inst));
    const uint32_t at = w.address();
    w.u32(0, 0x006EBEF0);
    w.u32(4, inst.disposerHeap ? inst.disposerHeap->objectAddress3ds : 0);
    // the disposer's node (+0x08) is written by 0x0010DA7C as it joins its heap's list: its words are the heap's
    w.u32(0x08, inst.listNode.prev == &inst.disposerHeap->disposers.startEnd
                    ? inst.disposerHeap->objectAddress3ds + 0x40
                    : static_cast<const sead::TListNode<sead::IDisposer>*>(inst.listNode.prev)->data->objectAddress3ds + 8);
    w.u32(0x0C, inst.disposerHeap->objectAddress3ds + 0x40);
    const RenderSingleton* const rs = RenderSingleton::sInstance;
    const uint32_t rsAt = sead::Heap::address3ds(rs);
    const uint32_t list50 = rsAt + 0x50;
    const ModelInstance* prevInst = nullptr;
    if (inst.singletonNode.prev != &rs->list50.startEnd)
        prevInst = static_cast<const sead::TListNode<ModelInstance>*>(inst.singletonNode.prev)->data;
    memberAtEnd(w.sub(0x10), at + 0x10, at, list50, prevInst ? instanceAddress(prevInst) + 0x10 : list50);
    const BchModel* const m = inst.model;
    const uint32_t mAt = sead::Heap::address3ds(m);
    // the states: the model's own (its +0x0C or +0x18), or a set of the instance's own, an 8-byte block
    const bool ownStates = inst.states != &m->units[0] && inst.states != &m->units[1];
    w.u32(0x20, ownStates ? sead::Heap::address3ds(inst.states)
                          : mAt + 0xC + 12 * uint32_t(inst.states - m->units));
    w.u32(0x24, sead::Heap::address3ds(inst.skeleton));
    w.u32(0x28, inst.bits.bits ? sead::Heap::address3ds(inst.bits.bits) : 0);
    w.u32(0x2C, inst.bits.count);
    w.u8(0x30, inst.bits.filled);
    w.u32(0x34, inst.weights.data ? sead::Heap::address3ds(inst.weights.data) : 0);
    w.u32(0x38, inst.weights.count);
    const ModelInstance* prevOfModel = nullptr;
    if (inst.modelNode.prev != &m->instances.startEnd)
        prevOfModel = static_cast<const sead::TListNode<ModelInstance>*>(inst.modelNode.prev)->data;
    memberAtEnd(w.sub(0x3C), at + 0x3C, at, mAt + 0xC4, prevOfModel ? instanceAddress(prevOfModel) + 0x3C : mAt + 0xC4);
    const uint32_t poolAt = rsAt + 0x5C;
    auto slotAt = [&](const PoolSlot* p) { return p ? poolAt + 0x14 + 8 * uint32_t(p - rs->poolA.slots) : 0; };
    w.u32(0x4C, slotAt(inst.poolSlot));
    w.u32(0x50, mAt);
    w.u32(0x54, inst.world ? sead::Heap::address3ds(inst.world) : 0);
    w.u32(0x58, 0);
    w.u32(0x5C, uint32_t(inst.meshes.ptrNum));
    w.u32(0x60, uint32_t(inst.meshes.ptrNumMax));
    w.u32(0x64, inst.meshes.ptrs ? sead::Heap::address3ds(inst.meshes.ptrs) : 0);
    w.u32(0x68, inst.m68);
    w.u32(0x6C, inst.m6C);
    w.u32(0x70, inst.m70);
    for (uint32_t j = 0; j < 3; ++j)
        w.f32(0x74 + 4 * j, inst.scale[j]);
    for (uint32_t j = 0; j < 12; ++j) {
        w.f32(0x80 + 4 * j, inst.matrix80[j]);
        w.f32(0xB0 + 4 * j, inst.matrixB0[j]);
        w.f32(0x104 + 4 * j, inst.matrix104[j]);
    }
    for (uint32_t j = 0; j < 9; ++j)
        w.f32(0xE0 + 4 * j, inst.rotation[j]);
    w.u32(0x134, inst.m134);
    w.u32(0x138, inst.m138);
    w.u32(0x13C, uint32_t(inst.shadowSlot));
    for (uint32_t j = 0; j < 4; ++j)
        w.f32(0x140 + 4 * j, inst.shadowCenter[j]);
    w.u32(0x150, inst.colors ? sead::Heap::address3ds(inst.colors) : 0);
    w.f32(0x154, inst.m154);
    w.f32(0x158, inst.m158);
    w.u32(0x15C, uint32_t(inst.m15C));
    w.u32(0x160, inst.argFlags);
    w.u32(0x164, inst.flags);
    w.u8(0x168, inst.m168);
    w.u8(0x169, inst.m169);
    w.u8(0x16A, inst.layer);
    w.u8(0x16B, inst.skinned);
    w.u32(0x16C, inst.m16C);
    w.u32(0x170, inst.m170);
    w.u32(0x174, inst.m174);

    // the states (8 bytes, when built), the skeleton (0x24 bytes, when built), the bits, the colors, the world pair
    if (ownStates && b.builtStates)
        writeBchStateSet(image, image.block(inst.states), *inst.states);
    const BchSkeleton& sk = *inst.skeleton;
    if (b.builtSkeleton)
        writeBchSkeleton(image, image.block(&sk), sk, sk.block);
    if (inst.bits.block) {
        const BlockImage::Writer x = image.block(inst.bits.block);
        x.bytes(0, inst.bits.block, (inst.bits.count + 7) >> 3);
    }
    if (const ColorPair* c = inst.colors) {
        const BlockImage::Writer x = image.block(c);
        for (uint32_t k = 0; k < 2; ++k) {
            const ColorSlot& s = c->slots[k];
            const BlockImage::Writer y = x.sub(0x14 * k);
            y.u8(0, s.m00);
            y.u8(1, s.m01);
            y.u8(2, s.m02);
            y.u32(4, s.m04);
            y.u32(8, s.m08);
            y.f32(0xC, s.m0C);
            y.bytes(0x10, s.color, 4);
        }
    }
    if (const WorldPair* p = inst.world) {
        const BlockImage::Writer x = image.block(p);
        x.u32(0, p->object == worldObject() && p->object ? kWorldObject3ds
                 : p->object                           ? sead::Heap::address3ds(p->object)
                                                       : 0);
        x.u32(4, p->m04);
    }
    if (inst.weights.data) {
        const BlockImage::Writer x = image.block(inst.weights.data);
        for (uint32_t j = 0; j < inst.weights.count; ++j)
            x.f32(4 * j, inst.weights.data[j]);
    }
    if (inst.meshes.ptrs) {
        const BlockImage::Writer x = image.block(inst.meshes.ptrs);
        for (int32_t k = 0; k < inst.meshes.ptrNum; ++k) {
            const MeshDraw* d = static_cast<const MeshDraw*>(inst.meshes.ptrs[k]);
            x.u32(4 * uint32_t(k), d ? sead::Heap::address3ds(d) : 0);
            if (d)
                writeMeshDraw(image, *d);
        }
    }

    // the model's list (+0xC4), the singleton's list (+0x50) and pool (the previous instance's node, also written,
    // is in a block made before: not compared)
    const BlockImage::Writer mw = image.block(m);
    pushedHead(mw.sub(0xC4), at + 0x3C, b.modelCount, m->instances.count);
    const BlockImage::Writer rw = image.block(rs);
    lockTaken(rw);
    pushedHead(rw.sub(0x50), at + 0x10, b.singletonCount, rs->list50.count);
    if (rs->poolA.array.ptrNum != b.poolNum) {
        rw.u32(0x5C, uint32_t(rs->poolA.array.ptrNum));
        rw.u32(0x5C + 0x1014 + 4 * uint32_t(b.poolNum), slotAt(inst.poolSlot));
    }
    if (b.freeHead && inst.poolSlot == b.freeHead) {
        rw.u32(0x68, slotAt(rs->poolA.freeHead));
        rw.u32(0x70 + 8 * uint32_t(inst.poolSlot - rs->poolA.slots), at);
        rw.u8(0x74 + 8 * uint32_t(inst.poolSlot - rs->poolA.slots), inst.poolSlot->taken.leaving);
    }
    // the render holder's shadow slot (0x0023328C), in each half
    if (const Holder2330F8* h = Holder2330F8::sInstance) {
        const BlockImage::Writer hw = image.block(h);
        for (int i = 0; i < 2; ++i) {
            const Half2334E0& half = h->halves[i];
            const BlockImage::Writer x = hw.sub(0x10 + 0x5C1C * uint32_t(i));
            if (half.count2 != b.holderCount2[i])
                x.u32(0x160C, half.count2);
            for (uint32_t k = 0; k < half.count2 && k < 0x140; ++k) {
                const Entry3A40D0& e = half.entries2[k];
                if (e.owner != &inst)
                    continue;
                const BlockImage::Writer y = x.sub(0x1618 + 0x38 * k);
                y.u32(0x30, at);
                y.u8(0x34, e.used);
                y.u8(0x35, e.m35);
                y.u8(0x36, e.m36);
            }
        }
    }
}

// The 3DS address of a slot of the render singleton's pool (+0x5C's +0x14, 8 bytes each).
inline uint32_t poolSlotAddress(const albw::display::PoolSlot* p) {
    using namespace albw::display;
    const RenderSingleton* const rs = RenderSingleton::sInstance;
    return sead::Heap::address3ds(rs) + 0x5C + 0x14 + 8 * uint32_t(p - rs->poolA.slots);
}

// What 'mslot' (0x001300D4 n times) wrote in the render singleton: the pool's count, the array's new entries, each
// slot taken (its instance and byte +4) and the free list's head.
inline void writeSlotsTaken(BlockImage& image, const albw::display::ModelInstance& inst, const InstanceBefore& b) {
    using namespace albw::display;
    const RenderSingleton* const rs = RenderSingleton::sInstance;
    const int32_t now = rs->poolA.array.ptrNum;
    if (now == b.poolNum)
        return;
    const BlockImage::Writer rw = image.block(rs);
    rw.u32(0x5C, uint32_t(now));
    bool popped = false;
    for (int32_t k = b.poolNum; k < now; ++k) {
        const PoolSlot* const p = static_cast<const PoolSlot*>(rs->poolA.array.ptrs[k]);
        rw.u32(0x5C + 0x1014 + 4 * uint32_t(k), p ? poolSlotAddress(p) : 0);
        if (!p)
            continue;
        popped = true;
        rw.u32(0x70 + 8 * uint32_t(p - rs->poolA.slots), instanceAddress(&inst));
        rw.u8(0x74 + 8 * uint32_t(p - rs->poolA.slots), p->taken.leaving);
    }
    if (popped)
        rw.u32(0x68, rs->poolA.freeHead ? poolSlotAddress(rs->poolA.freeHead) : 0);
}

// The render holder's shadow slots as 'mclaim' finds them, and what 0x0023328C wrote since: each half's count and
// every slot new or changed (its owner, +0x34, +0x35 and +0x36).
struct ClaimsBefore {
    uint32_t count[2] = {};
    std::vector<albw::display::Entry3A40D0> entries[2];
    static ClaimsBefore take() {
        ClaimsBefore b;
        const albw::display::Holder2330F8* const h = albw::display::Holder2330F8::sInstance;
        for (int i = 0; i < 2; ++i) {
            b.count[i] = h->halves[i].count2;
            b.entries[i].assign(h->halves[i].entries2, h->halves[i].entries2 + (b.count[i] < 0x140 ? b.count[i] : 0x140));
        }
        return b;
    }
};

inline void writeClaims(BlockImage& image, const ClaimsBefore& b) {
    using namespace albw::display;
    const Holder2330F8* const h = Holder2330F8::sInstance;
    for (int i = 0; i < 2; ++i) {
        const Half2334E0& half = h->halves[i];
        if (half.count2 != b.count[i])
            image.block(h).sub(0x10 + 0x5C1C * uint32_t(i)).u32(0x160C, half.count2);
        for (uint32_t k = 0; k < half.count2 && k < 0x140; ++k) {
            const Entry3A40D0& e = half.entries2[k];
            if (k < b.entries[i].size()) {
                const Entry3A40D0& o = b.entries[i][k];
                if (o.owner == e.owner && o.used == e.used && o.m35 == e.m35 && o.m36 == e.m36)
                    continue;
            }
            const BlockImage::Writer y = image.block(h).sub(0x10 + 0x5C1C * uint32_t(i) + 0x1618 + 0x38 * k);
            y.u32(0x30, e.owner ? instanceAddress(e.owner) : 0);
            y.u8(0x34, e.used);
            y.u8(0x35, e.m35);
            y.u8(0x36, e.m36);
        }
    }
}

// What 0x004CF478 meets: the instance's byte +0x30, its pool slot and the pool's array and free list.
struct InstanceShowBefore {
    uint8_t shown = 0;
    albw::display::PoolSlot* slot = nullptr;
    InstanceBefore lists;
    static InstanceShowBefore take(const albw::display::ModelInstance& i) {
        InstanceShowBefore b;
        b.shown = i.bits.filled;
        b.slot = i.poolSlot;
        b.lists = InstanceBefore::take(i.model);
        return b;
    }
};

// What 0x004CF478 wrote: the byte +0x30, and the pool slot taken (+0x4C, the pool's array and free list, the slot's
// words) or its byte +4 set. Nothing when the byte was already the one asked for.
inline void writeInstanceShown(BlockImage& image, const albw::display::ModelInstance& inst,
                               const InstanceShowBefore& b) {
    using namespace albw::display;
    if (inst.bits.filled == b.shown)
        return;
    const BlockImage::Writer w = image.block(dynamic_cast<const void*>(&inst));
    w.u8(0x30, inst.bits.filled);
    const RenderSingleton* const rs = RenderSingleton::sInstance;
    const BlockImage::Writer rw = image.block(rs);
    lockTaken(rw);
    const uint32_t poolAt = rw.address() + 0x5C;
    auto slotAt = [&](const PoolSlot* p) { return p ? poolAt + 0x14 + 8 * uint32_t(p - rs->poolA.slots) : 0; };
    if (!b.slot && inst.bits.filled) {   // taken (0x001300D4), when the array had room
        if (rs->poolA.array.ptrNum != b.lists.poolNum) {
            w.u32(0x4C, slotAt(inst.poolSlot));
            rw.u32(0x5C, uint32_t(rs->poolA.array.ptrNum));
            rw.u32(0x5C + 0x1014 + 4 * uint32_t(b.lists.poolNum), slotAt(inst.poolSlot));
            if (b.lists.freeHead) {
                rw.u32(0x68, slotAt(rs->poolA.freeHead));
                const uint32_t k = uint32_t(inst.poolSlot - rs->poolA.slots);
                rw.u32(0x70 + 8 * k, instanceAddress(&inst));
                rw.u8(0x74 + 8 * k, inst.poolSlot->taken.leaving);
            }
        } else {
            w.u32(0x4C, 0);
        }
    } else if (inst.poolSlot && (inst.bits.filled || (~inst.flags & 0x3Eu) == 0)) {
        rw.u8(0x74 + 8 * uint32_t(inst.poolSlot - rs->poolA.slots), inst.poolSlot->taken.leaving);
    }
}

// The mesh links whose list is `l`, among the instance's meshes.
inline albw::display::MeshLinks* linksOf(const albw::display::ModelInstance& inst, const sead::ListImpl* l) {
    for (int32_t k = 0; k < inst.meshes.ptrNum; ++k) {
        auto* d = static_cast<albw::display::MeshDraw*>(inst.meshes.ptrs[k]);
        if (d && d->links && &d->links->list == l)
            return d->links;
    }
    return nullptr;
}

// What 0x004CE68C wrote, for lists of at most one attachment: the attachment's node (+0x10 prev, +0x14 next, +0x1C
// list) and byte +0x38 at `at`, the head and count of the list it joined, and of the one it left.
inline void writeAttached(BlockImage& image, const albw::display::ModelInstance& inst,
                          const albw::display::MeshAttachment& a, uint32_t at, const albw::display::MeshLinks* old) {
    using namespace albw::display;
    const BlockImage::Writer w = image.at(at);
    const MeshLinks* const now = linksOf(inst, a.node.list);
    const uint32_t head = sead::Heap::address3ds(now) + 4;
    w.u32(0x10, head);
    w.u32(0x14, head);
    w.u32(0x1C, head);
    w.u8(0x38, a.attached);
    auto list = [&](const MeshLinks* l) {
        const BlockImage::Writer x = image.block(l);
        const uint32_t h = x.address() + 4;
        const bool one = l->list.count == 1;
        x.u32(4, one ? at + 0x10 : h);
        x.u32(8, one ? at + 0x10 : h);
        x.u32(0xC, uint32_t(l->list.count));
    };
    if (old)
        list(old);
    list(now);
}

}  // namespace objtest

#endif
