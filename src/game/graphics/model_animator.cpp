// A model's animator (model_animator.h), decompiled by hand.
#include "game/graphics/model_animator.h"

#include <cstring>
#include <new>

#include "crt/arm_arith.h"
#include "game/common/not_ported.h"
#include "game/effect/effect_links.h"
#include "game/graphics/asset_singleton.h"
#include "game/graphics/bch_animation.h"
#include "game/graphics/bch_file.h"
#include "game/graphics/model_instance.h"
#include "game/sdk/h3d_play.h"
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
    next.frames = 10;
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

namespace {

// 0x00169608 and 0x00169688 past the search. `kindPc` is where the kind of an animation found is read, `foundPc` where it
// is put in the table, `nonePc` and `clearPc` the same when none was found.
struct FindPlaces {
    uint32_t kindPc, foundPc, nonePc, clearPc;
};

void setFound(ModelAnimator* self, uint32_t i, BchAnimation* animation, const FindPlaces& pc) {
    if (!self)
        originalFaults(animation ? pc.kindPc : pc.nonePc, "no animator to find an animation for: its table read through null");
    if (animation && self->kind < 0)
        self->kind = bchBytes(*animation->h3d, animation->record, 8, pc.kindPc + 0x10)[5];
    BchAnimation** const place = at(self->table, self->tableSize, i);
    if (!place)
        originalFaults(animation ? pc.foundPc : pc.clearPc, "an animator with no table: written through null");
    *place = animation;
}

}  // namespace

// 0x00169608
void ModelAnimator::setMaterials(ModelAnimator* self, uint32_t i, const sead::SafeString& name, const BchResource* resource) {
    setFound(self, i, findAnimation(resource, name, 1), {0x0016962C, 0x00169654, 0x0016965C, 0x00169670});   // 0x00533304
}

// 0x00169688
void ModelAnimator::setJoints(ModelAnimator* self, uint32_t i, const sead::SafeString& name, const BchResource* resource) {
    setFound(self, i, findAnimation(resource, name, 0), {0x001696AC, 0x001696D4, 0x001696DC, 0x001696F0});   // 0x00533304
}

// 0x00133870
uint32_t ModelAnimator::bindTo(uint32_t i, ModelInstance& instance) {
    BchAnimation** const place = at(table, tableSize, i);
    if (!place)   // FIX (A)
        originalFaults(0x00133884, "an animator with no table: an animation to bind read through null");
    if (!*place)
        originalFaults(0x001338A0, "no animation to bind to an instance: its model written through null");
    return (*place)->rebind(instance);   // 0x0013388C
}

// Inlined in 0x0028DD64 and 0x00584D1C.
void ModelAnimator::leaveOut(uint16_t joint) {
    if (stepNum < stepMax)
        steps[stepNum++] = joint;
}

