// sead::FrameHeap (vtable 0x006F7D40): a heap that hands out blocks from either end of its memory and takes nothing
// back but all of it at once, decompiled by hand from the machine code and run on 3DS addresses like ExpHeap
// (docs/native-objects.md, "Memory").
#ifndef ALBW_GAME_SEAD_FRAME_HEAP_H
#define ALBW_GAME_SEAD_FRAME_HEAP_H

#include <cstdint>

#include "game/sead/heap.h"

namespace sead {

class FrameHeap : public Heap {
public:
    // The heap object's own size on the 3DS: the heap's first bytes (laid out from the start) or last (from the end).
    static constexpr uint32_t k3dsSize = 0x7C;

    // 0x004A107C: a heap inside a block of `parent` (the current heap when null), from its start (direction 1) or its
    // end (any other). A size of 0 takes all the parent can give; under 0x7C bytes gives null.
    static FrameHeap* create(uint32_t heapSize, const char* name, Heap* parent, int32_t direction, bool enableLock);
    ~FrameHeap() override;   // 0x004A1240

    // 0x004A0D58: destroyed under the heap tree's lock, then its block given back to its parent when the parent
    // takes blocks back.
    void destroy() override;

    uint32_t adjust() override;                                  // 0x004A0C3C
    uint32_t getFreeSize() override;                             // 0x00580E64
    uint32_t getMaxAllocatableSize(int32_t alignment) override;  // 0x00580EC4
    bool isInclude(uint32_t address) const override;             // 0x00580F4C
    bool isFreeable(uint32_t address) const override;            // 0x00580E5C: never

    uint32_t head;   // +0x74: the first free byte from the start
    uint32_t tail;   // +0x78: the end of the free bytes

protected:
    uint32_t reserve(uint32_t allocSize, int32_t alignment, void*& record) override;               // 0x004A0E58
    bool release(uint32_t address, void* record) override;                                          // 0x004A0C38
    uint32_t reserveResizeFront(uint32_t address, void*& record, uint32_t newSize) override;      // 0x004A0C30
    uint32_t reserveResizeBack(uint32_t address, void*& record, uint32_t newSize) override;       // 0x004A0C28
    void releaseAll() override;                                                                     // 0x004A0DC8

private:
    FrameHeap(const char* name, Heap* parent, uint32_t start, uint32_t heapSize, int8_t direction, bool enableLock,
              uint32_t address3ds);
    // The free bytes as the whole heap less its own object (0x004A107C's end and 0x004A0DC8, the same code).
    void resetEnds_();
};

}  // namespace sead

#endif
