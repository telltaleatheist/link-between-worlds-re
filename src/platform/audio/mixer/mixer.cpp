// SPDX-License-Identifier: MIT
#include "mixer.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace albw_audio {
namespace mixer {

namespace {

float finite_or_zero(float v) { return std::isfinite(v) ? v : 0.0f; }

int16_t to_pcm16(float v) {
    const long r = std::lround(v);
    return (int16_t)(r > 32767 ? 32767 : r < -32768 ? -32768 : r);
}

// One decoded sample in the voice's look-ahead, and where it came from. serial 0: silence past the queue's end.
struct Tap {
    float value = 0.0f;
    uint32_t serial = 0;
    uint32_t index = 0;   // the sample's place in its buffer
    bool last = false;    // the last sample of a buffer that does not loop
};

}  // namespace

struct Mixer::Voice {
    struct Queued {
        WaveBuffer buffer;
        uint32_t serial;
        bool played = false;
    };

    bool allocated = false;
    int priority = 0;
    DropCallback on_drop = nullptr;
    void* drop_user = nullptr;
    State state = State::Stop;
    Format format = Format::Pcm16;
    Interp interp = Interp::Polyphase;
    int channels = 1;
    int16_t coefs[16] = {};
    int32_t rate = 0;
    float pitch = 1.0f;
    double step = 1.0;
    float volume = 1.0f;
    float gains[kMixGains] = {1.0f, 1.0f};   // front left and right of the main mix
    bool mono_on = false;
    float mono_b0 = 0, mono_a1 = 0, mono_y1 = 0;
    bool biquad_on = false;
    float bq[5] = {}, bq_x1 = 0, bq_x2 = 0, bq_y1 = 0, bq_y2 = 0;
    VoiceState set;   // the filters' numbers as they were given

    std::deque<Queued> queue;   // front: the buffer at the playhead
    // The decoder runs ahead of the playhead: the buffer it reads (by its place in `queue`) and the next sample there.
    size_t dec_buffer = 0;
    uint32_t dec_index = 0;
    int adpcm_y1 = 0, adpcm_y2 = 0;
    // The playhead: taps[0] is the sample under it, `frac` the way to the next; `before` the sample it left last.
    std::deque<Tap> taps;
    float before = 0.0f;
    double frac = 0.0;

