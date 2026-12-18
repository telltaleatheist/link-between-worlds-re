// The game's aux-bus effects (game/sound/sound_effects.h).
#include "game/sound/sound_effects.h"

#include <new>

#include "game/common/not_ported.h"

namespace albw {
namespace sound {

namespace {

// Milliseconds to the DSP's frames of 160 samples: ((ms * 1000) * 0xD6853CC1 >> 32) >> 12, the product kept to 32 bits.
uint32_t framesOf(uint32_t ms) {
    const uint32_t scaled = ms * 1000u;
    return uint32_t((uint64_t(scaled) * 0xD6853CC1u) >> 32) >> 12;
}

}  // namespace

// 0x003DBC48 and 0x003DB6F4
bool DspEffect::assignWorkBuffer(void* block, uint32_t at, uint32_t blockSize) {
    if (assigned || !block || !blockSize)
        return false;
    if (buffer)
        return false;
    if (at < 0x14000000u || at + blockSize >= 0x1C000000u)
        return false;
    buffer = block;
    physical = at + 0x0C000000u;
    size = blockSize;
    assigned = 1;
    return true;
}

// 0x003DBD0C
uint32_t DspReverb::requiredMemSize() const {
    if (!param)
        originalFaults(0x003DBD18, "a DSP reverb with no parameters");
    int32_t early = int32_t(framesOf(param->earlyMs));
    if (early < 1)
        early = 1;
    int32_t preDelay = int32_t(framesOf(param->preDelayMs));
    if (preDelay < 1)
        preDelay = 1;
    const uint32_t* sizes = param->filterSizes ? param->filterSizes : kFilterSizes00716150;
    const uint32_t lines = uint32_t(preDelay + early) * 5u;
    return (sizes[2] + (sizes[0] + sizes[1]) + (lines << 5)) << 3;
}

// 0x003DB7B8
uint32_t DspDelay::requiredMemSize() const {
    if (!param)
        originalFaults(0x003DB7C4, "a DSP delay with no parameters");
    uint32_t frames = framesOf(param->delayMs);
    if (frames == 0)
        frames = 1;
    const uint32_t channels = param->surround ? 4 : 2;
    return (channels * frames * 5u) << 7;
}

// 0x00688DC4
bool ReverbWrapper::setParam(const void* p) {
    parameter = static_cast<const DspReverbParameter*>(p);
    if (!effect)
        originalFaults(0x00688DD0, "a reverb wrapper with no effect");
    effect->param = parameter;
    return true;
}

// 0x00688DA8
bool DelayWrapper::setParam(const void* p) {
    parameter = static_cast<const DspDelayParameter*>(p);
    if (!effect)
        originalFaults(0x00688DB4, "a delay wrapper with no effect");
    effect->param = parameter;
    return true;
}

// 0x0048C980
uint32_t EffectHolder::requiredMemSize() {
    if (!wrapper)
        originalFaults(0x0048C984, "an effect holder with no effect");
    return wrapper->requiredMemSize();
}

// 0x0048C7F8
bool EffectHolder::attachBuffer() {
    if (buffer)
        return true;
    if (!wrapper)
        originalFaults(0x0048C814, "an effect holder with no effect");
    wrapper->setParam(wrapper->param());
    void* record = sead::allocFromHeap(EffectBuffer::k3dsSize, heap, 4, sizeof(EffectBuffer));
    buffer = record ? new (record) EffectBuffer(sead::Heap::address3ds(record), heap) : nullptr;
    uint32_t need = wrapper->requiredMemSize();
    if (need == 0)
        need = 1;
    if (!buffer)
        originalFaults(0x0048C890, "no room for an effect's buffer record");
    EffectBuffer* b = buffer;
    if (!b->heap)   // the holder had no heap: the record came from the current heap, and its heap is read as null
        originalFaults(0x0048C894, "an effect's buffer record with no heap");
    if (need > b->heap->getMaxAllocatableSize(0x20)) {
        if (buffer) {
            buffer->~EffectBuffer();   // 0x0048C7CC, by the record's slot +0x04
            sead::freeBlock(buffer);
        }
        buffer = nullptr;
        return false;
    }
    if (int32_t(need) > 0) {
        if (void* block = sead::allocFromHeap(need, b->heap, 0x20, need)) {
            b->size = need;
            b->block = block;
        }
    }
    wrapper->assignWorkBuffer(buffer->block, buffer->size);
    return true;
}

// 0x0048C91C
void EffectHolder::releaseBuffer() {
    if (!buffer)
        return;
    if (!wrapper)
        originalFaults(0x0048C934, "an effect holder with no effect");
    wrapper->releaseWorkBuffer();
    EffectBuffer* b = buffer;
    if (b->block) {
        sead::freeBlock(b->block);   // 0x0058FA08
        b->block = nullptr;
        b->size = 0;
    }
    if (buffer) {
        buffer->~EffectBuffer();
        sead::freeBlock(buffer);
    }
    buffer = nullptr;
}

namespace {

// Kinds 5 and 6: the wrapper, then the effect, both from `heap`. With no room for the wrapper the holder keeps none;
// with no room for the effect the original writes through null.
template <class Wrapper, class Effect, class Parameter>
EffectWrapper* buildDsp(const Parameter* p, sead::Heap* heap, uint32_t faultAt) {
    void* w = sead::allocFromHeap(EffectWrapper::k3dsSize, heap, 4, sizeof(Wrapper));
    if (!w)
        return nullptr;
    Wrapper* wrapper = new (w) Wrapper();
    wrapper->parameter = p;
    void* e = sead::allocFromHeap(DspEffect::k3dsSize, heap, 4, sizeof(Effect));
    Effect* effect = e ? new (e) Effect() : nullptr;   // 0x003DC2BC / 0x003DBB54, then +0x10 cleared
    wrapper->effect = effect;
    wrapper->parameter = p;
    if (!effect)
        originalFaults(faultAt, "no room for a DSP effect");
    effect->param = p;
    return wrapper;
}

}  // namespace

// 0x00493800
bool makeEffect(EffectHolder& holder, int32_t kind, const EffectParams* params, sead::Heap* heap) {
    if (uint32_t(kind) >= 7) {
        holder.kind = uint8_t(kind);
        holder.params = params;
        return true;
    }
    EffectWrapper* made = nullptr;
    switch (kind) {
    case 5: {
        if (!params)
            originalFaults(0x00493BD0, "a reverb with no parameter object");
        const DspReverbParameter* p =
            params->isA(EffectParamType::DspReverb) ? &static_cast<const ReverbParams*>(params)->p : nullptr;
        if (holder.wrapper)
            return false;
        made = buildDsp<ReverbWrapper, DspReverb>(p, heap, 0x00493C64);
        break;
    }
    case 6: {
        if (!params)
            originalFaults(0x00493CB0, "a delay with no parameter object");
        const DspDelayParameter* p =
            params->isA(EffectParamType::DspDelay) ? &static_cast<const DelayParams*>(params)->p : nullptr;
        if (holder.wrapper)
            return false;
        made = buildDsp<DelayWrapper, DspDelay>(p, heap, 0x00493C64);
        break;
    }
    default:
        notPorted(0x00493800);   // kinds 0 to 4, the CPU effects: ALBW-139
    }
    holder.wrapper = made;
    holder.kind = uint8_t(kind);
    holder.params = params;
    return true;
}

}  // namespace sound
}  // namespace albw
