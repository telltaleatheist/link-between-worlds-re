#include "wave_sizes.h"

namespace albw {

// both functions take q = floor((samples + 1) x 0x49249249 / 2^32) >> 2, which is (samples + 1) / 14, and rem = samples - 14 q
static void adpcm_split(uint32_t samples, uint32_t* q, uint32_t* rem, uint32_t* hi_product) {
    const uint64_t p = (uint64_t)0x49249249u + (uint64_t)samples * 0x49249249u;   // two umlal into 0x49249249: the high word is the same in both
    const uint32_t hi = (uint32_t)(p >> 32);
    *hi_product = hi;
    *q = hi >> 2;
    *rem = samples + ((*q - (*q << 3)) << 1);   // samples - 14 q, with the original's shifts (q - 8 q, doubled)
}

uint32_t wave_bytes_for_samples(uint32_t samples, uint32_t format) {   // 0x00413B34
    if (format == 0) return samples;
    if (format == 1) return samples << 1;
    if (format != 3) return 0;
    uint32_t q, rem, hi;
    adpcm_split(samples, &q, &rem, &hi);
    const uint32_t bytes = q << 3;
    if (rem == 0) return bytes;
    return bytes + (((rem + 1u) >> 1) + 1u);
}

uint32_t wave_frame_bytes_for_samples(uint32_t samples, uint32_t format) {   // 0x00413F10
    if (format == 0) return samples;
    if (format == 1) return samples << 1;
    if (format != 3) return 0;
    uint32_t q, rem, hi;
    adpcm_split(samples, &q, &rem, &hi);
    uint32_t v = q << 4;
    if (rem != 0) v += rem + 2u;
    return v >> 1;
}

}  // namespace albw
