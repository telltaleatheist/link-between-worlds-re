// sead::PtrArray: a fixed-capacity array of pointers. The capacity is the original's count.
#ifndef ALBW_GAME_SEAD_PTR_ARRAY_H
#define ALBW_GAME_SEAD_PTR_ARRAY_H

#include <cstdint>

namespace sead {

class Heap;

class PtrArrayImpl {
public:
    int32_t ptrNum;      // +0x00
    int32_t ptrNumMax;   // +0x04
    void** ptrs;         // +0x08

    int32_t size() const { return ptrNum; }
    // 0x0010B3EC: empty, over `buffer` of `max` pointers; nothing when max is 0 or less or there is no buffer.
    void setBuffer(int32_t max, void** buffer);
    // 0x0010B380: empty, over a buffer of `max` pointers from `heap` (the current heap when null); nothing when max is
    // 0 or less, and the array as it was when the heap has no room.
    void allocBuffer(int32_t max, Heap* heap, int32_t alignment);
    // 0x0048C22C: the buffer given back to its heap and the array left empty with none; nothing with no buffer.
    void freeBuffer();
    // Added at the end; nothing when the array is full (inlined in 0x0027A604 and 0x0027B0F0).
    void pushBack(void* ptr) {
        if (ptrNum >= ptrNumMax)
            return;
        ptrs[ptrNum] = ptr;
        ptrNum += 1;
    }
    void insert(int32_t idx, void* ptr);    // 0x0048C378
    // 0x0048C258: sorted by `compare` (above 0: the first goes after the second), passing up and down in turn (a
    // shaker sort), each pass ending at the last swap.
    void shakerSort(int32_t (*compare)(const void* a, const void* b));
    // 0x0048C428: sorted by `compare` as a heap: pointers it calls the same don't keep their order.
    void heapSort(int32_t (*compare)(const void* a, const void* b));
    // 0x0048C320: `num` pointers from `idx` taken out, those after moved down; nothing for a negative index or count
    // or a range past the end.
    void erase(int32_t idx, int32_t num);
    // The first place holding `ptr`, or -1 (inlined in 0x002DF44C and 0x002DF504).
    int32_t indexOf(const void* ptr) const {
        for (int32_t i = 0; i < ptrNum; ++i)
            if (ptrs[i] == ptr)
                return i;
        return -1;
    }
    void* popBack() {
        if (ptrNum <= 0)
            return nullptr;
        ptrNum -= 1;
        return ptrs[ptrNum];
    }
};

template <class T>
class PtrArray : public PtrArrayImpl {
public:
    T* at(int32_t idx) const { return static_cast<T*>(ptrs[idx]); }
    void pushBack(T* ptr) { PtrArrayImpl::pushBack(ptr); }
    void insert(int32_t idx, T* ptr) { PtrArrayImpl::insert(idx, ptr); }
    T* popBack() { return static_cast<T*>(PtrArrayImpl::popBack()); }
};

}  // namespace sead

#endif
