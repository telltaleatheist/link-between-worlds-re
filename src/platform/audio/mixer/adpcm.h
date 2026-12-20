// SPDX-License-Identifier: MIT
// DSP-ADPCM, the 3DS's 4-bit sound format: frames of 8 bytes, a header byte (low nibble the scale, high nibble the
// predictor, which picks one of eight coefficient pairs) and 14 four-bit codes, high nibble first.
#pragma once
#include <cstdint>

namespace albw_audio {
namespace mixer {

constexpr int kAdpcmFrameBytes = 8;
constexpr int kAdpcmFrameSamples = 14;

// One sample, as the game's own decoder makes it (USA 003DD64C, 003DD6E8..003DD72C):
// ((code << (11 + scale)) + 0x400 + c[2p] y1 + c[2p+1] y2) >> 11, the sum wrapping in 32 bits, then held to 16 bits.
// `code` is the four-bit code as stored (8 to 15 are -8 to -1). The predictor is masked to 0..7, so a bad header cannot
// read past the 16 coefficients (FIX (A), docs/fixes.md).
int16_t adpcm_sample(const int16_t coefs[16], uint8_t header, int code, int y1, int y2);

}  // namespace mixer
}  // namespace albw_audio
