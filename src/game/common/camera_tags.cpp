// The actors that move what the camera looks at (camera_tags.h), decompiled by hand.
#include "game/common/camera_tags.h"

#include "game/collision/shape.h"
#include "game/common/not_ported.h"
#include "game/common/play_camera.h"
#include "game/common/stage_lookups.h"

namespace albw {

// 0x0054729C
int32_t TagCameraOffset::roomIndex() const {
    return record.arg3 ? int16_t(roomAt(Object0070C8E0::sInstance, m3D0)) : -1;
}

// 0x00547D48. A NaN is in no box.
bool AreaCameraOffset::offsetAt(float out[3], const float at[3]) const {
    if (!at)   // FIX (A): docs/fixes.md
        originalFaults(0x00547D4C, "Link with no place, for a camera area");
    if (!shape)   // FIX (A): docs/fixes.md
        originalFaults(0x00547D58, "a camera area with no box");
    for (int i = 0; i < 3; ++i)
        if (!(shape->boxMin[i] <= at[i] && at[i] <= shape->boxMax[i]))
            return false;
    for (int i = 0; i < 3; ++i)
        out[i] = offset[i];
    return true;
}

// 0x00589050
bool PlayCamera::areaOffset(float out[3], const float at[3]) const {
    for (uint32_t number : mC0) {
        if (number == 0)
            break;
        const auto* const area = dynamic_cast<AreaCameraOffset*>(Object00706E20::find(Object00706E20::sInstance, number));
        if (area && area->offsetAt(out, at))
            return true;
    }
    out[0] = out[1] = out[2] = 0.0f;
    return false;
}

}  // namespace albw