// 0x00584D1C, with 0x0011F6B4 (whether a joint is below another, up the parents' numbers).
void ModelAnimator::leaveOut(const ModelInstance& instance, const sead::SafeString& name) {
    if (!instance.model)
        originalFaults(0x00584D30, "an instance with no model: its joints' names read through null");
    const uint32_t top = instance.joint(name);
    const BchSkeleton* const sk = instance.skeleton;
    if (int32_t(sk ? sk->idCount : 0) < int32_t(top))
        return;
    if (!sk)
        originalFaults(0x00584DE8, "an instance with no skeleton: its joints' count read through null");
    for (uint16_t i = 0; i < sk->idCount; ++i) {
        uint32_t above = i;
        while (above != top && (above = sk->ids[above]) < sk->idCount) {}
        if (above == top)
            leaveOut(i);
    }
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

bool ModelAnimator::plays(const AnimatorRequest& request) const {
    if (plays0.num != request.count)
        return false;
    for (int32_t i = 0; i < plays0.num; ++i)
        if (plays0.ptr[i].m00 != request.plays[i].number)
            return false;
    return true;
}

namespace {

// An animation's name, the first word of its record.
const char* nameIn(const BchAnimation& animation, uint32_t faultAt) {
    if (!animation.hasRecord)
        originalFaults(faultAt, "an animation with no record asked for its name: read through null");
    uint32_t length;
    return bchName(*animation.h3d, animation.record, length, faultAt);
}

}  // namespace

// 0x005229E8
const char* ModelAnimator::nameOf(uint32_t i) const {
    if (!table)
        originalFaults(0x005229FC, "an animator with no table asked for a name: read through null");
    const BchAnimation* const animation = *at(table, tableSize, i);
    return animation ? nameIn(*animation, 0x00522A1C) : "";
}

void ModelAnimator::tellEffects(const ChangePlaces& pc) const {
    if (!effects)
        return;
    // FIX (A): the original reads each of these through null, also when nothing was started.
    if (!plays0.ptr)
        originalFaults(pc.playing, "an animator with effects and no room for what plays: read through null");
    if (!plays0.ptr->m04)
        originalFaults(pc.animation, "an animator with effects that has played nothing: its animation read through null");
    effects->play(nameIn(*plays0.ptr->m04, pc.record), plays0.ptr->m08);
}

void ModelAnimator::change(const AnimatorRequest& request, const ChangePlaces& pc) {
    if (plays0.num == 0) {
        m8C = 1.0f;
        m88 = 0.0f;
    } else {
        if (albw_fcmp_hi(m88, 0.0f) && albw_f32_bits_s(m88) >= 0x3F000000) {   // 0.5, compared by its bits
            freeSlots(*this, plays0, pc.freeNew);
        } else {
            freeSlots(*this, plays1, pc.freeOld);
            for (int32_t i = 0; i < plays0.num; ++i) {
                if (i >= plays1.max)   // FIX (A): the original copies on past the second array's room, or through null
                    originalFaults(pc.copy, "more animations playing than an animator's second array has room for");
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
    tellEffects(pc);
}

// 0x002C11E8
AnimatorRequest::AnimatorRequest(int32_t number, int32_t fade, uint8_t keepOld) : count(1), frames(fade), keep(keepOld) {
    plays[0].number = number;
}

// 0x001692F8. The original copies as many plays as `request` counts, and counts them only when they fit.
void ModelAnimator::ask(const AnimatorRequest& request) {
    if (request.count == 0)
        return;
    if (uint32_t(request.count) <= uint32_t(AnimatorRequest::kRoom)) {
        for (int32_t i = 0; i < request.count; ++i)
            next.plays[i] = request.plays[i];
        next.count = request.count;
    }
    next.frames = request.frames;
    next.keep = request.keep;
}

// 0x001696F8
uint32_t ModelAnimator::play(const AnimatorRequest& request) {
    const bool starts = request.count != 0 && (plays0.num == 0 || !plays(request));
    if (starts)
        change(request, {0x001698B4, 0x00169818, 0x00169840, 0, 0, 0x00169960, 0x00169968, 0x0016996C});
    next.count = 0;
    return starts;
}

namespace {

// An animation's record. FIX (A): one with no record is read by the original through null.
const uint8_t* recordOf(const BchAnimation& animation, uint32_t bytes, uint32_t faultAt) {
    if (!animation.hasRecord)
        originalFaults(faultAt, "an animation with no record asked to play: read through null");
    return bchBytes(*animation.h3d, animation.record, bytes, faultAt);
}

// A play put at the start of what `asked` says; its animation's record gives what it leaves open.
void begin(AnimatorPlay& p, const AnimatorRequest::Play& asked, uint32_t lastPc, uint32_t loopPc) {
    p.m14 = albw_fcmp_lo(asked.last, 0.0f) ? albw_f32_from_bits(albw_ctr::le32(recordOf(*p.m04, 0xC, lastPc) + 8))
                                           : asked.last;
    p.m1C = asked.loop == 0 ? 0 : asked.loop > 0 ? 1 : recordOf(*p.m04, 0xC, loopPc)[4] & 1;
    // Backward from frame 0 starts at the last one.
    const bool fromEnd = !albw_fcmp_ge(asked.rate, 0.0f) && albw_fcmp_eq(asked.from, 0.0f);
    p.m08 = p.m0C = fromEnd ? p.m14 : asked.from;
    p.m10 = asked.rate;
    p.m18 = 0;
    p.m26 = 1;
    p.m25 = 1;
    p.m20 = asked.m10;
    p.m20Set = true;
}

// A play moved on by one step. Past its last frame it goes round (by its last frame, once) or stays there; before frame
// 0 the same.
void moveOn(AnimatorPlay& p) {
    if (p.m04 && p.m25 == 0) {
        const float before = p.m08;
        const float at = before + p.m10;
        p.m0C = before;
        p.m08 = at;
        if (albw_fcmp_gt(at, p.m14)) {
            p.m08 = p.m1C ? at - p.m14 : p.m14;
            p.m18 += p.m1C ? 1 : 0;
        } else if (!p.m1C) {
            p.m08 = albw_fcmp_le(at, 0.0f) ? 0.0f : at;   // a NaN too
        } else if (albw_fcmp_lo(at, 0.0f)) {
            p.m08 = at + p.m14;
            ++p.m18;
        }
    }
    p.m25 = 0;
}

}  // namespace

void ModelAnimator::changeOrRestart(const AnimatorRequest& request, const ChangePlaces& pc) {
    if (plays0.num == 0 || !plays(request)) {
        change(request, pc);
        return;
    }
    for (int32_t i = 0; i < request.count; ++i)
        begin(plays0.ptr[i], request.plays[i], pc.last, pc.loop);
    tellEffects(pc);
}

// 0x0016898C
void ModelAnimator::playAgain(const AnimatorRequest& request) {
    if (request.count != 0)
        changeOrRestart(request, {0x00168C84, 0x00168BE8, 0x00168C10, 0x00168A80, 0x00168AA0, 0x00168B3C, 0x00168B48, 0x00168B4C});
    next.count = 0;
}

// 0x00169A80
void ModelAnimator::step() {
    if (next.count != 0) {
        changeOrRestart(next, {0x00169D78, 0x00169CDC, 0x00169D04, 0x00169B74, 0x00169B94, 0x00169C30, 0x00169C3C, 0x00169C40});
        next.count = 0;
    }
    if (albw_fcmp_gt(m88, 0.0f) && kind == 0)
        for (int32_t i = 0; i < plays1.num; ++i)
            moveOn(plays1.ptr[i]);
    for (int32_t i = 0; i < plays0.num; ++i)
        moveOn(plays0.ptr[i]);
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
        AnimatorPlay& p = plays0.ptr[plays0.num++];
        p.m00 = asked.number;
        p.m04 = animation;
        begin(p, asked, 0x001693F0, 0x0016940C);
        int32_t k = 0;
        while (k < slotCount && slots[k].m10 != 0)
            ++k;
        if (k >= slotCount)
            continue;   // none free: the play keeps the slot's number it had
        p.m24 = uint8_t(k);
        AnimatorSlot& slot = slots[k];
        slot.m10 = 1;
        slot.m11 = recordOf(*animation, 0xC, 0x00169518)[5] == 1 ? 1 : 0;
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

// 0x00168E9C
void ModelAnimator::apply(ModelInstance& instance, int32_t always) {
    if (kind == 0 && albw_fcmp_gt(m88, 0.0f)) {
        m88 = m88 - m8C;
        if (albw_f32_bits_s(m88) <= 0x3C23D70A)   // 0.01, compared by its bits
            m88 = 0.0f;
    }
    // A play's slot. FIX (A): with no slots the original reads at a small address.
    const auto slotOf = [&](const AnimatorPlay& p, uint32_t faultAt) -> AnimatorSlot& {
        if (!slots)
            originalFaults(faultAt, "an animator with no slots plays: its targets read through null");
        return *at(slots, slotCount, uint32_t(int32_t(int8_t(p.m24))));
    };
    const auto skeletonOf = [&](uint32_t faultAt) -> BchSkeleton& {
        if (!instance.skeleton)
            originalFaults(faultAt, "a skeletal animation on a model with no skeleton: read through null");
        return *instance.skeleton;
    };
    if (kind == 0 && albw_fcmp_gt(m88, 0.0f)) {
        const H3dJointWeights weights{instance.weights.data, instance.weights.count};
        const auto add = [&](const AnimatorPlay& p, float share, uint32_t recordPc, uint32_t formPc, uint32_t slotPc) {
            const BchAnimation& a = *p.m04;
            const float weight = p.m20 * share;
            if (recordOf(a, 0x14, recordPc)[5] != 0)
                return;
            const AnimatorSlot& s = slotOf(p, slotPc);
            if (h3dTrackForm(*a.h3d, a.record, formPc, formPc + 4, formPc + 8) == kTrackMatrices)
                h3dPlayJoints(*a.h3d, a.record, skeletonOf(0x00690644), s.targets, s.frames, p.m08);
            else
                h3dBlendJoints(*a.h3d, a.record, skeletonOf(0x00690834), weights, s.targets, s.frames, p.m08, weight);
        };
        for (int32_t i = 0; i < plays1.num; ++i)
            add(plays1.ptr[i], m88, 0x00169038, 0x00169048, 0x00169064);
        const float rest = 1.0f - m88;
        for (int32_t i = 0; i < plays0.num; ++i)
            add(plays0.ptr[i], rest, 0x00169140, 0x00169150, 0x00169168);
        h3dFinishJoints(weights, skeletonOf(0x0067867C));   // 0x00678674
        // FIX (A): with no weights the original clears memory from address 0 on without end.
        if (!weights.count)
            originalFaults(0x00169208, "a fade on a model with no weights: cleared through null");
        for (uint32_t i = 0; i < weights.count; ++i)
            weights.data[i] = 0.0f;
        return;
    }
    for (int32_t i = 0; i < plays0.num; ++i) {
        AnimatorPlay& p = plays0.ptr[i];
        const uint8_t moved = !albw_fcmp_eq(p.m0C, p.m08);
        if (p.m26 == 0)
            p.m26 = moved;
        if ((int32_t(int8_t(p.m26)) | always) == 0)
            continue;
        const BchAnimation& a = *p.m04;
        switch (recordOf(a, 0x14, 0x00168F9C)[5]) {
        case 0: {
            const AnimatorSlot& s = slotOf(p, 0x00169220);
            h3dPlayJoints(*a.h3d, a.record, skeletonOf(0x006906D4), s.targets, s.frames, p.m08);
            break;
        }
        case 1: {
            AnimatorSlot& s = slotOf(p, 0x0016925C);
            if (s.m11) {
                markAnimated(p.m04, instance);   // 0x0051E940
                s.m11 = 0;
            }
            h3dPlayMaterials(*a.h3d, a.record, instance.states, s.targets, a.textures, s.frames, p.m08);
            break;
        }
        case 2:
            h3dPlayVisibility(*a.h3d, a.record, instance.bits, slotOf(p, 0x00567F60).targets, p.m08);
            break;
        default:
            break;
        }
        p.m26 = moved;
    }
}

}  // namespace display
}  // namespace albw
