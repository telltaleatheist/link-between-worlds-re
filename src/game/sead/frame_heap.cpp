// sead::FrameHeap on 3DS addresses (docs/native-objects.md, "Memory"). The original keeps no record of a block: the
// heap's two ends are all it has.
#include "game/sead/frame_heap.h"

#include <mutex>
#include <new>

#include "crt/arm_int.h"

namespace sead {

namespace {

// |alignment| as the original works it out, (a ^ (a >> 31)) - (a >> 31): 0x80000000 stays 0x80000000.
uint32_t magnitude(int32_t alignment) {
    return static_cast<uint32_t>(alignment < 0 ? albw_s32_neg(alignment) : alignment);
}

bool isPowerOfTwoOrZero(uint32_t v) {
    return (v & (v - 1)) == 0;
}

void reportAllocFailed(HeapMgr* mgr, AllocFailedCallbackArg arg) {
    if (mgr && mgr->allocFailedCallback)
        mgr->allocFailedCallback->invoke(&arg);
}

}  // namespace

FrameHeap::FrameHeap(const char* name_, Heap* parent_, uint32_t start_, uint32_t heapSize, int8_t direction_,
                     bool enableLock, uint32_t address3ds_)
    : Heap(name_, parent_, start_, heapSize, direction_, enableLock, address3ds_), head(0), tail(0) {}

// 0x004A1240 sead::FrameHeap::~FrameHeap: its disposers destroyed and the heap out of its parent's children
// (0x0049B0E4), then the base's destructor.
FrameHeap::~FrameHeap() {
    destruct_();
}

void FrameHeap::resetEnds_() {
    head = direction == 1 ? start + k3dsSize : start;
    tail = direction == 1 ? start + size : start + size - k3dsSize;
}

// 0x004A107C sead::FrameHeap::create. The heap's 3DS object sits at the block's start (direction 1) or its end; the
// host object is the block's host memory either way. The original takes a block whose end less 0x7C wraps to 0 as
// no object and reads through null; no heap's block ends there.
FrameHeap* FrameHeap::create(uint32_t heapSize, const char* name, Heap* parentHeap, int32_t dir, bool enableLock) {
    std::lock_guard<CriticalSection> lock(HeapMgr::sHeapTreeLock);
    if (!parentHeap) {
        parentHeap = HeapMgr::getCurrentHeap();
        if (!parentHeap)
            return nullptr;
    }
    if (heapSize == 0)
        heapSize = parentHeap->getMaxAllocatableSize(4);
    heapSize = (heapSize + 3) & ~3u;
    if (heapSize < k3dsSize)
        return nullptr;
    void* block = parentHeap->tryAlloc(heapSize, albw_s32_mul(dir, 4), sizeof(FrameHeap));
    if (!block)
        return nullptr;
    const uint32_t blockAddress = Heap::address3ds(block);
    const uint32_t object = dir == 1 ? blockAddress : blockAddress + heapSize - k3dsSize;
    FrameHeap* heap = new (block)
        FrameHeap(name, parentHeap, blockAddress, heapSize, static_cast<int8_t>(dir), enableLock, object);
    ConditionalLock heapLock(*heap);
    heap->resetEnds_();
    return heap;
}

// 0x004A0D58 sead::FrameHeap::destroy: the parent and the start are read before the destructor runs.
void FrameHeap::destroy() {
    std::lock_guard<CriticalSection> lock(HeapMgr::sHeapTreeLock);
    Heap* parentHeap = parent;
    const uint32_t blockAddress = start;
    void* storage = this;
    this->~FrameHeap();
    if (parentHeap && parentHeap->isFreeable(blockAddress))
        parentHeap->free(storage);
}

// 0x004A0E58 sead::FrameHeap::tryAlloc: the size counted is at least 4 and a multiple of 4; the alignment times the
// heap's direction says from which end. A failure is told to the heap manager's callback, under the heap's lock past
// the alignment's check.
uint32_t FrameHeap::reserve(uint32_t requestSize, int32_t alignment, void*& record) {
    HeapMgr* mgr = HeapMgr::sInstance;
    const uint32_t allocSize = ((requestSize < 4 ? 4 : requestSize) + 3) & ~3u;
    if (!isPowerOfTwoOrZero(magnitude(alignment))) {
        reportAllocFailed(mgr, AllocFailedCallbackArg{this, requestSize, alignment, allocSize, alignment});
        return 0;
    }
    record = nullptr;
    ConditionalLock lock(*this);
    int32_t directed = albw_s32_mul(direction, alignment);
    if (directed >= 0) {
        const uint32_t mask = static_cast<uint32_t>(directed) - 1;   // an alignment of 0 aligns every address to 0
        const uint32_t address = (head + mask) & ~mask;
        const uint32_t end = address + allocSize;
        if (end >= address && tail >= end) {
            head = end;
            return address;
        }
    } else {
        directed = albw_s32_neg(directed);
        const uint32_t below = tail - allocSize;
        if (tail >= below) {
            const uint32_t address = below & ~(static_cast<uint32_t>(directed) - 1);
            if (address >= head) {
                tail = address;
                return address;
            }
        }
    }
    reportAllocFailed(mgr, AllocFailedCallbackArg{this, requestSize, alignment, allocSize, directed});
    return 0;
}

// 0x004A0C38: a block is never given back alone.
bool FrameHeap::release(uint32_t, void*) {
    return false;
}

// 0x004A0C30 and 0x004A0C28: a block is never resized.
uint32_t FrameHeap::reserveResizeFront(uint32_t, void*&, uint32_t) {
    return 0;
}

uint32_t FrameHeap::reserveResizeBack(uint32_t, void*&, uint32_t) {
    return 0;
}

// 0x004A0DC8 sead::FrameHeap::freeAll: its disposers destroyed first (the heaps made in it among them).
void FrameHeap::releaseAll() {
    ConditionalLock lock(*this);
    dispose_(0, 0);
    resetEnds_();
}

// 0x004A0C3C sead::FrameHeap::adjust: a heap with a parent gives back its free bytes at its far end (the end it isn't
// laid out from) when nothing was taken from that end. Gives the heap's size. The start and end come through the
// heap's slots +0x2C and +0x30 (0x00580EBC, 0x00580EAC).
uint32_t FrameHeap::adjust() {
    if (!parent)
        return size;
    ConditionalLock lock(*this);
    if (direction == 1) {
        if (start + size != tail)
            return size;
        const uint32_t newSize = head - start;
        if (!parent->resizeBack(this, newSize))
            return size;
        size = newSize;
        tail = head;
        return newSize;
    }
    if (start != head)
        return size;
    const uint32_t newSize = start + size - tail;
    if (!parent->resizeFront(this, newSize))
        return size;
    head = tail;
    start = tail;
    size = newSize;
    return newSize;
}

// 0x00580E64
uint32_t FrameHeap::getFreeSize() {
    ConditionalLock lock(*this);
    return tail - head;
}

// 0x00580EC4: the free bytes past the first address at the alignment (0 aligns to address 0).
uint32_t FrameHeap::getMaxAllocatableSize(int32_t alignment) {
    const uint32_t a = magnitude(alignment);
    if (!isPowerOfTwoOrZero(a))
        return 0;
    ConditionalLock lock(*this);
    const uint32_t address = (head + a - 1) & ~(a - 1);
    return address > tail ? 0 : tail - address;
}

// 0x00580F4C: the heap's bytes less its own object's.
bool FrameHeap::isInclude(uint32_t address) const {
    uint32_t low;
    uint32_t high;
    if (direction == 1) {
        low = start + k3dsSize;
        high = start + size;
    } else {
        low = start;
        high = start + size - k3dsSize;
    }
    return address >= low && high > address;
}

// 0x00580E5C
bool FrameHeap::isFreeable(uint32_t) const {
    return false;
}

}  // namespace sead
