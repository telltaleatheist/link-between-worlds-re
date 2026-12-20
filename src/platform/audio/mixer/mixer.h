// The 3DS DSP's job for nn::snd: 24 voices that decode wave buffers (PCM8, PCM16, DSP-ADPCM), resample, filter, scale and mix
// into one 160-sample stereo frame per mix_frame() call. Every rule and the sources it rests on: docs/audio.md ("The mixer").
// Adapted from the shape of albw-native's native/audio/mixer.c (credited in THIRD-PARTY.md); written for this project.
#pragma once
#include <cstdint>

#include <memory>

#include "adpcm.h"
#include "effects.h"
#include "frame_queue.h"

namespace albw_audio {
namespace mixer {

constexpr int kVoices = 24;           // nn::snd's voice count
constexpr int kQueueMax = 64;         // wave buffers one voice holds (a limit of this mixer, not of the 3DS)
constexpr int kAuxBuses = 2;          // aux A and aux B
constexpr int kMixGains = 12;         // main, aux A, aux B  x  front L, front R, rear L, rear R
constexpr int kPriorityMax = 0x7FFF;
constexpr double kDspRate = 268111856.0 / 8192.0;   // 32,728.498046875 Hz

enum class Format { Pcm8 = 0, Pcm16 = 1, Adpcm = 2 };            // nn::snd SetSampleFormat
enum class Interp { Polyphase = 0, Linear = 1, None = 2 };        // nn::snd SetInterpolationType
enum class State { Play = 0, Stop = 1, Pause = 2 };               // nn::snd Voice::SetState
enum class BufferStatus { Wait = 1, Play = 2, Done = 3 };         // the values nn::snd writes into a WaveBuffer

struct WaveBuffer {
    const void* data = nullptr;   // sample data in host memory
    uint32_t length = 0;          // in samples (a stereo pair is one sample); ADPCM: samples, 14 to a frame
    bool loop = false;            // the whole buffer repeats; there is no loop start (docs/audio.md)
    bool has_context = false;     // ADPCM: restore y1/y2 from `context` at the start and at every loop
    AdpcmContext context;
    uint32_t id = 0;              // reported back in events
};

// Called from mix_frame() (and from stop/free/append for the buffers they finish) with the voice, the buffer id and what
// happened: Play when its first sample reaches the playhead, Done when the playhead has passed its last sample.
using BufferEventFn = void (*)(void* user, int voice, uint32_t buffer_id, BufferStatus status);
using DropFn = void (*)(void* user, int voice);
// The hand-off to game code that works on an aux bus (nw::snd's CPU-side effects): the bus's four channels (front L, front R,
// rear L, rear R) of n 32-bit samples, 16-bit magnitude, changed in place; what is left is returned into the main mix.
using AuxFn = void (*)(void* user, int bus, int32_t* ch[4], int n);

class Mixer {
public:
    Mixer();

    void set_event_callback(BufferEventFn fn, void* user) { event_fn_ = fn; event_user_ = user; }

    // Voice manager (AllocVoice / FreeVoice). Returns the voice index, or -1. Priorities 0..0x7FFF.
    int alloc_voice(int priority, DropFn on_drop, void* drop_user);
    void free_voice(int voice);
    bool allocated(int voice) const;

    void set_state(int voice, State s);
    State state(int voice) const;
    void set_format(int voice, Format f);
    void set_channels(int voice, int n);                  // 1 or 2
    void set_rate(int voice, int32_t hz);
    void set_pitch(int voice, float pitch);
    // Input samples per output sample. set_rate and set_pitch set it to rate / kDspRate * pitch; this sets it directly.
    void set_step(int voice, double step);
    double step(int voice) const;
    void set_interpolation(int voice, Interp i);
    void set_volume(int voice, float v);
    void set_mix(int voice, const float gains[kMixGains]);
    void set_adpcm_coefs(int voice, const int16_t coefs[16]);
    // One-pole low pass y = (b0 x + a1 y1) in Q15, and the biquad b0 x + b1 x1 + b2 x2 + a1 y1 + a2 y2 in Q14.
    void set_mono_filter(int voice, bool enable, int32_t b0_q15, int32_t a1_q15);
    void set_biquad(int voice, bool enable, const int16_t coef[5]);
    // Coefficients for a cut-off in Hz, by albw-native's formula (not checked against the SDK; docs/audio.md).
    static void mono_filter_for_cutoff(uint32_t hz, int32_t* b0_q15, int32_t* a1_q15);

