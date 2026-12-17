// sead::IDisposer: an object a heap destroys when the heap itself is destroyed or emptied (docs/native-objects.md,
// "The heap tree").
#ifndef ALBW_GAME_SEAD_DISPOSER_H
#define ALBW_GAME_SEAD_DISPOSER_H

#include <cstdint>

#include "game/sead/list.h"

namespace sead {

class Heap;

class IDisposer {
public:
    // What a disposer given no heap joins (0x0010DA7C): with 0 or 1, the heap holding it, found from its 3DS address
    // (HeapMgr::findContainHeap); with 3, the current heap; with anything else, none. 0 and 1 work the same here.
    // A heap is looked for only when there is a heap manager.
    enum class HeapNullOption : int32_t {
        ContainHeapToo = 0,
        ContainHeap = 1,
        NoHeap = 2,
        CurrentHeap = 3,
    };

    // 0x0010CE7C: given no heap, it joins the heap holding it, when there is a heap manager.
    explicit IDisposer(uint32_t address3ds);
    // 0x0010DA7C
    IDisposer(Heap* heap, HeapNullOption option, uint32_t address3ds);
    // 0x004A1520: it leaves its heap's list. A disposer destroyed a second time is left alone (the original's heap
    // pointer then reads 1, the word at 0x007151D8).
    virtual ~IDisposer();
    IDisposer(const IDisposer&) = delete;
    IDisposer& operator=(const IDisposer&) = delete;

    Heap* disposerHeap;              // +0x04: the heap that destroys it
    TListNode<IDisposer> listNode;   // +0x08: its place in that heap's list of disposers
    // The 3DS address of the original's disposer: where findContainHeap looks for it and what Heap::dispose_ compares
    // with its range (a number in the bookkeeping; nothing dereferences it).
    uint32_t objectAddress3ds;

    // Destroyed already (the original's heap pointer then reads 1).
    bool destructed() const { return destructed_; }

private:
    bool destructed_;
};

}  // namespace sead

#endif
