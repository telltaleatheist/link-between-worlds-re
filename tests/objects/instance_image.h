// What 0x002C2D00 makes and changes for a model instance (src/game/graphics/model_instance.h; docs/bch.md, "A model's
// instances") written out in the 3DS layout (tests/objects/block_image.h), for startup_resload.py's 'minst': the
// instance, the blocks it made (its states, skeleton, bits, meshes and their lists, colors, world pair and weights)
// and the words it wrote in its model, the render singleton and the render holder.
#ifndef ALBW_TESTS_OBJECTS_INSTANCE_IMAGE_H
#define ALBW_TESTS_OBJECTS_INSTANCE_IMAGE_H

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <vector>

#include "bch_image.h"
#include "game/common/actors.h"
#include "block_image.h"
#include "game/graphics/holder_2330f8.h"
#include "game/graphics/model_instance.h"
#include "game/graphics/model_instance2.h"
#include "game/graphics/render_singleton.h"
#include "game/sead/exp_heap.h"
#include "game/sead/heap.h"

namespace objtest {

// What the lists and pools an instance joins held before it was made, so only the words it wrote are written.
struct InstanceBefore {
    int32_t modelCount = 0;
    int32_t singletonCount = 0;
    int32_t poolNum = 0;
    albw::display::PoolSlot* freeHead = nullptr;
    uint32_t holderCount2[2] = {};
    // the render holder's first arrays (0x002335E0): their counts and, for each entry, whether it was taken, given
    // back, its byte array's address and room
    uint32_t holderCount1[2] = {};
    struct Slot {
        uint8_t taken = 0, givenBack = 0;
        uint32_t visibleAt = 0;
    };
    Slot slots[2][0x30];
    bool builtStates = true;     // the call builds the states and the skeleton (neither given nor shared)
    bool builtSkeleton = true;
    // for a type 2 instance (0x002C1294, 0x004CE804): the model's two sets' numbers (+0x08), and each material's
    // parameters' +0xC4, whose 0.0 it makes -3.0
    int32_t unitNumbers[2] = {};
    std::vector<uint32_t> c4;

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
            for (int i = 0; i < 2; ++i) {
                b.holderCount2[i] = h->halves[i].count2;
                b.holderCount1[i] = h->halves[i].count;
                for (int k = 0; k < 0x30; ++k) {
                    const Entry1B80C0& e = h->halves[i].entries[k];
                    b.slots[i][k] = {e.m6C, e.m6D, e.visibleAt};
                }
            }
        if (m) {
            for (int k = 0; k < 2; ++k)
                b.unitNumbers[k] = m->units[k].m08;
            const uint8_t* const rec = bchBytes(*m->h3d, m->model, 0x3A, 0);
            for (uint32_t i = 0; i < uint32_t(rec[0x38] | rec[0x39] << 8); ++i) {
                uint32_t w = 0;
                if (const uint8_t* p = materialC4(*m, i, nullptr))
                    std::memcpy(&w, p, 4);
                b.c4.push_back(w);
            }
        }
        return b;
    }

