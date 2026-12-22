// The game's two aux-bus effects as its code builds them: the parameters, the effect objects of nn::snd's DSP reverb
// and delay, the game's wrapper and holder of each, the work buffer the holder takes from the effects' heap, and the
// handing of a holder to an aux bus (docs/audio.md, "Effects"; docs/sound.md, "The start-up's second half").
#ifndef ALBW_GAME_SOUND_SOUND_EFFECTS_H
#define ALBW_GAME_SOUND_SOUND_EFFECTS_H

#include <cstdint>

#include "game/common/game_tables.h"
#include "game/sead/disposer.h"
#include "game/sead/heap.h"
#include "game/sead/list.h"
#include "game/sead/obj_array.h"

namespace albw {
namespace sound {

// Milliseconds to the DSP's frames of 160 samples: ((ms * 1000) * 0xD6853CC1 >> 32) >> 12, the product kept to 32 bits.
inline uint32_t dspFrames(uint32_t ms) {
    const uint32_t scaled = ms * 1000u;
    return uint32_t((uint64_t(scaled) * 0xD6853CC1u) >> 32) >> 12;
}

// The kinds of parameters the factory tells apart before it builds an effect (the original tests the parameter object's
// run-time type against the one each kind needs).
enum class EffectParamType { DspReverb, DspDelay };

class EffectParams {
public:
    virtual bool isA(EffectParamType type) const = 0;   // slot +0x04

protected:
    ~EffectParams() = default;
};

// nn::snd's FxReverb parameters (the DSP reverb's), as the game keeps them at +0x04 of ReverbParams.
struct DspReverbParameter {
    uint32_t earlyMs = 60;                                 // +0x00
    uint32_t fusedMs = 4000;                               // +0x04
    uint32_t preDelayMs = 100;                             // +0x08
    float coloration = 0.5f;                               // +0x0C
    float damping = 0.4f;                                  // +0x10
    const uint32_t* filterSizes = albw::gameTables().filterSizes;   // +0x14: 0x00716150; null takes the defaults
    float earlyGain = 0.6f;                                // +0x18
    float fusedGain = 0.4f;                                // +0x1C
    uint8_t highPass = 0;                                  // +0x20
};

// nn::snd's FxDelay parameters (the DSP delay's), at +0x04 of DelayParams.
struct DspDelayParameter {
    uint32_t delayMs = 250;    // +0x00
    float feedback = 0.4f;     // +0x04
    float damping = 0.5f;      // +0x08
    uint8_t surround = 0;      // +0x0C: all four channels, not the front two only
};

// The reverb's parameters (0x28 bytes, vtable 0x006F71E4; 0x0010B930 over 0x0010C3D8 and 0x0010C8F8).
class ReverbParams : public EffectParams {
public:
    static constexpr uint32_t k3dsSize = 0x28;
    bool isA(EffectParamType type) const override { return type == EffectParamType::DspReverb; }
    DspReverbParameter p;   // +0x04
};

// The delay's parameters (0x14 bytes, vtable 0x006F70E4; 0x0010B8F0 over 0x0010C8F8).
class DelayParams : public EffectParams {
public:
    static constexpr uint32_t k3dsSize = 0x14;
    bool isA(EffectParamType type) const override { return type == EffectParamType::DspDelay; }
    DspDelayParameter p;   // +0x04
};

// nn::snd's DSP effect object (0x14 bytes): its work buffer and its parameters.
class DspEffect {
public:
    static constexpr uint32_t k3dsSize = 0x14;
    // 0x003DBC48 (the reverb's) and 0x003DB6F4 (the delay's), the same code: the buffer kept when none is yet, both
    // are given, and it lies in the 3DS's linear memory (0x14000000 to below 0x1C000000, by its 3DS address `at`).
    bool assignWorkBuffer(void* block, uint32_t at, uint32_t size);

    void* buffer = nullptr;   // +0x00
    uint32_t physical = 0;    // +0x04: the buffer's physical address (its 3DS address + 0x0C000000)
    uint32_t size = 0;        // +0x08
    uint8_t assigned = 0;     // +0x0C
    uint8_t m0D = 0xFF;       // +0x0D
    uint8_t m0E = 0;          // +0x0E
    uint8_t m0F = 0;          // +0x0F
};

// 0x003DC2BC (an empty DSP effect), then the parameters set by the factory.
class DspReverb : public DspEffect {
public:
    // 0x003DBD0C: the work buffer's size for the parameters.
    uint32_t requiredMemSize() const;
    const DspReverbParameter* param = nullptr;   // +0x10
};

// 0x003DBB54
class DspDelay : public DspEffect {
public:
    uint32_t requiredMemSize() const;            // 0x003DB7B8
    const DspDelayParameter* param = nullptr;    // +0x10
};

// The game's wrapper of one effect (0x0C bytes): the effect and its parameters.
class EffectWrapper {
public:
    static constexpr uint32_t k3dsSize = 0x0C;
    virtual bool setParam(const void* param) = 0;                   // +0x08
    virtual uint32_t requiredMemSize() = 0;                         // +0x0C
    virtual bool assignWorkBuffer(void* block, uint32_t size) = 0;  // +0x10
    virtual void releaseWorkBuffer() = 0;                           // +0x14
    virtual void* effectObject() const = 0;                         // +0x18: nn::snd's effect
    virtual const void* param() const = 0;                          // +0x1C

protected:
    ~EffectWrapper() = default;
};

// vtable 0x006F5AF8 (kind 5): 0x00688DC4, 0x003DBD0C, 0x003DBC48, 0x00688DC0, 0x00691BC0, 0x00691BC8.
class ReverbWrapper : public EffectWrapper {
public:
    bool setParam(const void* p) override;   // 0x00688DC4
    uint32_t requiredMemSize() override { return effect->requiredMemSize(); }
    bool assignWorkBuffer(void* block, uint32_t size) override {
        return effect->assignWorkBuffer(block, block ? sead::Heap::address3ds(block) : 0, size);
    }
    void releaseWorkBuffer() override {}     // 0x00688DC0
    void* effectObject() const override { return effect; }      // 0x00691BC0
    const void* param() const override { return parameter; }   // 0x00691BC8

