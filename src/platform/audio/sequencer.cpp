// The sequencer: docs/sequencer.md has every game address behind it and what each part was checked against.
#include "sequencer.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace albw_audio {
namespace {

template <typename T> T clampv(T v, T lo, T hi) { return v < lo ? lo : v > hi ? hi : v; }

constexpr float kStartValue = -904.0f;   // game 0x6C04C0 (-90.4) times 10 (0x40E2D0)
constexpr double kFrameBudget = 1310720000.0;   // 160 samples of the DSP clock, scaled by 1000 (game 0x41B6B8)
constexpr double kClock = 268111856.0;          // the ARM11 clock (game 0x41B83C)
constexpr float kInvClock = 3.72979e-09f;       // game 0x41B840

float rate_for(int i) {   // the decay and release rates, tenths of a decibel per tick (game 0x40E318, 0x40E4DC)
    if (i == 0x7F) return 65535.0f;
    if (i == 0x7E) return 24.0f;
    if (i < 0x32) return ((float)(1 + 2 * i) * 0.0078125f) * 0.2f;
    return (60.0f / (float)(0x7E - i)) * 0.2f;
}

int32_t sdiv(int32_t a, int32_t b) {   // the game's signed divide (0x1104E4): truncates toward zero
    if (b == 0) return 0;
    if (a == INT32_MIN && b == -1) return a;
    return a / b;
}
int32_t srem(int32_t a, int32_t b) {
    if (b == 0 || (a == INT32_MIN && b == -1)) return 0;
    return a % b;
}

// The opcodes the game's dispatch (0x56D830) has a case for, past the parser's own; every other one falls to its default.
bool known_opcode(uint32_t c) {
    if (c == 0x81 || c == 0x88 || c == 0x89 || c == 0x8A) return true;
    if (c >= 0xB0 && c <= 0xB6) return true;
    if (c == 0xBD || c == 0xBE || c == 0xBF) return true;
    if (c >= 0xC0 && c <= 0xDD) return true;
    return c == 0xDF || c == 0xE0 || c == 0xE1 || c == 0xE3 || c == 0xE4 || c == 0xFB || c == 0xFC || c == 0xFD;
}
// The extensions (0xF0 then a byte) the game's dispatch has a case for.
bool known_extension(uint32_t b) {
    if (b >= 0x80 && b <= 0x8B) return true;
    if (b >= 0x90 && b <= 0x95) return true;
    if (b >= 0xA0 && b <= 0xA2) return true;
    if (b >= 0xA4 && b <= 0xB1) return true;
    return b >= 0xE0 && b <= 0xE6;
}

}  // namespace

SeqTables SeqTables::defaults() {
    SeqTables t;
    for (int i = 0; i < 128; i++) {
        // i < 109: ((255 - i) / 256) ^ (1/5) (matches the game's table to float rounding). Above it the game's steps are 19
        // small integers; here a smooth fall-off stands in for them.
        if (i < 109) t.attack_rate[i] = std::pow((float)(255 - i) / 256.0f, 0.2f);
        else if (i == 127) t.attack_rate[i] = 0.0f;
        else t.attack_rate[i] = std::pow(147.0f * std::pow(1.0f / 147.0f, (float)(i - 108) / 18.0f) / 256.0f, 0.2f);
        t.sustain_level[i] = i < 3 ? (int16_t)(-723 + i) : (int16_t)std::lround(400.0 * std::log10((double)i / 127.0));
    }
    return t;
}

bool SeqTables::from_game_code(const uint8_t* code, size_t size, SeqTables* out) {
    // the code section is mapped at 0x100000; the tables sit at 0x6C05C4 (floats) and 0x6C04C4 (16-bit)
    const size_t a = 0x6C05C4 - 0x100000, s = 0x6C04C4 - 0x100000;
    if (!code || size < a + 128 * 4 || size < s + 128 * 2) return false;
    SeqTables t;
    for (int i = 0; i < 128; i++) {
        memcpy(&t.attack_rate[i], code + a + 4 * i, 4);
        t.sustain_level[i] = (int16_t)(code[s + 2 * i] | code[s + 2 * i + 1] << 8);
    }
    *out = t;
    return true;
}

