// SPDX-License-Identifier: MIT
#include "adpcm.h"

namespace albw_audio {
namespace mixer {

int16_t adpcm_sample(const int16_t coefs[16], uint8_t header, int code, int y1, int y2) {
    const int scale = header & 0xF;
    const int pair = (header >> 4) & 7;
    const int32_t signed_code = (code & 0xF) >= 8 ? (code & 0xF) - 16 : (code & 0xF);
    // In unsigned arithmetic so the sum wraps as the ARM's adds do.
    uint32_t sum = (uint32_t)signed_code << (11 + scale);
    sum += 0x400u;
    sum += (uint32_t)((int32_t)coefs[2 * pair] * y1);
    sum += (uint32_t)((int32_t)coefs[2 * pair + 1] * y2);
    const int32_t v = (int32_t)sum >> 11;
    return (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
}

}  // namespace mixer
}  // namespace albw_audio
