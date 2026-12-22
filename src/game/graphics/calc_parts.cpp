// The functions of the render task's calc that have no port (calc_parts.h): each stops at its address.
#include "game/graphics/calc_parts.h"

#include "game/common/not_ported.h"

namespace albw {
namespace display {

CalcParts gCalcParts = {
    [](AssetSingleton*, int32_t) { notPorted(0x00273210); },
    [](LightCtrl*) { notPorted(0x0026F910); },
    [](Object70BB18Entry*) { notPorted(0x001B74C0); },
    [](LightCtrl*, LightBuffers&, uint16_t, uint16_t, const float*, const float*) -> bool { notPorted(0x0026FB60); },
    [](LightList*, int32_t, uint32_t, LightBuffers&, const float*, const float*, const float*, int32_t) { notPorted(0x00270D04); },
    [](ModelInstance*, uint32_t) -> bool { notPorted(0x004CEF4C); },
    [](ModelInstance*, const float*, const float*, int32_t) { notPorted(0x004D033C); },
    [](Holder2330F8*, ModelInstance*, int32_t) { notPorted(0x002330A4); },
    [](Holder2330F8*, ModelInstance*, int32_t) { notPorted(0x002331F0); },
    [](Holder2330F8*, ModelInstance*, int32_t) { notPorted(0x002333F4); },
    [](Holder2330F8*, ModelInstance*, int32_t) { notPorted(0x00233450); },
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

}  // namespace display
}  // namespace albw
