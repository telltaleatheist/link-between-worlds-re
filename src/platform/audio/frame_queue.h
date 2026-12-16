// The sound output's two exact parts, free of SDL so they test without a device:
//  1. the cadence: how many DSP frames the game's sound library is owed after each logic step, from game time;
//  2. the buffer policy: a queue of mixed frames with a target, silence on underrun, whole-frame drops on overflow, and the
//     player's volume and mute applied to the samples that leave it.
// The 3DS's DSP mixes frames of 160 stereo samples at 268,111,856 / 8192 = 32,728.498046875 Hz (docs/platform-replacements.md,
// section 4; albw-native's sdk/snd.md): 4.8887 ms, 204.55 frames a second. docs/audio.md has the reasoning.
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace albw_audio {

constexpr uint32_t kFrameSamples = 160;               // stereo sample pairs in one DSP frame
constexpr uint64_t kDspRateNumerator = 268111856;     // the 3DS system tick rate
constexpr uint64_t kDspRateDivisor = 8192;            // ticks per DSP sample: 32,728.498046875 Hz
constexpr uint32_t kStreamRate = 32728;               // the rate given to SDL (an integer); 0.0015 % slower than the DSP's

// DSP frames owed after `steps` logic steps of 1/60 s: floor(steps * 268,111,856 / (8192 * 160 * 60)). Exact for any step
// count (quotient and remainder, no overflow); the pattern repeats every 4,915,200 steps (22.75 hours) with exactly
// 16,756,991 frames.
uint64_t dsp_frames_total(uint64_t steps);

struct QueueStats {
    uint64_t submitted_frames = 0;      // frames pushed
    uint64_t dropped_frames = 0;        // oldest frames dropped on overflow
    uint64_t underruns = 0;             // times playing ran dry
    uint64_t silent_samples = 0;        // stereo samples of silence played after running dry
    uint64_t priming_samples = 0;       // stereo samples of silence played while filling to the target
    uint64_t played_samples = 0;        // stereo samples taken from the queue
};

class FrameQueue {
public:
    // target and max in stereo samples (a frame is 160). max is raised to hold at least target plus one frame.
    FrameQueue(size_t target_samples, size_t max_samples);

    // Adds one frame (160 stereo pairs, interleaved L R). While the queue could not hold it, the oldest whole frame is
    // dropped and counted. Never blocks.
    void push_frame(const int16_t* lr);

    // Fills `out` with n stereo pairs (2n int16). Waiting for the target: silence (priming). Running dry while playing:
    // what there is, then silence, one underrun counted, and playing waits for the target again. Volume and mute apply to
    // every sample (silence stays silence).
    void pull(int16_t* out, size_t n);

    void set_gain_permille(int g) { gain_ = g < 0 ? 0 : g > 1000 ? 1000 : g; }   // 0..1000 of full amplitude
    void set_mute(bool m) { mute_ = m; }
    int gain_permille() const { return gain_; }
    bool muted() const { return mute_; }
    size_t queued_samples() const { return count_; }
    bool playing() const { return playing_; }
    const QueueStats& stats() const { return stats_; }
    size_t target_samples() const { return target_; }
    size_t max_samples() const { return max_; }

private:
    std::vector<int16_t> ring_;     // 2 * capacity
    size_t cap_, rd_ = 0, count_ = 0, target_, max_;
    size_t head_off_ = 0;           // samples of the oldest frame already pulled
    bool playing_ = false, mute_ = false;
    int gain_ = 1000;
    QueueStats stats_;
};

}  // namespace albw_audio
