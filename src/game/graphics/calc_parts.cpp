// The functions of the render task's calc that have no port (calc_parts.h): each stops at its address.
#include "game/graphics/calc_parts.h"

#include <initializer_list>

#include "crt/arm_arith.h"
#include "game/common/not_ported.h"

namespace albw {
namespace display {

CalcParts gCalcParts = {
    [](Object70BB18*, int32_t, float) { notPorted(0x0016B5B8); },
    [](AssetSingleton*) { notPorted(0x0027355C); },
    [](AssetSingleton*) { notPorted(0x00271AB8); },
    [](AssetSingleton*) { notPorted(0x00271D94); },
    [](AssetSingleton*) { notPorted(0x00272C20); },
    [](ModelInstance*) { notPorted(0x004CEAF0); },
    [](Entry50450C*) { notPorted(0x00504804); },
    [](EnvironmentSource*, LightBuffers*, uint32_t, const float*) { notPorted(0x00564B90); },
    [](ModelAnimator*) { notPorted(0x00169A80); },
    [](ModelAnimator*, ModelInstance*, int32_t) { notPorted(0x00168E9C); },
};

float fadeShare(uint32_t count, uint32_t frames, float step) {
    if (frames == 0 || count == 0)
        return 0.0f;
    if (frames <= count)
        return 1.0f;
    const float left = 1.0f - (float(count) * step - step);
    const float share = step / left;
    return share > 1.0f ? 1.0f : share;   // a NaN is kept
}

void mixColors(float out[4], const float a[4], const float b[4], float share) {
    if (albw_fcmp_lo(share, 0.0f))
        share = 0.0f;
    else if (albw_fcmp_gt(share, 1.0f))
        share = 1.0f;
    for (int i : {3, 0, 1, 2})
        out[i] = albw_vfp_mla(a[i], b[i] - a[i], share);
}

}  // namespace display
}  // namespace albw