    // Queues a buffer. A buffer of length 0 is Done at once. False when the voice's queue is full (the buffer is reported
    // Done, as nn::snd's replacement does).
    bool append(int voice, const WaveBuffer& wb);
    uint32_t play_position(int voice) const;               // sample under the playhead in its buffer
    uint32_t play_buffer(int voice) const;                 // the id of the buffer under the playhead, 0 for none
    bool busy(int voice) const;                            // buffers queued or still being played out

    // Aux buses. A bus runs only while it has an effect or a callback, as on the 3DS (nn::snd 003DDFC8..). Per frame: the
    // voices' aux levels sum into the bus, the DSP effect makes the wet signal, the callback may change it, and it returns
    // into the main mix (front L + rear L to the left, front R + rear R to the right) times the return volume.
    void set_aux_return(int bus, float volume);          // nn::snd SetAuxReturnVolume; the game sets 1.0
    float aux_return(int bus) const;
    bool set_aux_delay(int bus, const DelayParams& p);   // false: invalid parameters, nothing changed
    bool set_aux_reverb(int bus, const ReverbParams& p);
    void clear_aux_effect(int bus);
    void set_aux_callback(int bus, AuxFn fn, void* user);
    bool aux_active(int bus) const;

    void set_master_volume(float v);
    float master_volume() const { return master_; }

    // One frame: 160 stereo pairs, interleaved, clipped to 16 bits. Ready for AudioOutput::submit_frame.
    void mix_frame(int16_t* out);
    uint64_t frame_count() const { return frames_; }

private:
    struct Slot {
        float v = 0;
        bool real = false, first = false, last = false;
        uint32_t id = 0, index = 0;
    };
    struct Voice {
        bool allocated = false;
        int priority = 0;
        uint64_t seq = 0;
        DropFn drop = nullptr;
        void* drop_user = nullptr;
        State state = State::Pause;
        Format format = Format::Pcm16;
        int channels = 1;
        int32_t rate = kStreamRate;
        float pitch = 1.0f, volume = 1.0f;
        double step = 0;
        float mix[kMixGains];
        Interp interp = Interp::Polyphase;
        int16_t coefs[16];
        bool mono_en = false, bq_en = false;
        int32_t mono_b0 = 0, mono_a1 = 0;
        int16_t bq[5];
        float mono_y = 0, bx1 = 0, bx2 = 0, by1 = 0, by2 = 0;
        WaveBuffer q[kQueueMax];
        int head = 0, count = 0;
        bool started = false, fresh = false;
        uint32_t pos = 0;
        int16_t y1 = 0, y2 = 0;
        Slot w[4];
        double frac = 0;
        bool primed = false;
    };

    static void reset(Voice& v);
    void update_step(Voice& v);
    void report(int voice, uint32_t id, BufferStatus s);
    void flush(int voice, Voice& v);
    Slot fetch(int voice, Voice& v);
    void advance(int voice, Voice& v);
    float decode(Voice& v, const WaveBuffer& b, uint32_t pos);
    void mix_voice(int voice, Voice& v, float* ml, float* mr, float (*aux)[4][kFrameSamples]);
    bool ok(int voice) const { return voice >= 0 && voice < kVoices; }

    struct AuxBus {
        float ret = 1.0f;
        std::unique_ptr<Effect> fx;
        AuxFn fn = nullptr;
        void* user = nullptr;
    };
    AuxBus aux_[kAuxBuses];
    Voice v_[kVoices];
    float master_ = 1.0f;
    uint64_t frames_ = 0, seq_ = 0;
    BufferEventFn event_fn_ = nullptr;
    void* event_user_ = nullptr;
};

}  // namespace mixer
}  // namespace albw_audio
