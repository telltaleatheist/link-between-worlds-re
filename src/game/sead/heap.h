// The game's heaps, the current heap of each thread, and allocation charged at the original's sizes
// (docs/native-objects.md, "Memory").
#ifndef ALBW_GAME_SEAD_HEAP_H
#define ALBW_GAME_SEAD_HEAP_H

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <new>
#include <utility>

#include "game/sead/critical_section.h"

namespace sead {

// sead::Heap, the base of the game's heaps (sead::ExpHeap, game/sead/exp_heap.h, is the one the game uses). An
// allocation is charged at its 3DS size against the original heap's capacity by the original's own algorithm, run
// on 3DS addresses, while the memory itself comes from the host. So an allocation fails exactly when the original's
// would, and each block keeps the 3DS address the original would have given it. Those addresses (and `start`) are
// numbers in the allocator's bookkeeping: nothing dereferences them.
class Heap {
public:
    Heap(const char* name, Heap* parent, uint32_t start, uint32_t size, int8_t direction, bool enableLock);
    virtual ~Heap();
    Heap(const Heap&) = delete;
    Heap& operator=(const Heap&) = delete;

    // Slot +0x18 of the original's vtable: (size, alignment), here with the host size of what is built in the block.
    // Null when the original heap could not give `allocSize` bytes.
    void* tryAlloc(uint32_t allocSize, int32_t alignment, std::size_t host_size);
    // Slot +0x1C: a block of this heap back. A block the original would have kept (see release) is kept.
    void free(void* block);
    // Slot +0x20: the block's data now starts later, ending where it did; its 3DS address changes, its host memory
    // doesn't. Null when the original's gave 0.
    void* resizeFront(void* block, uint32_t newSize);
    // Slot +0x24: the block's data ends sooner. Null when the original's gave 0.
    void* resizeBack(void* block, uint32_t newSize);
    // Slot +0x28: every block back at once; no destructor runs, as on the 3DS.
    void freeAll();

    virtual uint32_t adjust() = 0;                                  // +0x14: the heap shrunk to what it uses
    virtual uint32_t getFreeSize() = 0;                             // +0x38
    virtual uint32_t getMaxAllocatableSize(int32_t alignment) = 0;  // +0x3C
    virtual bool isInclude(uint32_t address) const = 0;             // +0x40: is this 3DS address in the heap?
    uint32_t getStartAddress() const { return start; }              // +0x2C (0x00580354)
    uint32_t getSize() const { return size; }                       // +0x34 (0x00580734)

    // The 3DS address the original would have given a block (the allocator's own bookkeeping, the tests and logs).
    static uint32_t address3ds(const void* block);
    static Heap* owner(const void* block);
    // Every block not given back, newest first (for the tests and for logs).
    void forEachBlock(void (*fn)(void* block, void* context), void* context) const;

    const char* name;       // +0x14 (the string of the SafeString at +0x10)
    uint32_t start;         // +0x1C: the heap's 3DS address
    uint32_t size;          // +0x20
    Heap* parent;           // +0x24
    int8_t direction;       // +0x50: 1, the heap is laid out from its start; -1, from its end
    CriticalSection cs;     // +0x54
    uint32_t flag;          // +0x70: bit 0, take `cs`; bit 1, set while disposing; bit 2, set by the constructor

protected:
    // The original's algorithm on 3DS addresses. Each block's record is the allocator's own (its header on the 3DS).
    // reserve: the block's 3DS address, 0 if none. release: false when the original leaves the block as it was.
    // The resizes: the block's new 3DS address, 0 when the original's gave 0; they may change the record.
    virtual uint32_t reserve(uint32_t allocSize, int32_t alignment, void*& record) = 0;
    virtual bool release(uint32_t address, void* record) = 0;
    virtual uint32_t reserveResizeFront(uint32_t address, void*& record, uint32_t newSize) = 0;
    virtual uint32_t reserveResizeBack(uint32_t address, void*& record, uint32_t newSize) = 0;
    virtual void releaseAll() = 0;

