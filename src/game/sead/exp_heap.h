// sead::ExpHeap, the game's heap (vtable 0x006F7584): its allocator, decompiled by hand from the machine code and
// run on 3DS addresses (docs/native-objects.md, "Memory").
#ifndef ALBW_GAME_SEAD_EXP_HEAP_H
#define ALBW_GAME_SEAD_EXP_HEAP_H

#include <cstdint>

#include "game/sead/heap.h"
#include "game/sead/list.h"

namespace sead {

// A block's header, which the original keeps in the heap's memory just before the block's data: here a host
// record, with the header's 3DS address as a number.
struct ExpHeapMemBlock : ListNode {   // its node at +0x00, in the heap's free list or its used list
    uint32_t size = 0;      // +0x08: the data's size
    uint32_t offset = 0;    // +0x0C: the padding between the header and the data
    uint32_t address = 0;   // the header's 3DS address

    static constexpr uint32_t kHeaderSize = 0x10;
    uint32_t dataAddress() const { return address + kHeaderSize + offset; }
};

class ExpHeap : public Heap {
public:
    // The heap object's own size on the 3DS: the heap's first bytes (laid out from the start) or last (from the end).
    static constexpr uint32_t k3dsSize = 0x98;

    // 0x0010CC7C: a heap with no parent at a given 3DS address (the root heaps).
    static ExpHeap* create(uint32_t address, uint32_t heapSize, const char* name, bool enableLock);
    // 0x0010B954: a heap inside a block of `parent` (the current heap when null), from its start (direction 1) or
    // its end (-1). A size of 0 takes all the parent can give.
    static ExpHeap* create(uint32_t heapSize, const char* name, Heap* parent, int32_t direction, bool enableLock);
    ~ExpHeap() override;   // 0x0049CE64

    // 0x0049CAF8: destroyed under the heap tree's lock, then its block given back to its parent. A heap with no parent
    // was made at an address (create above): its host memory goes back instead.
    void destroy() override;

    uint32_t adjust() override;                                  // 0x0049C924
    uint32_t getFreeSize() override;                             // 0x00580270
    uint32_t getMaxAllocatableSize(int32_t alignment) override;  // 0x0058035C
    bool isInclude(uint32_t address) const override;             // 0x0058073C
    bool isFreeable(uint32_t address) const override;            // 0x005801FC: always

    // How a free block is picked: 0, the first that fits; 1, the smallest that fits (the first of equals);
    // 2, the largest. The heap's own blocks are searched from its start or its end, as the allocation asks.
    uint8_t allocMode;      // +0x74
    ListImpl freeList;      // +0x78: free blocks, by address
    ListImpl useList;       // +0x88: blocks given out, oldest first

protected:
    uint32_t reserve(uint32_t allocSize, int32_t alignment, void*& record) override;               // 0x0049CBE4
    bool release(uint32_t address, void* record) override;                                          // 0x0049C840
    uint32_t reserveResizeFront(uint32_t address, void*& record, uint32_t newSize) override;      // 0x0049C334
    uint32_t reserveResizeBack(uint32_t address, void*& record, uint32_t newSize) override;       // 0x0049C208
    void releaseAll() override;                                                                     // 0x0049CB68

private:
    using MemBlock = ExpHeapMemBlock;

    // 0x0010CD0C. `address3ds` is where the heap object is on the 3DS.
    ExpHeap(const char* name, Heap* parent, uint32_t start, uint32_t heapSize, int8_t direction, bool enableLock,
            uint32_t address3ds);

    static MemBlock* block(ListNode* node) { return static_cast<MemBlock*>(node); }
    MemBlock* newBlock_(uint32_t address);   // a zeroed header at `address`, in no list
    void deleteList_(ListImpl& list);

    MemBlock* findFreeBlockFromHead_(uint32_t allocSize, uint8_t mode);                      // 0x005804EC
    MemBlock* findFreeBlockFromHead_(uint32_t allocSize, uint32_t alignment, uint8_t mode);  // 0x00580588
    MemBlock* findFreeBlockFromTail_(uint32_t allocSize, uint8_t mode);  // inlined in 0x0049C5BC and 0x0058035C
    MemBlock* findFreeBlockFromTail_(uint32_t allocSize, uint32_t alignment, uint8_t mode);  // 0x00580654
    MemBlock* allocFromHead_(uint32_t allocSize);                        // inlined in 0x0049CBE4
    MemBlock* allocFromHead_(uint32_t allocSize, uint32_t alignment);    // 0x0049C4BC
    MemBlock* allocFromTail_(uint32_t allocSize);                        // 0x0049C5BC
    MemBlock* allocFromTail_(uint32_t allocSize, uint32_t alignment);    // 0x0049C724
    void useBlock_(MemBlock* b, uint32_t allocSize, uint32_t remainder); // the end of 0x0049C4BC, inlined
    void pushToFreeList_(MemBlock* b);   // 0x0010F0A8: in address order, then 0x0010F130 joins neighbors
    void mergeFreeBlocks_();             // 0x0010F130
    void createFreeBlock_();             // 0x0010CBE8: the whole heap one free block
    static void reportAllocFailed_(HeapMgr* mgr, AllocFailedCallbackArg arg);
};

}  // namespace sead

#endif
