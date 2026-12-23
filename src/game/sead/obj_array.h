// sead::ObjArray<T>: a PtrArray over objects it makes itself, in one buffer of its own: the objects' slots, then the
// pointers. The slots not in use are kept on a free list that runs through the slots themselves.
#ifndef ALBW_GAME_SEAD_OBJ_ARRAY_H
#define ALBW_GAME_SEAD_OBJ_ARRAY_H

#include <cstddef>
#include <cstdint>
#include <new>

#include "game/sead/heap.h"
#include "game/sead/list.h"
#include "game/sead/ptr_array.h"

namespace sead {

// 0x14 bytes on the 3DS: the PtrArray (+0x00 count, +0x04 capacity, +0x08 pointers), then the free list (+0x0C its
// first free slot, +0x10 the buffer). T::k3dsSize is a slot's size on the 3DS.
template <class T>
class ObjArray : public PtrArray<T> {
public:
    // A free slot holds the next free slot.
    struct FreeSlot {
        FreeSlot* next;
    };

    ObjArray() {
        this->ptrNum = 0;
        this->ptrNumMax = 0;
        this->ptrs = nullptr;
    }
    ObjArray(const ObjArray&) = delete;
    ObjArray& operator=(const ObjArray&) = delete;

    // The constructors' inlined allocBuffer: `n` slots and `n` pointers from the current heap with `new[]`
    // (0x0010CEE0), each slot pointing at the next and the last at nothing; with no room, the array stays empty.
    void allocBuffer(int32_t n) {
        const uint32_t size3ds = uint32_t(n) * (T::k3dsSize + 4);
        void* block = allocFromHeap(size3ds, nullptr, 4, std::size_t(n) * (sizeof(T) + sizeof(T*)));
        if (!block)
            return;
        unsigned char* bytes = static_cast<unsigned char*>(block);
        FreeSlot* next = nullptr;
        for (int32_t i = n - 1; i >= 0; --i)
            next = new (bytes + std::size_t(i) * sizeof(T)) FreeSlot{next};
        freeHead = next;
        work = block;
        this->setBuffer(n, static_cast<void**>(static_cast<void*>(bytes + std::size_t(n) * sizeof(T))));
    }

    // The constructors' inlined fill: `n` objects made at index 0 (0x0010B3C0 checks there is room), each in the next
    // free slot, or a null pointer when no slot is left.
    template <class... Args>
    void constructAll(int32_t n, const Args&... args) {
        if (!checkInsert(0, n))
            return;
        for (int32_t i = 0; i < n; ++i) {
            T* made = nullptr;
            if (FreeSlot* slot = freeHead) {
                freeHead = slot->next;
                made = new (static_cast<void*>(slot)) T(args...);
            }
            this->ptrs[i] = made;
        }
        this->ptrNum += n;
    }

    // The same for objects that need their own 3DS address (a disposer among their members): each is made with its
    // slot's address first.
    template <class... Args>
    void constructAllAt(int32_t n, const Args&... args) {
        if (!checkInsert(0, n))
            return;
        const uint32_t slots3ds = Heap::address3ds(work);
        for (int32_t i = 0; i < n; ++i) {
            T* made = nullptr;
            if (FreeSlot* slot = freeHead) {
                freeHead = slot->next;
                made = new (static_cast<void*>(slot)) T(slots3ds + uint32_t(i) * T::k3dsSize, args...);
            }
            this->ptrs[i] = made;
        }
        this->ptrNum += n;
    }

    // An object made in the next free slot, or null when none is left, put at the end; null with the array full.
    template <class... Args>
    T* emplaceBack(const Args&... args) {
        if (this->ptrNum >= this->ptrNumMax)
            return nullptr;
        T* made = nullptr;
        if (FreeSlot* slot = freeHead) {
            freeHead = slot->next;
            made = new (static_cast<void*>(slot)) T(args...);
        }
        this->pushBack(made);
        return made;
    }

    // The object at `idx` taken out, its slot the free list's first (inlined in 0x00260E30).
    void eraseAt(int32_t idx) {
        T* const object = this->at(idx);
        object->~T();
        freeHead = new (static_cast<void*>(object)) FreeSlot{freeHead};
        this->erase(idx, 1);   // 0x0048C320
    }

    // Every object taken out from the first on, each slot put before the free list's others (inlined in 0x004EE5AC).
    void clear() {
        for (int32_t i = 0; i < this->ptrNum; ++i) {
            T* const object = static_cast<T*>(this->ptrs[i]);
            object->~T();
            freeHead = new (static_cast<void*>(object)) FreeSlot{freeHead};
        }
        this->ptrNum = 0;
    }

    // 0x0010B3C0: whether `n` more fit at index `idx` (0 to the count).
    bool checkInsert(int32_t idx, int32_t n) const {
        return idx >= 0 && this->ptrNum + n <= this->ptrNumMax && idx <= this->ptrNum;
    }

    FreeSlot* freeHead = nullptr;   // +0x0C
    void* work = nullptr;           // +0x10: the buffer
};

// sead::FixedObjArray<T, N>: an ObjArray whose buffer is in the object itself, right after the free list (on the 3DS,
// N slots of T::k3dsSize bytes at +0x14, then N pointers). Its constructor, inlined in its owners' (0x00504698), makes
// each slot name the next and the last none, the first the free list's head and the buffer, then the pointers the
// array's (0x0010B3EC).
template <class T, int N>
class FixedObjArray : public ObjArray<T> {
public:
    FixedObjArray() {
        typename ObjArray<T>::FreeSlot* next = nullptr;
        for (int i = N - 1; i >= 0; --i)
            next = new (slots_[i].bytes) typename ObjArray<T>::FreeSlot{next};
        this->freeHead = next;
        this->work = slots_;
        this->setBuffer(N, ptrs_);
    }

    // Slot `i`'s storage, and the place of the slot holding `p` (-1 for none): the 3DS address of a slot is the
    // buffer's plus its place times T::k3dsSize.
    const void* slot(int i) const { return slots_[i].bytes; }
    int slotOf(const void* p) const {
        for (int i = 0; i < N; ++i)
            if (p == slots_[i].bytes)
                return i;
        return -1;
    }

private:
    struct alignas(alignof(T) > alignof(void*) ? alignof(T) : alignof(void*)) Slot {
        unsigned char bytes[sizeof(T) > sizeof(void*) ? sizeof(T) : sizeof(void*)];
    };
    Slot slots_[N];
    void* ptrs_[N];
};

// sead::OffsetList: a list whose elements hold their node `offset` bytes in (0x10 bytes on the 3DS, the offset at
// +0x0C). Here an element's node is a member, so the offset is kept only as the original's number.
class OffsetList : public ListImpl {
public:
    OffsetList() = default;   // 0x0010BDD8 (the offset -1)
    int32_t offset = -1;      // +0x0C
};

}  // namespace sead

#endif
