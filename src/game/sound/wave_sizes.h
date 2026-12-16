// The wave data sizes the sound library works out from a sample count and a format (0 = 8-bit PCM, 1 = 16-bit PCM, 3 = DSP ADPCM,
// 14 samples to an 8-byte frame). Each starts from its address (USA build). Any other format gives 0.
#ifndef ALBW_GAME_SOUND_WAVE_SIZES_H
#define ALBW_GAME_SOUND_WAVE_SIZES_H

#include <cstdint>

namespace albw {

// 0x00413B34: the bytes a wave of `samples` samples takes: the count, twice the count, or for ADPCM 8 per whole frame of 14, then for
// a part frame half its samples (rounded up) plus one, then one more byte.
uint32_t wave_bytes_for_samples(uint32_t samples, uint32_t format);

// 0x00413F10: the ADPCM count as the original's second helper forms it: 16 per whole frame, plus the remainder and 2 when there is
// one, all halved. The PCM formats are as above.
uint32_t wave_frame_bytes_for_samples(uint32_t samples, uint32_t format);

}  // namespace albw

#endif