float seq_amplitude(float value, bool attack_instant) {
    float db = attack_instant ? 0.0f : value * 0.1f;   // game 0x56A148
    if (db > 6.0f) db = 6.0f;                            // 0x413ADC
    else if (db < -90.4f) db = -90.4f;
    const int idx = (int)(db * 10.0f) + 904;
    if (idx <= 0) return 0.0f;
    return std::pow(10.0f, (float)(idx - 904) / 200.0f);   // the game's table (0x6BB870), to float rounding
}

// ---- envelope ----------------------------------------------------------------------------------------------------------
void SeqEnvelope::init(const SeqTables* t) {
    t_ = t;
    state_ = Attack;
    value_ = kStartValue;
    attack_rate_ = t ? t->attack_rate[127] : 0.0f;
    decay_rate_ = release_rate_ = 65535.0f;
    sustain_ = 127;
    hold_ticks_ = hold_left_ = 0;
}
void SeqEnvelope::set_attack(int i) { if (t_) attack_rate_ = t_->attack_rate[i & 127]; }
void SeqEnvelope::set_decay(int i) { decay_rate_ = rate_for(i & 127); }
void SeqEnvelope::set_release(int i) { release_rate_ = rate_for(i & 127); }
void SeqEnvelope::set_sustain(int i) { sustain_ = (uint8_t)(i & 127); }
void SeqEnvelope::set_hold(int i) {
    const uint32_t sq = (uint32_t)((i + 1) * (i + 1));   // game 0x40E4BC: (hold + 1)^2 / 4 in 16 bits
    hold_ticks_ = (uint16_t)((sq & 0x3FFFF) >> 2);
}

void SeqEnvelope::update(int ticks) {
    switch (state_) {
    case Attack:
        for (int k = 0; k < ticks; k++) {
            value_ = value_ * attack_rate_;
            uint32_t bits;
            memcpy(&bits, &value_, 4);
            if (bits >= 0xBD000000u) continue;   // still louder than 1/32 of a tenth-decibel below full
            value_ = 0.0f;
            state_ = Hold;
            hold_left_ = hold_ticks_;
            return;
        }
        return;
    case Hold: {
        if ((int)hold_left_ > ticks) { hold_left_ = (uint16_t)(hold_left_ - ticks); return; }
        ticks -= hold_left_;
        hold_left_ = 0;
        state_ = Decay;
    }   // fall through
    case Decay: {
        const float level = (float)(t_ ? t_->sustain_level[sustain_] : 0);
        value_ = value_ - decay_rate_ * (float)ticks;
        if (!(value_ < level)) return;   // the game's compare also holds when the value is not a number
        value_ = level;
        state_ = Sustain;
        return;
    }
    case Sustain:
        return;
    case Release:
        value_ = value_ - release_rate_ * (float)ticks;
        return;
    }
}

// ---- sequencer ---------------------------------------------------------------------------------------------------------
int Sequencer::Sweep::value() const {
    if (elapsed >= dur) return target;
    return cur + sdiv((target - cur) * elapsed, dur);
}

Sequencer::Sequencer() { for (int16_t& v : vars_) v = -1; }

bool Sequencer::start(const Config& c) {
    stop();
    if (!c.code || !c.sink || !c.tables || c.start >= c.code_size) return false;
    c_ = c;
    globals_ = c.globals ? c.globals : &own_globals_;
    for (Track& t : tracks_) { t = Track(); for (int16_t& v : t.vars) v = -1; }
    voices_.clear();
    for (int16_t& v : vars_) v = -1;
    tempo_ = 120;
    timebase_ = 48;
    player_volume_ = 127;
    carry_ = 0.0f;
    ratio_ = 1.0f;
    stats_ = SeqStats();
    Track& t0 = tracks_[0];
    t0.active = true;
    t0.cursor = c.start;
    running_ = true;
    return true;
}

void Sequencer::stop() {
    if (c_.sink) for (const Voice& v : voices_) c_.sink->voice_stop(v.handle);
    voices_.clear();
    for (Track& t : tracks_) t.active = false;
    running_ = false;
}

