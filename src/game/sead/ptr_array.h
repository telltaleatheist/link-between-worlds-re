// sead::PtrArray: a fixed-capacity array of pointers. The capacity is the original's count.
#ifndef ALBW_GAME_SEAD_PTR_ARRAY_H
#define ALBW_GAME_SEAD_PTR_ARRAY_H

#include <cstdint>

namespace sead {

class PtrArrayImpl {
public:
    int32_t ptrNum;      // +0x00
    int32_t ptrNumMax;   // +0x04
    void** ptrs;         // +0x08

    int32_t size() const { return ptrNum; }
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
