// Sound out of the speakers: the DSP's mixed frames played through an SDL3 audio stream on the default device, and the
// cadence the game's sound library counts in game time. Not called by the game yet. docs/audio.md has the policy and why.
//
//     albw_audio::AudioOutput out(config);
//     out.open();                                  // after SDL_Init(SDL_INIT_AUDIO); false: no device, the rest still works
//     // once per logic step (the clock's hook):
//     for (int i = out.frames_owed_this_step(); i > 0; i--) { mix one frame; out.submit_frame(lr); }
#pragma once
#include <atomic>
#include <memory>
#include <mutex>
#include <string>

#include "audio_config.h"
#include "frame_queue.h"

struct SDL_AudioStream;

namespace albw_audio {

class AudioOutput {
public:
    explicit AudioOutput(const AudioConfig& config = AudioConfig());
    ~AudioOutput();

    // Opens the default playback device with one stream (16-bit stereo at 32,728 Hz; SDL converts to the device's rate) and
    // starts it. Returns false with error() set when there is no device; submit_frame then discards frames.
    bool open();
    void close();
    bool is_open() const { return stream_ != nullptr; }
    const std::string& error() const { return error_; }

    // How many DSP frames the game's sound library is owed for this logic step: call once per step. Counted from the number
    // of steps taken, so a stall, a fast screen or the device's clock change nothing about it.
    int frames_owed_this_step();
    uint64_t steps() const { return steps_; }

    // Takes one mixed frame: 160 stereo samples, interleaved left and right. Never waits for the device: it takes a lock the
    // device thread holds only for a short copy, drops the oldest sound when the queue is past its ceiling, and with no
    // device only counts the frame.
    void submit_frame(const int16_t* lr);

    void set_volume_percent(int percent);
    void set_mute(bool mute);
    void apply_config(const AudioConfig& c) { set_volume_percent(c.volume); set_mute(c.mute); }

    int volume_permille() const;
    bool muted() const;
    QueueStats stats() const;
    uint64_t discarded_frames() const { return discarded_.load(); }   // submitted with no device open
    // Whether the device thread flushed denormals in its last callback: 0 or 1, -1 before the first (the tests' check that
    // it keeps the host's default float mode).
    int device_thread_flushes() const { return device_flushes_.load(); }
    size_t queued_samples() const;

    // Used by the device callback.
    void fill_from_device(int additional_bytes, SDL_AudioStream* stream);

private:
    AudioConfig config_;
    mutable std::mutex lock_;
    std::unique_ptr<FrameQueue> queue_;
    SDL_AudioStream* stream_ = nullptr;
    std::string error_;
    uint64_t steps_ = 0, owed_before_ = 0;
    std::atomic<uint64_t> discarded_{0};
    std::atomic<int> device_flushes_{-1};
};

}  // namespace albw_audio