uint8_t Sequencer::next(int ti) {
    Track& t = tracks_[ti];
    if (t.cursor >= c_.code_size) { t.cursor = (uint32_t)c_.code_size; return 0xFF; }   // off the end: the track finishes
    return c_.code[t.cursor++];
}

int16_t* Sequencer::variable(int ti, int idx) {
    if (idx < 0x10) return &vars_[idx];                          // game 0x41B9E0
    if (idx < 0x20) return &globals_->vars[idx - 0x10];
    if (idx < 0x30) return &tracks_[ti].vars[idx - 0x20];        // game 0x417118
    return nullptr;
}

int32_t Sequencer::read_arg(int ti, int type) {   // game 0x56EB4C
    switch (type) {
    case 1: return next(ti);
    case 2: { const uint32_t hi = next(ti); return (int32_t)((hi << 8 | next(ti)) & 0xFFFF); }
    case 3: {
        uint32_t v = 0;
        for (int i = 0; i < 8; i++) {   // seven bits a byte, high first; FIX (A): a runaway run of continuation bytes is cut off (docs/fixes.md)
            const uint8_t b = next(ti);
            v = (v << 7) | (b & 0x7F);
            if (!(b & 0x80)) break;
        }
        return (int32_t)v;
    }
    case 4: {
        uint32_t a = next(ti), b = next(ti);
        const int32_t lo = (int16_t)(a << 8 | b);
        a = next(ti); b = next(ti);
        const int32_t hi = (int16_t)(a << 8 | b);
        const uint32_t r = globals_->rng.next();
        return lo + (int32_t)(((hi - lo + 1) * (int32_t)r) >> 16);
    }
    case 5: {
        const int idx = next(ti);
        const int16_t* v = variable(ti, idx);
        return v ? *v : 0;
    }
    }
    return 0;
}

void Sequencer::jump(int ti, uint32_t off) {
    Track& t = tracks_[ti];
    if (off >= c_.code_size) { stats_.bad_jumps++; end_track(ti); return; }   // FIX (A): an offset outside the data ends the track (docs/fixes.md)
    t.cursor = off;
}

bool Sequencer::track_has_voices(int ti) const {
    for (const Voice& v : voices_) if (v.track == ti) return true;
    return false;
}

void Sequencer::close_track(int ti) {
    for (Voice& v : voices_) if (v.track == ti) { v.env.release(); v.track = -1; }
    tracks_[ti].active = false;
}

void Sequencer::end_track(int ti) {
    if (tracks_[ti].active) stats_.ended_tracks++;
    close_track(ti);   // game 0x4176AC: the track's voices are released
    tracks_[ti].cursor = (uint32_t)c_.code_size;
}

void Sequencer::open_track(int from, int n, uint32_t off) {   // game 0x56DEE8
    if (n < 0 || n >= kSeqTracks || n == from || !(c_.track_mask >> n & 1)) return;
    if (off >= c_.code_size) { stats_.bad_jumps++; return; }
    close_track(n);
    Track& t = tracks_[n];
    t.cursor = off;
    t.wait = 0;
    t.wait_note = false;
    t.active = true;
}

