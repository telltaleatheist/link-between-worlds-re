#include "game/sead/ptr_array.h"

#include <cstddef>
#include <cstring>
#include <utility>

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

// 0x0048C22C sead::PtrArrayImpl::freeBuffer
void PtrArrayImpl::freeBuffer() {
    if (!ptrs)
        return;
    freeBlock(ptrs);   // 0x0058FA08
    ptrs = nullptr;
    ptrNum = 0;
    ptrNumMax = 0;
}

void PtrArrayImpl::shakerSort(int32_t (*compare)(const void* a, const void* b)) {
    void** const a = ptrs;
    if (ptrNum <= 1)
        return;
    int32_t lo = 0;
    int32_t hi = ptrNum - 1;
    for (;;) {
        int32_t last = lo;
        for (int32_t i = lo; i < hi; ++i)
            if (compare(a[i], a[i + 1]) > 0) {
                std::swap(a[i], a[i + 1]);
                last = i;
            }
        hi = last;
        if (lo == hi)
            return;
        for (int32_t i = hi; i > lo; --i)
            if (compare(a[i], a[i - 1]) < 0) {
                std::swap(a[i], a[i - 1]);
                last = i;
            }
        if (last == hi)
            return;
        lo = last;
    }
}

namespace {

// `held` let down from the place `at` (counted from 1) of the heap's first `n`: past every child it goes before.
void siftDown(void** heap, int32_t n, int32_t at, void* held, int32_t (*compare)(const void* a, const void* b)) {
    for (int32_t child = at * 2; child <= n; child = at * 2) {
        if (child < n && compare(heap[child - 1], heap[child]) < 0)
            ++child;
        if (compare(held, heap[child - 1]) >= 0)
            break;
        heap[at - 1] = heap[child - 1];
        at = child;
    }
    heap[at - 1] = held;
}

}  // namespace

void PtrArrayImpl::heapSort(int32_t (*compare)(const void* a, const void* b)) {
    int32_t n = ptrNum;
    for (int32_t i = n / 2; i >= 1; --i)
        siftDown(ptrs, n, i, ptrs[i - 1], compare);
    while (n > 1) {
        void* const held = ptrs[n - 1];
        ptrs[n - 1] = ptrs[0];
        --n;
        siftDown(ptrs, n, 1, held, compare);
    }
}

}  // namespace sead
