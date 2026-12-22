// A model's animator (model_animator.h), decompiled by hand.
#include "game/graphics/model_animator.h"

#include <new>

#include "crt/arm_arith.h"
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

namespace {

// The slots of an array's plays free again. FIX (A): with no slots the original writes at a small address.
void freeSlots(const ModelAnimator& a, const AnimatorArray<AnimatorPlay>& plays, uint32_t faultAt) {
    for (int32_t i = 0; i < plays.num; ++i) {
        const int32_t slot = int8_t(plays.ptr[i].m24);
        if (slot < 0)
            continue;
        if (!a.slots)
            originalFaults(faultAt, "an animator with no slots: one freed through null");
        at(a.slots, a.slotCount, uint32_t(slot))->m10 = 0;
    }
}

}  // namespace

// 0x001696F8
uint32_t ModelAnimator::play(const AnimatorRequest& request) {
    const int32_t count = request.count;
    const auto same = [&] {
        if (plays0.num != count)
            return false;
        for (int32_t i = 0; i < plays0.num; ++i)
            if (plays0.ptr[i].m00 != request.plays[i].number)
                return false;
        return true;
    };
    if (count == 0 || (plays0.num != 0 && same())) {
        m24 = 0;
        return 0;
    }
    if (plays0.num == 0) {
        m8C = 1.0f;
        m88 = 0.0f;
    } else {
        if (albw_fcmp_hi(m88, 0.0f) && albw_f32_bits_s(m88) >= 0x3F000000) {   // 0.5, compared by its bits
            freeSlots(*this, plays0, 0x001698B4);
        } else {
            freeSlots(*this, plays1, 0x00169818);
            for (int32_t i = 0; i < plays0.num; ++i) {
                if (i >= plays1.max)   // FIX (A): the original copies on past the second array's room, or through null
                    originalFaults(0x00169840, "more animations playing than an animator's second array has room for");
                plays1.ptr[i] = plays0.ptr[i];
            }
            if (uint32_t(plays1.max) >= uint32_t(plays0.num))
                plays1.num = plays0.num;
            m88 = 1.0f;
        }
        if (!request.keep)
            for (int32_t i = 0; i < plays1.num; ++i)
                plays1.ptr[i].m10 = 0.0f;
        m8C = request.frames > 0 ? 1.0f / float(request.frames) : 1.0f;
    }
    plays0.num = 0;
    start(request);
    if (mA4)
        notPorted(0x0010DBB4);
    m24 = 0;
    return 1;
}

// 0x00169344
void ModelAnimator::start(const AnimatorRequest& request) {
    for (int32_t i = 0; i < request.count; ++i) {
        const AnimatorRequest::Play& asked = request.plays[i];
        if (asked.number < 0)
            continue;
        if (!table)   // FIX (A) from here on: the original reads or writes through null
            originalFaults(0x001693A0, "an animator with no table asked to play: read through null");
        BchAnimation* const animation = *at(table, tableSize, uint32_t(asked.number));
        if (!animation)
            continue;
        if (plays0.num >= plays0.max)
            originalFaults(0x001693D8, "more animations asked for than an animator has room for: written through null");
        const auto record = [&](uint32_t pc) {
            if (!animation->hasRecord)
                originalFaults(pc, "an animation with no record asked to play: read through null");
            return bchBytes(*animation->h3d, animation->record, 0xC, pc);
        };
        AnimatorPlay& p = plays0.ptr[plays0.num++];
        p.m00 = asked.number;
        p.m04 = animation;
        p.m14 = albw_fcmp_lo(asked.last, 0.0f) ? albw_f32_from_bits(albw_ctr::le32(record(0x001693F0) + 8)) : asked.last;
        p.m1C = asked.loop == 0 ? 0 : asked.loop > 0 ? 1 : record(0x0016940C)[4] & 1;
        // Backward from frame 0 starts at the last one.
        const bool fromEnd = !albw_fcmp_ge(asked.rate, 0.0f) && albw_fcmp_eq(asked.from, 0.0f);
        p.m08 = p.m0C = fromEnd ? p.m14 : asked.from;
        p.m10 = asked.rate;
        p.m18 = 0;
        p.m26 = 1;
        p.m25 = 1;
        p.m20 = asked.m10;
        p.m20Set = true;
        int32_t k = 0;
        while (k < slotCount && slots[k].m10 != 0)
            ++k;
        if (k >= slotCount)
            continue;   // none free: the play keeps the slot's number it had
        p.m24 = uint8_t(k);
        AnimatorSlot& slot = slots[k];
        slot.m10 = 1;
        slot.m11 = record(0x00169518)[5] == 1 ? 1 : 0;
        slot.m11Set = true;
        for (uint32_t t = 0; t < animation->targets.size; ++t) {
            uint16_t target = animation->targets.data[t];
            for (int32_t s = 0; s < stepNum; ++s)
                if (steps[s] == target) {
                    target = 0xFFFF;
                    break;
                }
            if (t >= slot.targets.size)   // FIX (A): the original writes on past the slot's targets
                originalFaults(0x001695B8, "an animation with more tracks than its slot has room for");
            slot.targets.data[t] = target;
        }
        h3dClearFrames(slot.frames);
    }
}

}  // namespace display
}  // namespace albw
