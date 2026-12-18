// sead's float math (mathf.h), decompiled by hand.
#include "game/sead/mathf.h"

#include "crt/arm_float.h"
#include "game/common/game_tables.h"
#include "game/common/not_ported.h"

namespace sead {

// 0x004905E0
uint32_t atanIdx(float t) {
    const float f = t * 128.0f;
    const int32_t i = albw_f32_to_s32(f);
    // FIX (A): the original indexes the table unchecked. With t from 0 to 1, as every caller gives, i is 0 to 128 (NaN
    // gives 0); past it the 3DS reads what follows the table, and ours stops (docs/fixes.md).
    if (i < 0 || i > 128)
        albw::originalFaults(0x004905F8, "an index past sead's atan table");
    const albw::AtanRow& row = albw::gameTables().atan[i];
    const float frac = f - static_cast<float>(i);
    return albw_f32_to_u32(row.slope * frac) + row.base;
}

}  // namespace sead
