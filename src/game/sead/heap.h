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
#include "game/sead/disposer.h"
#include "game/sead/list.h"
#include "game/sead/thread.h"

namespace sead {

// sead::Heap, the base of the game's heaps (sead::ExpHeap, game/sead/exp_heap.h, is the one the game uses). An
// allocation is charged at its 3DS size against the original heap's capacity by the original's own algorithm, run
// on 3DS addresses, while the memory itself comes from the host. So an allocation fails exactly when the original's
// would, and each block keeps the 3DS address the original would have given it. Those addresses (and `start`) are
// numbers in the allocator's bookkeeping: nothing dereferences them.
//
// Heaps form a tree: each made in a parent is in the parent's list of children, and it and its lock are among the
// parent's disposers, so destroying or emptying the parent destroys it (docs/native-objects.md, "The heap tree").
class Heap : public IDisposer {
public:
    // 0x0010DF58. `address3ds` is where the original's heap object is (its disposer's address).
    Heap(const char* name, Heap* parent, uint32_t start, uint32_t size, int8_t direction, bool enableLock,
         uint32_t address3ds);
    ~Heap() override;   // 0x0049B194; the host memory of its blocks goes back with it
    Heap(const Heap&) = delete;
    Heap& operator=(const Heap&) = delete;

    virtual void destroy() = 0;   // +0x10: the heap destroyed and its memory given back to its parent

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
    virtual bool isFreeable(uint32_t address) const = 0;            // +0x44
    uint32_t getStartAddress() const { return start; }              // +0x2C (0x00580354)
    uint32_t getSize() const { return size; }                       // +0x34 (0x00580734)

    // The 3DS address the original would have given a block (the allocator's own bookkeeping, the tests and logs).
    static uint32_t address3ds(const void* block);
    static Heap* owner(const void* block);
    // The 3DS address of any host address inside a live block of a heap the heap manager holds (a member, a file's
    // part inside an archive), 0 for anything else. Walks every block: for loaders, not for every frame.
    static uint32_t address3dsOf(const void* p);
    uint32_t address3dsInside(const void* p);   // the same over this heap and the heaps under it
    // Every block not given back, newest first (for the tests and for logs).
    void forEachBlock(void (*fn)(void* block, void* context), void* context) const;

    void appendDisposer_(IDisposer* disposer);   // 0x0010DEF0
    void removeDisposer_(IDisposer* disposer);   // 0x0049AFE4
    // 0x0049B044: destroys the disposers whose 3DS address is in [low, high), or all of them when both are 0.
    void dispose_(uint32_t low, uint32_t high);
    // 0x0010EF18: the innermost heap of this one's tree holding the 3DS address, or null.
    Heap* findContainHeap_(uint32_t address);

    const char* name;       // +0x14 (the string of the SafeString at +0x10)
    uint32_t start;         // +0x1C: the heap's 3DS address
    uint32_t size;          // +0x20
    Heap* parent;           // +0x24
    ListImpl children;          // +0x28: the heaps made in this one, oldest first (each one's childNode)
    TListNode<Heap> childNode;  // +0x38: this heap's place in its parent's children
    ListImpl disposers;         // +0x40: oldest first (each one's listNode)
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

    // 0x0049B0E4, the first part of a heap's destruction: its disposers destroyed, then it leaves its parent.
    void destruct_();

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

// sead::Arena (0x0079E03C): the memory a root heap is made in, as 3DS numbers.
class Arena {
public:
    // 0x0010E0B8: `size` bytes from the start of the device memory (nn::os, game/sdk/os_memory.h).
    void initialize(uint32_t size_);
    uint32_t start = 0;   // +0x00
    uint32_t size = 0;    // +0x04
    static bool sInitialized;   // 0x007166B0: set by initialize; what reads it is not checked
};

// The root heaps and the independent ones: a sead::PtrArray with room for 4 (the static initializer 0x005AEBDC sets
// both up with their buffers).
struct HeapArray {
    int32_t count = 0;      // +0x00
    int32_t max = 4;        // +0x04
    Heap* items[4] = {};    // +0x0C (+0x08 points at it)
    void pushBack(Heap* heap) {   // inlined in 0x0010D8FC and 0x0010D978
        if (count < max)
            items[count++] = heap;
    }
};

// sead::HeapMgr: the manager is 0x00715218, the pointer to it 0x00715210, set once the root heap is made.
// Functions given the manager as `this` that never read it are static.
class HeapMgr {
public:
    static HeapMgr* sInstance;                       // 0x00715210
    static HeapMgr sHeapMgr;                         // 0x00715218
    static Arena* sArena;                            // 0x00715214
    static Arena sDefaultArena;                      // 0x0079E03C
    static HeapArray sRootHeaps;                     // 0x0079E048
    static HeapArray sIndependentHeaps;              // 0x0079E080
    static CriticalSection sHeapTreeLock;            // 0x0079E064: held while a heap is made
    static Heap* getCurrentHeap();                   // 0x0010DB90
    static Heap* setCurrentHeap_(Heap* heap);        // 0x0010983C: returns the heap it replaces
    // 0x0010D8FC: the root heap made in `arena`, named "RootHeap", and the manager set.
    static void initialize(Arena* arena);
    // 0x0010D978: the same in sDefaultArena, made `size` bytes at the start of the device memory.
    static void initialize(uint32_t size);
    // 0x0010E2A4: the innermost heap holding the 3DS address, looked for in the current heap's tree, then each root
    // heap's, then each independent heap's; null if none.
    static Heap* findContainHeap(uint32_t address);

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
// 0x0010CF28 operator new(u32 size, Heap* heap, s32 alignment), and 0x0010CEE0, its new[], the same code: from
// `heap`, or the current heap when that is null; null when there is no heap or it is full.
void* allocFromHeap(uint32_t size, Heap* heap, int32_t alignment, std::size_t host_size);

// 0x0058FAAC: `size` bytes at `alignment` from the current heap (its slot +0x18), or null when there is no current heap
// or it is full.
void* tryAllocFromCurrentHeap(uint32_t size, int32_t alignment, std::size_t host_size);

// 0x0058FA5C (and its twin 0x0058FA08), sead's delete: a null pointer is left alone; any other goes back to the heap
// that holds it (none: nothing).
void freeBlock(void* block);

}  // namespace sead

namespace albw {

// `new T(args)` as the game wrote it: T::k3dsSize bytes charged to the current heap, T built in host memory, null
// (and no constructor run) when the original heap was full.
template <class T, class... Args>
T* game_new(Args&&... args) {
    void* p = sead::allocFromCurrentHeap(T::k3dsSize, sizeof(T));
    return p ? new (p) T(std::forward<Args>(args)...) : nullptr;
}

// `new (heap, alignment) T(args)`: the same from `heap` (the current heap when null).
template <class T, class... Args>
T* game_new_in(sead::Heap* heap, int32_t alignment, Args&&... args) {
    void* p = sead::allocFromHeap(T::k3dsSize, heap, alignment, sizeof(T));
    return p ? new (p) T(std::forward<Args>(args)...) : nullptr;
}

}  // namespace albw

#endif
