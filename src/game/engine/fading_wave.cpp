#include "fading_wave.h"

#include <cstring>

#include "../../crt/arm_arith.h"
#include "../globals/globals.h"

namespace albw {

static uint16_t u16_at(const uint8_t* p, uint32_t offset) { uint16_t v; memcpy(&v, p + offset, 2); return v; }
static void put_u16(uint8_t* p, uint32_t offset, uint16_t v) { memcpy(p + offset, &v, 2); }
static float f32_at(const uint8_t* p, uint32_t offset) { float v; memcpy(&v, p + offset, 4); return v; }
static void put_f32(uint8_t* p, uint32_t offset, float v) { memcpy(p + offset, &v, 4); }

bool fading_wave_step(uint8_t* wave, const SinCosTable& table) {   // 0x00394E74
    uint16_t left = u16_at(wave, 0x10);
    if (left == 0) return false;
    uint16_t delay = u16_at(wave, 0x12);
    if (delay != 0) {
        delay = (uint16_t)(delay - 1);
        put_u16(wave, 0x12, delay);
        if (delay != 0) {
            put_f32(wave, 0x14, 0.0f);
            return true;
        }
    }
    left = (uint16_t)(left - 1);
    put_u16(wave, 0x10, left);
    const uint16_t length = u16_at(wave, 0);
    float t = 0.0f;
    if (length != 0) t = (float)left / (float)length;   // vcvt.f32.u32 each, vdiv
    const float speed = f32_at(wave, 8);
    const uint32_t elapsed = (uint32_t)length - left;     // wraps when more frames are left than the length
    const int32_t angle = albw_f32_to_s32((float)(int32_t)(elapsed * g_00709A38) * speed);
    const float* row = table.row[(uint32_t)angle >> 24];
    const float frac = (float)((uint32_t)angle & 0x00FFFFFFu) * albw_f32_from_bits(0x33800000u);   // x 2^-24
    float v;
    if (wave[0xD] != 0)
        v = albw_vfp_mla(row[2], row[3], frac) - 1.0f;   // cosine, less 1
    else
        v = albw_vfp_mla(row[0], row[1], frac);          // sine
    float value = albw_f32_canon(v * t * f32_at(wave, 4));   // the VFP's default NaN, whatever the host makes of a NaN (arm_float.h)
    if (albw_fcmp_lo(speed, 0.0f)) value = -value;        // vcmpe, vneglo: a NaN speed does not negate
    put_f32(wave, 0x14, value);
    return true;
}

void step_two_fading_waves(uint8_t* self, const SinCosTable& table) {   // 0x00351CB0
    for (uint32_t i = 0; i < 2; i++) {
        if (!fading_wave_step(self + 0x14 + 0x18 * i, table))
            self[0x10] = (uint8_t)(self[0x10] & ~albw_lsl(1u, i));   // bic r1, r2, r6, lsl r4
    }
}

}  // namespace albw
