// A model's animator (model_animator.h), decompiled by hand.
#include "game/graphics/model_animator.h"

#include <new>

#include "game/common/not_ported.h"
#include "game/graphics/bch_animation.h"
#include "game/graphics/model_instance.h"
#include "game/sead/heap.h"
#include "platform/ctr/le_bytes.h"

namespace albw {
namespace display {

namespace {

// sead's Buffer::operator[] as the animator's code inlines it: the first element when the index is past the count.
template <class T>
T* at(T* data, int32_t count, uint32_t i) {
    return uint32_t(count) > i ? data + i : data;
}

}  // namespace

// 0x0016A2FC
ModelAnimator::ModelAnimator(int32_t count, const void*, int32_t plays) {
    const uint32_t playBytes = uint32_t(plays) * AnimatorPlay::k3dsSize;
    const std::size_t playHost = plays > 0 ? std::size_t(plays) * sizeof(AnimatorPlay) : 0;
    // The two play arrays: operator new[] from the current heap (0x0010BA78), each made by the array constructor
    // (0x00100118) with 0x00270A2C.
    for (AnimatorArray<AnimatorPlay>* a : {&plays0, &plays1}) {
        void* const block = sead::allocFromCurrentHeap(playBytes, playHost);
        AnimatorPlay* const p = static_cast<AnimatorPlay*>(block);
        if (block)
            for (int32_t i = 0; i < plays; ++i)
                new (p + i) AnimatorPlay();
        if (plays > 0 && block) {
            a->ptr = p;
            a->max = plays;
            a->num = 0;
        }
    }
    const int32_t slotsWanted = int32_t(uint32_t(plays) << 1);
    if (slotsWanted > 0) {
        void* const block = sead::allocFromHeap(uint32_t(slotsWanted) * AnimatorSlot::k3dsSize, nullptr, 4,
                                                std::size_t(slotsWanted) * sizeof(AnimatorSlot));   // 0x0010CEE0
        if (block) {
            AnimatorSlot* const s = static_cast<AnimatorSlot*>(block);
            for (int32_t i = 0; i < slotsWanted; ++i)
                new (s + i) AnimatorSlot();   // 0x00169A28
            slots = s;
            slotCount = slotsWanted;
        }
    }
    if (count > 0) {
        void* const block = sead::allocFromHeap(uint32_t(count) * 4, nullptr, 4,
                                                std::size_t(count) * sizeof(BchAnimation*));   // 0x0010CEE0
        if (block) {
            table = static_cast<BchAnimation**>(block);
            tableSize = count;
        }
    }
    for (int32_t i = 0; i < tableSize; ++i)
        table[i] = nullptr;
}

// 0x0016A2A4
void ModelAnimator::set(uint32_t i, BchAnimation* animation) {
    BchAnimation** const slot = at(table, tableSize, i);
    if (animation && kind < 0) {
        if (!animation->hasRecord)
            originalFaults(0x0016A2C8, "an animation with no record in an animator: its kind read through null");
        kind = bchBytes(*animation->h3d, animation->record, 8, 0x0016A2C8)[5];
    }
    // FIX (A): an animator with no table (none asked for, or no room) has the original write through null.
    if (!slot)
        originalFaults(animation ? 0x0016A2D8 : 0x0016A2F0, "an animator with no table: written through null");
    *slot = animation;
}

// 0x0016A02C
void ModelAnimator::setUp(int32_t tracks, int32_t frames, ModelInstance* instance) {
    int32_t mostTracks = 0;
    int32_t mostFrames = 0;
    for (int32_t i = 0; i < tableSize; ++i) {
        if (BchAnimation* const a = *at(table, tableSize, uint32_t(i))) {
            if (!a->hasRecord)
                originalFaults(0x0016A098, "an animation with no record in an animator: read through null");
            const uint8_t* const r = bchBytes(*a->h3d, a->record, 0x14, 0x0016A098);
            const int32_t t = int32_t(albw_ctr::le32(r + 0x10));
            const int32_t f = int32_t(albw_ctr::le16(r + 6));
            if (mostTracks < t)
                mostTracks = t;
            if (mostFrames < f)
                mostFrames = f;
        }
    }
    if (tracks > 0)
        mostTracks = tracks;
    if (frames > 0)
        mostFrames = frames;
    uint32_t targetBytes = uint32_t(mostTracks) << 1;
    uint32_t frameBytes = uint32_t(mostFrames) << 5;
    if (targetBytes)
        targetBytes = (targetBytes + 3) & ~3u;
    if (frameBytes)
        frameBytes = (frameBytes + 3) & ~3u;
    const uint32_t size = (targetBytes + frameBytes) * uint32_t(slotCount);
    sead::Heap* const heap = sead::HeapMgr::getCurrentHeap();   // 0x0010DB90
    if (!heap)
        originalFaults(0x0016A114, "no current heap for an animator's slots: its vtable read through null");
    uint8_t* const block = static_cast<uint8_t*>(heap->tryAlloc(size, 4, size));   // the heap's slot +0x18
    slotBlock = block;
    slotBlockSize = block ? size : 0;
    // The slots' arrays one after another from the block's start, each from the next word; with no block they
    // start at address 0, so only the first array the original writes is null. The block is 4-aligned (tryAlloc's
    // alignment), so aligning the offset aligns the address as the original does.
    uint32_t off = 0;
    auto next = [&](uint32_t bytes) -> uint8_t* {
        if (!bytes)
            return nullptr;
        off = (off + 3) & ~3u;
        const uint32_t p = off;
        off += bytes;
        // FIX (A): with no block the original writes the later arrays at small addresses the PC has nothing of.
        if (!block && p)
            originalFaults(0x0016A154, "no room for an animator's slots: arrays written at small addresses");
        return block ? block + p : nullptr;
    };
    for (int32_t k = 0; k < slotCount; ++k) {
        uint16_t* const t = reinterpret_cast<uint16_t*>(next(targetBytes));
        AnimatorSlot* const s = at(slots, slotCount, uint32_t(k));
        h3dInitTargets(s->targets, t, uint32_t(mostTracks));   // 0x003FA3F4
        H3dFrame* const f = reinterpret_cast<H3dFrame*>(next(frameBytes));
        h3dInitFrames(s->frames, f, uint32_t(mostFrames));   // 0x003FAF74
        s->m10 = 0;
        s->m10Set = true;
    }
    const int32_t steps_ = mostTracks + 1;
    if (steps_ > 0) {
        void* const b = sead::allocFromHeap(uint32_t(steps_) << 1, nullptr, 4,
                                            std::size_t(steps_) * sizeof(uint16_t));   // 0x0010CEE0
        if (b) {
            steps = static_cast<uint16_t*>(b);
            stepMax = steps_;
            stepNum = 0;
        }
    }
    if (instance) {
        for (int32_t i = 0; i < tableSize; ++i) {
            BchAnimation** const e = at(table, tableSize, uint32_t(i));
            if (*e)
                (*e)->rebind(*instance);   // 0x0013388C
        }
    }
    ready = 1;
}

}  // namespace display
}  // namespace albw
