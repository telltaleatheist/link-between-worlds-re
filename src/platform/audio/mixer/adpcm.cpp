#include "adpcm.h"

namespace albw_audio {
namespace mixer {

int16_t adpcm_sample(const int16_t* coefs, uint8_t header, unsigned nibble, int16_t y1, int16_t y2) {
    const int scale = header & 0xF;
    const int pred = (header >> 4) & 7;                                    // FIX (A): see adpcm.h
    const int32_t code = (int32_t)(nibble & 0xF) - ((nibble & 8) ? 16 : 0);  // sign-extended
    uint32_t sum = (uint32_t)code * (1u << (11 + scale)) + 0x400u;           // 003DD6FC..003DD700
    sum += (uint32_t)((int32_t)coefs[pred * 2] * y1);                        // 003DD6F0
    sum += (uint32_t)((int32_t)coefs[pred * 2 + 1] * y2);                    // 003DD6F8
    int32_t s = (int32_t)sum >> 11;                                          // 003DD708
    if (s < -32768) s = -32768;
    if (s > 32767) s = 32767;
    return (int16_t)s;
}

}  // namespace mixer
}  // namespace albw_audio
