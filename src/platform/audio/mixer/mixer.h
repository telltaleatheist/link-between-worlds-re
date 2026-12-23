// SPDX-License-Identifier: MIT
// The 3DS DSP's voices, done on the CPU (docs/audio.md, "The mixer"): 24 voices, each playing a queue of wave buffers
// (PCM8, PCM16 or DSP-ADPCM) at its own step, through an interpolator, a one-pole filter and a biquad, into the main mix
// and two aux buses with their effects. mix_frame makes one DSP frame of 160 stereo samples. The DSP is firmware, not
// code in code.bin: what the game's own code shows is followed (each rule's source is in docs/audio.md); the rest is
// this mixer's own choice, written down there as such.
#pragma once
#include <cstdint>
#include <deque>
#include <memory>
#include <vector>

#include "adpcm.h"
#include "effects.h"
#include "../frame_queue.h"

namespace albw_audio {
namespace mixer {

constexpr int kVoices = 24;              // the voice manager's limit (USA 003DC3D8: cmp #0x18)
constexpr int kMixGains = 12;            // SetMixParam's 12 floats (003E0C30)
constexpr int kQueueMax = 64;            // wave buffers a voice holds at once (this mixer's limit)
constexpr int kPriorityMax = 0x7FFF;     // the highest priority, never dropped (003DC3A8)
constexpr double kDspRate = 268111856.0 / 8192.0;   // 32,728.498046875 Hz: the system tick over 8192
constexpr double kMaxStep = 64.0;        // the fastest a voice moves through its samples (this mixer's limit)

enum class Format : uint8_t { Pcm8 = 0, Pcm16 = 1, Adpcm = 2 };          // nn::snd's SetSampleFormat values
enum class Interp : uint8_t { Polyphase = 0, Linear = 1, None = 2 };     // SetInterpolationType's
enum class State : uint8_t { Play = 0, Stop = 1, Pause = 2 };            // Voice::SetState's
enum class BufferStatus : uint8_t { Wait, Play, Done };

// An ADPCM buffer's starting state: the header (kept for the record: a buffer starts on a frame) and the two samples
// before it.
struct AdpcmContext {
    uint16_t pred_scale = 0;
    int16_t y1 = 0, y2 = 0;
};

struct WaveBuffer {
    const void* data = nullptr;   // the first sample (ADPCM: the frame holding it, which starts the buffer)
    uint32_t length = 0;          // in samples (a stereo pair is one)
    uint32_t id = 0;              // handed back in the events
    bool loop = false;            // the whole buffer repeats until the voice stops
    bool has_context = false;     // ADPCM: start (and restart every loop) from `context`; otherwise carry the history
    AdpcmContext context;
};

using EventCallback = void (*)(void* user, int voice, uint32_t id, BufferStatus status);
using DropCallback = void (*)(void* user, int voice);
using AuxCallback = void (*)(void* user, int bus, int32_t* channels[4], int samples);

class Mixer {
public:
    Mixer();
    ~Mixer();
    Mixer(const Mixer&) = delete;
    Mixer& operator=(const Mixer&) = delete;

    // Every buffer's Wait (on append), Play (its first sample reached) and Done (its last sample passed, or the voice
    // stopped or freed).
    void set_event_callback(EventCallback fn, void* user);

    // A voice for `priority` (0 to kPriorityMax), or -1. With all 24 in use, the lowest-priority voice, the oldest of
    // its equals, is stopped and freed for it when its priority is not above the new one and not kPriorityMax; then its
    // `on_drop` runs (USA 003DC3A8).
    int alloc_voice(int priority, DropCallback on_drop, void* user);
    // Stops the voice (its buffers Done) and frees it. The drop callback does not run.
    void free_voice(int voice);
    bool allocated(int voice) const;

    void set_state(int voice, State s);   // Stop: every queued buffer Done, the place back to the start
    State state(int voice) const;
    void set_format(int voice, Format f);
    void set_channels(int voice, int n);   // 2: a stereo PCM voice plays the average of each pair; stereo ADPCM is silent
    void set_interpolation(int voice, Interp i);
    void set_adpcm_coefs(int voice, const int16_t coefs[16]);
    // The step through the samples per output sample, 0 to kMaxStep. set_rate and set_pitch make it rate / kDspRate x
    // pitch; set_step sets it directly.
    void set_rate(int voice, int32_t hz);    // below 0 is 0
    void set_pitch(int voice, float pitch);  // below 0 or NaN is 0 (003DE4E4 clamps at 0)
    void set_step(int voice, double step);
    double step(int voice) const;
    void set_volume(int voice, float volume);         // not finite: 0
    void set_mix(int voice, const float gains[kMixGains]);   // each not finite: 0
    // What a voice was last given: its volume, its gains and its two filters, each with the numbers it was set with.
    struct VoiceState {
        float volume = 0.0f, gains[kMixGains] = {};
        bool mono = false, biquad = false;
        int32_t mono_b0 = 0, mono_a1 = 0;
        int16_t bq[5] = {};
    };
    VoiceState voice_state(int voice) const;
    // y = b0 x + a1 y1, Q15 (the game's 003DE458 makes them).
    void set_mono_filter(int voice, bool enable, int32_t b0, int32_t a1);
    // y = b0 x + b1 x1 + b2 x2 + a1 y1 + a2 y2, Q14, in that order, as the game's tables hold them.
    void set_biquad(int voice, bool enable, const int16_t coefs[5]);

    // Queues a buffer: false (and Done at once) when the queue is full. A buffer of no samples is Done at once.
    bool append(int voice, const WaveBuffer& b);
    bool busy(int voice) const;               // a buffer queued or playing
    uint32_t play_position(int voice) const;  // the sample of the playing buffer at the playhead (0: none)
    uint32_t play_buffer(int voice) const;    // that buffer's id (0: none)

    void set_master_volume(float v);   // not finite: 0
    float master_volume() const { return master_; }

    // The aux buses 0 and 1 (aux A and B): an effect, a callback, and the volume their output joins the main mix at.
    bool set_aux_delay(int bus, const DelayParams& p);
    bool set_aux_reverb(int bus, const ReverbParams& p);
    void clear_aux_effect(int bus);
    void set_aux_callback(int bus, AuxCallback fn, void* user);
    void set_aux_return(int bus, float volume);   // not finite: 0
    float aux_return(int bus) const;
    bool aux_active(int bus) const;   // an effect or a callback: only then does the bus carry sound

    // One DSP frame: kFrameSamples stereo pairs, interleaved L R.
    void mix_frame(int16_t* out);
    uint64_t frame_count() const { return frames_; }

private:
    struct Voice;
    struct Bus;
    Voice* voice_at(int v);
    const Voice* voice_at(int v) const;
    void report(int voice, uint32_t id, BufferStatus s);
    void stop(int voice);
    float next_sample(int voice);
    void decode_more(int voice);
    float decode_one(int voice, bool* have);
    void advance(int voice);

    std::vector<std::unique_ptr<Voice>> voices_;
    std::vector<int> by_priority_;   // allocated voices, highest priority first, newest first among equals
    std::unique_ptr<Bus> buses_[2];
    EventCallback on_event_ = nullptr;
    void* event_user_ = nullptr;
    float master_ = 1.0f;
    uint64_t frames_ = 0;
    uint32_t next_serial_ = 1;
};

}  // namespace mixer
}  // namespace albw_audio
