// Plays the game's note-by-note sounds: a sequence's commands run per track on the game's own tick clock, each note takes a
// region from the instrument bank and becomes a voice with the game's envelope, and a sink (the mixer, or a test) plays the
// voices. The command set, argument types, variables, random generator, tick timing and envelope follow the game's code
// (addresses in docs/sequencer.md); what was not read there is listed in that document and not claimed.
//
// Every number in a sequence is treated as hostile: a cursor outside the data ends its track, at most 10,000 commands run per
// track per tick (the game's own limit), the call stack holds 10 (a call or loop past it is ignored, as the game does), and a
// jump, call or open to nowhere ends the track.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "ctr_bank.h"

namespace albw_audio {

constexpr int kSeqTracks = 16;
constexpr int kSeqCallDepth = 10;           // game 0x56DF4C: a call past 10 frames is ignored
constexpr int kSeqCommandsPerTick = 10000;  // game 0x417084: the loop's cap, then the track waits for the next tick
constexpr int kSeqEnvTicksPerFrame = 5;     // game 0x41D0E8: each audio frame steps every envelope five ticks
constexpr int kSeqVars = 16;

// The tables the envelope needs: the attack's per-tick multiplier and the sustain levels in tenths of a decibel, 128 of each.
// The values are the game's; they are never committed. `from_game_code` reads them from the player's own code.bin (addresses
// in docs/sequencer.md). `defaults` is for tests and tools only: its steepest 18 attack steps are an approximation (the real ones
// are never committed), so nothing that plays for a player may use it; play paths take the tables from `from_game_code` or play nothing.
struct SeqTables {
    float attack_rate[128];
    int16_t sustain_level[128];
    static SeqTables defaults();
    static bool from_game_code(const uint8_t* code, size_t size, SeqTables* out);
};

// Linear amplitude for an envelope value (tenths of a decibel; game 0x56A148, 0x413ADC).
float seq_amplitude(float value, bool attack_instant);

// The game's random generator (game 0x4137E4): a linear congruential step on a 32-bit state, the high 16 bits out.
struct SeqRandom {
    uint32_t state = 0;
    uint32_t next() { state = state * 0x0019660Du + 0x3C6EF35Fu; return state >> 16; }
};

// The envelope (game 0x40E2D0..0x40E4DC): five states, the value in tenths of a decibel from -904 up to 0.
class SeqEnvelope {
public:
    enum State : uint8_t { Attack = 0, Hold = 1, Decay = 2, Sustain = 3, Release = 4 };
    void init(const SeqTables* t);
    void set_attack(int i);
    void set_decay(int i);
    void set_sustain(int i);
    void set_hold(int i);
    void set_release(int i);
    void update(int ticks);
    void release() { state_ = Release; }
    State state() const { return state_; }
    float value() const { return value_; }
    float amplitude() const { return seq_amplitude(value_, state_ == Attack && attack_rate_ == 0.0f); }
    bool finished() const { return state_ == Release && value_ <= -904.0f; }

private:
    const SeqTables* t_ = nullptr;
    State state_ = Attack;
    float value_ = -904.0f, attack_rate_ = 0, decay_rate_ = 65535.0f, release_rate_ = 65535.0f;
    uint8_t sustain_ = 127;
    uint16_t hold_ticks_ = 0, hold_left_ = 0;
};

// What plays the voices.
class SeqSink {
public:
    virtual ~SeqSink() {}
    // A voice for the wave `wave_index` of the wave archive item `archive_item`; 0 if none could be had.
    virtual uint32_t voice_start(uint32_t archive_item, uint32_t wave_index, int priority) = 0;
    // Once per frame while the voice sounds: linear volume, pitch as a ratio of the wave's own rate, pan -1 (left) to 1 (right).
    virtual void voice_update(uint32_t handle, float volume, float pitch, float pan) = 0;
    virtual void voice_stop(uint32_t handle) = 0;
    // False once the voice has ended by itself (its wave finished) or was taken away.
    virtual bool voice_alive(uint32_t handle) = 0;
};

// Variables shared by every sequence (variables 16..31).
struct SeqGlobals {
    int16_t vars[kSeqVars];
    SeqRandom rng;
    SeqGlobals() { for (int16_t& v : vars) v = -1; }
};

struct SeqStats {
    uint32_t commands[256 + 256] = {};   // by opcode; an 0xF0 extension counts at 256 + its second byte
    uint32_t unknown_opcodes = 0;        // opcodes the game's dispatch has no case for
    uint32_t ticks = 0, frames = 0, notes = 0, notes_dropped = 0, peak_voices = 0;
    uint32_t ended_tracks = 0, runaway_ticks = 0, call_overflows = 0, bad_jumps = 0;
};

class Sequencer {
public:
    struct Config {
        const uint8_t* code = nullptr;   // the sequence file's command bytes
        size_t code_size = 0;
        uint32_t start = 0;
        uint32_t track_mask = 0xFFFF;    // the tracks the sequence may open
        const Bank* const* banks = nullptr;   // the instrument banks, selected by the bank command
        int bank_count = 0;
        const SeqTables* tables = nullptr;
        SeqSink* sink = nullptr;
        SeqGlobals* globals = nullptr;   // null: private ones
        int priority = 64;
    };

