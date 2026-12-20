// SPDX-License-Identifier: MIT
// The sound device: the mixer's frames played through an SDL3 audio stream (docs/audio.md). The game thread submits
// frames at game-time cadence and never waits; the device thread takes them from a FrameQueue (frame_queue.h), which
// holds the buffer policy, the volume and the mute.
#pragma once
#include <SDL3/SDL.h>

#include <atomic>
#include <cstdint>
#include <mutex>
#include <vector>

#include "audio_config.h"
#include "frame_queue.h"

namespace albw_audio {

class AudioOutput {
public:
    AudioOutput();
    explicit AudioOutput(const AudioConfig& config);
    ~AudioOutput();
    AudioOutput(const AudioOutput&) = delete;
    AudioOutput& operator=(const AudioOutput&) = delete;

    // Opens the default playback device at kStreamRate, 16-bit stereo (SDL converts to the device's own format). Needs
    // SDL's audio subsystem. False when there is no device: submitted frames are then counted as discarded.
    bool open();
    void close();
    bool is_open() const { return stream_ != nullptr; }

    // [audio]'s volume and mute, and the queue's target and ceiling (a new queue when those change).
    void apply_config(const AudioConfig& config);
    void set_volume_percent(int percent);   // held to 0..100
    int volume_permille() const;
    void set_mute(bool mute);
    bool muted() const;

    // One mixed frame (kFrameSamples stereo pairs, interleaved L R). Never waits for the device.
    void submit_frame(const int16_t* lr);
    // Frames submitted while no device was open.
    uint64_t discarded_frames() const { return discarded_; }

    // The DSP frames the sound library is owed after one more logic step of 1/60 s (3 or 4; dsp_frames_total).
    int frames_owed_this_step();
    uint64_t steps() const { return steps_; }

    QueueStats stats() const;
    size_t queued_samples() const;

    // Whether the device thread flushed denormals in its last callback: 0 or 1, -1 before the first. The device thread
    // keeps the host's default float mode (docs/arm-arithmetic.md); the tests read this to check it.
    int device_thread_flushes() const { return device_flushes_.load(); }

private:
    static void SDLCALL on_device(void* user, SDL_AudioStream* stream, int additional, int total);
    static FrameQueue make_queue(const AudioConfig& config);

    mutable std::mutex lock_;   // guards queue_; the device thread holds it only to copy one request's samples
    FrameQueue queue_;
    AudioConfig config_;
    SDL_AudioStream* stream_ = nullptr;
    uint64_t steps_ = 0, discarded_ = 0;
    std::vector<int16_t> scratch_;   // the device thread's copy
    std::atomic<int> device_flushes_{-1};
};

}  // namespace albw_audio
