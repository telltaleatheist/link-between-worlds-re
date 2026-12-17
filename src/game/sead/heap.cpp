// The game's heaps and the current heap of each thread (docs/native-objects.md, "Memory").
#include "game/sead/heap.h"

namespace sead {

// Each block's host memory starts with this record; what is built in the block follows it, aligned for any type.
struct alignas(std::max_align_t) Heap::Block {
    Heap* owner;
    Block* prev;
    Block* next;
    uint32_t address;   // the 3DS address the original would have given the block
    void* record;       // the allocator's record of the block (its header on the 3DS)
};

Heap::Block* Heap::blockOf(const void* p) {
    return static_cast<Block*>(const_cast<void*>(p)) - 1;
}

// The fields of 0x0010DF58 sead::Heap::Heap that the allocator reads. Its disposer and its place in the parent's
// list of children are not here (docs/native-objects.md, "Memory").
Heap::Heap(const char* name_, Heap* parent_, uint32_t start_, uint32_t size_, int8_t direction_, bool enableLock)
    : name(name_), start(start_), size(size_), parent(parent_), direction(direction_), flag(enableLock ? 5 : 4),
      blocks_(nullptr) {}

Heap::~Heap() {
    while (blocks_) {
        Block* b = blocks_;
        blocks_ = b->next;
        ::operator delete(b);
    }
}

void* Heap::tryAlloc(uint32_t allocSize, int32_t alignment, std::size_t host_size) {
    void* record = nullptr;
    const uint32_t address = reserve(allocSize, alignment, record);
    if (address == 0)
        return nullptr;
    void* raw = ::operator new(sizeof(Block) + host_size, std::nothrow);
    if (!raw) {
        release(address, record);
        return nullptr;
    }
    Block* b = static_cast<Block*>(raw);
    b->owner = this;
    b->address = address;
    b->record = record;
    std::lock_guard<std::mutex> lock(hostLock_);
    b->prev = nullptr;
    b->next = blocks_;
    if (blocks_)
        blocks_->prev = b;
    blocks_ = b;
    return b + 1;
}

void Heap::unlinkBlock_(Block* b) {
    std::lock_guard<std::mutex> lock(hostLock_);
    if (b->prev)
        b->prev->next = b->next;
    else
        blocks_ = b->next;
    if (b->next)
        b->next->prev = b->prev;
}

// FIX (A): the original frees through the address alone, so a block of another heap would be taken for one of this
// heap's (when nested in it) or ignored. Here a block knows its heap, and one of another heap is left alone.
void Heap::free(void* block) {
    if (!block)
        return;
    Block* b = blockOf(block);
    if (b->owner != this)
        return;
    if (!release(b->address, b->record))
        return;
    unlinkBlock_(b);
    ::operator delete(b);
}

void* Heap::resizeFront(void* block, uint32_t newSize) {
    Block* b = blockOf(block);
    if (b->owner != this)
        return nullptr;
    const uint32_t address = reserveResizeFront(b->address, b->record, newSize);
    if (address == 0)
        return nullptr;
    b->address = address;
    return block;
}

void* Heap::resizeBack(void* block, uint32_t newSize) {
    Block* b = blockOf(block);
    if (b->owner != this)
        return nullptr;
    const uint32_t address = reserveResizeBack(b->address, b->record, newSize);
    if (address == 0)
        return nullptr;
    b->address = address;
    return block;
}

void Heap::freeAll() {
    releaseAll();
    std::lock_guard<std::mutex> lock(hostLock_);
    while (blocks_) {
        Block* b = blocks_;
        blocks_ = b->next;
        ::operator delete(b);
    }
}

uint32_t Heap::address3ds(const void* block) {
    return blockOf(block)->address;
}

Heap* Heap::owner(const void* block) {
    return blockOf(block)->owner;
}

void Heap::forEachBlock(void (*fn)(void* block, void* context), void* context) const {
    for (Block* b = blocks_; b; b = b->next)
        fn(b + 1, context);
}

static ThreadMgr* s_thread_mgr;              // 0x00715430
static thread_local Thread* t_current;       // the TLS slot 0x0010E294 reads

ThreadMgr* ThreadMgr::instance() { return s_thread_mgr; }
void ThreadMgr::setInstance(ThreadMgr* mgr) { s_thread_mgr = mgr; }
Thread* ThreadMgr::getCurrentThread() const { return t_current; }
void ThreadMgr::setCurrentThread(Thread* thread) { t_current = thread; }

HeapMgr* HeapMgr::sInstance;
CriticalSection HeapMgr::sHeapTreeLock;

// 0x0010DB90 sead::HeapMgr::getCurrentHeap
Heap* HeapMgr::getCurrentHeap() {
    return ThreadMgr::instance()->getCurrentThread()->currentHeap;
}

// 0x0010983C sead::HeapMgr::setCurrentHeap_
Heap* HeapMgr::setCurrentHeap_(Heap* heap) {
    Thread* thread = ThreadMgr::instance()->getCurrentThread();
    Heap* prev = thread->currentHeap;
    thread->currentHeap = heap;
    return prev;
}

// 0x0010BAB4 operator new(u32 size)
void* allocFromCurrentHeap(uint32_t size, std::size_t host_size) {
    Heap* heap = HeapMgr::getCurrentHeap();
    if (!heap)
        return nullptr;
    return heap->tryAlloc(size, 4, host_size);
}

}  // namespace sead