    Sequencer();
    bool start(const Config& c);
    // One audio frame (160 samples): the ticks that fit, then the envelopes and voices.
    void run_frame();
    void stop();
    // Every track has ended and the voices have played out.
    bool finished() const { return !running_ && voices_.empty(); }
    bool tracks_done() const { return !running_; }
    const SeqStats& stats() const { return stats_; }
    uint32_t tempo() const { return tempo_; }
    uint32_t timebase() const { return timebase_; }
    int16_t player_var(int i) const { return vars_[i & 15]; }
    int16_t track_var(int track, int i) const { return tracks_[track & 15].vars[i & 15]; }
    uint32_t track_cursor(int track) const { return tracks_[track & 15].cursor; }
    bool track_active(int track) const { return tracks_[track & 15].active; }
    size_t voice_count() const { return voices_.size(); }
    SeqGlobals* globals() { return globals_; }

    // One tick of every track (exposed so the timing can be tested apart from the frame clock).
    void run_tick();
    // The tick clock for one frame, with the ticks it ran counted (test and timing use).
    uint32_t ticks_this_frame() const { return frame_ticks_; }

private:
    struct Sweep {
        int cur = 0, target = 0, dur = 0, elapsed = 0;
        int value() const;
        void set(int v, int d) { cur = value(); target = v; dur = d; elapsed = 0; }
        void tick() { if (elapsed < dur) elapsed++; }
    };
    struct Voice {
        uint32_t handle = 0;
        SeqEnvelope env;
        int key = 60, root_key = 60;
        float tune = 1.0f, base_volume = 0, pan = 0;
        int length = -1;            // ticks left, -1 for none
        bool ignore_note_off = false;
        int track = -1;             // the track it belongs to, -1 once the track closed
        int bank = 0;
    };
    struct Frame { uint32_t cursor; uint8_t type, count; };   // type 0 call, 1 loop
    struct Track {
        bool active = false, cond = false, note_wait = true, tie = false, mono = false, porta = false, pedal = false, mute = false;
        bool wait_note = false;
        uint32_t cursor = 0;
        int wait = 0, program = 0, bank_sel = 0;
        int transpose = 0, bend_range = 2, priority = 64, velocity_range = 127, pan_init = 0, porta_key = 0, porta_time = 0;
        int attack = 0xFF, decay = 0xFF, sustain = 0xFF, release = 0xFF, hold = 0xFF;
        Sweep vol = {127, 127, 0, 0}, vol2 = {127, 127, 0, 0};   // a track starts at full volume (not checked in the game's code)
        Sweep pan, bend;
        float lfo_depth = 0, lfo_speed = 0;
        int lfo_type = 0, lfo_range = 1, lfo_delay = 0;
        float sweep_pitch = 0;
        Frame stack[kSeqCallDepth];
        int depth = 0;
        int16_t vars[kSeqVars];
    };

    // The parser (game 0x56E5D0) and executor (game 0x56D830).
    bool parse_one(int ti);
    void execute(int ti, uint32_t cmd, uint32_t arg, uint32_t extra);
    int32_t read_arg(int ti, int type);
    uint8_t next(int ti);
    int16_t* variable(int ti, int idx);
    void note_on(int ti, int key, int vel, int len, bool tie);
    void track_tick(int ti);
    void channel_tick(int ti);
    bool track_has_voices(int ti) const;
    void close_track(int ti);
    void jump(int ti, uint32_t off);
    void end_track(int ti);
    void open_track(int from, int n, uint32_t off);
    void update_voices();
    bool rate(float* ticks_per_ms) const;

    Config c_;
    SeqGlobals own_globals_;
    SeqGlobals* globals_ = &own_globals_;
    Track tracks_[kSeqTracks];
    std::vector<Voice> voices_;
    int16_t vars_[kSeqVars];
    uint32_t tempo_ = 120, timebase_ = 48;
    int player_volume_ = 127;
    float carry_ = 0.0f, ratio_ = 1.0f;
    bool running_ = false;
    uint32_t frame_ticks_ = 0;
    SeqStats stats_;
};

}  // namespace albw_audio