    // Material `i`'s parameters' +0xC4 in the model's file (null when it has none), and its 3DS address.
    static uint8_t* materialC4(const albw::display::BchModel& m, uint32_t i, uint32_t* at3ds) {
        using namespace albw::display;
        const H3dResource& h = *m.h3d;
        const BchRef mat = h3dMaterialAt(h, m.model, i, 0);
        if (!bchIsSet(h, mat, 0))
            return nullptr;
        const BchTarget t = bchTarget(h, mat, 0);
        if (t.room < 0xC8)
            return nullptr;
        if (at3ds)
            *at3ds = t.file->sections[t.place].address3ds + t.ref.offset + 0xC4;
        return t.host + 0xC4;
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
inline const albw::ActorProfile*& worldObject() {
    static const albw::ActorProfile* p = nullptr;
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

inline void writeMeshDraw(BlockImage& image, const albw::display::MeshDraw& d,
                          const albw::display::MeshDraw0* d0 = nullptr) {
    using namespace albw::display;
    const BlockImage::Writer w = image.block(&d);
    const uint32_t at = w.address();
    const bool two = dynamic_cast<const ModelInstance2*>(d.instance) != nullptr;
    const MeshDraw2* const d2 = two ? static_cast<const MeshDraw2*>(&d) : nullptr;
    // the vtable at +0x00 by the mesh's kind: type 2's 0x006C8B14, type 0's 0x006E18C0 and 0x006E18A0, or type 1's
    // 0x006C8AF4
    w.u32(0, d2 ? 0x006C8B14
             : dynamic_cast<const MeshDraw0First*>(d0) ? 0x006E18C0
             : dynamic_cast<const MeshDraw0Second*>(d0) ? 0x006E18A0 : 0x006C8AF4);
    if (d2)
        w.u32(0xAC, instanceAddress(d2->instance2));
    if (d0) {   // a type 0 instance's mesh (0x00330D98, 0x002C3B70)
        w.u32(0xAC, d0->other ? sead::Heap::address3ds(d0->other) : 0);
        w.u8(0xB0, d0->mB0);
        w.u8(0xB1, d0->mB1);
    }
    for (uint32_t k = 0; k < 7; ++k) {
        const BlockImage::Writer x = w.sub(4 + 0x10 * k);
        // a mesh just made is in no list: its node's words and list 0
        x.u32(0, 0);
        x.u32(4, 0);
        x.u32(8, at);
        x.u32(0xC, 0);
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

// What a type 2 instance adds (0x002C1754, 0x002C1294 with 0x004CE804): its words past +0x178 and the blocks they
// name (the three arrays' object, the indices, each pass's arrays, which nothing writes, and its commands); in the
// model's file each material's +0xC4 made -3.0 from 0.0; in the material states their numbers (+0x20) and flags;
// with the model's own states, the set given the number (+0x08) and the model's +0x24 and +0x100.
inline void writeModelInstance2(BlockImage& image, const albw::display::ModelInstance2& inst, const InstanceBefore& b) {
    using namespace albw::display;
    const BlockImage::Writer w = image.block(dynamic_cast<const void*>(&inst));
    auto addr = [](const void* p) { return p ? sead::Heap::address3ds(p) : 0u; };
    auto inside = [](const uint32_t* block, const uint32_t* p) {
        return p ? sead::Heap::address3ds(block) + 4 * uint32_t(p - block) : 0u;
    };
    auto fileWord = [](const BchWordAt& a) {
        return a.file ? a.file->sections[a.at.section].address3ds + a.at.offset : 0u;
    };
    w.u32(0x178, addr(inst.arrays));
    for (uint32_t k = 0; k < 2; ++k) {
        const InstancePass& p = inst.passes[k];
        const BlockImage::Writer x = w.sub(0x17C + InstancePass::k3dsSize * k);
        x.u32(0x00, uint32_t(p.count0));
        x.u32(0x04, addr(p.attr0));
        x.u32(0x08, uint32_t(p.count4));
        x.u32(0x0C, addr(p.attr4));
        x.u32(0x10, uint32_t(p.count1));
        x.u32(0x14, addr(p.attr1));
        if (p.boolWord)
            x.u32(0x18, inside(p.commands, p.boolWord));
        if (p.drawCount)
            x.u32(0x1C, inside(p.commands, p.drawCount));
        x.u32(0x20, addr(p.commands));
        x.u32(0x24, uint32_t(p.words));
        for (const uint8_t* a : {p.attr0, p.attr4, p.attr1})
            if (a)
                image.block(a);
        if (p.commands) {
            const BlockImage::Writer c = image.block(p.commands);
            for (int32_t j = 0; j < p.words; ++j)
                c.u32(4 * uint32_t(j), p.commands[j]);
        }
    }
    w.u32(0x1CC, inst.m1CC);
    w.u32(0x1D0, uint32_t(inst.indexCount));
    w.u32(0x1D4, addr(inst.indices));
    w.u32(0x1D8, inst.draw.address);
    w.u32(0x1DC, inst.draw.count);
    w.u8(0x1E0, inst.draw.bytes);
    if (inst.boolWordSet)
        w.u32(0x1E4, fileWord(inst.boolWord));
    w.u32(0x1E8, fileWord(inst.texAddress));
    w.u32(0x1EC, fileWord(inst.texSize));
    for (uint32_t j = 0; j < 12; ++j)
        w.f32(0x1F0 + 4 * j, inst.matrix1F0[j]);
    if (const ThreeArrays<uint8_t*>* t = inst.arrays) {
        const BlockImage::Writer x = image.block(t);
        for (uint32_t k = 0; k < 3; ++k) {
            x.u32(12 * k, uint32_t(t->a[k].num));
            x.u32(12 * k + 4, uint32_t(t->a[k].max));
            x.u32(12 * k + 8, addr(t->a[k].data));
        }
    }
    if (inst.indices) {
        const BlockImage::Writer x = image.block(inst.indices);
        for (int32_t j = 0; j < inst.indexCount; ++j)
            x.u16(2 * uint32_t(j), inst.indices[j]);
    }

    const BchModel& m = *inst.model;
    const BlockImage::Writer mw = image.block(&m);
    const bool own = (inst.argFlags & 0x40000000) != 0;
    const uint32_t number = uint32_t(inst.m15C);
    // the states 0x004CE804 numbered: with the model's own, the set that had no number (or the other one), unless one
    // had it already; else the instance's
    const BchStateSet* numbered = nullptr;
    if (own) {
        // the sets are looked at in turn up to the one with the number, +0x100 written for each with none (below 0);
        // with no set numbered, the last of those is numbered, or with none the other one than +0x100's
        bool found = false;
        bool wrote100 = false;
        for (int k = 0; k < 2 && !found; ++k) {
            found = uint32_t(b.unitNumbers[k]) == number;
            wrote100 = wrote100 || (!found && b.unitNumbers[k] < 0);
        }
        if (!found) {
            wrote100 = true;
            numbered = &m.units[m.m100];
            mw.u32(0xC + 12 * m.m100 + 8, uint32_t(m.units[m.m100].m08));
        }
        if (wrote100)
            mw.u8(0x100, m.m100);
        mw.u32(0x24, sead::Heap::address3ds(&m) + 0xC + 12 * uint32_t(m.unit - m.units));
    } else {
        numbered = inst.states;
    }
    const BchStateSet* const st = inst.states;
    if (numbered && numbered->block) {
        const BlockImage::Writer x = image.block(numbered->block);
        for (uint32_t j = 0; j < numbered->count; ++j) {
            x.u16(BchMaterialState::k3dsSize * j + 0x20, numbered->states[j].m20);
            if (!own)
                x.u16(BchMaterialState::k3dsSize * j, numbered->states[j].flags);
        }
    }
    if (st && st->block) {
        const BlockImage::Writer x = image.block(st->block);
        for (uint32_t i = 0; i < b.c4.size() && i < st->count; ++i) {
            const BchMaterialState& s = st->states[i];
            bool set = false;
            for (int k = 0; k < 3; ++k) {
                const BchWordFrom& t = s.textureWords[2 * k + 1];
                set = set || (t.file && bchIsSet(*t.file, t.at, 0));
            }
            if (set)
                x.u16(BchMaterialState::k3dsSize * i, s.flags);
        }
    }
    // the file's +0xC4s, in the block the file was loaded into
    const H3dResource& h = *m.h3d;
    const uint32_t fileAt = sead::Heap::address3ds(h.header);
    for (uint32_t i = 0; i < b.c4.size(); ++i) {
        uint32_t c4At = 0;
        const uint8_t* const now = InstanceBefore::materialC4(m, i, &c4At);
        if (!now)
            continue;
        uint32_t w;
        std::memcpy(&w, now, 4);
        if (w != b.c4[i]) {   // a word the call changed, as it is now
            image.block(h.header);
            image.at(fileAt).u32(c4At - fileAt, w);
        }
    }
}

// The culling arrays of a slot (0x00522FA4): each entry of the boxes' block (their place and count; the boxes are
// not written) and of the runs' block (their place, count and how many were used) and each run used.
inline void writeCulling(BlockImage& image, const albw::display::BchCulling& c) {
    using namespace albw::display;
    if (c.boxesBlock) {
        const BlockImage::Writer x = image.block(c.boxesBlock);
        for (uint32_t j = 0; j < c.boxCount; ++j) {
            x.u32(8 * j, c.boxes[j].at);
            x.u32(8 * j + 4, c.boxes[j].count);
        }
    }
    if (c.runsBlock) {
        const BlockImage::Writer x = image.block(c.runsBlock);
        for (uint32_t j = 0; j < c.runCount; ++j) {
            const H3dRuns& r = c.runs[j];
            x.u32(12 * j, r.at);
            x.u32(12 * j + 4, r.count);
            x.u8(12 * j + 8, r.used);
            for (uint32_t k = 0; k < r.used; ++k) {
                x.u32(r.at - x.address() + 8 * k, r.runs[k][0]);
                x.u32(r.at - x.address() + 8 * k + 4, r.runs[k][1]);
            }
        }
    }
}

// A slot of a model with no records asks for its bytes all the same (none of them) and keeps no address: the block
// made just after its runs' block, in the heap both are in.
inline void writeNoBytes(BlockImage& image, const albw::display::BchCulling& c) {
    const auto* heap = dynamic_cast<const sead::ExpHeap*>(sead::Heap::owner(c.runsBlock));
    const uint32_t runs = sead::Heap::address3ds(c.runsBlock);
    if (!heap)
        return;
    for (const sead::ListNode* n = heap->useList.front(); n != heap->useList.end(); n = n->next)
        if (static_cast<const sead::ExpHeapMemBlock*>(n)->dataAddress() == runs && n->next != heap->useList.end()) {
            image.at(static_cast<const sead::ExpHeapMemBlock*>(n->next)->dataAddress());
            return;
        }
}

// What 0x002335E0 (and, with mode 1, 0x001B8048 and 0x001B7F54) wrote in the render holder's first arrays: in each
// half the entry it took, found again from the arrays as they were (`b`): its culling words and arrays, its byte array
// (the words when it was cleared or made, the count when it had room, the bytes), its instance, lock and bytes; and
// with mode 1 the entry the slot names (the first past the count), its instance, byte and matrix.
inline void writeCullingSlots(BlockImage& image, const albw::display::ModelInstance& inst, const InstanceBefore& b) {
    using namespace albw::display;
    const Holder2330F8* const h = Holder2330F8::sInstance;
    const uint32_t at = instanceAddress(&inst);
    for (int i = 0; i < 2; ++i) {
        const Half2334E0& half = h->halves[i];
        const BlockImage::Writer x = image.block(h).sub(0x10 + 0x5C1C * uint32_t(i));
        if (half.count != b.holderCount1[i])
            x.u32(0x80, half.count);
        int32_t found = -1;
        for (uint32_t k = 0; k < b.holderCount1[i]; ++k)
            if (!b.slots[i][k].taken) {
                found = int32_t(k);
                break;
            }
        if (found < 0)
            found = int32_t(b.holderCount1[i] < half.capacity ? b.holderCount1[i] : b.holderCount1[i] - 1);
        const uint32_t k = uint32_t(found) < half.count ? uint32_t(found) : 0;
        const Entry1B80C0& e = half.array[k];
        const InstanceBefore::Slot& was = b.slots[i][k];
        const BlockImage::Writer y = x.sub(0x8C + 0x70 * k);
        const BchCulling& c = e.culling;
        y.u32(0, c.runsAt);
        y.u32(4, c.runCount);
        y.u32(8, c.boxesAt);
        y.u32(0xC, c.boxCount);
        const bool cleared = was.givenBack && was.visibleAt;
        const bool made = int32_t(c.runCount) > 0 && e.visibleAt && e.visibleAt != was.visibleAt;
        if (cleared || made || e.visibleRoom >= c.runCount)
            y.u32(0x10, e.visibleCount);
        if (cleared || made) {
            y.u32(0x14, e.visibleRoom);
            y.u32(0x18, e.visibleAt);
        }
        if (e.visible && int32_t(e.visibleCount) > 0) {
            const BlockImage::Writer v = image.block(e.visible);
            for (uint32_t j = 0; j < e.visibleCount; ++j)
                v.u8(j, e.visible[j]);
        }
        y.u32(0x4C, at);
        y.u32(0x60, 1);   // its lock (+0x50) taken and let go
        y.u32(0x64, 0);
        y.u32(0x68, 0);
        y.u8(0x6C, e.m6C);
        y.u8(0x6D, e.m6D);
        writeCulling(image, c);
        if (c.runsBlock && !c.runCount)
            writeNoBytes(image, c);
    }
    if (!(inst.flags & 0x1000))
        return;
    for (int i = 0; i < 2; ++i) {   // mode 1 (0x001B8048, then 0x001B7F54's runs again)
        const Half2334E0& half = h->halves[i];
        const uint32_t k = half.count > uint32_t(inst.shadowSlot) ? uint32_t(inst.shadowSlot) : 0;
        const Entry1B80C0& e = half.array[k];
        const BlockImage::Writer y = image.block(h).sub(0x10 + 0x5C1C * uint32_t(i) + 0x8C + 0x70 * k);
        y.u32(0x4C, instanceAddress(e.owner));
        y.u8(0x6C, e.m6C);
        for (uint32_t j = 0; j < 12; ++j)
            y.f32(0x1C + 4 * j, e.matrix[j]);
        writeCulling(image, e.culling);
    }
}

// The instance (type 1) and what it made, and the words it wrote elsewhere.
inline void writeModelInstance(BlockImage& image, const albw::display::ModelInstance& inst, const InstanceBefore& b) {
    using namespace albw::display;
    const BlockImage::Writer w = image.block(dynamic_cast<const void*>(&inst));
    const uint32_t at = w.address();
    const ModelInstance2* const two = dynamic_cast<const ModelInstance2*>(&inst);
    const auto* const t0 = dynamic_cast<const ModelInstance0*>(&inst);
    w.u32(0, two ? 0x006DBB00 : t0 ? 0x006DBB44 : 0x006EBEF0);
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
    w.u32(0x68, uint32_t(inst.meshes68.ptrNum));
    w.u32(0x6C, uint32_t(inst.meshes68.ptrNumMax));
    w.u32(0x70, inst.meshes68.ptrs ? sead::Heap::address3ds(inst.meshes68.ptrs) : 0);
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
    w.u32(0x16C, inst.m16C ? ~0u : 0);   // nothing gives it one as it is made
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
    // a list of meshes: its pointers, and each mesh (a type 0 instance's are MeshDraw0)
    auto meshList = [&](const sead::PtrArrayImpl& a) {
        if (!a.ptrs)
            return;
        const BlockImage::Writer x = image.block(a.ptrs);
        for (int32_t k = 0; k < a.ptrNum; ++k) {
            const MeshDraw* d = static_cast<const MeshDraw*>(a.ptrs[k]);
            x.u32(4 * uint32_t(k), d ? sead::Heap::address3ds(d) : 0);
            if (d)
                writeMeshDraw(image, *d, t0 ? static_cast<const MeshDraw0*>(d) : nullptr);
        }
    };
    if (t0) {
        auto header = [&](uint32_t off, const sead::PtrArrayImpl& a) {
            w.u32(off, uint32_t(a.ptrNum));
            w.u32(off + 4, uint32_t(a.ptrNumMax));
            w.u32(off + 8, a.ptrs ? sead::Heap::address3ds(a.ptrs) : 0);
        };
        header(0x178, t0->firsts);
        header(0x184, t0->seconds);
        meshList(t0->firsts);
        meshList(t0->seconds);
        meshList(inst.meshes68);
    }
    meshList(inst.meshes);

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
        if (inst.flags & 0x2000000)
            writeCullingSlots(image, inst, b);
    }
    if (two)
        writeModelInstance2(image, *two, b);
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

// The words of the lists an instance's draw lists and its destruction change, by 3DS address, as they are now: the
// render singleton's five draw lists (+0x288C) and its list at +0x50 and the model's list of instances (+0xC4), each
// head (prev, next, count) and member (prev, next, and the list), and the instance's own nodes and its meshes' slots
// wherever they are. The instance's heap's list of disposers is left out: the heaps' disposers are not all the
// original's (the test's blocks are its heap's objects alone), and the instance's own node in it is written apart.
// The words that differ between two of them are the ones the call wrote (a list's words change whenever they are
// written).
struct ListWords {
    std::map<uint32_t, uint32_t> words;
    std::map<uint32_t, const void*> owner;   // each word's block (the host pointer its 3DS address is from)

    static ListWords take(const albw::display::ModelInstance& inst, uint32_t inst3ds) {
        using namespace albw::display;
        std::map<const sead::ListNode*, uint32_t> at;   // every node and head, its 3DS address
        std::map<const sead::ListNode*, const void*> block;   // and the block it is in
        std::map<const sead::ListImpl*, uint32_t> heads;
        std::vector<std::pair<const sead::ListNode*, const sead::ListImpl* const*>> members;   // with their list word
        const RenderSingleton* const rs = RenderSingleton::sInstance;
        const uint32_t rs3ds = rs ? sead::Heap::address3ds(rs) : 0;
        auto meshSlots = [&](const MeshDraw* d) {
            const uint32_t d3ds = sead::Heap::address3ds(d);
            for (uint32_t k = 0; k < 7; ++k) {
                at[&d->slots[k]] = d3ds + 4 + 0x10 * k;
                block[&d->slots[k]] = d;
                members.push_back({&d->slots[k], &d->slots[k].list});
            }
        };
        auto head = [&](const sead::ListImpl& l, uint32_t a, const void* b) {
            heads[&l] = a;
            at[&l.startEnd] = a;
            block[&l.startEnd] = b;
        };
        if (rs) {
            for (uint32_t i = 0; i < 5; ++i) {
                head(rs->lists[i], rs3ds + 0x288C + 0xC * i, rs);
                for (const sead::ListNode* n = rs->lists[i].front(); n && n != rs->lists[i].end(); n = n->next)
                {
                    // A draw item of another kind (the shader singleton's, 0x006EF6EC and 0x006EF708) has no image
                    // here: the run stops rather than read it as a mesh.
                    const DrawItem* item = static_cast<const DrawItemSlot*>(n)->data;
                    const MeshDraw* mesh = dynamic_cast<const MeshDraw*>(item);
                    if (item && !mesh) {
                        std::fprintf(stderr, "instance_image: a draw item in render list %u that is not a mesh\n", i);
                        std::exit(2);
                    }
                    meshSlots(mesh);
                }
            }
            head(rs->list50, rs3ds + 0x50, rs);
            for (const sead::ListNode* n = rs->list50.front(); n && n != rs->list50.end(); n = n->next) {
                const ModelInstance* const i = static_cast<const sead::TListNode<ModelInstance>*>(n)->data;
                at[n] = instanceAddress(i) + 0x10;
                block[n] = dynamic_cast<const void*>(i);
                members.push_back({n, &static_cast<const sead::TListMember<ModelInstance>*>(n)->list});
            }
        }
        if (const BchModel* m = inst.model) {
            head(m->instances, sead::Heap::address3ds(m) + 0xC4, m);
            for (const sead::ListNode* n = m->instances.front(); n && n != m->instances.end(); n = n->next) {
                const ModelInstance* const i = static_cast<const sead::TListNode<ModelInstance>*>(n)->data;
                at[n] = instanceAddress(i) + 0x3C;
                block[n] = dynamic_cast<const void*>(i);
                members.push_back({n, &static_cast<const sead::TListMember<ModelInstance>*>(n)->list});
            }
        }
        const void* const me = dynamic_cast<const void*>(&inst);
        block[&inst.singletonNode] = block[&inst.modelNode] = me;
        at[&inst.singletonNode] = inst3ds + 0x10;
        members.push_back({&inst.singletonNode, &inst.singletonNode.list});
        at[&inst.modelNode] = inst3ds + 0x3C;
        members.push_back({&inst.modelNode, &inst.modelNode.list});
        for (const sead::PtrArrayImpl* a : {&inst.meshes, &inst.meshes68})
            for (int32_t k = 0; k < a->ptrNum; ++k)
                if (const auto* d = static_cast<const MeshDraw*>(a->ptrs[k]))
                    meshSlots(d);
        auto addr = [&](const sead::ListNode* n) -> uint32_t {
            if (!n)
                return 0;
            const auto it = at.find(n);
            if (it == at.end()) {
                std::fprintf(stderr, "instance_image: a list node the image doesn't know\n");
                std::exit(2);
            }
            return it->second;
        };
        ListWords w;
        for (const auto& [l, a] : heads) {
            for (uint32_t o = 0; o < 0xC; o += 4)
                w.owner[a + o] = block[&l->startEnd];
            w.words[a] = addr(l->startEnd.prev);
            w.words[a + 4] = addr(l->startEnd.next);
            w.words[a + 8] = uint32_t(l->count);
        }
        for (const auto& [n, list] : members) {
            const uint32_t a = at[n];
            for (uint32_t o = 0; o < 0x10; o += 4)
                w.owner[a + o] = block[n];
            w.words[a] = addr(n->prev);
            w.words[a + 4] = addr(n->next);
            if (list) {
                const auto it = heads.find(*list);
                w.words[a + 0xC] = !*list ? 0 : it != heads.end() ? it->second : 0xFFFFFFFFu;
            }
        }
        return w;
    }
};

// Each word that differs between `before` and `after` (a word only one has is written as `after` has it, or 0).
inline void writeChangedWords(BlockImage& image, const ListWords& before, const ListWords& after) {
    auto put = [&](const ListWords& w, uint32_t a, uint32_t v) {
        image.block(w.owner.at(a));
        BlockImage::Writer(&image, a).u32(0, v);
    };
    for (const auto& [a, v] : after.words) {
        const auto it = before.words.find(a);
        if (it == before.words.end() || it->second != v)
            put(after, a, v);
    }
    for (const auto& [a, v] : before.words)
        if (!after.words.count(a))
            put(before, a, 0);
}

// The render singleton's first lock (+0x2BAC): set to an address no thread has (a tag of the test's own) before a
// call, so whether the call took it shows; then its words written (as lockTaken's) when it did, and it is put back.
inline const char kLockUnheldTag = 0;
inline const void* const kLockUnheld = &kLockUnheldTag;
inline void lockAWatch() {
    if (albw::display::RenderSingleton* rs = albw::display::RenderSingleton::sInstance)
        rs->lockA->cs.owner = kLockUnheld;
}
inline void lockAWritten(BlockImage& image) {
    albw::display::RenderSingleton* rs = albw::display::RenderSingleton::sInstance;
    if (!rs)
        return;
    if (rs->lockA->cs.owner == kLockUnheld) {
        rs->lockA->cs.owner = nullptr;
        return;
    }
    const BlockImage::Writer rw = image.block(rs);
    rw.u32(0x2BBC, 1);
    rw.u32(0x2BC0, 0);
    rw.u32(0x2BC4, 0);
}

// Whether a walk over the draw lists (0x004CE4C8 and the three like it) with `on` and no index gets past +0x164's
// bit `readBit`, and the flags it leaves (the bits `written` set or cleared).
inline bool walkPasses(uint32_t& flags, int32_t on, uint32_t readBit, uint32_t written) {
    if (int32_t(1u & ~(flags >> readBit)) == on)
        return false;
    flags = on == 1 ? flags & ~written : flags | written;
    return true;
}

// What the instance held before 'mlist' or 'mdel', so the words written are known.
struct InstanceDownBefore {
    const void* block = nullptr;   // the instance's block
    uint32_t inst3ds = 0;
    uint32_t flags = 0;
    albw::display::PoolSlot* poolSlot = nullptr;
    int32_t shadowSlot = -1;
    bool destructed = false;
    bool inHeap = false;   // in a heap's list of disposers
    uint32_t prev3ds = 0, next3ds = 0;   // its neighbors there (0: the heap's head), their nodes' 3DS addresses
    ListWords lists;
    static InstanceDownBefore take(const albw::display::ModelInstance& i) {
        InstanceDownBefore b;
        b.block = dynamic_cast<const void*>(&i);
        b.inst3ds = instanceAddress(&i);
        b.flags = i.flags;
        b.poolSlot = i.poolSlot;
        b.shadowSlot = i.shadowSlot;
        b.destructed = i.destructed();
        b.inHeap = !b.destructed && i.disposerHeap;
        if (b.inHeap) {
            auto node = [&](const sead::ListNode* n) -> uint32_t {
                if (!n || n == &i.disposerHeap->disposers.startEnd)
                    return 0;
                return static_cast<const sead::TListNode<sead::IDisposer>*>(n)->data->objectAddress3ds + 8;
            };
            b.prev3ds = node(i.listNode.prev);
            b.next3ds = node(i.listNode.next);
        }
        b.lists = ListWords::take(i, b.inst3ds);
        lockAWatch();
        return b;
    }
};

// What the shadow slot's release (0x00232C04 or 0x00233370, by +0x164's bits 25 and 26) will write in the render
// holder: in each half, the entry the slot names (the first when past the count) when it is taken. Found before the
// call (holderRelease), written after it as the entries are then (`write`), and any of them the call changed.
struct HolderRelease {
    struct Seen {
        const void* entry;
        uint32_t at;
        bool taken;
        uint8_t a, b;   // the two bytes before the call
    };
    std::vector<Seen> first, second;
    const void* holder = nullptr;

    void write(BlockImage& image) const {
        using namespace albw::display;
        for (const Seen& s : first) {
            const auto* e = static_cast<const Entry1B80C0*>(s.entry);
            if (!s.taken && e->m6C == s.a && e->m6D == s.b)
                continue;
            image.block(holder);
            const BlockImage::Writer y(&image, s.at);
            y.u32(0x60, 1);   // its lock (+0x50) taken and let go
            y.u32(0x64, 0);
            y.u32(0x68, 0);
            y.u8(0x6C, e->m6C);
            y.u8(0x6D, e->m6D);
        }
        for (const Seen& s : second) {
            const auto* e = static_cast<const Entry3A40D0*>(s.entry);
            if (!s.taken && e->used == s.a && e->m36 == s.b)
                continue;
            image.block(holder);
            const BlockImage::Writer y(&image, s.at);
            y.u8(0x34, e->used);
            y.u8(0x36, e->m36);
        }
    }
};
inline HolderRelease holderRelease(const albw::display::ModelInstance& inst) {
    using namespace albw::display;
    HolderRelease r;
    const Holder2330F8* const h = Holder2330F8::sInstance;
    r.holder = h;
    if (inst.shadowSlot < 0 || !h || !(inst.flags & 0x6000000u))
        return r;
    const uint32_t h3ds = sead::Heap::address3ds(h);
    const uint32_t slot = uint32_t(inst.shadowSlot);
    for (uint32_t i = 0; i < 2; ++i) {
        const Half2334E0& half = h->halves[int(i)];
        const uint32_t xa = h3ds + 0x10 + 0x5C1C * i;
        if (inst.flags & 0x2000000u) {
            const uint32_t k = half.count > slot ? slot : 0;
            const Entry1B80C0& e = half.array[k];
            r.first.push_back({&e, xa + 0x8C + 0x70 * k, e.m6C != 0, e.m6C, e.m6D});
        } else {
            const uint32_t k = half.count2 > slot ? slot : 0;
            const Entry3A40D0& e = half.array2[k];
            r.second.push_back({&e, xa + 0x1618 + 0x38 * k, e.used != 0, e.used, e.m36});
        }
    }
    return r;
}

// What a walk 'mlist k on index' wrote: +0x164 when the walk wrote it, the lists' words, the lock.
inline void writeDrawListWalk(BlockImage& image, const albw::display::ModelInstance& inst, const InstanceDownBefore& b,
                              int32_t k, int32_t on, int32_t index) {
    static const uint32_t kRead[5] = {0, 1, 3, 4, 5}, kWritten[5] = {0, 8, 8, 0x10, 0x20};
    uint32_t flags = b.flags;
    const bool wrote = (k <= 2 && index >= 0) ? on != 0 : walkPasses(flags, on, kRead[k], kWritten[k]);
    if (wrote)
        image.block(b.block).u32(0x164, inst.flags);
    writeChangedWords(image, b.lists, ListWords::take(inst, b.inst3ds));
    lockAWritten(image);
}

// What the destructor 'mdel' (0x004D0A60, then 0x004A1520) wrote: the vtables at +0, the pool slot given up, the
// shadow slot given back (+0x13C, +0x164 and the holder's entry in each half), +0x164 as the walks leave it, the lists'
// words, the lock, and the heap word +4 (1 once destroyed).
inline void writeInstanceDown(BlockImage& image, const albw::display::ModelInstance& inst, const InstanceDownBefore& b) {
    using namespace albw::display;
    const BlockImage::Writer w = image.block(b.block);
    w.u32(0, 0x006F7DF0);   // sead::IDisposer's vtable, the last written
    uint32_t flags = b.flags;
    bool flagsWritten = false;
    if (b.poolSlot) {
        w.u32(0x4C, inst.poolSlot ? poolSlotAddress(inst.poolSlot) : 0);
        image.block(RenderSingleton::sInstance);
        const BlockImage::Writer pw(&image, poolSlotAddress(b.poolSlot));
        pw.u32(0, b.poolSlot->taken.instance ? instanceAddress(b.poolSlot->taken.instance) : 0);
        pw.u8(4, b.poolSlot->taken.leaving);
    }
    if (b.shadowSlot >= 0) {
        w.u32(0x13C, uint32_t(inst.shadowSlot));
        flags &= ~0x6000000u;
        flagsWritten = true;
    }
    flagsWritten |= walkPasses(flags, 0, 1, 8);
    flagsWritten |= walkPasses(flags, 0, 3, 8);
    flagsWritten |= walkPasses(flags, 0, 4, 0x10);
    flagsWritten |= walkPasses(flags, 0, 5, 0x20);
    if (flagsWritten)
        w.u32(0x164, inst.flags);
    if (!b.destructed) {
        if (b.inHeap) {   // 0x0049AFE4: its node in the heap's list taken out and cleared (0x0010F1F8)
            w.u32(8, 0);
            w.u32(0xC, 0);
            // the neighbors' words, in the heap's blocks they are in (the heap's head and count are in the heap
            // object, which the test's blocks leave out)
            std::map<uint32_t, const void*> blocks;
            inst.disposerHeap->forEachBlock(
                [](void* blk, void* ctx) {
                    (*static_cast<std::map<uint32_t, const void*>*>(ctx))[sead::Heap::address3ds(blk)] = blk;
                },
                &blocks);
            auto put = [&](uint32_t a, uint32_t v) {
                auto it = blocks.upper_bound(a);
                if (!a || it == blocks.begin())
                    return;
                --it;
                image.block(it->second);
                BlockImage::Writer(&image, a).u32(0, v);
            };
            const uint32_t head = inst.disposerHeap->objectAddress3ds + 0x40;
            if (b.prev3ds)
                put(b.prev3ds + 4, b.next3ds ? b.next3ds : head);
            put(b.next3ds, b.prev3ds ? b.prev3ds : head);
        }
        w.u32(4, inst.destructed() ? 1 : 0);   // the word at 0x007151D8 once destroyed
    }
    writeChangedWords(image, b.lists, ListWords::take(inst, b.inst3ds));
    lockAWritten(image);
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
