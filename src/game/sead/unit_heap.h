// sead::UnitHeap (vtable 0x006F79B0): a heap of blocks that are all the same size, decompiled by hand from the machine code
// and run on 3DS addresses like ExpHeap (docs/native-objects.md, "Memory"). The binary has no name for it: UnitHeap is
// sead's (not in this binary), matched by what it does and by the names the game gives its own ("ActorUnitHeap").
#ifndef ALBW_GAME_SEAD_UNIT_HEAP_H
#define ALBW_GAME_SEAD_UNIT_HEAP_H

#include <cstdint>
#include <vector>

#include "game/sead/heap.h"

namespace sead {

class UnitHeap : public Heap {
public:
    // The heap object's own size on the 3DS: the heap's first bytes.
    static constexpr uint32_t k3dsSize = 0x8C;

    // 0x004A0038: a heap of `count` blocks of `unitSize` bytes (rounded up to the alignment, at least 4) inside a block of
    // `parent` (the current heap when null). Null when a number is 0, the alignment no power of two or the parent full.
    static UnitHeap* create(uint32_t unitSize, uint32_t count, const char* name, int32_t alignment, Heap* parent,
                            bool enableLock);
    ~UnitHeap() override;   // 0x004A0570

    // 0x004A021C: destroyed under the heap tree's lock, then its block given back to its parent when the parent takes blocks
    // back.
    void destroy() override;

    uint32_t adjust() override;                                  // 0x004A0214: never shrinks
    uint32_t getFreeSize() override;                             // 0x005809EC
    uint32_t getMaxAllocatableSize(int32_t alignment) override;  // 0x005809FC: a unit, or 0 when none is free
    bool isInclude(uint32_t address) const override;             // 0x00580A18
    bool isFreeable(uint32_t address) const override;            // 0x005809E4: always

    // 0x004A034C: every unit free, the first at the first aligned address past the heap's object. With `past`, as
    // 0x004A0038 calls it, one that needs no rounding up is moved one alignment further.
    void layOut(uint32_t alignment, bool past);

    uint32_t unitSize = 0;    // +0x74
    uint32_t firstUnit = 0;   // +0x78: its 3DS address (+0x88 is a copy)
    uint32_t unitBytes = 0;   // +0x7C: from the first unit to the heap's end
    uint32_t freeBytes = 0;   // +0x80
    // +0x84, the first of the free units, each holding the next one's address in its first word on the 3DS: here their
    // addresses, the first of them last.
    std::vector<uint32_t> freeUnits;

protected:
    uint32_t reserve(uint32_t allocSize, int32_t alignment, void*& record) override;           // 0x004A0454
    bool release(uint32_t address, void* record) override;                                      // 0x004A0188
    uint32_t reserveResizeFront(uint32_t address, void*& record, uint32_t newSize) override;  // 0x004A0030
    uint32_t reserveResizeBack(uint32_t address, void*& record, uint32_t newSize) override;   // 0x004A0028
    void releaseAll() override;                                                                 // 0x004A028C

private:
    UnitHeap(const char* name, Heap* parent, uint32_t start, uint32_t heapSize, uint32_t unitSize, bool enableLock);
    void freeEveryUnit_();
};

}  // namespace sead

#endif
