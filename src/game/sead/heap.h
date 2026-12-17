// The game's heaps, the current heap of each thread, and allocation charged at the original's sizes
// (docs/native-objects.md, "Memory").
#ifndef ALBW_GAME_SEAD_HEAP_H
#define ALBW_GAME_SEAD_HEAP_H

#include <cstddef>
#include <cstdint>
#include <new>
#include <utility>

namespace sead {

// sead::Heap, the base of the game's heaps (sead::ExpHeap's vtable is 0x006F7584). An allocation is charged at its
// 3DS size against the original heap's capacity by the original's own algorithm, run on 3DS addresses (reserve),
// while the memory itself comes from the host. So an allocation fails exactly when the original's would, and each
// block keeps the 3DS address the original would have given it.
class Heap {
public:
    Heap();
    virtual ~Heap();

    // Slot +0x18 of the original's vtable: (size, alignment), here with the host size of what is built in the block.
    // Null when the original heap could not give `size` bytes.
    void* tryAlloc(uint32_t size, int32_t alignment, std::size_t host_size);
    // Slot +0x1C: a block of this heap back.
    void free(void* block);
    // Slot +0x28: every block back at once; no destructor runs, as on the 3DS.
    void freeAll();

    // The 3DS address the original would have given a block (for the tests and for logs read beside the original's).
    static uint32_t address3ds(const void* block);
    static Heap* owner(const void* block);
    // Every block not given back, newest first (for the tests and for logs).
    void forEachBlock(void (*fn)(void* block, void* context), void* context) const;

protected:
    // The original's allocation algorithm on 3DS addresses: the address of the block it would give, 0 if none.
    virtual uint32_t reserve(uint32_t size, int32_t alignment) = 0;
    virtual void release(uint32_t address) = 0;
    virtual void releaseAll() = 0;

private:
    struct Block;
    static Block* blockOf(const void* block);
    Block* blocks_;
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

// sead::HeapMgr (its instance is 0x00715210). The original passes the instance as `this` and never reads it, so
// these are static.
class HeapMgr {
public:
    static Heap* getCurrentHeap();                 // 0x0010DB90
    static Heap* setCurrentHeap_(Heap* heap);      // 0x0010983C: returns the heap it replaces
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