// One command of a track (game 0x56E5D0). Returns true when the track has ended.
bool Sequencer::parse_one(int ti) {
    Track& t = tracks_[ti];
    uint32_t cmd = next(ti);
    int type = 0, extra_type = 0;
    bool has_type = false, cond = true;
    uint32_t extra = 0;
    if (cmd == 0xA2) { cmd = next(ti); cond = t.cond; }
    if (cmd == 0xA3) { extra_type = 2; cmd = next(ti); }
    else if (cmd == 0xA4) { extra_type = 4; cmd = next(ti); }
    else if (cmd == 0xA5) { extra_type = 5; cmd = next(ti); }
    if (cmd == 0xA0) { cmd = next(ti); type = 4; has_type = true; }
    else if (cmd == 0xA1) { cmd = next(ti); type = 5; has_type = true; }
    stats_.commands[cmd & 0xFF]++;

    if (!(cmd & 0x80)) {   // a note: key, velocity, length
        const int vel = next(ti);
        if (!has_type) type = 3;
        const int32_t len = read_arg(ti, type);
        const int key = t.transpose + (int)cmd;
        if (!cond) return false;
        if (!t.mute) note_on(ti, clampv(key, 0, 127), vel, len > 0 ? len : -1, t.tie);
        if (t.note_wait) {
            t.wait = len;
            if (len == 0) t.wait_note = true;
        }
        return false;
    }
    switch (cmd >> 4) {
    case 0x8:
        if (cmd == 0x88) {
            const uint32_t n = next(ti);
            uint32_t off = (uint32_t)next(ti) << 16;
            off |= (uint32_t)next(ti) << 8;
            off |= next(ti);
            if (cond) execute(ti, cmd, n, off);
        } else if (cmd == 0x80) {
            if (!has_type) type = 3;
            const int32_t v = read_arg(ti, type);
            if (cond) t.wait = v;
        } else if (cmd == 0x81) {
            if (!has_type) type = 3;
            const int32_t v = read_arg(ti, type);
            if (cond) execute(ti, cmd, (uint32_t)v, 0);
        } else if (cmd == 0x89 || cmd == 0x8A) {
            uint32_t off = (uint32_t)next(ti) << 16;
            off |= (uint32_t)next(ti) << 8;
            off |= next(ti);
            if (cond) execute(ti, cmd, off, 0);
        }
        return false;
    case 0x9:
        if (cond) execute(ti, cmd, 0, 0);
        return false;
    case 0xA:
        return false;
    case 0xB: case 0xC: case 0xD: {
        if (!has_type) type = 1;
        const uint32_t v = (uint32_t)read_arg(ti, type) & 0xFF;
        if (extra_type) extra = (uint32_t)read_arg(ti, extra_type);
        if (!cond) return false;
        execute(ti, cmd, (cmd == 0xC3 || cmd == 0xC4) ? (uint32_t)(int32_t)(int8_t)v : v, extra);
        return false;
    }
    case 0xE: {
        if (!has_type) type = 2;
        const int32_t v = read_arg(ti, type);
        if (cond) execute(ti, cmd, (uint32_t)(int32_t)(int16_t)v, 0);
        return false;
    }
    default:
        if (cmd == 0xF0) {
            const uint32_t c2 = next(ti);
            stats_.commands[256 + c2]++;
            const uint32_t hi = c2 & 0xF0;
            if (hi == 0xA0 || hi == 0xB0) {
                const uint32_t v = next(ti);
                if (cond) execute(ti, c2 + 0xF000, v, 0);
            } else if (hi == 0xE0) {
                if (!has_type) type = 2;
                const uint32_t v = (uint32_t)read_arg(ti, type) & 0xFFFF;
                if (cond) execute(ti, c2 + 0xF000, v, 0);
            } else if (hi == 0x80 || hi == 0x90) {
                const uint32_t var = next(ti);
                if (!has_type) type = 2;
                const int32_t v = (int16_t)read_arg(ti, type);
                if (cond) execute(ti, c2 + 0xF000, var, (uint32_t)v);
            }
            return false;
        }
        if (cmd == 0xFE) { t.cursor += 2; return false; }
        if (cmd == 0xFF) return cond;
        if (cond) execute(ti, cmd, 0, 0);
        return false;
    }
}

