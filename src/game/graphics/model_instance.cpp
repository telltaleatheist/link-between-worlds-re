#include "game/graphics/model_instance.h"
#include "game/graphics/model_instance2.h"

#include <algorithm>
#include <cstring>
#include <new>

#include "crt/arm_float.h"
#include "game/app/resource_root.h"
#include "game/common/actors.h"
#include "game/common/not_ported.h"
#include "game/graphics/bch_animation.h"
#include "game/graphics/bch_model.h"
#include "game/graphics/holder_2330f8.h"
#include "game/graphics/model_animator.h"
#include "game/graphics/render_mgr.h"
#include "game/graphics/render_singleton.h"
#include "game/sead/heap.h"
#include "platform/ctr/le_bytes.h"

namespace albw {
namespace display {

namespace {

using albw_ctr::le32;
using albw_ctr::le16;
BchRef plus(BchRef r, uint32_t off) { return {r.section, r.offset + off}; }

// The 3DS address of a place in a file (its part's address plus the offset).
uint32_t addressOf(const H3dResource& h, BchRef r) { return h.sections[r.section].address3ds + r.offset; }

const float kIdentity34[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};

// Room for `T` (its 3DS size) from the current heap, built there; null with no room.
template <class T>
T* newInCurrentHeap(uint32_t size3ds) {
    void* const p = sead::allocFromCurrentHeap(size3ds, sizeof(T));
    return p ? new (p) T() : nullptr;
}

}  // namespace

int32_t ModelInstance::sShadowMode = -1;

// 0x0026F124, with 0x0026F0F0 for each slot.
ColorPair::ColorPair() {
    const uint8_t black[4] = {0, 0, 0, 0xFF}, grey[4] = {0x80, 0x80, 0x80, 0xFF};
    std::memcpy(slots[0].color, black, 4);
    std::memcpy(slots[1].color, grey, 4);
}

// 0x003FA4B8. FIX (A): with no floats the original's loop runs on past the buffer, and with no buffer it writes at
// address 0 (docs/fixes.md).
void FloatBuffer::init(float* p, uint32_t n) {
    data = p;
    count = n;
    if (!n)
        originalFaults(0x003FA4DC, "a buffer of no floats: its fill runs past it");
    if (!p)
        originalFaults(0x003FA4DC, "no room for a buffer of floats: it is filled at address 0");
    for (uint32_t i = 0; i < n; ++i)
        p[i] = 0.0f;
}

// 0x001712B4. FIX (A): the reads the original makes through null or past the instance's states stop here (docs/fixes.md).
// Inlined in 0x001712B4 (0x001712C0 to 0x00171378) and 0x002C2610: the vtable 0x006D78B4 until the kind's own.
DrawItem::DrawItem() {
    for (DrawItemSlot& s : slots)
        s.data = this;
    keyLow = materialWord;
    keyHigh = packed();
}

MeshDraw::MeshDraw(ModelInstance* inst, const H3dResource& file, BchRef meshRef) {
    instance = inst;
    mesh = meshRef;
    meshFile = &file;
    const uint8_t* const me = bchBytes(file, meshRef, 0x38, 0x00171394);
    const uint16_t material16 = le16(me);
    const BchTarget record = bchTarget(file, plus(meshRef, 0x2C), 0x00171390);
    const BchTarget list = bchTarget(*record.file, plus(record.ref, 0x34), 0x00171398);
    material = plus(list.ref, 0x2C * uint32_t(material16));
    materialFile = list.file;
    const BchModel* const model = inst->model;
    if (!model->uniforms)
        originalFaults(0x001713C8, "a model with no uniform records: read through null");
    uniformRecord = model->uniforms[material16 < model->uniformCount ? material16 : 0];
    const BchTarget meshes = bchTarget(*record.file, plus(record.ref, 0x40), 0x001713DC);
    index = int32_t(addressOf(file, meshRef) - addressOf(*meshes.file, meshes.ref)) / 0x38;
    links = newInCurrentHeap<MeshLinks>(MeshLinks::k3dsSize);   // 0x0010BAB4, 0x003714B4
    layer = 0xC4;
    bchBytes(*materialFile, material, 4, 0x0017141C);   // the material's word read; what it names is read next
    const BchTarget params = bchTarget(*materialFile, material, 0x00171420);
    materialWordFrom = {params.file, params.ref};
    materialWord = bchWordValue(*params.file, params.ref, 0x00171420);
    if (!uniformRecord)
        originalFaults(0x0017142C, "a material with no uniform record: its number read through null");
    uniform = uniformRecord->index;
    const BchStateSet* const set = inst->states;
    if (!set->states || material16 >= set->count)
        originalFaults(0x00171454, "a mesh's material past the instance's material states: read past them");
    state20 = uint8_t(set->states[material16].m20);
    const uint16_t flags06 = le16(me + 6);
    mesh07 = uint8_t((flags06 >> 8) & 3);
    mesh06 = uint8_t(flags06);
    keyLow = materialWord;
    keyHigh = packed();
    const uint8_t* const p = bchBytes(*params.file, params.ref, 8, 0x001714C8);
    const BchTarget commands = bchTarget(*params.file, plus(params.ref, 0xD0), 0x001714CC);
    mA4 = uint16_t(le32(bchBytes(*commands.file, plus(commands.ref, 0x10 + 4 * uint32_t(p[7])), 4, 0x001714D4)));
    mA6 = uint16_t(le32(bchBytes(*commands.file, plus(commands.ref, 0x18 + 4 * uint32_t(p[7])), 4, 0x001714F0)));
}

uint32_t DrawItem::packed() const {
    return (state20 & 0x1Fu) | uint32_t(uniform) << 5 | uint32_t(mesh06) << 13 | uint32_t(layer) << 19 |
           uint32_t(m88 != 0) << 27 | uint32_t(mesh07 & 3) << 28;
}

int32_t DrawItem::compare(const void* a, const void* b) {
    const DrawItem* const x = static_cast<const DrawItem*>(a);
    const DrawItem* const y = static_cast<const DrawItem*>(b);
    const uint64_t kx = uint64_t(x->keyHigh) << 32 | x->keyLow;
    const uint64_t ky = uint64_t(y->keyHigh) << 32 | y->keyLow;
    if (kx < ky)
        return -1;
    return kx == ky ? 0 : 1;
}

// 0x004D08D4
ModelInstance::ModelInstance(uint32_t address3ds)
    : IDisposer(nullptr, HeapNullOption::CurrentHeap, address3ds) {
    bits.filled = 1;
    for (float& f : scale)
        f = 1.0f;
    std::memcpy(matrix80, kIdentity34, sizeof matrix80);
    std::memcpy(matrixB0, kIdentity34, sizeof matrixB0);
    const float identity33[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};
    std::memcpy(rotation, identity33, sizeof rotation);
    std::memcpy(matrix104, kIdentity34, sizeof matrix104);
    colors = newInCurrentHeap<ColorPair>(ColorPair::k3dsSize);   // 0x0010BAB4, 0x0026F124
}

namespace {

// Mesh `i` of a list of the instance's meshes, as the original reads it: null past its count.
MeshDraw* meshAt(const sead::PtrArrayImpl& a, int32_t i) {
    return uint32_t(a.ptrNum) > uint32_t(i) ? static_cast<MeshDraw*>(a.ptrs[i]) : nullptr;
}

using MeshOp = void (*)(RenderSingleton*, MeshDraw*);

// The walks' common part (0x004CE4C8 and the three like it), past the singleton's read: one mesh (`index` at or above
// 0, the bit `indexBit` cleared first when putting in) or, when bit `readBit` of +0x164 says otherwise, all of them,
// the bits `written` set when taking out and cleared when putting in.
void walk(ModelInstance& inst, RenderSingleton* rs, int32_t on, int32_t index, uint32_t readBit, uint32_t written,
          uint32_t indexBit, MeshOp add, MeshOp remove) {
    auto call = [&](MeshOp op, MeshDraw* d) { op(rs, d); };
    if (index >= 0) {
        if (on)
            inst.flags &= ~indexBit;
        call(on ? add : remove, meshAt(inst.meshes, index));
        if (inst.meshes68.ptrNum == 0)
            return;
        call(on ? add : remove, meshAt(inst.meshes68, index));
        return;
    }
    if (int32_t(1u & ~(inst.flags >> readBit)) == on)
        return;
    if (on == 1)
        inst.flags &= ~written;
    else
        inst.flags |= written;
    for (int32_t i = 0; i < inst.meshes.ptrNum; ++i)
        call(on ? add : remove, meshAt(inst.meshes, i));
    for (int32_t i = 0; i < inst.meshes68.ptrNum; ++i)
        call(on ? add : remove, meshAt(inst.meshes68, i));
}

// Every slot of each mesh of the list out of any list it is in. FIX (A): a null mesh is read through by the
// original at `faultAt` (docs/fixes.md).
void unlinkMeshes(const sead::PtrArrayImpl& a, uint32_t faultAt) {
    for (int32_t i = 0; i < a.ptrNum; ++i) {
        MeshDraw* const d = meshAt(a, i);
        if (!d)
            originalFaults(faultAt, "no mesh in an instance's list: its slots read through null");
        for (DrawItemSlot& s : d->slots)
            if (sead::ListImpl* const l = s.list) {
                s.list = nullptr;
                l->erase(&s);
            }
    }
}

}  // namespace

// 0x004CE4C8
void ModelInstance::drawList1(int32_t on, int32_t index) {
    walk(*this, RenderSingleton::sInstance, on, index, 1, 8, 2, &RenderSingleton::addToList1,
         &RenderSingleton::removeFromList1);
}

// 0x004CF864
void ModelInstance::drawList2(int32_t on, int32_t index) {
    walk(*this, RenderSingleton::sInstance, on, index, 3, 8, 8, &RenderSingleton::addToList2,
         &RenderSingleton::removeFromList2);
}

// 0x004CF294
void ModelInstance::drawList3(int32_t on) {
    walk(*this, RenderSingleton::sInstance, on, -1, 4, 0x10, 0, &RenderSingleton::addToList3,
         &RenderSingleton::removeFromList3);
}

// 0x004CF118
void ModelInstance::drawList4(int32_t on) {
    walk(*this, RenderSingleton::sInstance, on, -1, 5, 0x20, 0, &RenderSingleton::addToList4,
         &RenderSingleton::removeFromList4);
}

// 0x004D0804. FIX (A): no model, states or render holder is read through null (docs/fixes.md).
void ModelInstance::takeTextures(sead::Heap* heap) {
    if (!model)
        originalFaults(0x004D0818, "a model's instance with no model: its record read through null");
    if (!states)
        originalFaults(0x004D0820, "a model's instance with no states: their count read through null");
    for (uint32_t i = 0; i < states->count; ++i) {
        h3dTakeTextures(*model->h3d, model->model, uint16_t(i), states->states[i]);
        states->states[i].flags |= 0x100;
    }
    if (flags & 0x2000000) {
        Holder2330F8* const h = Holder2330F8::sInstance;
        if (!h)
            originalFaults(0x00232C30, "no render holder: its slots read through null");
        h->releaseSlot(shadowSlot);
        shadowSlot = h->claimSlot(this, heap, heap);
    }
    flags |= 0x4000;
}

// 0x004D0A60. FIX (A): with a shadow slot and no render holder the original reads through null (docs/fixes.md).
ModelInstance::~ModelInstance() {
    if (poolSlot) {
        poolSlot->taken.instance = nullptr;
        poolSlot->taken.leaving = 1;
        poolSlot = nullptr;
    }
    if (shadowSlot >= 0) {
        Holder2330F8* const h = Holder2330F8::sInstance;
        if (flags & 0x2000000) {
            if (!h)
                originalFaults(0x00232C30, "no render holder: its slots read through null");
            h->releaseSlot(shadowSlot);   // 0x00232C04
        } else if (flags & 0x4000000) {
            if (!h)
                originalFaults(0x0023339C, "no render holder: its shadow slots read through null");
            h->releaseShadowSlot(shadowSlot);   // 0x00233370
        }
        shadowSlot = -1;
        flags &= ~0x6000000u;
    }
    if (sead::ListImpl* const l = singletonNode.list) {
        singletonNode.list = nullptr;
        l->erase(&singletonNode);
    }
    if (sead::ListImpl* const l = modelNode.list) {
        modelNode.list = nullptr;
        l->erase(&modelNode);
    }
    drawList1(0, -1);
    drawList2(0, -1);
    drawList3(0);
    drawList4(0);
    unlinkMeshes(meshes, 0x004D0B9C);
    unlinkMeshes(meshes68, 0x004D0C10);
}

// 0x004CF230
void ModelInstance::setLayer(uint8_t v) {
    layer = v;
    for (int32_t i = 0; i < meshes.ptrNum; ++i) {
        MeshDraw* const d = static_cast<MeshDraw*>(meshes.ptrs[i]);
        d->layer = layer;
        d->keyHigh = (d->keyHigh & 0xF807FFFFu) | uint32_t(layer) << 19;
    }
}

// 0x004CE738
MeshDraw* ModelInstance::makeMesh(const H3dResource& file, BchRef meshRef) {
    void* const p = sead::allocFromCurrentHeap(MeshDraw::k3dsSize, sizeof(MeshDraw));
    return p ? new (p) MeshDraw(this, file, meshRef) : nullptr;
}

// 0x004CE0BC. FIX (A): where the original writes or reads through null (no room for the world pair, a skinned model
// with no skeleton or no bones, no render singleton or holder), it stops (docs/fixes.md).
void ModelInstance::init(BchModel* m, BchStateSet* st, BchSkeleton* sk, const ModelInstanceArg& arg) {
    model = m;
    shadowSlot = -1;
    states = st;
    skeleton = sk;
    argFlags = arg.flags;
    const H3dResource& h = *m->h3d;
    const uint8_t* const rec = bchBytes(h, m->model, 0x94, 0x004CE0F0);
    skinned = uint8_t((rec[0] & 2) >> 1);
    m->buildBits(bits, nullptr);   // 0x00522F44
    world = newInCurrentHeap<WorldPair>(WorldPair::k3dsSize);
    bool lit = false;
    if (const Object00706E20* w = Object00706E20::sInstance) {
        if (!world)
            originalFaults(0x004CE158, "no room for an instance's world pair: written at address 0");
        world->object = w->m3DBDC;
        world->m04 = w->m3DBE0;
        if (const ActorProfile* o = world->object) {
            m134 = o->m2C;
            m138 = o->m30;
            lit = o->m23 == 2;
        }
    }
    meshes.allocBuffer(int32_t(le32(rec + 0x44)), nullptr, 4);   // 0x0010B380
    for (int32_t i = 0; i < meshes.ptrNumMax; ++i) {
        const BchTarget list = bchTarget(h, plus(m->model, 0x40), 0x004CE1D0);
        MeshDraw* const d = makeMesh(*list.file, plus(list.ref, 0x38 * uint32_t(i)));
        if (d && meshes.ptrNum < meshes.ptrNumMax)
            meshes.ptrs[meshes.ptrNum++] = d;
    }
    meshes.shakerSort(&MeshDraw::compare);   // 0x0048C258 with 0x00429EB4
    if (skinned) {
        if (!sk)
            originalFaults(0x004CE248, "a skinned model's instance with no skeleton: read through null");
        const uint32_t n = sk->poseCount;
        float* const buf = static_cast<float*>(sead::allocFromCurrentHeap(n * 0xC, n * 3 * sizeof(float)));   // 0x0010BA78
        weights.init(buf, n * 3);   // 0x003FA4B8
        for (uint32_t i = 0; i < weights.count; ++i)
            weights.data[i] = 0.0f;
        if (!sk->poses)
            originalFaults(0x004CE2A0, "a skinned model's skeleton with no poses: its first pose read through null");
        sk->poses[0].flags |= 2;
    }
    flags = 0x0080003E;
    if (lit)
        flags += 0x90000;
    if (arg.skeleton)
        flags |= 0x1000000;
    if (skinned)
        for (uint32_t i = 0; i < sk->poseCount; ++i) {
            const BchTarget bones = bchTarget(h, plus(m->model, 0x70), 0x004CE308);
            if (le32(bchBytes(*bones.file, plus(bones.ref, 100 * i), 4, 0x004CE30C)) & 0x70000) {
                flags |= 0x10000000;
                break;
            }
        }
    const int32_t mode = sShadowMode >= 0 ? sShadowMode : int32_t(arg.mode);
    if (rec[0] & 4) {
        // a slot in each half of the render holder for the model's culling, and with mode 1 its owner and matrix
        sead::Heap* const heap = arg.slotHeap ? arg.slotHeap : sead::HeapMgr::getCurrentHeap();   // 0x0010DB90
        Holder2330F8* const h = Holder2330F8::sInstance;
        if (!h)
            originalFaults(0x00233640, "no render holder: its slots read through null");
        shadowSlot = h->claimSlot(this, heap, arg.slotHeap2);   // 0x002335E0
        if (shadowSlot >= 0)
            flags |= 0x2000000;
        if (mode == 1 && (flags & 0x1000) != 0x1000) {
            flags |= 0x1000;
            if (flags & 0x2000000)
                for (int half = 0; half < 2; ++half) {
                    h->setSlotOwner(half, this, shadowSlot);   // 0x001B8048
                    h->cullSlot(half, shadowSlot);             // 0x001B7F54
                }
        }
    } else if (mode == 0 && 0.0f < m->radius) {
        if (!Holder2330F8::sInstance)
            originalFaults(0x002332C4, "no render holder: its shadow slots read through null");
        shadowSlot = Holder2330F8::sInstance->claimShadowSlot(this);   // 0x0023328C
        if (shadowSlot >= 0) {
            shadowCenter[0] = m->center[0];
            shadowCenter[1] = m->center[1];
            shadowCenter[2] = m->center[2];
            shadowCenter[3] = m->radius;
            flags |= 0x4000000;
        }
    }
    RenderSingleton* const rs = RenderSingleton::sInstance;
    if (!rs)
        originalFaults(0x0010C0CC, "no render singleton: its lock (+0x2BC8) read through null");
    rs->lockB->lock();
    poolSlot = rs->takeSlot(this);   // 0x001300D4
    rs->lockB->unlock();
}

// 0x004CE68C. FIX (A): a mesh number past the instance's meshes, or a mesh with no links, is read through null.
void ModelInstance::attach(uint32_t meshNumber, MeshAttachment* a) {
    MeshDraw* const d = meshNumber < uint32_t(meshes.ptrNum) ? static_cast<MeshDraw*>(meshes.ptrs[meshNumber]) : nullptr;
    if (!d)
        originalFaults(0x004CE6AC, "a mesh past the instance's: its links read through null");
    MeshLinks* const l = d->links;
    auto leave = [&]() {
        if (sead::ListImpl* old = a->node.list) {
            a->node.list = nullptr;
            old->erase(&a->node);
        }
    };
    if (a->attached) {
        leave();
        a->attached = 0;
    }
    leave();
    if (!l)
        originalFaults(0x004CE71C, "a mesh with no links: the attachment linked at address 4");
    a->node.list = &l->list;
    l->list.pushBack(&a->node);
    a->attached = 1;
}

// 0x004D0194. The original compares the numbers as floats, here and in the next.
void ModelInstance::askFirstColor(int32_t which) {
    if (!colors)
        originalFaults(0x004D01D0, "a model with no colors: written through null");
    colors->slots[0].m01 = uint8_t(std::clamp(which, 0, 25));
}

// 0x004D0268
void ModelInstance::askSecondColor(int32_t which) {
    if (!colors)
        originalFaults(0x004D02A0, "a model with no colors: written through null");
    colors->slots[1].m01 = uint8_t(std::clamp(which, 0, 4));
}

// 0x00584E64
int32_t ModelInstance::firstColor() const {
    if (!colors)   // FIX (A): docs/fixes.md
        originalFaults(0x00584E68, "a model with no colors: read through null");
    return int8_t(colors->slots[0].m00);
}

// 0x00584E70
int32_t ModelInstance::secondColor() const {
    if (!colors)   // FIX (A): docs/fixes.md
        originalFaults(0x00584E74, "a model with no colors: read through null");
    return int8_t(colors->slots[1].m00);
}

// 0x004CF478
void ModelInstance::setShown(int32_t v) {
    if (int32_t(int8_t(bits.filled)) == v)
        return;
    RenderSingleton* const rs = RenderSingleton::sInstance;
    if (!rs)
        originalFaults(0x0010C0CC, "no render singleton: its lock (+0x2BC8) read through null");
    rs->lockB->lock();
    if (v == 0) {
        if (poolSlot && (~flags & 0x3Eu) == 0)
            poolSlot->taken.leaving = 1;
    } else if (!poolSlot) {
        poolSlot = rs->takeSlot(this);   // 0x001300D4
    } else {
        poolSlot->taken.leaving = 0;
    }
    bits.filled = uint8_t(v);
    rs->lockB->unlock();
}

// 0x004CEA18
void ModelInstance::showMesh(bool show, int32_t mesh) {
    const MeshDraw* const draw = uint32_t(meshes.ptrNum) > uint32_t(mesh) ? static_cast<const MeshDraw*>(meshes.ptrs[mesh]) : nullptr;
    if (!draw)
        originalFaults(0x004CEA38, "a mesh the instance does not have: read through null");
    const uint8_t* const record = bchBytes(*draw->meshFile, draw->mesh, 6, 0x004CEA3C);
    const uint32_t bit = le16(record + 4);
    uint8_t& bits8 = bits.bits[bit >> 3];
    const uint8_t mask = uint8_t(1u << (bit & 7));
    if (show && !(bits8 & mask)) {
        uint16_t& flags16 = states->states[le16(record)].flags;
        if (flags16 & 1)
            flags16 |= 0x100;
    }
    bits8 = uint8_t(show ? bits8 | mask : bits8 & ~mask);
}

void ModelInstance::setLit(bool on, uint32_t at) {
    if (!states)   // FIX (A): docs/fixes.md
        originalFaults(at, "an instance with no materials: read through null");
    display::BchStateSet& all = *states;
    for (int32_t i = 0; i < int32_t(all.count); ++i) {
        if (!all.states) {   // the original passes over the first of them, and no more
            if (i == 0)
                continue;
            originalFaults(at + 0x28, "materials counted that are not there");
        }
        uint16_t& flags16 = all.states[i].flags;
        flags16 = on ? flags16 | 0x400 : flags16 & ~0x400;
    }
    if (on)
        flags |= 0x10000;
    else
        flags = (flags | 0x4000) & ~0x10000u;
}

// 0x00584CA8. FIX (A): a material past the instance's states is read past them; ours models a state's words up to
// +0x50 (docs/fixes.md).
uint32_t* ModelInstance::stateWord(int32_t material, int32_t word) {
    if (!states || !states->states || uint32_t(material) >= states->count)
        originalFaults(0x00584CA8, "a material past the instance's states: read past them");
    BchMaterialState& s = states->states[material];
    if (word >= 0 && word < 11)
        return &s.m24[word];
    if (word == 11)
        return &s.m50;
    notPorted(0x00584CA8);   // a state's words past +0x50 are not modeled
}

namespace {

// The model's flag for material `material` in `flags` (`count` of them; the first past them), as 0x00330D98 and
// 0x002C3B70 read it. FIX (A): with no flags the original reads through null at `faultAt` (docs/fixes.md).
uint8_t materialFlag(const uint8_t* flags, uint32_t count, uint16_t material, uint32_t faultAt) {
    if (!flags)
        originalFaults(faultAt, "a model with no material flags: read through null");
    return flags[count > material ? material : 0];
}

// 0x00330D98's walk of the material's command list (as readCommandFlags in bch_model.cpp walks it): 1 when the first
// command for register 0x107 (depth and color masks) has bit 12 (depth writes) clear, else 0. The command after it is
// read before the walk ends. FIX (A): a list past the end of its part is read by the original into whatever follows.
uint8_t depthWritesOff(const H3dResource& h, BchRef params) {
    const uint32_t count = le32(bchBytes(h, plus(params, 0xCC), 4, 0x00330DE8));
    const uint32_t end = count << 2;
    if (!end)
        return 0;
    const BchTarget list = bchTarget(h, plus(params, 0xD0), 0x00330DEC);
    auto word = [&](uint32_t off, uint32_t faultAt) {
        if (uint64_t(off) + 4 > list.room)
            originalFaults(faultAt, "a material's command list past the end of its part");
        return le32(list.host + off);
    };
    uint32_t cur = 0, next = 0, reg = 0;
    auto load = [&](uint32_t at, uint32_t faultAt) {
        cur = at;
        const uint32_t header = word(at + 4, faultAt);
        reg = header & 0xFFFF;
        next = at + 8 + ((header >> 20) & 0xFF) * 4;
        if (end <= next)
            next = end;
        else if (next & 4)
            next += 4;
    };
    load(0, 0x00330E08);
    uint8_t off = 0;
    for (;;) {
        const bool found = reg == 0x107;
        if (found && !(word(cur, 0x00330EA8) & 0x1000))
            off = 1;
        if (next == end)
            return off;
        load(next, 0x00330ED0);
        if (found)
            return off;
    }
}

// A type 0 mesh's block: room for 0xB8 bytes in the 3DS heap (0x0010BAB4), or null.
template <class T>
void* meshDraw0Block() {
    return sead::allocFromCurrentHeap(MeshDraw0::k3dsSize, sizeof(T));
}

// The ARM's PtrArray push (inlined): `p` at the end while there is room.
void pushIfRoom(sead::PtrArrayImpl& a, void* p) {
    if (a.ptrNum < a.ptrNumMax)
        a.ptrs[a.ptrNum++] = p;
}

}  // namespace

// 0x002C3DA4. FIX (A): a mesh not made (no room) is written through null by the original (docs/fixes.md).
void ModelInstance0::setLayer(uint8_t v) {
    layer = v;
    const uint8_t below = int32_t(albw_f32_bits(m154)) < 0x3F800000 ? 1 : 0;
    auto set = [&](MeshDraw* d, uint8_t l, uint32_t faultAt) {
        if (!d)
            originalFaults(faultAt, "an instance's mesh not made: written through null");
        d->layer = l;
        d->keyHigh = (d->keyHigh & ~0x07F80000u) | uint32_t(l) << 19;
        d->m88 = below;
        d->keyHigh = below ? d->keyHigh | 0x8000000u : d->keyHigh & ~0x8000000u;
    };
    for (int32_t i = 0; i < firsts.ptrNum; ++i) {
        set(meshAt(firsts, i), layer, 0x002C3DEC);
        set(meshAt(seconds, i), uint8_t(layer + 1), 0x002C3E54);
    }
}

// 0x00330D98: type 1's mesh (0x001712B4), then +0xAC cleared, the alpha flag and whether the material's commands
// turn depth writes off.
MeshDraw0First::MeshDraw0First(ModelInstance* instance, const H3dResource& file, BchRef mesh)
    : MeshDraw0(instance, file, mesh) {
    const BchModel* const m = this->instance->model;
    const uint16_t material = le16(bchBytes(*meshFile, this->mesh, 2, 0x00330DC4));
    mB1 = materialFlag(m->alphaTest, m->alphaTestCount, material, 0x00330DD8);
    const BchTarget params = bchTarget(*materialFile, this->material, 0x00330DE8);
    mB0 = depthWritesOff(*params.file, params.ref);
}

// Inlined in 0x002C3B70 (0x002C3C3C to 0x002C3C90): type 1's mesh (0x001712B4), the first named, the model's flags.
MeshDraw0Second::MeshDraw0Second(ModelInstance* instance, const H3dResource& file, BchRef mesh, MeshDraw0First* first)
    : MeshDraw0(instance, file, mesh) {
    other = first;
    const BchModel* const m = this->instance->model;
    const uint16_t material = le16(bchBytes(*meshFile, this->mesh, 2, 0x002C3C54));
    mB0 = materialFlag(m->noDepthWrite, m->noDepthWriteCount, material, 0x002C3C6C);
    mB1 = materialFlag(m->alphaTest, m->alphaTestCount, material, 0x002C3C90);
}

// 0x002C3D9C
MeshDraw* ModelInstance0::makeMesh(const H3dResource&, BchRef) { return nullptr; }

// 0x002C3B70. FIX (A): a second mesh made when its first was not is written through null by the original
// (docs/fixes.md).
void ModelInstance0::init(BchModel* m, BchStateSet* st, BchSkeleton* sk, const ModelInstanceArg& arg) {
    ModelInstance::init(m, st, sk, arg);   // 0x004CE0BC
    const int32_t count = int32_t(le32(bchBytes(*m->h3d, m->model, 0x48, 0x002C3B98) + 0x44));
    meshes68.allocBuffer(count, nullptr, 4);   // 0x0010B380
    firsts.allocBuffer(count, nullptr, 4);
    seconds.allocBuffer(count, nullptr, 4);
    for (int32_t i = 0; i < count; ++i) {
        const BchTarget list = bchTarget(*model->h3d, plus(model->model, 0x40), 0x002C3BEC);
        const BchRef mesh = plus(list.ref, 0x38 * uint32_t(i));
        void* const pa = meshDraw0Block<MeshDraw0First>();
        MeshDraw0First* const a = pa ? new (pa) MeshDraw0First(this, *list.file, mesh) : nullptr;
        void* const pb = meshDraw0Block<MeshDraw0Second>();
        MeshDraw0Second* const b = pb ? new (pb) MeshDraw0Second(this, *list.file, mesh, a) : nullptr;
        if (b) {
            if (!a)
                originalFaults(0x002C3C98, "a type 0 instance's first mesh not made: its other written through null");
            a->other = b;
        }
        pushIfRoom(firsts, a);
        pushIfRoom(seconds, b);
    }
    meshes.ptrNum = 0;
    for (int32_t i = 0; i < count; ++i) {
        pushIfRoom(meshes, meshAt(firsts, i));
        pushIfRoom(meshes68, meshAt(seconds, i));
    }
    flags |= 0x20000000;
}

// 0x00504CC0 (sead's type check of the found resource against the .bch resource's type, 0x007261F8).
BchResource* findBchResource(const sead::SafeString& name) {
    if (!ResourceRoot::sInstance)
        originalFaults(0x001E1080, "no resource root: its slots read through null");
    sead::NamedResource* const r = ResourceRoot::sInstance->findResource(name, -1);   // 0x001E1064
    return r ? dynamic_cast<BchResource*>(r) : nullptr;
}

// 0x00533400
BchModel* findModel(const BchResource& resource, const sead::SafeString& name) {
    for (int32_t i = 0; i < resource.models.ptrNum; ++i) {
        BchModel* const m = static_cast<BchModel*>(resource.models.ptrs[i]);
        const BchTarget n = bchTarget(*m->h3d, plus(m->model, 0x84), 0x00533438);
        name.assureTermination();
        if (name.isEqual(sead::SafeString(reinterpret_cast<const char*>(n.host))))
            return m;
    }
    return nullptr;
}

// 0x005330BC
int32_t findModelNumber(const BchResource& resource, const sead::SafeString& name) {
    for (int32_t i = 0; i < resource.models.ptrNum; ++i) {
        const BchModel* const m = static_cast<const BchModel*>(resource.models.ptrs[i]);
        const BchTarget n = bchTarget(*m->h3d, plus(m->model, 0x84), 0x005330F4);
        name.assureTermination();
        if (name.isEqual(sead::SafeString(reinterpret_cast<const char*>(n.host))))
            return i;
    }
    return -1;
}

// 0x00533304
BchAnimation* findAnimation(const BchResource* resource, const sead::SafeString& name, uint32_t kind) {
    if (!resource)
        originalFaults(0x00533314, "no .bch resource to look for an animation in: its animations read through null");
    for (int32_t i = 0; i < resource->animations.ptrNum; ++i) {
        BchAnimation* const a = static_cast<BchAnimation*>(resource->animations.ptrs[i]);
        if (bchBytes(*a->h3d, a->record, 6, 0x00533334)[5] != kind)
            continue;
        const BchTarget n = bchTarget(*a->h3d, a->record, 0x00533340);
        if (name.isEqual(sead::SafeString(reinterpret_cast<const char*>(n.host))))
            return a;
    }
    return nullptr;
}

namespace {

// What `name` is in one of a model's name trees (`tree` its place in the model's record). FIX (A): no model is read through null.
uint16_t namedIn(const BchModel* model, uint32_t tree, const sead::SafeString& name, uint32_t faultAt) {
    if (!model)
        originalFaults(faultAt, "an instance with no model: its names read through null");
    const char* const text = name.cstr();
    return findName(*model->h3d, plus(model->model, tree), text, uint32_t(std::strlen(text)));   // 0x00564ABC
}

}  // namespace

// 0x00564A78
uint32_t ModelInstance::joint(const sead::SafeString& name) const { return namedIn(model, 0x74, name, 0x00564A84); }

// 0x00584C14
int32_t ModelInstance::meshNamed(const sead::SafeString& name) const {
    const uint16_t wanted = namedIn(model, 0x88, name, 0x00584C24);
    if (wanted == 0xFFFF)
        return -1;
    for (int32_t i = 0; i < meshes.ptrNum; ++i) {
        const MeshDraw* const d = static_cast<const MeshDraw*>(meshes.ptrs[i]);
        if (!d)
            originalFaults(0x00584C84, "a mesh there was no room for: its record read through null");
        if (le16(bchBytes(*d->meshFile, d->mesh, 6, 0x00584C88) + 4) == wanted)
            return i;
    }
    return -1;
}

// 0x003B59C8
void ModelInstance::rest(ModelInstance* instance, ModelAnimator* animator) {
    if (!animator)
        originalFaults(0x00169318, "no animator to stop: what it is asked read through null");
    animator->ask(AnimatorRequest(-1, 0, 0));
    if (!instance)
        originalFaults(0x003B5A00, "no instance to put back as its file has it: its skeleton read through null");
    if (!instance->model)
        originalFaults(0x003B5A08, "an instance with no model: its joints read through null");
    if (!instance->skeleton)
        originalFaults(0x00566764, "an instance with no skeleton: its joints' count read through null");
    h3dRestJoints(*instance->model->h3d, instance->model->model, *instance->skeleton);   // 0x00566750
}

// 0x004D0134
void ModelInstance::setMeshes07(uint8_t v) {
    for (int32_t i = 0; i < meshes.ptrNum; ++i) {
        MeshDraw* const d = static_cast<MeshDraw*>(meshes.ptrs[i]);
        d->mesh07 = v;
        d->keyHigh = (d->keyHigh & ~0x30000000u) | (uint32_t(v & 3) << 28);
    }
}

// 0x002C2D00. FIX (A): with no model found, no room for the states, skeleton or instance, a type past 2 or no render
// singleton, the original reads or writes through null; ours stops there (docs/fixes.md).
ModelInstance* createModelInstance(ModelInstanceArg& a) {
    BchModel* model = a.source ? a.source->model : a.model;
    if (!a.source && !model) {
        BchResource* const res = findBchResource(a.resourceName);   // 0x00504CC0
        if (!res)
            originalFaults(0x0053340C, "no .bch resource of that name: its models read through null");
        model = findModel(*res, a.modelName.cstr()[0] ? a.modelName : a.resourceName);   // 0x00533400
    }
    const bool build = !a.states && (!a.ownStates || (a.flags & 1));
    if (!model)
        originalFaults(!a.states && !a.source ? 0x002C2D90 : (build ? 0x00522EAC : 0x002C2DEC),
                       "no model: read through null");
    BchStateSet* states = a.states;
    if (!states)
        states = a.source ? a.source->states : model->unit;
    if (build) {
        void* const p = sead::allocFromHeap(8, a.heap, 4, sizeof(BchStateSet));   // 0x0010CF28
        states = p ? new (p) BchStateSet() : nullptr;
        if (!states)
            originalFaults(0x00566A74, "no room for an instance's material states: built at address 0");
        model->buildStates(*states, a.heap, a.workHeap);   // 0x00522E7C
    } else if (model->unit == states) {
        a.flags |= 0x40000000;
    }
    BchSkeleton* sk = a.skeleton;
    if (!sk) {
        sk = newInCurrentHeap<BchSkeleton>(0x24);   // 0x0010BAB4, its nine words cleared
        if (!sk)
            originalFaults(0x00566394, "no room for an instance's skeleton: built at address 0");
        model->buildSkeleton(*sk, nullptr);   // 0x00522E1C
    }
    ModelInstance* inst = nullptr;
    if (a.type == 0) {
        void* const p = sead::allocFromCurrentHeap(ModelInstance0::k3dsSize, sizeof(ModelInstance0));
        inst = p ? new (p) ModelInstance0(sead::Heap::address3ds(p)) : nullptr;   // 0x002C4098
    } else if (a.type == 1) {
        void* const p = sead::allocFromCurrentHeap(ModelInstance::k3dsSize, sizeof(ModelInstance));
        inst = p ? new (p) ModelInstance(sead::Heap::address3ds(p)) : nullptr;   // 0x004D08D4
    } else if (a.type == 2) {
        void* const p = sead::allocFromCurrentHeap(ModelInstance2::k3dsSize, sizeof(ModelInstance2));
        inst = p ? new (p) ModelInstance2(sead::Heap::address3ds(p)) : nullptr;   // 0x002C1754
    }
    if (!inst)
        originalFaults(0x002C2EEC, "no instance (no room, or a type past 2): its vtable read through null");
    inst->init(model, states, sk, a);   // slot +0x1C
    inst->setLayer(a.layer);            // slot +0x10
    if (!RenderSingleton::sInstance)
        originalFaults(0x0010F1DC, "no render singleton: the instance linked into its list at 0x50");
    RenderSingleton::sInstance->addInstance(inst);   // 0x001329C4
    inst->model->instances.pushBackMember(&inst->modelNode);
    return inst;
}

}  // namespace display
}  // namespace albw
