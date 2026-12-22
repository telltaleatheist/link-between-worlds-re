// sead::UnitHeap on 3DS addresses (docs/native-objects.md, "Memory").
#include "game/sead/unit_heap.h"

#include <mutex>
#include <new>

namespace sead {

namespace {

void reportAllocFailed(HeapMgr* mgr, AllocFailedCallbackArg arg) {
    if (mgr && mgr->allocFailedCallback)
        mgr->allocFailedCallback->invoke(&arg);
}

}  // namespace

UnitHeap::UnitHeap(const char* name_, Heap* parent_, uint32_t start_, uint32_t heapSize, uint32_t unitSize_, bool enableLock)
    : Heap(name_, parent_, start_, heapSize, 1, enableLock, start_), unitSize(unitSize_) {}

// 0x004A0570: its disposers destroyed and the heap out of its parent's children (0x0049B0E4), then the base's destructor.
UnitHeap::~UnitHeap() {
    destruct_();
}

// 0x004A0038
UnitHeap* UnitHeap::create(uint32_t unitSize, uint32_t count, const char* name, int32_t alignment, Heap* parentHeap,
                           bool enableLock) {
    std::lock_guard<CriticalSection> lock(HeapMgr::sHeapTreeLock);
    uint32_t align = alignment < 0 ? 0u - uint32_t(alignment) : uint32_t(alignment);
    if (unitSize == 0 || count == 0)
        return nullptr;
    if (int32_t(align) < 4)   // 0x80000000 is still below 0 here
        align = 4;
    if ((align & (align - 1)) != 0)
        return nullptr;
    if (!parentHeap) {
        parentHeap = HeapMgr::getCurrentHeap();
        if (!parentHeap)
            return nullptr;
    }
    const uint32_t heapSize = ((unitSize + align - 1) & ~(align - 1)) * count + align + k3dsSize;
    void* block = parentHeap->tryAlloc(heapSize, 4, sizeof(UnitHeap));
    if (!block)
        return nullptr;
    UnitHeap* heap = new (block) UnitHeap(name, parentHeap, Heap::address3ds(block), heapSize, unitSize, enableLock);
    heap->layOut(align, true);
    return heap;
}

void UnitHeap::layOut(uint32_t alignment, bool past) {
    ConditionalLock lock(*this);
    const uint32_t afterObject = start + k3dsSize;
    firstUnit = (afterObject + alignment - 1) & ~(alignment - 1);
    if (past && firstUnit == afterObject)
        firstUnit += alignment;
    unitSize = (unitSize + alignment - 1) & ~(alignment - 1);
    unitBytes = size - (firstUnit - start);
    freeEveryUnit_();
}

void UnitHeap::freeEveryUnit_() {
    const uint32_t count = unitBytes / unitSize;
    freeBytes = count * unitSize;
    freeUnits.clear();
    for (uint32_t i = count; i-- > 0;)
        freeUnits.push_back(firstUnit + i * unitSize);
}

// 0x004A021C: the parent and the start are read before the destructor runs.
void UnitHeap::destroy() {
    std::lock_guard<CriticalSection> lock(HeapMgr::sHeapTreeLock);
    Heap* parentHeap = parent;
    const uint32_t blockAddress = start;
    void* storage = this;
    this->~UnitHeap();
    if (parentHeap && parentHeap->isFreeable(blockAddress))
        parentHeap->free(storage);
}

// 0x004A0454: the first free unit, whatever is asked, when the units are as large and as aligned as that. A failure is told
// to the heap manager's callback; the size counted is what was asked, or the unit's when none is free.
uint32_t UnitHeap::reserve(uint32_t requestSize, int32_t alignment, void*& record) {
    HeapMgr* mgr = HeapMgr::sInstance;
    record = nullptr;
    if (alignment < 0 || ((uint32_t(alignment) - 1) & unitSize) != 0 || requestSize > unitSize) {
        reportAllocFailed(mgr, AllocFailedCallbackArg{this, requestSize, alignment, requestSize, alignment});
        return 0;
    }
    ConditionalLock lock(*this);
    if (freeUnits.empty()) {
        reportAllocFailed(mgr, AllocFailedCallbackArg{this, requestSize, alignment, unitSize, alignment});
        return 0;
    }
    const uint32_t unit = freeUnits.back();
    freeUnits.pop_back();
    freeBytes -= unitSize;
    return unit;
}

// 0x004A0188 past its check for null: the unit is the next to be given out.
bool UnitHeap::release(uint32_t address, void*) {
    if (!isInclude(address) || (flag & 2))
        return false;
    ConditionalLock lock(*this);
    freeUnits.push_back(address);
    freeBytes += unitSize;
    return true;
}

// 0x004A0030 and 0x004A0028: a unit is never resized.
uint32_t UnitHeap::reserveResizeFront(uint32_t, void*&, uint32_t) {
    return 0;
}

uint32_t UnitHeap::reserveResizeBack(uint32_t, void*&, uint32_t) {
    return 0;
}

// 0x004A028C: its disposers destroyed first (the heaps made in it among them).
void UnitHeap::releaseAll() {
    ConditionalLock lock(*this);
    dispose_(0, 0);
    freeEveryUnit_();
}

uint32_t UnitHeap::adjust() {
    return size;
}

uint32_t UnitHeap::getFreeSize() {
    return freeBytes;
}

uint32_t UnitHeap::getMaxAllocatableSize(int32_t) {
    return freeUnits.empty() ? 0 : unitSize;
}

bool UnitHeap::isInclude(uint32_t address) const {
    return address >= firstUnit && firstUnit + unitBytes > address;
}

bool UnitHeap::isFreeable(uint32_t) const {
    return true;
}

}  // namespace sead
