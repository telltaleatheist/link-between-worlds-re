// The game's heaps and the current heap of each thread (docs/native-objects.md, "Memory").
#include "game/sead/heap.h"

namespace sead {

// Each block's host memory starts with this record; what is built in the block follows it, aligned for any type.
struct alignas(std::max_align_t) Heap::Block {
    Heap* owner;
    Block* prev;
    Block* next;
    uint32_t address;   // the 3DS address the original would have given the block
};

Heap::Block* Heap::blockOf(const void* p) {
    return static_cast<Block*>(const_cast<void*>(p)) - 1;
}

Heap::Heap() : blocks_(nullptr) {}

Heap::~Heap() {
    while (blocks_) {
        Block* b = blocks_;
        blocks_ = b->next;
        ::operator delete(b);
    }
}

void* Heap::tryAlloc(uint32_t size, int32_t alignment, std::size_t host_size) {
    const uint32_t address = reserve(size, alignment);
    if (address == 0)
        return nullptr;
    void* raw = ::operator new(sizeof(Block) + host_size, std::nothrow);
    if (!raw) {
        release(address);
        return nullptr;
    }
    Block* b = static_cast<Block*>(raw);
    b->owner = this;
    b->prev = nullptr;
    b->next = blocks_;
    b->address = address;
    if (blocks_)
        blocks_->prev = b;
    blocks_ = b;
    return b + 1;
}

void Heap::free(void* block) {
    Block* b = blockOf(block);
    release(b->address);
    if (b->prev)
        b->prev->next = b->next;
    else
        blocks_ = b->next;
    if (b->next)
        b->next->prev = b->prev;
    ::operator delete(b);
}

void Heap::freeAll() {
    releaseAll();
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
