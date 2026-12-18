// The effect system's heap (vtable 0x006D1A70, 8 bytes): an adapter that hands the effect code's allocations to a sead
// heap. The effect system calls it through its slots, so any object with the same two slots could stand in
// (docs/effects.md).
#ifndef ALBW_GAME_EFFECT_EFFECT_HEAP_H
#define ALBW_GAME_EFFECT_EFFECT_HEAP_H

#include <cstddef>
#include <cstdint>

#include "game/common/not_ported.h"
#include "game/sead/heap.h"

namespace albw {
namespace effect {

class EffectHeap {
public:
    explicit EffectHeap(sead::Heap* heap_) : heap(heap_) {}
    virtual ~EffectHeap() = default;

    // Slot +8 (0x001DB4F4): `size` bytes at `alignment` from the sead heap (its slot +0x18), or null. `hostSize` is what
    // the native code builds there.
    virtual void* alloc(uint32_t size, uint32_t alignment, std::size_t hostSize) {
        if (!heap)
            originalFaults(0x001DB4F8, "an effect heap with no sead heap: its vtable is read through null");
        return heap->tryAlloc(size, int32_t(alignment), hostSize);
    }
    // Slot +0xC (0x001DB4E4): the block back to the sead heap (its slot +0x1C).
    virtual void free(void* block) {
        if (!heap)
            originalFaults(0x001DB4E8, "an effect heap with no sead heap: its vtable is read through null");
        heap->free(block);
    }

    sead::Heap* heap;   // +0x04
};

}  // namespace effect
}  // namespace albw

#endif
