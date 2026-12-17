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
    void insert(int32_t idx, void* ptr);    // 0x0048C378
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
    void insert(int32_t idx, T* ptr) { PtrArrayImpl::insert(idx, ptr); }
    T* popBack() { return static_cast<T*>(PtrArrayImpl::popBack()); }
};

}  // namespace sead

#endif
