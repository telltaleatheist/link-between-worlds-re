// sead::ExpHeap's allocator on 3DS addresses (docs/native-objects.md, "Memory"). The original keeps each block's
// 16-byte header in the heap's memory; here the headers are host records (ExpHeapMemBlock), and what the original
// writes into the heap's memory besides them (zeroed headers, the word before an aligned block that points back
// to its header) has no host counterpart: a block's record travels with its host memory instead.
#include "game/sead/exp_heap.h"

#include <mutex>
#include <vector>

#include "crt/arm_int.h"

namespace sead {

namespace {

constexpr uint32_t kHeaderSize = ExpHeapMemBlock::kHeaderSize;

// |alignment| as the original works it out, (a ^ (a >> 31)) - (a >> 31): 0x80000000 stays 0x80000000.
uint32_t magnitude(int32_t alignment) {
    return static_cast<uint32_t>(alignment < 0 ? albw_s32_neg(alignment) : alignment);
}

bool isPowerOfTwoOrZero(uint32_t v) {
    return (v & (v - 1)) == 0;
}

uint32_t alignDown(uint32_t v, uint32_t alignment) {
    return v & ~(alignment - 1);
}

uint32_t alignUp(uint32_t v, uint32_t alignment) {
    return alignDown(v + alignment - 1, alignment);
}

// What every search does with a free block that fits: true when it stops there (mode 0, the first fit).
bool choose(ExpHeapMemBlock*& best, ExpHeapMemBlock* b, uint8_t mode) {
    if (mode == 0) {
        best = b;
        return true;
    }
    if (!best)
        best = b;
    else if (mode == 1 && best->size > b->size)
        best = b;
    else if (mode == 2 && best->size < b->size)
        best = b;
    return false;
}

// 0x0049C82C: the order 0x0049C924 sorts the used blocks in, by their headers' addresses (the difference read as
// signed, as the original does).
int compareAddress(const ListNode* a, const ListNode* b) {
    const uint32_t difference = static_cast<const ExpHeapMemBlock*>(a)->address -
                                static_cast<const ExpHeapMemBlock*>(b)->address;
    return albw_s32_from_u32(difference) >= 0 ? 1 : -1;
}

uint32_t addressOf(const ExpHeapMemBlock* b) {
    return b ? b->address : 0;
}

}  // namespace

ExpHeap::ExpHeap(const char* name_, Heap* parent_, uint32_t start_, uint32_t heapSize, int8_t direction_,
                 bool enableLock, uint32_t address3ds_)
    : Heap(name_, parent_, start_, heapSize, direction_, enableLock, address3ds_), allocMode(0) {}

// 0x0049CE64 sead::ExpHeap::~ExpHeap: its disposers destroyed and the heap out of its parent's children (0x0049B0E4),
// then the base's destructor. The host records of its blocks go too.
ExpHeap::~ExpHeap() {
    destruct_();
    deleteList_(useList);
    deleteList_(freeList);
}

// 0x0049CAF8 sead::ExpHeap::destroy: the parent and the start are read before the destructor runs.
void ExpHeap::destroy() {
    std::lock_guard<CriticalSection> lock(HeapMgr::sHeapTreeLock);
    Heap* parentHeap = parent;
    const uint32_t blockAddress = start;
    void* storage = this;
    this->~ExpHeap();
    if (parentHeap) {
        if (parentHeap->isFreeable(blockAddress))
            parentHeap->free(storage);
    } else {
        ::operator delete(storage);
    }
}

// 0x0010CC7C sead::ExpHeap::create (at an address, with no parent)
ExpHeap* ExpHeap::create(uint32_t address, uint32_t heapSize, const char* name, bool enableLock) {
    std::lock_guard<CriticalSection> lock(HeapMgr::sHeapTreeLock);
    const uint32_t rounded = (heapSize + 3) & ~3u;
    if (rounded <= k3dsSize + kHeaderSize)
        return nullptr;
    ExpHeap* heap = new (::operator new(sizeof(ExpHeap))) ExpHeap(name, nullptr, address, rounded, 1, enableLock, address);
    heap->createFreeBlock_();
    return heap;
}

// 0x0010B954 sead::ExpHeap::create (in a block of a parent heap). The heap's 3DS object sits at the block's start
// (direction 1) or its end; the host object is the block's host memory either way.
ExpHeap* ExpHeap::create(uint32_t heapSize, const char* name, Heap* parentHeap, int32_t dir, bool enableLock) {
    std::lock_guard<CriticalSection> lock(HeapMgr::sHeapTreeLock);
    if (!parentHeap) {
        parentHeap = HeapMgr::getCurrentHeap();
        if (!parentHeap)
            return nullptr;
    }
    if (heapSize == 0)
        heapSize = parentHeap->getMaxAllocatableSize(4);
    heapSize = (heapSize + 3) & ~3u;
    if (heapSize <= k3dsSize + kHeaderSize)
        return nullptr;
    void* block = parentHeap->tryAlloc(heapSize, albw_s32_mul(dir, 4), sizeof(ExpHeap));
    if (!block)
        return nullptr;
    const uint32_t blockAddress = Heap::address3ds(block);
    const uint32_t object = dir == 1 ? blockAddress : blockAddress + heapSize - k3dsSize;
    ExpHeap* heap = new (block)
        ExpHeap(name, parentHeap, blockAddress, heapSize, static_cast<int8_t>(dir), enableLock, object);
    heap->createFreeBlock_();
    return heap;
}

ExpHeapMemBlock* ExpHeap::newBlock_(uint32_t address) {
    MemBlock* b = new MemBlock();
    b->address = address;
    return b;
}

void ExpHeap::deleteList_(ListImpl& list) {
    std::vector<MemBlock*> blocks;
    for (ListNode* node = list.front(); node != list.end(); node = node->next)
        blocks.push_back(block(node));
    list.clear();
    for (MemBlock* b : blocks)
        delete b;
}

// 0x0049CBE4 sead::ExpHeap::tryAlloc: the size counted is at least 4 and a multiple of 4; the alignment times the
// heap's direction says from which end, and an alignment above 4 is honored. A failure is told to the heap
// manager's callback, under the heap's lock past the first two checks.
uint32_t ExpHeap::reserve(uint32_t requestSize, int32_t alignment, void*& record) {
    HeapMgr* mgr = HeapMgr::sInstance;
    uint32_t allocSize = requestSize < 4 ? 4 : requestSize;
    if (!(size > allocSize) || !isPowerOfTwoOrZero(magnitude(alignment))) {
        reportAllocFailed_(mgr, AllocFailedCallbackArg{this, requestSize, alignment, allocSize, alignment});
        return 0;
    }
    allocSize = (allocSize + 3) & ~3u;
    ConditionalLock lock(*this);
    int32_t directed = albw_s32_mul(direction, alignment);
    MemBlock* b;
    if (directed < 0) {
        directed = albw_s32_neg(directed);
        b = directed > 4 ? allocFromTail_(allocSize, static_cast<uint32_t>(directed)) : allocFromTail_(allocSize);
    } else {
        b = directed > 4 ? allocFromHead_(allocSize, static_cast<uint32_t>(directed)) : allocFromHead_(allocSize);
    }
    if (!b) {
        reportAllocFailed_(mgr, AllocFailedCallbackArg{this, requestSize, alignment, allocSize, directed});
        return 0;
    }
    record = b;
    return b->dataAddress();
}

void ExpHeap::reportAllocFailed_(HeapMgr* mgr, AllocFailedCallbackArg arg) {
    if (mgr && mgr->allocFailedCallback)
        mgr->allocFailedCallback->invoke(&arg);
}

// 0x005804EC
ExpHeapMemBlock* ExpHeap::findFreeBlockFromHead_(uint32_t allocSize, uint8_t mode) {
    MemBlock* best = nullptr;
    for (ListNode* node = freeList.front(); node != freeList.end(); node = node->next) {
        MemBlock* b = block(node);
        if (allocSize > b->size)
            continue;
        if (choose(best, b, mode))
            break;
    }
    return best;
}

// 0x00580588: a block fits when the data, moved up to the alignment, still ends inside it.
ExpHeapMemBlock* ExpHeap::findFreeBlockFromHead_(uint32_t allocSize, uint32_t alignment, uint8_t mode) {
    MemBlock* best = nullptr;
    for (ListNode* node = freeList.front(); node != freeList.end(); node = node->next) {
        MemBlock* b = block(node);
        if (b->size < allocSize)
            continue;
        const uint32_t data = b->dataAddress();
        if (alignUp(data, alignment) - data + allocSize > b->size)
            continue;
        if (choose(best, b, mode))
            break;
    }
    return best;
}

// Inlined in 0x0049C5BC and 0x0058035C: the same search from the heap's end.
ExpHeapMemBlock* ExpHeap::findFreeBlockFromTail_(uint32_t allocSize, uint8_t mode) {
    if (freeList.count <= 0)
        return nullptr;
    MemBlock* best = nullptr;
    for (ListNode* node = freeList.back(); node != freeList.end(); node = node->prev) {
        MemBlock* b = block(node);
        if (allocSize > b->size)
            continue;
        if (choose(best, b, mode))
            break;
    }
    return best;
}

// 0x00580654: a block fits when the data, placed at its end and moved down to the alignment, still starts in it.
ExpHeapMemBlock* ExpHeap::findFreeBlockFromTail_(uint32_t allocSize, uint32_t alignment, uint8_t mode) {
    if (freeList.count <= 0)
        return nullptr;
    MemBlock* best = nullptr;
    for (ListNode* node = freeList.back(); node != freeList.end(); node = node->prev) {
        MemBlock* b = block(node);
        if (b->size < allocSize)
            continue;
        const uint32_t unaligned = b->dataAddress() + (b->size - allocSize);
        if (unaligned - alignDown(unaligned, alignment) + allocSize > b->size)
            continue;
        if (choose(best, b, mode))
            break;
    }
    return best;
}

// The end of every allocation from the head: the block moves to the used list, and what it doesn't need past the
// data becomes a free block when there is room for a header and more, or stays in the block when there isn't.
void ExpHeap::useBlock_(MemBlock* b, uint32_t allocSize, uint32_t remainder) {
    b->size = allocSize;
    freeList.erase(b);
    useList.pushBack(b);
    if (remainder > kHeaderSize) {
        MemBlock* rest = newBlock_(b->dataAddress() + allocSize);
        rest->size = remainder - kHeaderSize;
        pushToFreeList_(rest);
    } else if (remainder != 0) {
        b->size = allocSize + remainder;
    }
}

// Inlined in 0x0049CBE4.
ExpHeapMemBlock* ExpHeap::allocFromHead_(uint32_t allocSize) {
    MemBlock* b = findFreeBlockFromHead_(allocSize, allocMode);
    if (!b)
        return nullptr;
    useBlock_(b, allocSize, b->size - allocSize);
    return b;
}

// 0x0049C4BC: the padding before the aligned data becomes the block's offset.
ExpHeapMemBlock* ExpHeap::allocFromHead_(uint32_t allocSize, uint32_t alignment) {
    MemBlock* b = findFreeBlockFromHead_(allocSize, alignment, allocMode);
    if (!b)
        return nullptr;
    const uint32_t data = b->dataAddress();
    const uint32_t padding = alignUp(data, alignment) - data;
    const uint32_t remainder = b->size - (allocSize + padding);
    b->offset = padding;
    useBlock_(b, allocSize, remainder);
    return b;
}

// 0x0049C5BC: a new header at the free block's end when the rest has room for one and more; the whole block when not.
ExpHeapMemBlock* ExpHeap::allocFromTail_(uint32_t allocSize) {
    MemBlock* b = findFreeBlockFromTail_(allocSize, allocMode);
    if (!b)
        return nullptr;
    const uint32_t remainder = b->size - allocSize;
    if (remainder > kHeaderSize) {
        b->size = remainder - kHeaderSize;
        MemBlock* used = newBlock_(b->dataAddress() + b->size);
        used->size = allocSize;
        useList.pushBack(used);
        return used;
    }
    freeList.erase(b);
    useList.pushBack(b);
    return b;
}

// 0x0049C724: the data at the highest aligned address it fits at; the bytes after it up to the free block's end stay
// in the block given out.
ExpHeapMemBlock* ExpHeap::allocFromTail_(uint32_t allocSize, uint32_t alignment) {
    MemBlock* b = findFreeBlockFromTail_(allocSize, alignment, allocMode);
    if (!b)
        return nullptr;
    const uint32_t unaligned = b->dataAddress() + (b->size - allocSize);
    const uint32_t used = unaligned - alignDown(unaligned, alignment) + allocSize;
    const uint32_t remainder = b->size - used;
    if (remainder > kHeaderSize) {
        b->size = remainder - kHeaderSize;
        MemBlock* given = newBlock_(b->dataAddress() + b->size);
        given->size = used;
        useList.pushBack(given);
        return given;
    }
    b->offset = remainder;
    b->size = used;
    freeList.erase(b);
    useList.pushBack(b);
    return b;
}

// 0x0010F0A8: before the first free block at a higher address. Its machine code runs on into 0x0010F130.
void ExpHeap::pushToFreeList_(MemBlock* b) {
    ListNode* node = freeList.front();
    while (node != freeList.end() && block(node)->address <= b->address)
        node = node->next;
    node->insertFront_(b);
    ++freeList.count;
    mergeFreeBlocks_();
}

// 0x0010F130: a free block whose data ends where the next one's header starts takes it in, header and all.
void ExpHeap::mergeFreeBlocks_() {
    ListNode* node = freeList.front();
    while (node != freeList.end()) {
        MemBlock* b = block(node);
        ListNode* nextNode = b->next;
        if (nextNode == freeList.end())
            return;
        MemBlock* next = block(nextNode);
        if (b->dataAddress() + b->size != next->address) {
            node = nextNode;
            continue;
        }
        b->size = b->size + next->offset + (next->size + kHeaderSize);
        freeList.erase(next);
        delete next;
    }
}

// 0x0010CBE8
void ExpHeap::createFreeBlock_() {
    ConditionalLock lock(*this);
    MemBlock* b = newBlock_(direction == 1 ? start + k3dsSize : start);
    b->size = size - (k3dsSize + kHeaderSize);
    pushToFreeList_(b);
}

// 0x0049C840 sead::ExpHeap::free: nothing happens for an address outside the heap or while it is disposing. The
// original finds the header from the word before the data (odd: the header's address plus 1) or 0x10 before it.
bool ExpHeap::release(uint32_t address, void* record) {
    if (!isInclude(address))
        return false;
    if (flag & 2)
        return false;
    ConditionalLock lock(*this);
    MemBlock* b = static_cast<MemBlock*>(record);
    useList.erase(b);
    b->size += b->offset;
    b->offset = 0;
    pushToFreeList_(b);
    return true;
}

// 0x0049C334 sead::ExpHeap::resizeFront: the data keeps its end and starts `newSize` before it. What comes free
// before it becomes a free block when it can hold a header; when it can't, the block's offset takes it and the
// block's size stays (so its end moves past where it was: the original's own arithmetic). The original finds the
// block by its data address in the used list; here the block's record comes with it.
uint32_t ExpHeap::reserveResizeFront(uint32_t address, void*& record, uint32_t newSize) {
    if (!isInclude(address))
        return 0;
    ConditionalLock lock(*this);
    MemBlock* b = static_cast<MemBlock*>(record);
    const uint32_t spare = b->offset + b->size - newSize;
    if (spare < kHeaderSize) {
        b->offset = spare;
        return b->dataAddress();
    }
    MemBlock* used = newBlock_(b->address + spare);
    used->size = newSize;
    useList.pushBack(used);
    useList.erase(b);
    b->size = spare - kHeaderSize;
    b->offset = 0;
    pushToFreeList_(b);
    record = used;
    return used->dataAddress();
}

// 0x0049C208 sead::ExpHeap::resizeBack: the data ends `newSize` after its start; what comes free after it becomes a
// free block when it holds at least a header. A larger size wraps the spare count, as in the original. Gives the
// data's address (the original finds the block by it in the used list).
uint32_t ExpHeap::reserveResizeBack(uint32_t address, void*& record, uint32_t newSize) {
    if (!isInclude(address))
        return 0;
    ConditionalLock lock(*this);
    MemBlock* b = static_cast<MemBlock*>(record);
    const uint32_t spare = b->size - newSize;
    if (spare >= kHeaderSize) {
        b->size = newSize;
        MemBlock* rest = newBlock_(b->dataAddress() + newSize);
        rest->size = spare - kHeaderSize;
        pushToFreeList_(rest);
    }
    return b->dataAddress();
}

// 0x0049CB68 sead::ExpHeap::freeAll: its disposers destroyed first (the heaps made in it among them).
void ExpHeap::releaseAll() {
    ConditionalLock lock(*this);
    dispose_(0, 0);
    deleteList_(useList);
    deleteList_(freeList);
    createFreeBlock_();
}

// 0x0049C924 sead::ExpHeap::adjust: a heap with a parent gives back its free space at its far end (the end it
// isn't laid out from), when that space lies past every used block. Gives the heap's size.
uint32_t ExpHeap::adjust() {
    if (!parent)
        return size;
    ConditionalLock lock(*this);
    useList.sort(compareAddress);
    if (direction == 1) {
        MemBlock* lastFree = freeList.count > 0 ? block(freeList.back()) : nullptr;
        MemBlock* lastUsed = useList.count > 0 ? block(useList.back()) : nullptr;
        if (addressOf(lastFree) <= addressOf(lastUsed) || !lastFree)
            return size;
        const uint32_t newSize = lastFree->address - start;
        freeList.erase(lastFree);
        delete lastFree;
        if (!parent->resizeBack(this, newSize))
            return size;
        size = newSize;
        return newSize;
    }
    MemBlock* firstFree = freeList.count > 0 ? block(freeList.front()) : nullptr;
    MemBlock* firstUsed = useList.count > 0 ? block(useList.front()) : nullptr;
    if (addressOf(firstFree) >= addressOf(firstUsed) || !firstFree)
        return size;
    const uint32_t newSize = size - (firstFree->offset + firstFree->size) - kHeaderSize;
    freeList.erase(firstFree);
    delete firstFree;
    if (!parent->resizeFront(this, newSize))
        return size;
    start = Heap::address3ds(this);
    size = newSize;
    return newSize;
}

// 0x00580270
uint32_t ExpHeap::getFreeSize() {
    ConditionalLock lock(*this);
    uint32_t total = 0;
    for (ListNode* node = freeList.front(); node != freeList.end(); node = node->next)
        total += block(node)->size;
    return total;
}

// 0x0058035C: the size of the largest free block that can hold 4 bytes at the alignment, from the end the
// alignment and direction say; the padding the alignment needs is not taken off.
uint32_t ExpHeap::getMaxAllocatableSize(int32_t alignment) {
    if (!isPowerOfTwoOrZero(magnitude(alignment)))
        return 0;
    ConditionalLock lock(*this);
    int32_t directed = albw_s32_mul(direction, alignment);
    MemBlock* b;
    if (directed < 0) {
        directed = albw_s32_neg(directed);
        b = directed > 4 ? findFreeBlockFromTail_(4, static_cast<uint32_t>(directed), 2) : findFreeBlockFromTail_(4, 2);
    } else {
        b = directed > 4 ? findFreeBlockFromHead_(4, static_cast<uint32_t>(directed), 2) : findFreeBlockFromHead_(4, 2);
    }
    return b ? b->size : 0;
}

// 0x005801FC
bool ExpHeap::isFreeable(uint32_t) const {
    return true;
}

// 0x0058073C: the heap's bytes less its own object's.
bool ExpHeap::isInclude(uint32_t address) const {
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

}  // namespace sead
