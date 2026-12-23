#include "game/graphics/bch_animation.h"

#include "game/common/not_ported.h"
#include "game/graphics/bch_model.h"
#include "game/graphics/model_instance.h"
#include "game/sead/heap.h"
#include "platform/ctr/le_bytes.h"

namespace albw {
namespace display {

namespace {

using albw_ctr::le32;
using albw_ctr::le16;

BchRef plus(BchRef r, uint32_t off) { return {r.section, r.offset + off}; }

// Whether one of the animation's tracks is of kind 6 (its entry's +0x06), read as the original reads them.
bool hasKind6(const H3dResource& h, BchRef record, uint32_t listPc, uint32_t entryPc, uint32_t kindPc) {
    const uint32_t count = le32(bchBytes(h, plus(record, 0x10), 4, listPc));
    for (uint32_t i = 0; i < count; ++i) {
        const BchTarget list = bchTarget(h, plus(record, 0xC), listPc);
        const BchRef word = plus(list.ref, 4 * i);
        bchBytes(*list.file, word, 4, entryPc);
        const BchTarget entry = bchTarget(*list.file, word, entryPc);
        if (le16(bchBytes(*entry.file, entry.ref, 8, kindPc) + 6) == 6)
            return true;
    }
    return false;
}

}  // namespace

// 0x00133600. The animation's record: byte +5 its kind (0 bones, 1 materials, 2 shapes), +0x0C and +0x10 its tracks'
// list and count, +0x18 and +0x1C its textures' names and count.
void BchAnimation::bind(sead::Heap* heap, BchModel* m, const H3dResource* file, BchRef at) {
    sead::Heap* const hp = heap ? heap : sead::HeapMgr::getCurrentHeap();   // 0x0010DB90
    h3d = file;
    record = at;
    hasRecord = true;
    const H3dResource& h = *file;
    const uint8_t* const r = bchBytes(h, record, 0x20, 0x0013362C);
    const uint32_t tracks = le32(r + 0x10);
    // FIX (A): no heap is read by the original through null (docs/fixes.md).
    if (!hp)
        originalFaults(0x00133638, "no heap for an animation's arrays: its allocation read through null");
    void* const t = hp->tryAlloc(tracks * 2, 4, tracks * sizeof(uint16_t));   // the heap's slot +0x18
    h3dInitTargets(targets, static_cast<uint16_t*>(t), tracks);   // 0x003FA3F4
    if (r[5] == 1 && hasKind6(h, record, 0x00133678, 0x00133680, 0x00133684)) {
        const uint32_t n = le32(r + 0x1C);
        void* const w = hp->tryAlloc(n * 4, 4, n * sizeof(BchWordFrom));   // the heap's slot +0x18
        h3dInitTextures(textures, static_cast<BchWordFrom*>(w), n);   // 0x003FB198
    }
    if (!m)
        return;
    model = m;
    switch (r[5]) {
    case 0:
        h3dBindTargets(targets, h, record, *m->h3d, m->model, H3dTargetKind::kBones);   // 0x003FA1C8
        break;
    case 1:
        h3dBindTargets(targets, h, record, *m->h3d, m->model, H3dTargetKind::kMaterials);   // 0x003FA0B0
        if (hasKind6(h, record, 0x00133734, 0x0013373C, 0x00133740))
            h3dBindTextures(textures, h, record, *m->h3d);   // 0x003FB084
        h3dMarkStates(h, record, m->unit, targets);   // 0x005675BC
        break;
    case 2:
        h3dBindTargets(targets, h, record, *m->h3d, m->model, H3dTargetKind::kShapes);   // 0x003FA2E0
        break;
    default:
        break;
    }
}

// 0x0013388C
uint32_t BchAnimation::rebind(ModelInstance& instance) {
    BchModel* const m = instance.model;
    model = m;
    BchStateSet* const states = instance.states;
    if (!m)
        originalFaults(0x001338AC, "an animation bound to an instance with no model: its record read through null");
    if (!hasRecord)
        originalFaults(0x001338B0, "an animation with no record bound to an instance: its kind read through null");
    const H3dResource& h = *h3d;
    const uint8_t* const r = bchBytes(h, record, 0x20, 0x001338B0);
    uint32_t answer = 0;
    switch (r[5]) {
    case 0:
        answer = h3dBindTargets(targets, h, record, *m->h3d, m->model, H3dTargetKind::kBones);   // 0x003FA1C8
        break;
    case 1:
        answer = h3dBindTargets(targets, h, record, *m->h3d, m->model, H3dTargetKind::kMaterials);   // 0x003FA0B0
        if (hasKind6(h, record, 0x00133908, 0x00133910, 0x00133914))
            h3dBindTextures(textures, h, record, *m->h3d);   // 0x003FB084, its record's +0x90
        if (states)
            h3dMarkStates(h, record, states, targets);   // 0x005675BC
        break;
    case 2:
        answer = h3dBindTargets(targets, h, record, *m->h3d, m->model, H3dTargetKind::kShapes);   // 0x003FA2E0
        break;
    default:
        break;
    }
    return 1u & ~(answer >> 15);
}

// 0x00133790
uint32_t BchAnimation::rebind(BchAnimation* self, BchModel* m) {
    if (!self)
        originalFaults(0x0013379C, "no animation to bind to a model: its model written through null");
    self->model = m;
    if (!m)
        originalFaults(0x001337A4, "an animation bound to no model: its record read through null");
    if (!self->hasRecord)
        originalFaults(0x001337B0, "an animation with no record bound to a model: its kind read through null");
    const H3dResource& h = *self->h3d;
    const BchRef record = self->record;
    uint32_t answer = 0;
    switch (bchBytes(h, record, 0x20, 0x001337B0)[5]) {
    case 0:
        answer = h3dBindTargets(self->targets, h, record, *m->h3d, m->model, H3dTargetKind::kBones);   // 0x003FA1C8
        break;
    case 1:
        answer = h3dBindTargets(self->targets, h, record, *m->h3d, m->model, H3dTargetKind::kMaterials);   // 0x003FA0B0
        if (hasKind6(h, record, 0x001337F0, 0x00133808, 0x0013380C))
            h3dBindTextures(self->textures, h, record, *m->h3d);   // 0x003FB084
        h3dMarkStates(h, record, m->unit, self->targets);   // 0x005675BC
        break;
    case 2:
        answer = h3dBindTargets(self->targets, h, record, *m->h3d, m->model, H3dTargetKind::kShapes);   // 0x003FA2E0
        break;
    default:
        break;
    }
    return 1u & ~(answer >> 15);
}

}  // namespace display
}  // namespace albw
