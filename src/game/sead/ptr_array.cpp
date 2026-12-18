#include "game/sead/ptr_array.h"

#include <cstddef>
#include <cstring>

#include "crt/arm_int.h"
#include "game/sead/heap.h"

namespace sead {

// 0x0048C378 sead::PtrArrayImpl::insert
void PtrArrayImpl::insert(int32_t idx, void* ptr) {
    if (idx < 0)
        return;
    if (ptrNumMax < albw_s32_add(ptrNum, 1) || ptrNum < idx)
        return;
    if (ptrNum > idx)
        std::memmove(ptrs + idx + 1, ptrs + idx, static_cast<std::size_t>(ptrNum - idx) * sizeof(void*));
    ptrs[idx] = ptr;
    ptrNum = albw_s32_add(ptrNum, 1);
}

// 0x0048C320 sead::PtrArrayImpl::erase
void PtrArrayImpl::erase(int32_t idx, int32_t num) {
    if (idx < 0 || num < 0)
        return;
    const int32_t end = idx + num;
    if (ptrNum < end)
        return;
    if (ptrNum > end)
        std::memmove(ptrs + idx, ptrs + end, static_cast<std::size_t>(ptrNum - end) * sizeof(void*));
    ptrNum -= num;
}

// 0x0010B3EC sead::PtrArrayImpl::setBuffer
void PtrArrayImpl::setBuffer(int32_t max, void** buffer) {
    if (max <= 0 || !buffer)
        return;
    ptrNum = 0;
    ptrNumMax = max;
    ptrs = buffer;
}

// 0x0010B380 sead::PtrArrayImpl::allocBuffer: the buffer charged at 4 bytes a pointer, as on the 3DS
void PtrArrayImpl::allocBuffer(int32_t max, Heap* heap, int32_t alignment) {
    if (max <= 0)
        return;
    void* buffer = allocFromHeap(uint32_t(max) * 4, heap, alignment, std::size_t(max) * sizeof(void*));
    if (!buffer)
        return;
    ptrs = static_cast<void**>(buffer);
    ptrNum = 0;
    ptrNumMax = max;
}

}  // namespace sead