// The executor (game 0x56D830). `arg` and `extra` as the parser passes them.
void Sequencer::execute(int ti, uint32_t cmd, uint32_t arg, uint32_t extra) {
    Track& t = tracks_[ti];
    const int iarg = (int)arg;
    const int dur = (int)(int16_t)extra;   // the sweep time of the commands that take one
    if (cmd >= 0x10000) { stats_.unknown_opcodes++; return; }
    if (cmd < 0xF000 && !known_opcode(cmd)) { stats_.unknown_opcodes++; return; }   // the game's table sends these to its default
    if (cmd >= 0xF080 && cmd <= 0xF0FF) {
        if ((cmd & 0xF0) == 0x80 || (cmd & 0xF0) == 0x90) {
            int16_t* var = variable(ti, iarg);
            if (!var) return;
            const int32_t v = (int32_t)extra;   // already a sign-extended 16-bit value
            const int32_t a = *var;
            auto store = [&](int32_t r) { *var = (int16_t)r; };
            switch (cmd & 0xFF) {
            case 0x80: store(v); break;
            case 0x81: store(a + v); break;
            case 0x82: store((int32_t)(uint16_t)*var - v); break;
            case 0x83: store(a * (int32_t)(int16_t)v); break;
            case 0x84: if (v) store(sdiv(a, v)); break;
            case 0x85:
                if (v >= 0) store(v >= 32 ? 0 : (int32_t)((uint32_t)(uint16_t)*var << v));
                else store(a >> std::min(-v, 31));
                break;
            case 0x86: {
                int32_t m = v;
                const bool neg = m < 0;
                if (neg) m = (int16_t)(-m);
                int32_t r = ((m + 1) * (int32_t)globals_->rng.next()) >> 16;
                store(neg ? -r : r);
                break;
            }
            case 0x87: store((int32_t)(uint16_t)*var & v); break;
            case 0x88: store((int32_t)(uint16_t)*var | v); break;
            case 0x89: store((int32_t)(uint16_t)*var ^ v); break;
            case 0x8A: store(~v); break;
            case 0x8B: if (v) store(srem(a, v)); break;
            case 0x90: t.cond = a == v; break;
            case 0x91: t.cond = a >= v; break;
            case 0x92: t.cond = a > v; break;
            case 0x93: t.cond = a <= v; break;
            case 0x94: t.cond = a < v; break;
            case 0x95: t.cond = a != v; break;
            default: stats_.unknown_opcodes++; break;   // 0x8C..0x8F and 0x96..0x9F
            }
            return;
        }
        if (!known_extension(cmd & 0xFF)) stats_.unknown_opcodes++;
        return;   // the other extensions (0xF0A0..0xF0E6): modulation settings the sequencer does not apply (docs/sequencer.md)
    }
    switch (cmd) {
    case 0x81: if (iarg < 0x10000) t.program = iarg; break;
    case 0x88: open_track(ti, iarg, extra); break;
    case 0x89: jump(ti, arg); break;
    case 0x8A:
        if (t.depth >= kSeqCallDepth) { stats_.call_overflows++; break; }
        t.stack[t.depth++] = Frame{t.cursor, 0, 0};
        jump(ti, arg);
        break;
    case 0xB0: timebase_ = (uint32_t)iarg & 0xFF; break;   // game 0x56D8D0 stores the byte, zero included (the clock then stops)
    case 0xB1: t.hold = iarg & 0xFF; break;
    case 0xB2:
        t.mono = iarg != 0;
        if (t.mono) for (Voice& v : voices_) if (v.track == ti && v.env.state() != SeqEnvelope::Release) v.env.release();
        break;
    case 0xB3: t.velocity_range = iarg; break;
    case 0xB6: t.bank_sel = iarg; break;
    case 0xBF: break;
    case 0xC0: t.pan.set(iarg - 0x40, dur); break;
    case 0xC1: t.vol.set(iarg, dur); break;
    case 0xC2: break;   // the player's own volume (sweep)
    case 0xC3: t.transpose = (int8_t)iarg; break;
    case 0xC4: t.bend.set((int8_t)iarg, dur); break;
    case 0xC5: t.bend_range = iarg; break;
    case 0xC6: t.priority = iarg; break;
    case 0xC7: t.note_wait = iarg != 0; break;
    case 0xC8: t.tie = iarg != 0; break;
    case 0xC9: t.porta = true; t.porta_key = t.transpose + iarg; break;
    case 0xCA: t.lfo_depth = (float)iarg * 0.0078125f; break;
    case 0xCB: t.lfo_speed = (float)iarg * 0.390625f; break;
    case 0xCC: t.lfo_type = iarg; break;
    case 0xCD: t.lfo_range = iarg; break;
    case 0xCE: t.porta = iarg != 0; break;
    case 0xCF: t.porta_time = iarg; break;
    case 0xD0: t.attack = iarg; break;
    case 0xD1: t.decay = iarg; break;
    case 0xD2: t.sustain = iarg; break;
    case 0xD3: t.release = iarg; break;
    case 0xD4:
        if (t.depth >= kSeqCallDepth) { stats_.call_overflows++; break; }
        t.stack[t.depth++] = Frame{t.cursor, 1, (uint8_t)iarg};
        break;
    case 0xD5: t.vol2.set(iarg, dur); break;
    case 0xDC: t.pan_init = iarg - 0x40; break;
    case 0xDF: t.pedal = iarg >= 0x40; break;
    case 0xE1: tempo_ = (uint32_t)clampv(iarg, 0, 0x3FF); break;
    case 0xE3: t.sweep_pitch = (float)iarg * 0.015625f; break;
    case 0xFB: t.attack = t.decay = t.sustain = t.release = 0xFF; t.hold = -1; break;   // game 0x56DD7C stores 0xFFFF, which its signed compare takes as set
    case 0xFC: {   // loop end
        if (t.depth == 0) break;
        Frame& f = t.stack[t.depth - 1];
        if (f.type == 0) break;
        if (f.count != 0) {
            if (--f.count == 0) { t.depth--; break; }
        }
        t.cursor = f.cursor;
        break;
    }
    case 0xFD:   // return: loops above the call are dropped
        while (t.depth > 0) {
            Frame f = t.stack[--t.depth];
            if (f.type == 0) { t.cursor = f.cursor; break; }
        }
        break;
    default:
        break;   // cases the game's dispatch has and the sequencer does not apply (docs/sequencer.md)
    }
}

