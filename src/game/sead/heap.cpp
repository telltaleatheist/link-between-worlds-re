// The game's heaps and the current heap of each thread (docs/native-objects.md, "Memory").
#include "game/sead/heap.h"

#include <functional>

#include "game/common/not_ported.h"
#include "game/sdk/os_memory.h"
#include "game/sead/exp_heap.h"
#include "platform/gfx/record/draw_record.h"

namespace sead {

// Each block's host memory starts with this record; what is built in the block follows it, aligned for any type.
struct alignas(std::max_align_t) Heap::Block {
    Heap* owner;
    Block* prev;
    Block* next;
    uint32_t address;   // the 3DS address the original would have given the block
    void* record;       // the allocator's record of the block (its header on the 3DS)
    std::size_t hostSize;   // the host bytes after this record
    uint32_t size;      // its bytes on the 3DS, as asked for

    // What our renderer was told of the block is told to be forgotten (docs/draw-record.md, "Memory that is freed").
    void forgotten() const {
        albw_gfx::record::tell_freed(this + 1, hostSize);
        albw_gfx::record::tell_freed(address, size);
    }
    // The block's host memory given back.
    static void drop(Block* b) {
        b->forgotten();
        ::operator delete(b);
    }
};

Heap::Block* Heap::blockOf(const void* p) {
    return static_cast<Block*>(const_cast<void*>(p)) - 1;
}

// 0x0010DF58 sead::Heap::Heap: the heap and then its lock join the parent's disposers (or, with no parent, those of
// the heap holding them), and the heap joins the parent's children under both heaps' locks. The lists' node offsets
// the original sets (+0x34 0x38, +0x4C 8) are the nodes' data pointers here.
Heap::Heap(const char* name_, Heap* parent_, uint32_t start_, uint32_t size_, int8_t direction_, bool enableLock,
           uint32_t address3ds_)
    : IDisposer(parent_, HeapNullOption::ContainHeap, address3ds_), name(name_), start(start_), size(size_),
      parent(parent_), childNode(this), direction(direction_), cs(parent_, address3ds_ + 0x54), flag(4),
      blocks_(nullptr) {
    if (enableLock)
        flag = 5;
    ConditionalLock lock(*this);
    if (parent) {
        ConditionalLock parentLock(*parent);
        parent->children.pushBack(&childNode);
    }
}

// 0x0049B194 sead::Heap::~Heap: the lock and then the heap leave their heap's disposers (the members' and the base's
// destructors, in that order). The host memory of the heap's blocks goes back, no destructor run.
Heap::~Heap() {
    while (blocks_) {
        Block* b = blocks_;
        blocks_ = b->next;
        Block::drop(b);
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
    b->hostSize = host_size;
    b->size = allocSize;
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
    Block::drop(b);
}

void* Heap::resizeFront(void* block, uint32_t newSize) {
    Block* b = blockOf(block);
    if (b->owner != this)
        return nullptr;
    const uint32_t address = reserveResizeFront(b->address, b->record, newSize);
    if (address == 0)
        return nullptr;
    b->forgotten();   // its first byte is at another address from here on
    b->address = address;
    b->size = newSize;
    return block;
}

void* Heap::resizeBack(void* block, uint32_t newSize) {
    Block* b = blockOf(block);
    if (b->owner != this)
        return nullptr;
    const uint32_t address = reserveResizeBack(b->address, b->record, newSize);
    if (address == 0)
        return nullptr;
    if (newSize < b->size)
        albw_gfx::record::tell_freed(b->address + newSize, b->size - newSize);
    b->address = address;
    b->size = newSize;
    return block;
}

void Heap::freeAll() {
    releaseAll();
    std::lock_guard<std::mutex> lock(hostLock_);
    while (blocks_) {
        Block* b = blocks_;
        blocks_ = b->next;
        Block::drop(b);
    }
}

// 0x0010DEF0 sead::Heap::appendDisposer_
void Heap::appendDisposer_(IDisposer* disposer) {
    ConditionalLock lock(*this);
    disposers.pushBack(&disposer->listNode);
}

// 0x0049AFE4 sead::Heap::removeDisposer_
void Heap::removeDisposer_(IDisposer* disposer) {
    ConditionalLock lock(*this);
    disposers.erase(&disposer->listNode);
}

// 0x0049B044 sead::Heap::dispose_: flag bit 1 is set throughout (free gives nothing back meanwhile). Each disposer
// destroyed leaves the list, so the walk starts over from the front after each one. The original calls slot 0 of the
// disposer's vtable, its most derived class's destructor; its memory stays where it is.
void Heap::dispose_(uint32_t low, uint32_t high) {
    flag |= 2;
    const bool all = (low | high) == 0;
    ListNode* node = disposers.front();
    while (node != disposers.end()) {
        IDisposer* d = static_cast<TListNode<IDisposer>*>(node)->data;
        if (d->disposerHeap && (all || (low <= d->objectAddress3ds && d->objectAddress3ds < high))) {
            d->~IDisposer();
            node = disposers.front();
        } else {
            node = node->next;
        }
    }
    flag &= ~2u;
}

// 0x0049B0E4
void Heap::destruct_() {
    ConditionalLock lock(*this);
    dispose_(0, 0);
    if (parent) {
        ConditionalLock parentLock(*parent);
        parent->children.erase(&childNode);
    }
}

// 0x0010EF18 sead::Heap::findContainHeap_
Heap* Heap::findContainHeap_(uint32_t address) {
    if (!isInclude(address))
        return nullptr;
    ConditionalLock lock(*this);
    for (ListNode* node = children.front(); node != children.end(); node = node->next) {
        Heap* child = static_cast<TListNode<Heap>*>(node)->data;
        if (child->isInclude(address))
            return child->findContainHeap_(address);
    }
    return this;
}

uint32_t Heap::address3ds(const void* block) {
    return blockOf(block)->address;
}

Heap* Heap::owner(const void* block) {
    return blockOf(block)->owner;
}

uint32_t Heap::address3dsInside(const void* p) {
    const char* const at = static_cast<const char*>(p);
    {
        std::lock_guard<std::mutex> lock(hostLock_);
        for (const Block* b = blocks_; b; b = b->next) {
            const char* const start = reinterpret_cast<const char*>(b + 1);
            // std::less orders pointers into different blocks too; a block of 0 bytes has its start
            if (at == start || (std::less<const char*>()(start, at) && std::less<const char*>()(at, start + b->hostSize)))
                return b->address + uint32_t(at - start);
        }
    }
    for (ListNode* node = children.front(); node != children.end(); node = node->next)
        if (const uint32_t a = static_cast<TListNode<Heap>*>(node)->data->address3dsInside(p))
            return a;
    return 0;
}

uint32_t Heap::address3dsOf(const void* p) {
    if (!p || !HeapMgr::sInstance)
        return 0;
    for (const HeapArray* list : {&HeapMgr::sRootHeaps, &HeapMgr::sIndependentHeaps})
        for (int32_t i = 0; i < list->count; ++i)
            if (const uint32_t a = list->items[i]->address3dsInside(p))
                return a;
    return 0;
}

void Heap::forEachBlock(void (*fn)(void* block, void* context), void* context) const {
    for (Block* b = blocks_; b; b = b->next)
        fn(b + 1, context);
}

HeapMgr* HeapMgr::sInstance;
HeapMgr HeapMgr::sHeapMgr;
Arena* HeapMgr::sArena;
Arena HeapMgr::sDefaultArena;
HeapArray HeapMgr::sRootHeaps;
HeapArray HeapMgr::sIndependentHeaps;
CriticalSection HeapMgr::sHeapTreeLock(0x0079E064);
bool Arena::sInitialized;

// 0x0010E0B8 sead::Arena::initialize
void Arena::initialize(uint32_t size_) {
    sInitialized = true;
    size = size_;
    start = nn::os::GetDeviceMemoryAddress();
}

// 0x0010D8FC sead::HeapMgr::initialize(Arena*). A root heap too small to make is recorded as null, as in the original.
void HeapMgr::initialize(Arena* arena) {
    sArena = arena;
    sHeapMgr.allocFailedCallback = nullptr;
    sRootHeaps.pushBack(ExpHeap::create(arena->start, arena->size, "RootHeap", false));
    sInstance = &sHeapMgr;
}

// 0x0010D978 sead::HeapMgr::initialize(u32)
void HeapMgr::initialize(uint32_t size) {
    std::lock_guard<CriticalSection> lock(sHeapTreeLock);
    sArena = &sDefaultArena;
    sDefaultArena.initialize(size);
    sHeapMgr.allocFailedCallback = nullptr;
    sRootHeaps.pushBack(ExpHeap::create(sArena->start, sArena->size, "RootHeap", false));
    sInstance = &sHeapMgr;
}

// 0x0010E2A4 sead::HeapMgr::findContainHeap
Heap* HeapMgr::findContainHeap(uint32_t address) {
    std::lock_guard<CriticalSection> lock(sHeapTreeLock);
    if (ThreadMgr* threads = ThreadMgr::instance()) {
        Thread* thread = threads->getCurrentThread();
        if (thread && thread->currentHeap) {
            if (Heap* heap = thread->currentHeap->findContainHeap_(address))
                return heap;
        }
    }
    for (int32_t i = 0; i < sRootHeaps.count; ++i)
        if (Heap* heap = sRootHeaps.items[i]->findContainHeap_(address))
            return heap;
    for (int32_t i = 0; i < sIndependentHeaps.count; ++i)
        if (Heap* heap = sIndependentHeaps.items[i]->findContainHeap_(address))
            return heap;
    return nullptr;
}

namespace {
// The running thread, as 0x0010DB90 and 0x0010983C find it. FIX (A): with no thread manager or no thread the original
// reads through null, at `read`; ours stops there.
Thread* runningThread(uint32_t read) {
    ThreadMgr* threads = ThreadMgr::instance();
    if (!threads)
        albw::originalFaults(0x0010E298, "the running thread asked of no thread manager");
    Thread* thread = threads->getCurrentThread();
    if (!thread)
        albw::originalFaults(read, "the current heap asked of no running thread");
    return thread;
}
}  // namespace

// 0x0010DB90 sead::HeapMgr::getCurrentHeap
Heap* HeapMgr::getCurrentHeap() {
    return runningThread(0x0010DBA4)->currentHeap;
}

// 0x0010983C sead::HeapMgr::setCurrentHeap_
Heap* HeapMgr::setCurrentHeap_(Heap* heap) {
    Thread* thread = runningThread(0x00109854);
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

// 0x0058FAAC
void* tryAllocFromCurrentHeap(uint32_t size, int32_t alignment, std::size_t host_size) {
    Heap* heap = HeapMgr::getCurrentHeap();
    if (!heap)
        return nullptr;
    return heap->tryAlloc(size, alignment, host_size);
}

// 0x0010CF28 and 0x0010CEE0
void* allocFromHeap(uint32_t size, Heap* heap, int32_t alignment, std::size_t host_size) {
    if (!heap) {
        heap = HeapMgr::getCurrentHeap();
        if (!heap)
            return nullptr;
    }
    return heap->tryAlloc(size, alignment, host_size);
}

// 0x0058FA5C, 0x0058FA08
void freeBlock(void* block) {
    if (!block)
        return;
    if (Heap* heap = HeapMgr::findContainHeap(Heap::address3ds(block)))
        heap->free(block);
}

}  // namespace sead
