#include "audio_output.h"

#include <SDL3/SDL.h>

#include "../system/float_mode.h"

namespace albw_audio {

static size_t ms_to_samples(int ms) { return (size_t)((uint64_t)ms * kStreamRate / 1000); }

AudioOutput::AudioOutput(const AudioConfig& config) : config_(config) {
    queue_.reset(new FrameQueue(ms_to_samples(config.target_ms), ms_to_samples(config.max_ms)));
    apply_config(config);
}

AudioOutput::~AudioOutput() { close(); }

static void SDLCALL device_callback(void* user, SDL_AudioStream* stream, int additional, int /*total*/) {
    static_cast<AudioOutput*>(user)->fill_from_device(additional, stream);
}

bool AudioOutput::open() {
    close();
    SDL_AudioSpec spec;
    SDL_zero(spec);
    spec.format = SDL_AUDIO_S16;
    spec.channels = 2;
    spec.freq = (int)kStreamRate;
    SDL_AudioStream* s = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, device_callback, this);
    if (!s) {
        error_ = std::string("no sound device: ") + SDL_GetError();
        return false;
    }
    {
        std::lock_guard<std::mutex> g(lock_);
        stream_ = s;
    }
    SDL_ResumeAudioStreamDevice(s);   // streams from SDL_OpenAudioDeviceStream start paused
    error_.clear();
    return true;
}

void AudioOutput::close() {
    SDL_AudioStream* s;
    {
        std::lock_guard<std::mutex> g(lock_);
        s = stream_;
        stream_ = nullptr;
    }
    // Destroyed outside the lock: SDL waits for a running callback, which takes the lock.
    if (s) SDL_DestroyAudioStream(s);
}

int AudioOutput::frames_owed_this_step() {
    steps_++;
    uint64_t total = dsp_frames_total(steps_);
    int n = (int)(total - owed_before_);
    owed_before_ = total;
    return n;
}

void AudioOutput::submit_frame(const int16_t* lr) {
    std::lock_guard<std::mutex> g(lock_);
    if (!stream_) {
        discarded_++;
        return;
    }
    queue_->push_frame(lr);
}

void AudioOutput::set_volume_percent(int percent) {
    std::lock_guard<std::mutex> g(lock_);
    queue_->set_gain_permille(percent * 10);
}

void AudioOutput::set_mute(bool mute) {
    std::lock_guard<std::mutex> g(lock_);
    queue_->set_mute(mute);
}

int AudioOutput::volume_permille() const {
    std::lock_guard<std::mutex> g(lock_);
    return queue_->gain_permille();
}

bool AudioOutput::muted() const {
    std::lock_guard<std::mutex> g(lock_);
    return queue_->muted();
}

QueueStats AudioOutput::stats() const {
    std::lock_guard<std::mutex> g(lock_);
    return queue_->stats();
}

size_t AudioOutput::queued_samples() const {
    std::lock_guard<std::mutex> g(lock_);
    return queue_->queued_samples();
}

void AudioOutput::fill_from_device(int additional_bytes, SDL_AudioStream* stream) {
    // SDL's device thread runs none of the game's code (it only copies finished frames), so it keeps the host's default
    // float mode, set here because a Linux thread inherits its creator's (docs/arm-arithmetic.md, "Our program's threads").
    albw::enter_platform_float_mode();
    device_flushes_ = albw::float_mode_flushes() ? 1 : 0;
    int16_t buf[512 * 2];
    int need = additional_bytes / 4;   // stereo pairs of 16 bits
    std::lock_guard<std::mutex> g(lock_);
    while (need > 0) {
        int n = need > 512 ? 512 : need;
        queue_->pull(buf, (size_t)n);
        SDL_PutAudioStreamData(stream, buf, n * 4);
        need -= n;
    }
}

}  // namespace albw_audio