void Sequencer::note_on(int ti, int key, int vel, int len, bool tie) {
    Track& t = tracks_[ti];
    stats_.notes++;
    // The velocity is scaled by the track's velocity range over 127 (game 0x417744).
    const int v = sdiv(vel * t.velocity_range, 127);
    // A tied or mono note joins the voice already sounding on the track (game 0x417780..0x4178AC).
    if (tie || t.mono) {
        for (Voice& vc : voices_) {
            if (vc.track != ti || (!tie && vc.env.state() == SeqEnvelope::Release)) continue;
            vc.key = key;
            vc.length = len;
            vc.base_volume = ((float)v / 127.0f) * ((float)v / 127.0f);   // game 0x4177A8
            return;
        }
    }
    const Bank* bank = (t.bank_sel >= 0 && t.bank_sel < c_.bank_count) ? c_.banks[t.bank_sel] : nullptr;
    BankRegion r;
    if (!bank || !bank->find((uint32_t)t.program, (uint32_t)key, (uint32_t)v, &r)) { stats_.notes_dropped++; return; }
    const uint32_t h = c_.sink->voice_start(r.wave_archive_item, r.wave_index, c_.priority + t.priority);
    if (!h) { stats_.notes_dropped++; return; }
    Voice vc;
    vc.handle = h;
    vc.track = ti;
    vc.bank = t.bank_sel;
    vc.key = key;
    vc.root_key = r.root_key;
    vc.tune = r.tune;
    vc.length = len;
    vc.ignore_note_off = r.ignore_note_off;
    // game 0x56D75C: velocity squared times the region's volume over 127 cubed
    vc.base_volume = (float)(v * v * (int)r.volume) * (1.0f / 2048383.0f);
    vc.pan = ((float)((int)r.pan + t.pan_init - 0x40)) * (1.0f / 63.0f);
    vc.env.init(c_.tables);
    vc.env.set_attack(t.attack <= 0x7F ? t.attack : r.attack);
    vc.env.set_decay(t.decay <= 0x7F ? t.decay : r.decay);
    vc.env.set_sustain(t.sustain <= 0x7F ? t.sustain : r.sustain);
    vc.env.set_release(t.release <= 0x7F ? t.release : r.release);
    vc.env.set_hold((int16_t)t.hold <= 0x7F ? t.hold : r.hold);
    voices_.push_back(vc);
    stats_.peak_voices = std::max<uint32_t>(stats_.peak_voices, (uint32_t)voices_.size());
}

