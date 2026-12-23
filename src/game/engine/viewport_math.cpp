#include "viewport_math.h"

#include <cstring>

#include "../../platform/gfx/record/draw_record.h"

namespace albw {

uint32_t viewport_f24(uint32_t b) {      // 0x00563A7C to 0x00563AB0
    uint32_t r = 0;
    int32_t e = 0;
    if ((b & 0x7FFFFFFFu) != 0) {
        e = (int32_t)((b << 1) >> 24) - 0x40;
        if (e < 0) return (b >> 31) << 23;
    }
    r = ((b << 9) >> 16) | ((uint32_t)e << 16) | ((b >> 31) << 23);
    return r;
}

uint32_t viewport_f31(uint32_t b) {      // 0x00563AC8 to 0x00563B08
    uint32_t e = 0;
    const uint32_t mant = (b << 9) >> 9;
    if ((b & 0x7FFFFFFFu) != 0) {
        const int32_t x = (int32_t)((b << 1) >> 24) - 0x40;
        if (x < 0) return (b >> 31) << 30;
        e = (uint32_t)x;
    }
    return mant | (e << 23) | ((b >> 31) << 30);
}

static uint32_t bits_of(float f) { uint32_t u; memcpy(&u, &f, 4); return u; }

void viewport_commands(const uint8_t* rect, uint32_t out[10]) {
    uint32_t x, y, w, h;
    memcpy(&x, rect, 4); memcpy(&y, rect + 4, 4); memcpy(&w, rect + 8, 4); memcpy(&h, rect + 12, 4);
    const float half_w = (float)w * 0.5f, half_h = (float)h * 0.5f;
    const float inv_w = 2.0f / (float)w, inv_h = 2.0f / (float)h;
    out[0] = viewport_f24(bits_of(half_w));
    out[1] = 0x00070041;
    out[2] = viewport_f31(bits_of(inv_w)) << 1;
    out[3] = 0x000F0042;
    out[4] = viewport_f24(bits_of(half_h));
    out[5] = 0x00070043;
    out[6] = viewport_f31(bits_of(inv_h)) << 1;
    out[7] = 0x000F0044;
    out[8] = x | (y << 16);
    out[9] = 0x000F0068;
    // As the GPU gets them: a place left of the screen puts its sign over how high it is.
    albw_gfx::record::tell(albw_gfx::record::Viewport{float(int16_t(out[8])), float(int16_t(out[8] >> 16)), float(w), float(h)});
}

}  // namespace albw