    DspReverb* effect = nullptr;                     // +0x04
    const DspReverbParameter* parameter = nullptr;   // +0x08
};

// vtable 0x006F5AD0 (kind 6): 0x00688DA8, 0x003DB7B8, 0x003DB6F4, 0x00688DA4, 0x00691BB0, 0x00691BB8.
class DelayWrapper : public EffectWrapper {
public:
    bool setParam(const void* p) override;   // 0x00688DA8
    uint32_t requiredMemSize() override { return effect->requiredMemSize(); }
    bool assignWorkBuffer(void* block, uint32_t size) override {
        return effect->assignWorkBuffer(block, block ? sead::Heap::address3ds(block) : 0, size);
    }
    void releaseWorkBuffer() override {}     // 0x00688DA4
    void* effectObject() const override { return effect; }      // 0x00691BB0
    const void* param() const override { return parameter; }   // 0x00691BB8

    DspDelay* effect = nullptr;                    // +0x04
    const DspDelayParameter* parameter = nullptr;  // +0x08
};

// The work buffer a holder takes (0x1C bytes, a disposer, vtable 0x006F5230: destructors 0x0048C7E8 and, deleting,
// 0x0048C7CC).
class EffectBuffer : public sead::IDisposer {
public:
    static constexpr uint32_t k3dsSize = 0x1C;
    EffectBuffer(uint32_t address3ds, sead::Heap* heap_) : IDisposer(address3ds), heap(heap_) {}

    uint32_t size = 0;            // +0x10
    void* block = nullptr;        // +0x14
    sead::Heap* heap;             // +0x18
};

// One effect as the first music machine keeps it (0x20 bytes, vtable 0x006F675C; 0x0010B85C over 0x0010C908).
class EffectHolder {
public:
    static constexpr uint32_t k3dsSize = 0x20;
    // 0x0048C980: the effect's work buffer size.
    uint32_t requiredMemSize();
    // 0x0048C7F8: the work buffer taken from the holder's heap and handed to the effect, once. False when the heap
    // cannot give it (nothing kept then).
    bool attachBuffer();
    // 0x0048C91C: the work buffer given back.
    void releaseBuffer();

    EffectWrapper* wrapper = nullptr;       // +0x04
    EffectBuffer* buffer = nullptr;         // +0x08
    sead::Heap* heap = nullptr;             // +0x0C
    sead::ListNode node;                    // +0x10: its place in a bus's lists
    uint8_t kind = 0;                       // +0x18
    const EffectParams* params = nullptr;   // +0x1C
};

// 0x00493800: the effect of `kind` built from `params` in `heap`, once per holder (false when the holder has one).
// Kinds 5 (the DSP reverb) and 6 (the DSP delay) are the only ones the game builds; kind 0 and 7 and up only record
// the kind and parameters; 1 to 4 (the processor-side effects) stop as not ported, being never reached.
bool makeEffect(EffectHolder& holder, int32_t kind, const EffectParams* params, sead::Heap* heap);

class AudioMgr;

// One aux bus (0x40 bytes, vtable 0x006F525C; made by Part1095EC's start, 0x0048CB18): the audio manager that owns it,
// its id and three lists of holders (each at offset 0x10): waiting to start (+0x0C), running (+0x1C) and being taken
// off (+0x2C).
class EffectBus {
public:
    static constexpr uint32_t k3dsSize = 0x40;
    EffectBus() { waiting.offset = running.offset = leaving.offset = 0x10; }
    EffectBus(AudioMgr* owner_, int8_t busId_) : EffectBus() {
        owner = owner_;
        busId = busId_;
    }
    // 0x0048CA2C: each holder waiting, in order: a new work buffer, then handed to nw::snd (the framework part's slot
    // +0x24) and put at the end of the running list; one refused gives its buffer back and is in no list.
    void startWaiting();
    // 0x0048C990: the holders of `from`, in order, moved to the end of `to`, each giving its work buffer back first when
    // `release` is set; `from` cleared.
    static void moveHolders(sead::OffsetList& to, sead::OffsetList& from, bool release);

    AudioMgr* owner = nullptr;      // +0x04
    int8_t busId = 0;               // +0x08
    sead::OffsetList waiting;       // +0x0C
    sead::OffsetList running;       // +0x1C
    sead::OffsetList leaving;       // +0x2C
    uint8_t m3C = 0;                // +0x3C: set, the bus takes no effect now
};

}  // namespace sound
}  // namespace albw

#endif
