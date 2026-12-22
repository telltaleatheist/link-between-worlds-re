// The lights' step of the game's frame (object_0070bb18.h), decompiled by hand (docs/render-task.md, "The lights'
// step").
#include "crt/arm_arith.h"
#include "game/app/engine_singleton.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070bb18.h"
#include "game/common/world_objects.h"
#include "game/graphics/asset_singleton.h"
#include "game/graphics/calc_parts.h"
#include "game/graphics/light_ctrl.h"
#include "game/graphics/render_singleton.h"
#include "platform/ctr/le_bytes.h"

namespace albw {

using albw_ctr::putLe32;

// 0x00522E00. FIX (A): with no lights they are read through null (docs/fixes.md).
uint32_t Object70BB18::colorSetNumber(const Object70BB18* lights) {
    if (!lights)
        originalFaults(0x00522E00, "no lights: their number read through null");
    return lights->mF74 && lights->mF74->m08 ? lights->mF74->m08->m04 : 0;
}

namespace {

constexpr int32_t kRows = 0x33;
constexpr uint32_t kLightBytes = 0x278;

// A color of four floats as the GPU takes it, red in the low byte.
uint32_t packed(const float c[4]) {
    uint32_t word = 0;
    for (int i = 0; i < 4; ++i)
        word |= uint32_t(albw_f32_to_u8(c[i] * 255.0f)) << (8 * i);
    return word;
}

}  // namespace

// 0x0016AAAC. FIX (A): with no singleton, engine singleton, light or color set's list the original reads or writes
// through null (docs/fixes.md).
void Object70BB18::calc(Object70BB18* self, const float left[12], const float right[12]) {
    if (!self)
        originalFaults(0x0016AAD0, "no light singleton: its +0xFA6 written through null");
    self->step(left, right);
}

void Object70BB18::step(const float left[12], const float right[12]) {
    mFA6 = 0;
    EngineSingleton* const engine = EngineSingleton::sInstance;
    if (mFA8 || mFA7 || !mF74) {
        mFAB = 0;
        return;
    }
    if (!engine)
        originalFaults(0x0016AB04, "no engine singleton: its +0x28 read through null");
    if (!engine->m28) {
        mFAB = 0;
        return;
    }
    const display::CalcParts& parts = display::gCalcParts;
    parts.environments(display::AssetSingleton::sInstance, 1);   // 0x00273210
    for (LightColorSet& c : colors284)
        c.m15 = 1;
    if (!engine->m22) {
        for (display::LightCtrl* const light : lights) {
            parts.stepLight(light);   // 0x0026F910
            if (!light)
                originalFaults(0x0016ABA0, "a light never made: its +0x71 read through null");
            if (light->m71)
                mFA6 = 1;
        }
        for (int32_t i = 0; i < m90; ++i)
            parts.stepLightEntry(m98[i]);   // 0x001B74C0
    }
    for (int32_t i = 0; i < kRows; ++i) {
        LightColorSet& c = colors284[i];
        display::clearLightTableRow(buffers, uint32_t(i));
        if (!c.m00 || !c.m15)
            continue;
        uint8_t* const light = buffers.lights + kLightBytes * uint32_t(i);
        putLe32(light + 0x234, c.m14 ? packed(c.colors[0]) : 0xFF000000u);
        if ((c.m00->flags & 2) || c.m16 || mFA4)
            light[0] |= 1;
        putLe32(light + 0x168, 0);
        putLe32(light + 0x16C, 0);
        uint32_t place = 0;
        if (c.m17)
            for (display::LightCtrl* const k : lights)
                if (parts.addLight(k, buffers, uint16_t(i), uint16_t(place), left, right))   // 0x0026FB60
                    ++place;
        const float center[3] = {c.m08, c.m0C, c.m10};
        parts.addLights(c.m00, i, place, buffers, center, left, right, int8_t(c.m14));   // 0x00270D04
        c.m15 = 0;
        c.m16 = 0;
    }
    display::writeLightTableCommands(buffers);   // 0x003FA6B0
    mFA9 = 0;
    mFAA = 0;
    mFAB = 1;
    mF78 = 0;
    // How much the first light of the set in use looks along the camera, but for three of Link's states.
    const Object0070FB60* const link = Object0070FB60::sInstance;
    if (!link || link->part28Not1() || link->part14Is67() || link->part14Is68To6A())
        return;
    const float* const view = display::RenderSingleton::sInstance->stereoSets[0]->usedCamera().view;   // 0x0051E6AC
    const uint32_t number = colorSetNumber(this);
    const display::LightList* const list = colors284[number < uint32_t(kRows) ? number : 0].m00;
    if (!list)
        originalFaults(0x0016AEC8, "a color set with no lights: their count read through null");
    const display::LightInstance* const first = list->at(0);
    if (!first)
        originalFaults(0x0016AEDC, "a color set's list with no light: its direction read through null");
    float along = view[2] * first->floatAt(0x40);
    along = albw_vfp_mla(along, view[6], first->floatAt(0x44));
    along = albw_vfp_mla(along, view[10], first->floatAt(0x48));
    mF88 = along;
}

}  // namespace albw
