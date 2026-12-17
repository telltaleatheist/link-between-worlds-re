#include "seq_math.h"

#include <cmath>
#include <cstring>

#include "../../crt/arm_arith.h"
#include "../../crt/game_sine.h"

namespace albw_audio {
namespace {

uint32_t bits_of(float f) { uint32_t b; std::memcpy(&b, &f, 4); return b; }

// The two pitch tables (game 0x6BB440: 12 floats, 0x6BB470: 256 floats): float(2^(i/12)) and float(2^(j/3072)).
struct PitchTables {
    float semi[12], fine[256];
    PitchTables() {
        for (int i = 0; i < 12; i++) semi[i] = (float)std::pow(2.0, (double)i / 12.0);
        for (int j = 0; j < 256; j++) fine[j] = (float)std::pow(2.0, (double)j / 3072.0);
    }
};
const PitchTables& pitch_tables() {
    static const PitchTables t;
    return t;
}

// The game's float compare patterns (vcmpe then a conditional move): a value above the top becomes the top, one below the bottom
// the bottom; a number that is not a number passes through.
float clamp_hi_lo(float x, float hi, float lo) {
    if (x > hi) return hi;
    if (x < lo) return lo;
    return x;
}

// The VFP of the game's CPU runs with denormal results flushed to zero (FPSCR flush-to-zero): so does every product here that can
// get that small.
float ftz(float x) {
    return (x > -1.17549435e-38f && x < 1.17549435e-38f) ? (std::signbit(x) ? -0.0f : 0.0f) : x;
}

// The sine's 16-bit phase form (game 0x3E21B4): the 256-row table by the top eight bits, the next row's slope by the low eight.
float game_sin16(uint32_t u) {
    const albw_crt::GameSineRow* rows = albw_crt::game_sine_rows();
    const albw_crt::GameSineRow& r = rows[(u >> 8) & 0xFF];
    float frac = (float)(u & 0xFF) * game_float(0x3B800000u);
    float v = r.sin;
    v = v + r.dsin * frac;
    return v;
}

}  // namespace

int32_t game_sdiv(int32_t a, int32_t b) {
    if (b == 0) return 0;
    if (a == INT32_MIN && b == -1) return a;
    return a / b;
}

// ---- tables ------------------------------------------------------------------------------------------------------------------------
SoundTables SoundTables::defaults() {
    SoundTables t;
    t.amplitude[0] = 0.0f;
    for (int i = 1; i < kAmplitudeEntries; i++) t.amplitude[i] = (float)std::pow(10.0, (double)(i - 904) / 200.0);
    for (int i = 0; i < kPanEntries; i++) {
        const double u = (double)i / 256.0;
        t.pan[0][0][i] = (float)std::sqrt(1.0 - u);
        t.pan[0][1][i] = (float)std::cos(1.5707963267948966 * u);
        t.pan[0][2][i] = (float)(1.0 - u);
    }
    for (int c = 0; c < 3; c++)
        for (int i = 0; i < kPanEntries; i++) {
            if (i >= 128) t.pan[1][c][i] = t.pan[0][c][i];
            else t.pan[1][c][i] = (float)(0.8 + ((double)t.pan[0][c][128] - 0.8) * (double)i / 128.0);
        }
    return t;
}

bool SoundTables::from_game_code(const uint8_t* code, size_t size, SoundTables* out) {
    // code.bin is the code segment mapped at 0x100000; the tables sit in its read-only data after it (the segment is 0x593000 bytes
    // there, and the read-only data starts at 0x693000)
    const size_t ro = 0x593000;   // file offset of 0x693000
    auto at = [&](uint32_t addr) { return ro + (addr - 0x693000); };
    const uint32_t amp = 0x6BB870, pans[2][3] = {{0x6BC784, 0x6BCF8C, 0x6BD794}, {0x6BCB88, 0x6BD390, 0x6BDB98}};
    if (!code || size < at(0x6BDB98) + kPanEntries * 4) return false;
    SoundTables t;
    std::memcpy(t.amplitude, code + at(amp), sizeof t.amplitude);
    for (int s = 0; s < 2; s++)
        for (int c = 0; c < 3; c++) std::memcpy(t.pan[s][c], code + at(pans[s][c]), sizeof t.pan[s][c]);
    const uint32_t cut = 0x6BB410, cosa = 0x6A6D54, bq[5] = {0x6BF08C, 0x6BF4EC, 0x6BF8B6, 0x6BFD7A, 0x6C011C};
    if (size >= at(bq[4]) + 93 * 10) {
        FilterTables& f = t.filter;
        std::memcpy(f.cutoff_hz, code + at(cut), sizeof f.cutoff_hz);
        std::memcpy(f.cos_table, code + at(cosa), sizeof f.cos_table);
        std::memset(f.biquad, 0, sizeof f.biquad);
        for (int k = 0; k < 5; k++) std::memcpy(f.biquad[k], code + at(bq[k]), (size_t)kBiquadRows[k] * 10);
        f.valid = true;
    }
    *out = t;
    return true;
}

// ---- pitch --------------------------------------------------------------------------------------------------------------------------
float game_pitch_ratio(int32_t x) {   // game 0x4139B0
    int64_t angle = x;
    int64_t turns = 0;
    const int64_t diff = (int64_t)0x0BFF - angle;
    if (diff >= 0x0C00) {
        const int64_t q = diff / 3072;
        turns = -q;
        angle += q * 3072;
    }
    if (angle >= 3072) {   // angle / 0xC00 > 0 after the negation the game takes
        const int64_t n = angle / 3072;
        turns += n;
        angle -= n * 3072;
    }
    const int64_t high = angle >> 8;        // 0..11
    const int64_t low = angle - (high << 8);
    float value = 1.0f;
    if (turns > 0) {
        if (turns & 1) value = 2.0f;
        for (int64_t n = turns >> 1; n; --n) { value = ftz(value * 2.0f); value = ftz(value * 2.0f); }
    } else {
        const int64_t n0 = -turns;
        if (n0 > 0) {
            if (turns & 1) value = ftz(value * 0.5f);
            for (int64_t n = n0 >> 1; n; --n) { value = ftz(value * 0.5f); value = ftz(value * 0.5f); }
        }
    }
    const PitchTables& pt = pitch_tables();
    if (high != 0) value = ftz(value * pt.semi[high]);
    if (low != 0) value = ftz(value * pt.fine[low]);
    return value;
}

float game_db_gain(const SoundTables& t, float db) {   // game 0x413ADC
    db = clamp_hi_lo(db, 6.0f, game_float(0xC2B4CCCDu));
    const int32_t i = albw_f32_to_s32(db * 10.0f) + 0x388;
    return t.amplitude[i];
}

// ---- pan ----------------------------------------------------------------------------------------------------------------------------
PanCurve PanCurve::from_byte(uint8_t b, uint8_t byte23) {   // game 0x4140E4: the jump table
    PanCurve c;
    if (b < 9) { c.curve = (uint8_t)(b / 3); c.normalize = (uint8_t)(b % 3 >= 1); c.narrow = (uint8_t)(b % 3 == 2); }
    c.first_set = byte23;
    return c;
}

float game_pan_gain(const SoundTables& t, const PanCurve& c, OutputMode m, float pan) {   // game 0x4138A8
    pan = clamp_hi_lo(pan, 1.0f, -1.0f);
    float u = pan + 1.0f;
    u = u * 0.5f;
    const int set = (c.first_set == 0 && m == OutputMode::Surround) ? 1 : 0;
    const float* tab = t.pan[set][c.curve % 3];
    float f = 0.5f;
    f = f + u * 256.0f;
    int32_t idx = albw_f32_to_s32(f);
    if (idx < 0) idx = 0;
    if (idx > 256) idx = 256;
    float v = tab[idx];
    if (c.normalize) v = v / tab[128];
    if (c.narrow) {
        if (v > 1.0f) return 1.0f;
        if (v < -1.0f) return -1.0f;
        return v;
    }
    if (v > 2.0f) return 2.0f;
    if (v < -1.0f) return -1.0f;
    return v;
}

float game_rear_gain(const SoundTables& t, const PanCurve& c, float x) {   // game 0x413BA4
    x = clamp_hi_lo(x, 2.0f, 0.0f);
    float s = x * 0.5f;
    float f = 0.5f;
    f = f + s * 256.0f;
    int32_t idx = albw_f32_to_s32(f);
    if (idx < 0) idx = 0;
    if (idx > 256) idx = 256;
    float v = t.pan[0][c.curve % 3][idx];
    return clamp_hi_lo(v, 2.0f, 0.0f);
}

namespace {
// The game compares a send's bits as a signed integer first (anything above 1.0, not-a-numbers included, is 1.0), then the value
// against zero (game 0x414080..0x4140B4).
float send_clamp(float v) {
    if ((int32_t)bits_of(v) > 0x3f800000) return 1.0f;
    if (v <= 0.0f || !(v == v)) return 0.0f;
    return v;
}
}  // namespace

void game_mix_matrix(const SoundTables& t, const VoiceMix& v, OutputMode m, int index, float out[12]) {   // game 0x414038
    float s20;   // the main send, 0..1
    if (v.send_main > 1.0f) s20 = 1.0f;
    else if (!(v.send_main < 0.0f)) s20 = v.send_main;
    else s20 = 0.0f;
    const float s21 = send_clamp(v.send_a), s22 = send_clamp(v.send_b);
    float s16 = 0.0f, s17 = 0.0f, s18 = 0.0f, s19 = 0.0f;
    const PanCurve& pc = v.curve;
    const float zero = 0.0f;
    bool done = false;
    if (m == OutputMode::Mono) {
        s16 = s17 = game_pan_gain(t, pc, m, zero);
    } else if (m == OutputMode::Stereo || m == OutputMode::Surround) {
        if (v.channels > 1 && v.stereo_source == 1) {
            if (index == 0) s17 = game_pan_gain(t, pc, m, v.pan);
            else if (index == 1) { s17 = s16; s16 = game_pan_gain(t, pc, m, zero - v.pan); }
            else done = true;
        } else {
            s16 = v.pan;
            if (v.channels == 2) {
                if (index == 0) s16 = s16 - 1.0f;
                else if (index == 1) s16 = s16 + 1.0f;
            }
            const float p = s16;
            s17 = game_pan_gain(t, pc, m, p);
            s16 = game_pan_gain(t, pc, m, zero - p);
        }
        (void)done;
    }
    if (m == OutputMode::Mono || m == OutputMode::Stereo) {
        s18 = game_rear_gain(t, pc, 0.0f);
        s19 = game_rear_gain(t, pc, 2.0f);
    } else if (m == OutputMode::Surround) {
        s18 = game_rear_gain(t, pc, v.span);
        s19 = game_rear_gain(t, pc, 2.0f - v.span);
    }
    const float s1 = s18 * s17, s2 = s18 * s16, s0 = s19 * s16, s3 = s19 * s17;
    out[0] = s1 * s20;
    out[4] = s21 * s1;
    out[1] = s2 * s20;
    out[5] = s21 * s2;
    out[11] = s22 * s0;
    out[8] = s22 * s1;
    out[9] = s22 * s2;
    out[10] = s22 * s3;
    out[2] = s3 * s20;
    out[3] = s0 * s20;
    out[6] = s21 * s3;
    out[7] = s21 * s0;
}

// ---- the LFO ------------------------------------------------------------------------------------------------------------------------
void Lfo::start(const LfoSlot& s) {
    cfg = s;
    restart();
}

void Lfo::restart() {   // game 0x41D66C
    counter = 0;
    acc = 0.0f;
    cached = 1.0f;
    started = false;
    wrapped = false;
}

void Lfo::step(uint32_t ms) {   // game 0x41D698
    int32_t d = (int32_t)ms;
    const uint32_t cur = counter, lim = cfg.delay;
    if (cur < lim) {
        const uint32_t nc = cur + (uint32_t)d;
        if (nc <= lim) { counter = nc; return; }
        d = d - (int32_t)(lim - cur);
        counter = lim;
    }
    if (!(cfg.speed > 0.0f)) return;
    if (!started) {
        started = true;
        acc = (float)cfg.phase * game_float(0x3C010204u);
    }
    const float s2 = (float)d * game_float(0x3A83126Fu);
    float a = acc;
    a = albw_f32_canon(a + cfg.speed * s2);
    const int32_t trunc_a = albw_f32_to_s32(a);
    wrapped = (int32_t)bits_of(a) >= 0x3f800000;
    a = albw_f32_canon(a - (float)trunc_a);
    acc = a;
}

float Lfo::value(SeqRandom& rng) {   // game 0x56F090
    if (cfg.depth == 0.0f) return 0.0f;
    if (cfg.delay > counter) return 0.0f;
    float gain;
    const uint8_t mode = cfg.curve;
    if (mode > 4) {
        gain = 1.0f;
    } else if (mode != 4) {
        gain = curve(mode, acc, rng);
    } else if (!wrapped) {
        gain = cached;
    } else {
        gain = curve(mode, acc, rng);
        cached = gain;
    }
    gain = cfg.depth * gain;
    return (float)cfg.range * gain;
}

float Lfo::curve(uint8_t mode, float x, SeqRandom& rng) {
    switch (mode) {
    case 0: {   // game 0x41376C: the sine, by a 16-bit phase
        float p = x * 65536.0f;
        return game_sin16(albw_f32_to_u16(p));   // vcvt.u32.f32, uxth
    }
    case 1: {   // game 0x413708: four straight segments, offset + slope * x
        static const float slope[5] = {4.0f, -4.0f, -4.0f, 4.0f, 4.0f}, offset[5] = {0.0f, 2.0f, 2.0f, -4.0f, 0.0f};   // game 0x6BB330
        float p = x * 4.0f;
        uint32_t i = albw_f32_to_u32(p);
        if (i > 4) i = 4;   // FIX (A): the table has five entries (docs/fixes.md)
        float v = offset[i];
        v = v + slope[i] * x;
        return v;
    }
    case 2: return x;   // game 0x413768: the phase itself
    case 3: return (int32_t)bits_of(x) < 0x3f000000 ? 0.0f : 1.0f;   // game 0x4136EC: a square
    default: {          // game 0x4136CC: a random value, 16 bits of the generator over 65535
        const float f = (float)rng.next();
        return f * game_float(0x37800080u);
    }
    }
}

// ---- sweeps -------------------------------------------------------------------------------------------------------------------------
uint8_t game_sweep_u8(uint8_t start, uint8_t target, int16_t duration, int16_t elapsed) {
    if (elapsed >= duration) return target;
    const int32_t r = game_sdiv(((int32_t)target - (int32_t)start) * (int32_t)elapsed, duration) + start;
    return (uint8_t)(r & 0xFF);
}
int8_t game_sweep_s8(int8_t start, int8_t target, int16_t duration, int16_t elapsed) {
    if (elapsed >= duration) return target;
    const int32_t r = game_sdiv(((int32_t)target - (int32_t)start) * (int32_t)elapsed, duration) + start;
    return (int8_t)(uint8_t)(r & 0xFF);
}

// ---- portamento ---------------------------------------------------------------------------------------------------------------------
float Porta::pitch() const {   // game 0x41CF84
    if (offset != 0.0f && total > elapsed) return ((float)(total - elapsed) * offset) / (float)total;
    return 0.0f;
}
void Porta::step(int ms) {   // game 0x41D0B0
    if (running) advance(ms);
}
void Porta::advance(int n) {   // game 0x41CA24
    const int32_t e = (int32_t)((uint32_t)elapsed + (uint32_t)n);
    elapsed = e > total ? total : e;
}

// ---- the clock ----------------------------------------------------------------------------------------------------------------------
uint64_t game_f2u64(float x) {   // game 0x6920B0; FIX (A): a value the helper reports as an error is 0 here (docs/fixes.md)
    if (!(x >= 1.0f)) return 0;
    if (x >= 18446744073709551616.0f) return UINT64_MAX;
    return (uint64_t)x;
}
float TickRate::first() const {
    float s = (float)timebase_times_tempo;
    s = s * ratio;
    return s * game_float(0x378BCF65u);
}
float TickRate::later() const {
    float s = (float)timebase_times_tempo;
    s = s * game_float(0x378BCF65u);
    return s * ratio;
}

// ---- a track's push to its channels -------------------------------------------------------------------------------------------------
void game_track_push(const TrackIn& t, const PlayerIn& p, ChannelPush* out) {   // game 0x417200
    const float inv127cubed = game_float(0x35030C28u), inv128 = game_float(0x3C000000u), inv63 = game_float(0x3C820821u), inv127 = game_float(0x3C010204u);
    const uint32_t prod = (uint32_t)t.vol_a * (uint32_t)t.vol_b;
    const uint32_t all = prod * (uint32_t)p.volume_sweep;
    float s2 = t.vol_f * p.volume;
    float s0 = (float)all;
    s0 = s0 * inv127cubed;
    s0 = s0 * s0;
    const float s17 = s2 * s0;
    // the bend
    float s3 = (float)(int32_t)t.bend_sweep;
    s3 = s3 * inv128;
    const float s19 = p.pitch * t.rate_f;
    const float s18 = s3 * (float)t.bend_range;
    // the pan
    float s22 = (float)(int32_t)t.pan_sweep * inv63;
    s22 = clamp_hi_lo(s22, 1.0f, -1.0f);
    float pr = t.pan_range * p.pan_range;
    float s16 = t.pan + p.pan;
    s16 = s16 + s22 * pr;
    // the surround pan
    float sw = (float)(int32_t)t.span_sweep * inv63;
    sw = clamp_hi_lo(sw, 2.0f, 0.0f);
    int8_t type = p.biquad_type == -1 ? t.biquad_type : p.biquad_type;
    float s23 = p.biquad_type != -1 ? p.lowpass : t.lowpass;
    float s1 = t.span + p.span;
    const float s20 = sw + s1;
    const float s21 = t.f104 + p.f24;
    float s25 = -(1.0f) + (float)t.send_main_byte * inv127;
    const float s22b = s25 + p.send_main;
    out->volume = s17;
    out->bend = s18;
    out->rate = s19;
    out->pan = s16;
    out->span = s20;
    out->f148 = s21;
    out->lowpass = s23;
    out->biquad_type = type;
    out->send_main = s22b;
    for (int i = 0; i < 2; i++) {
        float v = p.send[i];
        v = v + (float)t.send_byte[i] * inv127;
        out->send[i] = v;
    }
}


float game_main_send_value(float a) {   // game 0x413F7C
    const float v = albw_f32_canon(a + 1.0f);
    return v < 0.0f ? 0.0f : v;
}

// ---- a wave or stream sound's track to its voices (game 0x41A728) -------------------------------------------------------------------
void game_sound_voice(const SoundTrackIn& t, const SoundPlayerIn& p, int channel, SoundVoiceOut* out) {
    const float k127 = game_float(0x3C010204u), k63 = game_float(0x3C820821u), k64 = game_float(0x3C800000u);   // 0x41A9BC, 0x41A9C8, 0x41A9CC
    const float one = 1.0f;
    const float vol = (float)t.volume;
    const float s0 = albw_f32_canon((vol * k127) * p.volume);
    const float volume = albw_f32_canon(t.volume_f * s0);
    const float pitch = albw_f32_canon(p.pitch2 * p.pitch);
    const int pan_adj = t.pan <= 1 ? (int)t.pan - 0x3F : (int)t.pan - 0x40;
    float s2 = p.pan;
    { const float prod = (float)pan_adj * k63; s2 = albw_f32_canon(s2 + prod); }
    const float pan = albw_f32_canon(t.pan_f + s2);
    float sp = t.span_f;
    if (t.span > 0x3F) { const float prod = (float)((uint32_t)t.span + 1u) * k64; sp = albw_f32_canon(sp + prod); }
    else { const float prod = (float)t.span * k63; sp = albw_f32_canon(sp + prod); }
    const float span = albw_f32_canon(p.span + sp);
    const float send_off = albw_f32_canon(p.f24 + (float)t.send_c * k64);
    const bool own = p.biquad != -1;
    const float lowpass_raw = own ? p.lowpass : albw_f32_canon((float)t.lowpass * k127);
    const int8_t biquad = own ? p.biquad : (int8_t)t.biquad;
    const float a = ((float)p.send_main_byte * k127) - one;
    const float b = ((float)t.send_main * k127) - one;
    const float s19 = albw_f32_canon(b + albw_f32_canon(a + p.send_main));
    float arr[2];
    for (int i = 0; i < 2; i++) {
        float v = albw_f32_canon(p.send[i] + 0.0f);
        { const float prod = (float)p.send_byte[i] * k127; v = albw_f32_canon(v + prod); }
        { const float prod = (float)t.send[i] * k127; v = albw_f32_canon(v + prod); }
        arr[i] = v;
    }
    auto floor0 = [](float x) { return x < 0.0f ? 0.0f : x; };
    out->volume = floor0(volume);
    out->pitch = pitch;
    out->span = span;
    out->send_off = send_off;
    float lp = lowpass_raw;
    if (lp > 1.0f) lp = 1.0f;
    else if (lp < 0.0f) lp = 0.0f;
    out->lowpass = lp;
    out->biquad = biquad;
    out->send_main = game_main_send_value(s19);
    out->send[0] = floor0(arr[0]);
    out->send[1] = floor0(arr[1]);
    out->pan_set = t.channels == 1 || t.channels == 2;
    out->pan = !out->pan_set ? 0.0f : t.channels == 1 ? pan : channel == 0 ? albw_f32_canon(pan - one) : channel == 1 ? albw_f32_canon(pan + one) : pan;
}

// ---- a voice's filters ----------------------------------------------------------------------------------------------------------------
uint32_t game_lowpass_hz(const FilterTables& f, float x) {   // game 0x413810
    const float one = game_float(0x3F800000u), zero = 0.0f;
    const int32_t k90 = (int32_t)0x3F666666u, k_low = (int32_t)0x3E0ADE7Fu;
    int32_t bits;
    if (x > one) {
        x = one;
    } else if (x < zero) {
        return 0x50;                                                  // blo: below zero only (a number that is not a number goes on)
    } else {
        std::memcpy(&bits, &x, 4);
        if (bits < k_low) return 0x50;
    }
    std::memcpy(&bits, &x, 4);
    if (k90 <= bits) return 0x3E80;
    const float s1 = game_float(0x3E0ADE7Fu), s2 = game_float(0x41EFFFFFu);
    float d = x - s1;
    d = d * s2;
    const int32_t i = albw_f32_to_s32(d);
    return f.cutoff_hz[(uint32_t)i < 23u ? (uint32_t)i : 0u];
}

float game_cos_turn(const FilterTables& f, float x) {   // game 0x3E2230
    x = x < 0.0f ? -x : (x == 0.0f ? 0.0f : x);
    const float turn = game_float(0x47800000u);
    int32_t bits;
    std::memcpy(&bits, &x, 4);
    for (int n = 0; bits >= (int32_t)0x47800000u && n < 1000; n++) { x = x - turn; std::memcpy(&bits, &x, 4); }
    const uint32_t u = albw_f32_to_u16(x);   // vcvt.u32.f32, the low 16 bits
    const float whole = (float)u;
    const float frac = x - whole;
    const float* row = f.cos_table[u & 0xFFu];
    float v = row[1];
    { const float prod = frac * row[3]; v = v + prod; }
    return v;
}

void game_mono_filter(const FilterTables& f, uint32_t hz, int16_t* b0, int16_t* a1) {   // game 0x3DE458
    if (hz > 0x3E80u) hz = 0x3E80u;
    const float k = game_float(0x3C03126Fu), two = 2.0f, one = 1.0f, q15 = 32768.0f;
    float s0 = (float)hz;
    s0 = s0 * k;
    s0 = game_cos_turn(f, s0);
    const float c = two - s0;
    float t;
    { const float prod = c * c; t = prod - one; }
    const float sq = std::sqrt(t);
    const float n = sq - c;
    const float s1 = n * q15;
    const float s0b = n + one;
    const float s2 = s0b * q15;
    *a1 = (int16_t)(-albw_f32_to_s32(s1));
    *b0 = (int16_t)albw_f32_to_s32(s2);
}

bool game_biquad(const FilterTables& f, int type, float x, int16_t out[5]) {
    if (type < 1 || type > 5) return false;
    int32_t row;
    if (type == 1) {
        row = albw_f32_to_s32(x * 111.0f);
    } else if (type == 2) {
        row = albw_f32_to_s32(x * 96.0f);
    } else {
        const float two = 2.0f;
        float s0 = two - x;
        s0 = s0 * x;
        row = albw_f32_to_s32(s0 * (type == 3 ? 121.0f : 92.0f));
    }
    const int32_t top = kBiquadRows[type - 1] - 1;
    row = row > top ? top : row < 0 ? 0 : row;
    for (int i = 0; i < 5; i++) out[i] = f.biquad[type - 1][row][i];
    return true;
}

void game_voice_filter(const FilterTables& f, float value, float lowpass, uint8_t type, VoiceFilter* out) {   // game 0x414730
    *out = VoiceFilter();
    if (!f.valid) return;
    const uint32_t hz = game_lowpass_hz(f, value);
    if (hz < 0x3E80u) {
        out->mono = true;
        game_mono_filter(f, hz, &out->mono_b0, &out->mono_a1);
    }
    if (type >= 1 && type <= 5 && !(lowpass <= 0.0f)) out->biquad = game_biquad(f, type, lowpass, out->bq);
}

}  // namespace albw_audio