    void reset_place() {
        dec_buffer = 0;
        dec_index = 0;
        adpcm_y1 = adpcm_y2 = 0;
        taps.clear();
        before = 0.0f;
        frac = 0.0;
        mono_y1 = bq_x1 = bq_x2 = bq_y1 = bq_y2 = 0.0f;
    }
};

struct Mixer::Bus {
    std::unique_ptr<Effect> effect;
    AuxCallback callback = nullptr;
    void* user = nullptr;
    float return_volume = 1.0f;   // the game sets 1.0 (003DE188)
    float sum[4][kFrameSamples] = {};
    int32_t samples[4][kFrameSamples] = {};
};

Mixer::Mixer() {
    for (int i = 0; i < kVoices; i++) voices_.emplace_back(new Voice());
    buses_[0].reset(new Bus());
    buses_[1].reset(new Bus());
}

Mixer::~Mixer() {}

void Mixer::set_event_callback(EventCallback fn, void* user) {
    on_event_ = fn;
    event_user_ = user;
}

void Mixer::report(int voice, uint32_t id, BufferStatus s) {
    if (on_event_) on_event_(event_user_, voice, id, s);
}

Mixer::Voice* Mixer::voice_at(int v) { return v >= 0 && v < kVoices ? voices_[v].get() : nullptr; }
const Mixer::Voice* Mixer::voice_at(int v) const { return v >= 0 && v < kVoices ? voices_[v].get() : nullptr; }

// ---- the voice manager (USA 003DC3A8)

int Mixer::alloc_voice(int priority, DropCallback on_drop, void* user) {
    if ((uint32_t)priority > (uint32_t)kPriorityMax) return -1;   // the original's unsigned compare refuses negatives too
    if ((int)by_priority_.size() == kVoices) {
        const int lowest = by_priority_.back();
        const Voice& l = *voices_[lowest];
        if (l.priority == kPriorityMax || l.priority > priority) return -1;
        const DropCallback cb = l.on_drop;
        void* const cb_user = l.drop_user;
        free_voice(lowest);
        if (cb) cb(cb_user, lowest);
    }
    int v = 0;
    while (v < kVoices && voices_[v]->allocated) v++;
    if (v == kVoices) return -1;
    voices_[v].reset(new Voice());
    Voice& n = *voices_[v];
    n.allocated = true;
    n.priority = priority;
    n.on_drop = on_drop;
    n.drop_user = user;
    // Ahead of the first voice of the same or a lower priority, so the last of the list is the lowest and the oldest.
    auto at = std::find_if(by_priority_.begin(), by_priority_.end(),
                           [&](int o) { return voices_[o]->priority <= priority; });
    by_priority_.insert(at, v);
    return v;
}

void Mixer::free_voice(int voice) {
    Voice* p = voice_at(voice);
    if (!p || !p->allocated) return;
    stop(voice);
    p->allocated = false;
    by_priority_.erase(std::remove(by_priority_.begin(), by_priority_.end(), voice), by_priority_.end());
}

bool Mixer::allocated(int voice) const {
    const Voice* p = voice_at(voice);
    return p && p->allocated;
}

// ---- the voice's settings

void Mixer::stop(int voice) {
    Voice& p = *voices_[voice];
    std::deque<Voice::Queued> q;
    q.swap(p.queue);
    for (const Voice::Queued& b : q) report(voice, b.buffer.id, BufferStatus::Done);
    p.reset_place();
    p.state = State::Stop;
}

void Mixer::set_state(int voice, State s) {
    Voice* p = voice_at(voice);
    if (!p) return;
    if (s == State::Stop) stop(voice);
    else p->state = s;
}

State Mixer::state(int voice) const {
    const Voice* p = voice_at(voice);
    return p ? p->state : State::Stop;
}

void Mixer::set_format(int voice, Format f) {
    if (Voice* p = voice_at(voice)) p->format = f;
}

void Mixer::set_channels(int voice, int n) {
    if (Voice* p = voice_at(voice)) p->channels = n == 2 ? 2 : 1;
}

void Mixer::set_interpolation(int voice, Interp i) {
    if (Voice* p = voice_at(voice)) p->interp = i;
}

void Mixer::set_adpcm_coefs(int voice, const int16_t coefs[16]) {
    if (Voice* p = voice_at(voice)) std::memcpy(p->coefs, coefs, sizeof p->coefs);
}

static double clamp_step(double s) { return std::isfinite(s) && s > 0.0 ? std::min(s, kMaxStep) : 0.0; }

void Mixer::set_rate(int voice, int32_t hz) {
    Voice* p = voice_at(voice);
    if (!p) return;
    p->rate = std::max<int32_t>(0, hz);
    p->step = clamp_step((double)p->rate / kDspRate * (double)p->pitch);
}

void Mixer::set_pitch(int voice, float pitch) {
    Voice* p = voice_at(voice);
    if (!p) return;
    p->pitch = pitch >= 0.0f ? pitch : 0.0f;   // NaN fails the compare: 0
    p->step = clamp_step((double)p->rate / kDspRate * (double)p->pitch);
}

void Mixer::set_step(int voice, double step) {
    if (Voice* p = voice_at(voice)) p->step = clamp_step(step);
}

double Mixer::step(int voice) const {
    const Voice* p = voice_at(voice);
    return p ? p->step : 0.0;
}

void Mixer::set_volume(int voice, float volume) {
    if (Voice* p = voice_at(voice)) p->volume = finite_or_zero(volume);
}

void Mixer::set_mix(int voice, const float gains[kMixGains]) {
    if (Voice* p = voice_at(voice))
        for (int k = 0; k < kMixGains; k++) p->gains[k] = finite_or_zero(gains[k]);
}

void Mixer::set_mono_filter(int voice, bool enable, int32_t b0, int32_t a1) {
    Voice* p = voice_at(voice);
    if (!p) return;
    if (enable && !p->mono_on) p->mono_y1 = 0.0f;
    p->mono_on = enable;
    p->mono_b0 = (float)b0 / 32768.0f;
    p->mono_a1 = (float)a1 / 32768.0f;
    p->set.mono_b0 = b0;
    p->set.mono_a1 = a1;
}

void Mixer::set_biquad(int voice, bool enable, const int16_t coefs[5]) {
    Voice* p = voice_at(voice);
    if (!p) return;
    if (enable && !p->biquad_on) p->bq_x1 = p->bq_x2 = p->bq_y1 = p->bq_y2 = 0.0f;
    p->biquad_on = enable;
    for (int k = 0; k < 5; k++) {
        p->bq[k] = (float)coefs[k] / 16384.0f;
        p->set.bq[k] = coefs[k];
    }
}

Mixer::VoiceState Mixer::voice_state(int voice) const {
    const Voice* p = voice_at(voice);
    if (!p) return VoiceState();
    VoiceState s = p->set;
    s.volume = p->volume;
    for (int k = 0; k < kMixGains; k++) s.gains[k] = p->gains[k];
    s.mono = p->mono_on;
    s.biquad = p->biquad_on;
    return s;
}

// ---- the buffer queue

bool Mixer::append(int voice, const WaveBuffer& b) {
    Voice* p = voice_at(voice);
    if (!p) return false;
    if (b.length == 0) {
        report(voice, b.id, BufferStatus::Done);
        return true;
    }
    if ((int)p->queue.size() >= kQueueMax) {
        report(voice, b.id, BufferStatus::Done);
        return false;
    }
    p->queue.push_back({b, next_serial_++});
    // Silence the decoder put past the old end is not sound: the new buffer follows the last real sample.
    while (!p->taps.empty() && p->taps.back().serial == 0) p->taps.pop_back();
    report(voice, b.id, BufferStatus::Wait);
    return true;
}

bool Mixer::busy(int voice) const {
    const Voice* p = voice_at(voice);
    return p && !p->queue.empty();
}

uint32_t Mixer::play_position(int voice) const {
    const Voice* p = voice_at(voice);
    return p && !p->taps.empty() && p->taps.front().serial ? p->taps.front().index : 0;
}

uint32_t Mixer::play_buffer(int voice) const {
    const Voice* p = voice_at(voice);
    if (!p || p->taps.empty() || !p->taps.front().serial) return 0;
    for (const Voice::Queued& q : p->queue)
        if (q.serial == p->taps.front().serial) return q.buffer.id;
    return 0;
}

// ---- decoding: the decoder reads the queue in order, ahead of the playhead

float Mixer::decode_one(int voice, bool* have) {
    Voice& p = *voices_[voice];
    *have = false;
    while (p.dec_buffer < p.queue.size()) {
        Voice::Queued& q = p.queue[p.dec_buffer];
        const WaveBuffer& b = q.buffer;
        if (p.dec_index >= b.length) {   // the end of a pass
            if (b.loop) {
                p.dec_index = 0;
            } else {
                p.dec_buffer++;
                p.dec_index = 0;
                continue;
            }
        }
        const uint32_t i = p.dec_index;
        if (i == 0 && p.format == Format::Adpcm && b.has_context) {
            p.adpcm_y1 = b.context.y1;
            p.adpcm_y2 = b.context.y2;
        }
        float v = 0.0f;
        const bool stereo = p.channels == 2;
        switch (p.format) {
        case Format::Pcm8: {
            const int8_t* d = static_cast<const int8_t*>(b.data);
            v = stereo ? ((float)d[2 * i] + (float)d[2 * i + 1]) * 0.5f * 256.0f : (float)d[i] * 256.0f;
            break;
        }
        case Format::Pcm16: {
            const int16_t* d = static_cast<const int16_t*>(b.data);
            v = stereo ? ((float)d[2 * i] + (float)d[2 * i + 1]) * 0.5f : (float)d[i];
            break;
        }
        case Format::Adpcm: {
            if (stereo) break;   // the DSP takes mono ADPCM only; the game never makes another
            const uint8_t* frame = static_cast<const uint8_t*>(b.data) + (i / kAdpcmFrameSamples) * kAdpcmFrameBytes;
            const uint32_t k = i % kAdpcmFrameSamples;
            const uint8_t byte = frame[1 + k / 2];
            const int code = (k % 2 == 0) ? byte >> 4 : byte & 0xF;
            const int16_t s = adpcm_sample(p.coefs, frame[0], code, p.adpcm_y1, p.adpcm_y2);
            p.adpcm_y2 = p.adpcm_y1;
            p.adpcm_y1 = s;
            v = (float)s;
            break;
        }
        }
        Tap t;
        t.value = v;
        t.serial = q.serial;
        t.index = i;
        t.last = !b.loop && i + 1 == b.length;
        p.taps.push_back(t);
        p.dec_index++;
        if (t.last) {   // on to the next buffer at once: the playhead may take this one off the queue before the next read
            p.dec_buffer++;
            p.dec_index = 0;
        }
        *have = true;
        return v;
    }
    return 0.0f;
}

// Keeps the playhead's sample and the two after it decoded (silence past the end of the queue).
void Mixer::decode_more(int voice) {
    Voice& p = *voices_[voice];
    while (p.taps.size() < 3) {
        bool have = false;
        decode_one(voice, &have);
        if (!have) p.taps.push_back(Tap());
    }
}

// The playhead moves on one sample: the buffer it leaves is Done when that was its last sample, and the buffer it
// reaches reports Play at its first.
void Mixer::advance(int voice) {
    Voice& p = *voices_[voice];
    const Tap left = p.taps.front();
    p.taps.pop_front();
    p.before = left.value;
    if (left.serial && left.last && !p.queue.empty() && p.queue.front().serial == left.serial) {
        const uint32_t id = p.queue.front().buffer.id;
        p.queue.pop_front();
        if (p.dec_buffer > 0) p.dec_buffer--;
        report(voice, id, BufferStatus::Done);
    }
    decode_more(voice);
    const Tap& now = p.taps.front();
    if (now.serial && !p.queue.empty() && p.queue.front().serial == now.serial && !p.queue.front().played) {
        p.queue.front().played = true;
        report(voice, p.queue.front().buffer.id, BufferStatus::Play);
    }
}

// The voice's next output sample: interpolated at the playhead, then the playhead moved by the step.
float Mixer::next_sample(int voice) {
    Voice& p = *voices_[voice];
    decode_more(voice);
    const Tap& now = p.taps.front();   // the first buffer, or one queued after the voice ran dry
    if (now.serial && !p.queue.empty() && p.queue.front().serial == now.serial && !p.queue.front().played) {
        p.queue.front().played = true;
        report(voice, p.queue.front().buffer.id, BufferStatus::Play);
    }
    const float a = p.before, b = p.taps[0].value, c = p.taps[1].value, d = p.taps[2].value;
    const float t = (float)p.frac;
    float v;
    switch (p.interp) {
    case Interp::None: v = b; break;
    case Interp::Linear: v = b + (c - b) * t; break;
    default:   // the Catmull-Rom cubic through the four samples around the playhead (this mixer's stand-in)
        v = 0.5f * (2.0f * b + (c - a) * t + (2.0f * a - 5.0f * b + 4.0f * c - d) * t * t +
                    (3.0f * (b - c) + d - a) * t * t * t);
        break;
    }
    p.frac += p.step;
    while (p.frac >= 1.0) {
        p.frac -= 1.0;
        advance(voice);
    }
    return v;
}

// ---- the aux buses

bool Mixer::set_aux_delay(int bus, const DelayParams& prm) {
    if (bus != 0 && bus != 1) return false;
    std::unique_ptr<Effect> e = make_delay(prm);
    if (!e) return false;
    buses_[bus]->effect = std::move(e);
    return true;
}

bool Mixer::set_aux_reverb(int bus, const ReverbParams& prm) {
    if (bus != 0 && bus != 1) return false;
    std::unique_ptr<Effect> e = make_reverb(prm);
    if (!e) return false;
    buses_[bus]->effect = std::move(e);
    return true;
}

void Mixer::clear_aux_effect(int bus) {
    if (bus == 0 || bus == 1) buses_[bus]->effect.reset();
}

void Mixer::set_aux_callback(int bus, AuxCallback fn, void* user) {
    if (bus != 0 && bus != 1) return;
    buses_[bus]->callback = fn;
    buses_[bus]->user = user;
}

void Mixer::set_aux_return(int bus, float volume) {
    if (bus == 0 || bus == 1) buses_[bus]->return_volume = finite_or_zero(volume);
}

float Mixer::aux_return(int bus) const { return bus == 0 || bus == 1 ? buses_[bus]->return_volume : 0.0f; }

bool Mixer::aux_active(int bus) const {
    return (bus == 0 || bus == 1) && (buses_[bus]->effect || buses_[bus]->callback);
}

void Mixer::set_master_volume(float v) { master_ = finite_or_zero(v); }

// ---- the frame

void Mixer::mix_frame(int16_t* out) {
    float left[kFrameSamples] = {}, right[kFrameSamples] = {};
    const bool bus_on[2] = {aux_active(0), aux_active(1)};
    for (int b = 0; b < 2; b++)
        if (bus_on[b]) std::memset(buses_[b]->sum, 0, sizeof buses_[b]->sum);

    for (int v = 0; v < kVoices; v++) {
        Voice& p = *voices_[v];
        if (!p.allocated || p.state != State::Play) continue;
        const float* g = p.gains;
        for (uint32_t i = 0; i < kFrameSamples; i++) {
            float s = next_sample(v);
            if (p.mono_on) {
                s = p.mono_b0 * s + p.mono_a1 * p.mono_y1;
                p.mono_y1 = s;
            }
            if (p.biquad_on) {
                const float y = p.bq[0] * s + p.bq[1] * p.bq_x1 + p.bq[2] * p.bq_x2 + p.bq[3] * p.bq_y1 + p.bq[4] * p.bq_y2;
                p.bq_x2 = p.bq_x1;
                p.bq_x1 = s;
                p.bq_y2 = p.bq_y1;
                p.bq_y1 = y;
                s = y;
            }
            s *= p.volume;
            // Each group of four: front left, front right, rear left, rear right (the game's 0x00414038 fills them so);
            // the rear joins its side of the stereo output.
            left[i] += s * (g[0] + g[2]);
            right[i] += s * (g[1] + g[3]);
            for (int b = 0; b < 2; b++)
                if (bus_on[b])
                    for (int k = 0; k < 4; k++) buses_[b]->sum[k][i] += s * g[4 + 4 * b + k];
        }
    }

    // Each bus: its effect, then its callback, then back into the main mix at its return volume.
    for (int b = 0; b < 2; b++) {
        if (!bus_on[b]) continue;
        Bus& bus = *buses_[b];
        int32_t* ch[4];
        for (int k = 0; k < 4; k++) {
            ch[k] = bus.samples[k];
            for (uint32_t i = 0; i < kFrameSamples; i++) ch[k][i] = (int32_t)std::lround(bus.sum[k][i]);
        }
        if (bus.effect) bus.effect->process(ch, (int)kFrameSamples);
        if (bus.callback) bus.callback(bus.user, b, ch, (int)kFrameSamples);
        for (uint32_t i = 0; i < kFrameSamples; i++) {
            left[i] += (float)(ch[0][i] + ch[2][i]) * bus.return_volume;
            right[i] += (float)(ch[1][i] + ch[3][i]) * bus.return_volume;
        }
    }

    for (uint32_t i = 0; i < kFrameSamples; i++) {
        out[2 * i] = to_pcm16(left[i] * master_);
        out[2 * i + 1] = to_pcm16(right[i] * master_);
    }
    frames_++;
}

}  // namespace mixer
}  // namespace albw_audio