// The per-tick channel update (game 0x417614): each voice's length counts down and, at zero, the note is released.
void Sequencer::channel_tick(int ti) {
    for (Voice& v : voices_) {
        if (v.track != ti) continue;
        if (v.length > 0) v.length--;
        if (v.length == 0 && v.env.state() != SeqEnvelope::Release && !tracks_[ti].pedal && !v.ignore_note_off)
            v.env.release();
    }
}

// One tick of one track (game 0x416FB4).
void Sequencer::track_tick(int ti) {
    Track& t = tracks_[ti];
    if (!t.active) return;
    t.vol.tick(); t.vol2.tick(); t.pan.tick(); t.bend.tick();
    if (t.wait_note) {
        if (!track_has_voices(ti)) t.wait_note = false;
        else return;
    }
    if (t.wait > 0) {
        t.wait--;
        if (t.wait > 0) return;
    }
    int n = 0;
    while (true) {
        if (++n > kSeqCommandsPerTick) { stats_.runaway_ticks++; return; }
        if (parse_one(ti) || t.cursor >= c_.code_size) { end_track(ti); return; }
        if (!t.active) return;
        if (t.wait == 0 && !t.wait_note) continue;
        return;
    }
}

bool Sequencer::rate(float* per_ms) const {
    const float r = (float)(timebase_ * tempo_) * ratio_ * 1.66667e-05f;   // game 0x41B830: one sixty-thousandth
    *per_ms = r;
    return r != 0.0f;
}

void Sequencer::run_tick() {
    stats_.ticks++;
    frame_ticks_++;
    for (int i = 0; i < kSeqTracks; i++) {
        if (!tracks_[i].active) continue;
        channel_tick(i);
        track_tick(i);
    }
}

void Sequencer::update_voices() {
    for (size_t i = 0; i < voices_.size();) {
        Voice& v = voices_[i];
        v.env.update(kSeqEnvTicksPerFrame);
        const bool dead = v.env.finished() || !c_.sink->voice_alive(v.handle);
        if (dead) {
            c_.sink->voice_stop(v.handle);
            voices_.erase(voices_.begin() + (long)i);
            continue;
        }
        const Track& t = tracks_[v.track < 0 ? 0 : v.track];
        float vol = v.base_volume * v.env.amplitude();
        float semis = (float)(v.key - v.root_key);
        float pan = v.pan;
        if (v.track >= 0) {
            const float tv = (float)t.vol.value() / 127.0f, tv2 = (float)t.vol2.value() / 127.0f, pv = (float)player_volume_ / 127.0f;
            vol *= tv * tv * tv2 * tv2 * pv * pv;
            semis += (float)t.bend.value() * (float)t.bend_range / 127.0f + t.sweep_pitch;
            pan += (float)t.pan.value() / 63.0f;
        }
        pan = clampv(pan, -1.0f, 1.0f);
        c_.sink->voice_update(v.handle, vol, std::pow(2.0f, semis / 12.0f) * v.tune, pan);
        i++;
    }
}

void Sequencer::run_frame() {
    if (!running_) { update_voices(); return; }
    stats_.frames++;
    frame_ticks_ = 0;
    // The tick clock (game 0x41B66C): the time to the next tick is carried between frames; each frame has a budget, ticks
    // are paid for out of it.
    float rate_ms;
    if (rate(&rate_ms)) {
        uint64_t owed = (uint64_t)std::max(0.0, (double)(carry_ * (float)kClock / rate_ms));
        double budget = kFrameBudget;
        if ((double)owed >= budget) {
            carry_ = (float)((double)owed - budget) * rate_ms * kInvClock;
        } else {
            budget -= (double)owed;
            while (true) {
                run_tick();
                bool any = false;
                for (const Track& t : tracks_) any = any || t.active;
                if (!any) {
                    running_ = false;   // no track left: the voices are released (the game's 0x41B814 path; not read further)
                    for (Voice& v : voices_) v.env.release();
                    break;
                }
                if (!rate(&rate_ms)) break;
                const double cost = (double)(uint64_t)(kClock / rate_ms);
                if (cost < budget) { budget -= cost; continue; }
                carry_ = (float)(cost - budget) * rate_ms * kInvClock;
                break;
            }
        }
    }
    update_voices();
}

}  // namespace albw_audio
