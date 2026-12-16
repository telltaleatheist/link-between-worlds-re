// The DSP's two aux-bus effects, the only ones the game builds: a delay and a reverb (docs/audio.md, "Effects"). They run in the
// DSP's firmware on the 3DS, so they are reimplemented here: the parameters and their DSP-side encoding are the game's own
// (USA 003DB9EC and 003DBF3C turn the SDK's float parameters into the integers the DSP gets); the filter structure is an
// approximation of the firmware, which is not in code.bin. Input and output are the bus's four channels (front L, front R,
// rear L, rear R) of 32-bit samples with 16-bit magnitude, processed in place; the output is the wet signal only.
#pragma once
#include <cstdint>
#include <memory>

namespace albw_audio {
namespace mixer {

// nn::snd::FxDelay::Parameter (the block USA 003DB9EC reads): delay time in ms, feedback and damping in 0..1, surround.
struct DelayParams {
    uint32_t delay_ms = 160;
    float feedback = 0.4f, damping = 0.0f;
    bool surround = false;     // true: all four channels delay; false: front L and R only
};

// nn::snd::FxReverb::Parameter (the block USA 003DBF3C reads).
struct ReverbParams {
    uint32_t early_ms = 0, fused_ms = 1, predelay_ms = 0;
    float coloration = 0.0f, damping = 0.0f;
    uint32_t filter_size[3] = {0, 0, 0};   // comb lengths in samples; zeros take the SDK's default {0xBE0, 0xE60, 0x820}
    float early_gain = 0.0f, fused_gain = 0.0f;
    bool high_pass = false;
};

constexpr uint32_t kDefaultFilterSize[3] = {0xBE0, 0xE60, 0x820};   // data at USA 00716150, read by 003DC06C

// The SDK's own checks: floats in 0..1 (the unit_range checks in 003DB9EC / 003DBF3C), a filter size without a zero.
bool valid(const DelayParams& p);
bool valid(const ReverbParams& p);

// Milliseconds to DSP frames of 160 samples, as the DSP commands carry them: ((ms * 1000) * 0xD6853CC1 >> 32) >> 12, at least
// 1 (003DBA58..003DBA74, 003DBFF8..003DC04C). 0xD6853CC1 / 2^32 / 4096 is 1 / 4.8887 ms rounded down.
uint32_t delay_frames(uint32_t ms);

// A comb filter's feedback for a decay time: trunc(10^(-3 N / T60) * 128), N = frames * 160 samples and T60 = fused_ms * 0.001 *
// 32728 samples, in float as the SDK computes it (003DC0A4..003DC0E4).
int32_t comb_coefficient(uint32_t fused_ms, uint32_t comb_frames);

class Effect {
public:
    virtual ~Effect() {}
    virtual void process(int32_t* ch[4], int n) = 0;
};

// Null when the parameters are not valid.
std::unique_ptr<Effect> make_delay(const DelayParams& p);
std::unique_ptr<Effect> make_reverb(const ReverbParams& p);

}  // namespace mixer
}  // namespace albw_audio
