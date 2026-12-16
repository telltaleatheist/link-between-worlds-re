// DSP-ADPCM, the one compressed format the 3DS DSP plays. The rule is the game's own CPU-side decoder, USA 003DD64C
// (code.bin, read in the disassembly), which the DSP's firmware matches: docs/audio.md, "ADPCM".
#pragma once
#include <cstdint>

namespace albw_audio {
namespace mixer {

constexpr int kAdpcmFrameBytes = 8;       // 1 header byte + 7 bytes of 14 nibbles
constexpr int kAdpcmFrameSamples = 14;

// The state a wave buffer's AdpcmContext carries (USA 003DD64C reads and writes it as u16 header, s16 y1, s16 y2).
struct AdpcmContext {
    uint16_t pred_scale = 0;   // header byte of the frame the context was taken at
    int16_t y1 = 0;            // the last decoded sample
    int16_t y2 = 0;            // the one before it
};

// One sample. `coefs` is the voice's 16 coefficients (8 pairs); `header` the frame's first byte (predictor << 4 | scale);
// `nibble` the 4-bit code, 0..15 as stored.
//   s = ((signed_nibble << (11 + scale)) + 0x400 + c[2p] * y1 + c[2p+1] * y2) >> 11, clamped to 16 bits,
// the sum in 32 bits with wraparound, as the original's smulbb/smlabb do (003DD6F0..003DD708).
// FIX (A): the original indexes the pairs with the whole high nibble (0..15), reading past the 16 coefficients for 8..15; the
// predictor is masked to 0..7, as the DSP does (Azahar's decoder masks it the same way).
int16_t adpcm_sample(const int16_t* coefs, uint8_t header, unsigned nibble, int16_t y1, int16_t y2);

}  // namespace mixer
}  // namespace albw_audio