    // The original's pattern: the heap's lock taken when its flag says so, read once on the way in.
    class ConditionalLock {
    public:
        explicit ConditionalLock(Heap& heap) : cs_((heap.flag & 1) ? &heap.cs : nullptr) {
            if (cs_)
                cs_->lock();
        }
        ~ConditionalLock() {
            if (cs_)
                cs_->unlock();
        }
        ConditionalLock(const ConditionalLock&) = delete;
        ConditionalLock& operator=(const ConditionalLock&) = delete;

    private:
        CriticalSection* cs_;
    };

private:
    struct Block;
    static Block* blockOf(const void* block);
    void unlinkBlock_(Block* b);
    Block* blocks_;
    std::mutex hostLock_;   // the host's list of blocks only; nothing of the original's
};

class Thread {
public:
    Heap* currentHeap;    // +0x68
};

// sead::ThreadMgr (its instance is 0x00715430). The thread running the caller was a TLS slot whose index the
// manager holds at +0x24 (0x0010E294 reads it); here it is a C++ thread_local.
class ThreadMgr {
public:
    static ThreadMgr* instance();
    static void setInstance(ThreadMgr* mgr);
    Thread* getCurrentThread() const;
    void setCurrentThread(Thread* thread);
};

// What a failed allocation tells the heap manager's callback: built on the stack by 0x0049CBE4.
struct AllocFailedCallbackArg {
    Heap* heap;                 // +0x00
    uint32_t requestSize;       // +0x04: as asked
    int32_t requestAlignment;   // +0x08: as asked
    uint32_t allocSize;         // +0x0C: as the heap counted it
    int32_t allocAlignment;     // +0x10: as the heap counted it
};

class AllocFailedCallback {
public:
    virtual void invoke(AllocFailedCallbackArg* arg) = 0;   // slot 0
};

// sead::HeapMgr: the manager is 0x00715218, the pointer to it 0x00715210. getCurrentHeap and setCurrentHeap_ are
// given the manager as `this` and never read it, so they are static.
class HeapMgr {
public:
    static HeapMgr* sInstance;                       // 0x00715210
    static CriticalSection sHeapTreeLock;            // 0x0079E064: held while a heap is made
    static Heap* getCurrentHeap();                   // 0x0010DB90
    static Heap* setCurrentHeap_(Heap* heap);        // 0x0010983C: returns the heap it replaces

    AllocFailedCallback* allocFailedCallback = nullptr;   // +0x04
};

// The current heap set for a scope, and put back after it when it was set (no heap given: nothing changes).
class ScopedCurrentHeapSetter {
public:
    explicit ScopedCurrentHeapSetter(Heap* heap) : set_(heap != nullptr), prev_(nullptr) {
        if (set_)
            prev_ = HeapMgr::setCurrentHeap_(heap);
    }
    ~ScopedCurrentHeapSetter() {
        if (set_)
            HeapMgr::setCurrentHeap_(prev_);
    }
    ScopedCurrentHeapSetter(const ScopedCurrentHeapSetter&) = delete;
    ScopedCurrentHeapSetter& operator=(const ScopedCurrentHeapSetter&) = delete;

private:
    bool set_;
    Heap* prev_;
};

// 0x0010BAB4 operator new(u32 size): from the current heap, aligned to 4; null when there is no heap or it is full.
void* allocFromCurrentHeap(uint32_t size, std::size_t host_size);

}  // namespace sead

namespace albw {

// `new T(args)` as the game wrote it: T::k3dsSize bytes charged to the current heap, T built in host memory, null
// (and no constructor run) when the original heap was full.
template <class T, class... Args>
T* game_new(Args&&... args) {
    void* p = sead::allocFromCurrentHeap(T::k3dsSize, sizeof(T));
    return p ? new (p) T(std::forward<Args>(args)...) : nullptr;
}

}  // namespace albw

#endif
