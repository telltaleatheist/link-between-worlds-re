#include "game/sead/ptr_array.h"

#include <cstddef>
#include <cstring>

#include "crt/arm_int.h"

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

}  // namespace sead
