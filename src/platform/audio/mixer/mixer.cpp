#include "mixer.h"

#include <cmath>
#include <cstring>

namespace albw_audio {
namespace mixer {

namespace {
float finite_or_0(float g) { return std::isfinite(g) ? g : 0.0f; }
}

Mixer::Mixer() {
    for (int i = 0; i < kVoices; i++) reset(v_[i]);
}

void Mixer::reset(Voice& v) {
    bool al = v.allocated;
    int pr = v.priority;
    uint64_t sq = v.seq;
    DropFn d = v.drop;
    void* du = v.drop_user;
    v = Voice();
    v.allocated = al, v.priority = pr, v.seq = sq, v.drop = d, v.drop_user = du;
    for (int i = 0; i < kMixGains; i++) v.mix[i] = 0.0f;
    v.mix[0] = v.mix[1] = 1.0f;            // nn::snd's default MixParam: front left and right 1.0, the rest 0
    std::memset(v.coefs, 0, sizeof v.coefs);
    std::memset(v.bq, 0, sizeof v.bq);
    v.mono_b0 = 1 << 15;
    v.step = (double)kStreamRate / kDspRate;
}

void Mixer::update_step(Voice& v) {
    double s = (double)v.rate / kDspRate * (double)v.pitch;
    if (s > 64.0) s = 64.0;   // rate and pitch are never negative or NaN here
    v.step = s;
}

void Mixer::report(int voice, uint32_t id, BufferStatus s) {
    if (event_fn_) event_fn_(event_user_, voice, id, s);
}

// ---- voice manager
int Mixer::alloc_voice(int priority, DropFn on_drop, void* drop_user) {
    if (priority < 0 || priority > kPriorityMax) return -1;
    int pick = -1;
    for (int i = 0; i < kVoices && pick < 0; i++)
        if (!v_[i].allocated) pick = i;
    if (pick < 0) {
        int victim = 0;
        for (int i = 1; i < kVoices; i++)
            if (v_[i].priority < v_[victim].priority || (v_[i].priority == v_[victim].priority && v_[i].seq < v_[victim].seq))
                victim = i;
        if (v_[victim].priority == kPriorityMax || priority < v_[victim].priority) return -1;
        DropFn d = v_[victim].drop;
        void* du = v_[victim].drop_user;
        free_voice(victim);
        if (d) d(du, victim);
        if (v_[victim].allocated) return -1;   // the callback took it again
        pick = victim;
    }
    Voice& v = v_[pick];
    reset(v);
    v.allocated = true;
    v.priority = priority;
    v.seq = ++seq_;
    v.drop = on_drop;
    v.drop_user = drop_user;
    v.state = State::Pause;
    return pick;
}

void Mixer::free_voice(int voice) {
    if (!ok(voice) || !v_[voice].allocated) return;
    flush(voice, v_[voice]);
    v_[voice].state = State::Stop;
    v_[voice].allocated = false;
    v_[voice].drop = nullptr;
}

bool Mixer::allocated(int voice) const { return ok(voice) && v_[voice].allocated; }

// ---- parameters
void Mixer::set_state(int voice, State s) {
    if (!ok(voice)) return;
    if (s == State::Stop) flush(voice, v_[voice]);
    v_[voice].state = s;
}
State Mixer::state(int voice) const { return ok(voice) ? v_[voice].state : State::Stop; }
void Mixer::set_format(int voice, Format f) { if (ok(voice)) v_[voice].format = f; }
void Mixer::set_channels(int voice, int n) { if (ok(voice)) v_[voice].channels = n == 2 ? 2 : 1; }
void Mixer::set_rate(int voice, int32_t hz) {
    if (!ok(voice)) return;
    v_[voice].rate = hz < 0 ? 0 : hz;
    update_step(v_[voice]);
}
void Mixer::set_pitch(int voice, float p) {
    if (!ok(voice)) return;
    v_[voice].pitch = (p >= 0.0f) ? p : 0.0f;   // 003DE4E4 clamps below 0.0; NaN counts as 0
    update_step(v_[voice]);
}
void Mixer::set_step(int voice, double s) {
    if (!ok(voice)) return;
    if (!(s >= 0.0)) s = 0.0;
    v_[voice].step = s > 64.0 ? 64.0 : s;
}
double Mixer::step(int voice) const { return ok(voice) ? v_[voice].step : 0.0; }
void Mixer::set_interpolation(int voice, Interp i) { if (ok(voice)) v_[voice].interp = i; }
// Non-finite levels are silenced where they are applied (mix_voice), so the setters store what they are given.
void Mixer::set_volume(int voice, float x) { if (ok(voice)) v_[voice].volume = x; }
void Mixer::set_mix(int voice, const float g[kMixGains]) {
    if (!ok(voice)) return;
    for (int i = 0; i < kMixGains; i++) v_[voice].mix[i] = g[i];
}
void Mixer::set_adpcm_coefs(int voice, const int16_t c[16]) { if (ok(voice)) std::memcpy(v_[voice].coefs, c, sizeof v_[voice].coefs); }
void Mixer::set_mono_filter(int voice, bool en, int32_t b0, int32_t a1) {
    if (!ok(voice)) return;
    v_[voice].mono_en = en, v_[voice].mono_b0 = b0, v_[voice].mono_a1 = a1;
}
void Mixer::set_biquad(int voice, bool en, const int16_t c[5]) {
    if (!ok(voice)) return;
    v_[voice].bq_en = en;
    if (c) std::memcpy(v_[voice].bq, c, sizeof v_[voice].bq);
}
void Mixer::mono_filter_for_cutoff(uint32_t hz, int32_t* b0, int32_t* a1) {
    double w = 2.0 * 3.14159265358979323846 * (double)hz / kDspRate;
    double c = 2.0 - std::cos(w);
    double a = c - std::sqrt(c * c - 1.0);   // the pole
    if (!(a >= 0.0 && a < 1.0)) a = 0.0;
    *a1 = (int32_t)std::lrint(a * 32768.0);
    *b0 = 32768 - *a1;
}
void Mixer::set_aux_return(int bus, float v) { if (bus >= 0 && bus < kAuxBuses) aux_[bus].ret = finite_or_0(v); }
float Mixer::aux_return(int bus) const { return bus >= 0 && bus < kAuxBuses ? aux_[bus].ret : 0.0f; }
bool Mixer::set_aux_delay(int bus, const DelayParams& p) {
    if (bus < 0 || bus >= kAuxBuses) return false;
    std::unique_ptr<Effect> e = make_delay(p);
    if (!e) return false;
    aux_[bus].fx = std::move(e);
    return true;
}
bool Mixer::set_aux_reverb(int bus, const ReverbParams& p) {
    if (bus < 0 || bus >= kAuxBuses) return false;
    std::unique_ptr<Effect> e = make_reverb(p);
    if (!e) return false;
    aux_[bus].fx = std::move(e);
    return true;
}
void Mixer::clear_aux_effect(int bus) { if (bus >= 0 && bus < kAuxBuses) aux_[bus].fx.reset(); }
void Mixer::set_aux_callback(int bus, AuxFn fn, void* user) {
    if (bus < 0 || bus >= kAuxBuses) return;
    aux_[bus].fn = fn, aux_[bus].user = user;
}
bool Mixer::aux_active(int bus) const { return bus >= 0 && bus < kAuxBuses && (aux_[bus].fx || aux_[bus].fn); }

void Mixer::set_master_volume(float v) { master_ = (v >= 0.0f && std::isfinite(v)) ? v : 0.0f; }

// ---- queue
bool Mixer::append(int voice, const WaveBuffer& wb) {
    if (!ok(voice)) return false;
    Voice& v = v_[voice];
    if (wb.length == 0) { report(voice, wb.id, BufferStatus::Done); return true; }
    if (v.count >= kQueueMax) { report(voice, wb.id, BufferStatus::Done); return false; }
    v.q[(v.head + v.count) % kQueueMax] = wb;
    v.count++;
    report(voice, wb.id, BufferStatus::Wait);
    return true;
}

// Stop: everything queued or already decoded ahead of the playhead is Done; the position resets.
void Mixer::flush(int voice, Voice& v) {
    for (int i = 1; i < 4; i++)
        if (v.w[i].real && v.w[i].last) report(voice, v.w[i].id, BufferStatus::Done);
    while (v.count > 0) {
        report(voice, v.q[v.head].id, BufferStatus::Done);
        v.head = (v.head + 1) % kQueueMax;
        v.count--;
    }
    v.head = 0;
    v.started = v.fresh = false;
    v.pos = 0;
    v.primed = false;
    v.frac = 0;
    for (Slot& s : v.w) s = Slot();
    v.mono_y = v.bx1 = v.bx2 = v.by1 = v.by2 = 0;
}

uint32_t Mixer::play_position(int voice) const {
    if (!ok(voice) || !v_[voice].w[1].real) return 0;
    return v_[voice].w[1].index;
}
uint32_t Mixer::play_buffer(int voice) const {
    if (!ok(voice) || !v_[voice].w[1].real) return 0;
    return v_[voice].w[1].id;
}
bool Mixer::busy(int voice) const {
    if (!ok(voice)) return false;
    const Voice& v = v_[voice];
    return v.count > 0 || v.w[1].real || v.w[2].real || v.w[3].real;
}

// ---- decoding
float Mixer::decode(Voice& v, const WaveBuffer& b, uint32_t pos) {
    const int ch = v.channels;
    switch (v.format) {
    case Format::Pcm8: {
        const int8_t* d = (const int8_t*)b.data + (size_t)pos * ch;
        return ch == 2 ? (float)(d[0] + d[1]) * 128.0f : (float)d[0] * 256.0f;   // << 8, as the DSP does
    }
    case Format::Pcm16: {
        const int16_t* d = (const int16_t*)b.data + (size_t)pos * ch;
        return ch == 2 ? (float)(d[0] + d[1]) * 0.5f : (float)d[0];
    }
    case Format::Adpcm: {
        if (ch != 1) return 0.0f;   // the DSP's ADPCM is mono
        const uint8_t* fr = (const uint8_t*)b.data + (size_t)(pos / kAdpcmFrameSamples) * kAdpcmFrameBytes;
        unsigned i = pos % kAdpcmFrameSamples;
        unsigned byte = fr[1 + i / 2];
        unsigned nib = (i & 1) ? (byte & 0xF) : (byte >> 4);
        int16_t s = adpcm_sample(v.coefs, fr[0], nib, v.y1, v.y2);
        v.y2 = v.y1;
        v.y1 = s;
        return (float)s;
    }
    }
    return 0.0f;
}

// The next sample the voice would play, tagged with where it came from. Silent when nothing is queued.
Mixer::Slot Mixer::fetch(int voice, Voice& v) {
    (void)voice;
    if (v.count == 0) return Slot();
    const WaveBuffer& b = v.q[v.head];
    if (!v.started) {
        v.started = v.fresh = true;
        v.pos = 0;
        if (v.format == Format::Adpcm && b.has_context) v.y1 = b.context.y1, v.y2 = b.context.y2;
    }
    Slot s;
    s.real = true;
    s.id = b.id;
    s.index = v.pos;
    s.first = v.fresh;
    v.fresh = false;
    s.v = decode(v, b, v.pos);
    v.pos++;
    if (v.pos >= b.length) {
        if (b.loop) {
            v.pos = 0;
            if (v.format == Format::Adpcm && b.has_context) v.y1 = b.context.y1, v.y2 = b.context.y2;
        } else {
            s.last = true;
            v.head = (v.head + 1) % kQueueMax;
            v.count--;
            v.started = false;
        }
    }
    return s;
}

// Moves the playhead one input sample on: the sample it leaves may finish its buffer, the one it reaches may start one.
void Mixer::advance(int voice, Voice& v) {
    if (v.w[1].real && v.w[1].last) report(voice, v.w[1].id, BufferStatus::Done);
    v.w[0] = v.w[1], v.w[1] = v.w[2], v.w[2] = v.w[3];
    v.w[3] = fetch(voice, v);
    if (v.w[1].real && v.w[1].first) report(voice, v.w[1].id, BufferStatus::Play);
}

void Mixer::mix_voice(int voice, Voice& v, float* ml, float* mr, float (*aux)[4][kFrameSamples]) {
    if (!v.allocated || v.state != State::Play) return;
    if (!v.primed) {
        if (v.count == 0) return;
        v.w[0] = Slot();
        v.w[1] = fetch(voice, v);
        v.w[2] = fetch(voice, v);
        v.w[3] = fetch(voice, v);
        v.frac = 0;
        v.primed = true;
        if (v.w[1].real && v.w[1].first) report(voice, v.w[1].id, BufferStatus::Play);
    } else if (v.count == 0 && !v.w[1].real && !v.w[2].real && !v.w[3].real) {
        return;   // nothing queued and the history is drained
    }
    const float vol = v.volume;
    const float gl = finite_or_0(vol * (v.mix[0] + v.mix[2]));   // rear folds into the stereo output (docs/audio.md)
    const float gr = finite_or_0(vol * (v.mix[1] + v.mix[3]));
    float ag[kAuxBuses][4];
    for (int b = 0; b < kAuxBuses; b++)
        for (int c = 0; c < 4; c++) ag[b][c] = aux_active(b) ? finite_or_0(vol * v.mix[4 + 4 * b + c]) : 0.0f;
    for (int i = 0; i < (int)kFrameSamples; i++) {
        const float h0 = v.w[0].v, h1 = v.w[1].v, h2 = v.w[2].v, h3 = v.w[3].v;
        const float f = (float)v.frac;
        float s;
        switch (v.interp) {
        case Interp::None: s = h1; break;
        case Interp::Linear: s = h1 + (h2 - h1) * f; break;
        default: {   // Catmull-Rom through the four samples: a stand-in for the DSP's polyphase tables
            float c1 = 0.5f * (h2 - h0);
            float c2 = h0 - 2.5f * h1 + 2.0f * h2 - 0.5f * h3;
            float c3 = 0.5f * (h3 - h0) + 1.5f * (h1 - h2);
            s = ((c3 * f + c2) * f + c1) * f + h1;
        }
        }
        v.frac += v.step;
        while (v.frac >= 1.0) {
            v.frac -= 1.0;
            advance(voice, v);
        }
        if (v.mono_en) {
            v.mono_y = ((float)v.mono_b0 * s + (float)v.mono_a1 * v.mono_y) / 32768.0f;
            s = v.mono_y;
        }
        if (v.bq_en) {
            float y = ((float)v.bq[0] * s + (float)v.bq[1] * v.bx1 + (float)v.bq[2] * v.bx2 + (float)v.bq[3] * v.by1 +
                       (float)v.bq[4] * v.by2) / 16384.0f;
            if (!(std::fabs(y) < 1.0e6f)) y = 0.0f, v.by1 = v.by2 = 0.0f;   // unstable: reset
            v.bx2 = v.bx1, v.bx1 = s, v.by2 = v.by1, v.by1 = y;
            s = y;
        }
        ml[i] += s * gl;
        mr[i] += s * gr;
        for (int b = 0; b < kAuxBuses; b++)
            if (ag[b][0] != 0.0f || ag[b][1] != 0.0f || ag[b][2] != 0.0f || ag[b][3] != 0.0f)
                for (int c = 0; c < 4; c++) aux[b][c][i] += s * ag[b][c];
    }
}

void Mixer::mix_frame(int16_t* out) {
    float ml[kFrameSamples] = {}, mr[kFrameSamples] = {};
    float aux[kAuxBuses][4][kFrameSamples] = {};
    for (int i = 0; i < kVoices; i++) mix_voice(i, v_[i], ml, mr, aux);
    for (int b = 0; b < kAuxBuses; b++) {
        if (!aux_active(b)) continue;
        int32_t buf[4][kFrameSamples];
        int32_t* ch[4] = {buf[0], buf[1], buf[2], buf[3]};
        for (int c = 0; c < 4; c++)
            for (uint32_t i = 0; i < kFrameSamples; i++) {
                float x = aux[b][c][i];
                buf[c][i] = !(x == x) ? 0 : x > 2.0e9f ? 2000000000 : x < -2.0e9f ? -2000000000 : (int32_t)std::lrint(x);
            }
        if (aux_[b].fx) aux_[b].fx->process(ch, (int)kFrameSamples);
        if (aux_[b].fn) aux_[b].fn(aux_[b].user, b, ch, (int)kFrameSamples);
        const float r = aux_[b].ret;
        for (uint32_t i = 0; i < kFrameSamples; i++) {
            ml[i] += (float)((int64_t)buf[0][i] + buf[2][i]) * r;
            mr[i] += (float)((int64_t)buf[1][i] + buf[3][i]) * r;
        }
    }
    auto clip = [&](float x) -> int16_t {
        double y = (double)x * (double)master_;
        if (!(y == y)) return 0;
        if (y > 32767.0) return 32767;
        if (y < -32768.0) return -32768;
        return (int16_t)std::lrint(y);
    };
    for (uint32_t i = 0; i < kFrameSamples; i++) {
        out[2 * i] = clip(ml[i]);
        out[2 * i + 1] = clip(mr[i]);
    }
    frames_++;
}

}  // namespace mixer
}  // namespace albw_audio
