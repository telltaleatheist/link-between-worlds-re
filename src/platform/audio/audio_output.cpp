// SPDX-License-Identifier: MIT
#include "audio_output.h"

#include <algorithm>

#include "../system/float_mode.h"

namespace albw_audio {

FrameQueue AudioOutput::make_queue(const AudioConfig& c) {
    const size_t target = (size_t)std::max(0, c.target_ms) * kStreamRate / 1000;
    const size_t max = (size_t)std::max(0, c.max_ms) * kStreamRate / 1000;
    return FrameQueue(target, max);
}

AudioOutput::AudioOutput() : AudioOutput(AudioConfig()) {}

AudioOutput::AudioOutput(const AudioConfig& config) : queue_(make_queue(config)), config_(config) {
    apply_config(config);
}

AudioOutput::~AudioOutput() { close(); }

bool AudioOutput::open() {
    if (stream_) return true;
    SDL_AudioSpec spec;
    spec.format = SDL_AUDIO_S16;
    spec.channels = 2;
    spec.freq = (int)kStreamRate;
    stream_ = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, &AudioOutput::on_device, this);
    if (!stream_) return false;
    SDL_ResumeAudioStreamDevice(stream_);
    return true;
}

void AudioOutput::close() {
    if (!stream_) return;
    SDL_DestroyAudioStream(stream_);   // stops the device thread's calls before it returns
    stream_ = nullptr;
}

void AudioOutput::apply_config(const AudioConfig& c) {
    std::lock_guard<std::mutex> g(lock_);
    if (c.target_ms != config_.target_ms || c.max_ms != config_.max_ms) queue_ = make_queue(c);
    config_ = c;
    queue_.set_gain_permille(std::max(0, std::min(100, c.volume)) * 10);
    queue_.set_mute(c.mute);
}

void AudioOutput::set_volume_percent(int percent) {
    std::lock_guard<std::mutex> g(lock_);
    queue_.set_gain_permille(std::max(0, std::min(100, percent)) * 10);
}

int AudioOutput::volume_permille() const {
    std::lock_guard<std::mutex> g(lock_);
    return queue_.gain_permille();
}

void AudioOutput::set_mute(bool mute) {
    std::lock_guard<std::mutex> g(lock_);
    queue_.set_mute(mute);
}

bool AudioOutput::muted() const {
    std::lock_guard<std::mutex> g(lock_);
    return queue_.muted();
}

void AudioOutput::submit_frame(const int16_t* lr) {
    if (!stream_) {
        discarded_++;
        return;
    }
    std::lock_guard<std::mutex> g(lock_);
    queue_.push_frame(lr);
}

int AudioOutput::frames_owed_this_step() {
    steps_++;
    return (int)(dsp_frames_total(steps_) - dsp_frames_total(steps_ - 1));
}

QueueStats AudioOutput::stats() const {
    std::lock_guard<std::mutex> g(lock_);
    return queue_.stats();
}

size_t AudioOutput::queued_samples() const {
    std::lock_guard<std::mutex> g(lock_);
    return queue_.queued_samples();
}

void SDLCALL AudioOutput::on_device(void* user, SDL_AudioStream* stream, int additional, int) {
    AudioOutput* self = static_cast<AudioOutput*>(user);
    albw::enter_platform_float_mode();   // a Linux device thread may have inherited the game thread's mode
    self->device_flushes_.store(albw::float_mode_flushes() ? 1 : 0);
    const size_t pairs = additional > 0 ? (size_t)additional / (2 * sizeof(int16_t)) : 0;
    if (!pairs) return;
    self->scratch_.resize(2 * pairs);
    {
        std::lock_guard<std::mutex> g(self->lock_);
        self->queue_.pull(self->scratch_.data(), pairs);
    }
    SDL_PutAudioStreamData(stream, self->scratch_.data(), (int)(2 * pairs * sizeof(int16_t)));
}

}  // namespace albw_audio
