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
#include "seq_math.h"
#include "sound_command.h"

namespace albw_audio {

constexpr int kSeqTracks = 16;
constexpr int kSeqCallDepth = 10;           // game 0x56DF4C: a call past 10 frames is ignored
constexpr int kSeqCommandsPerTick = 10000;  // game 0x417084: the loop's cap, then the track waits for the next tick
constexpr int kSeqEnvTicksPerFrame = 5;     // game 0x41D0E8: each audio frame steps every envelope five ticks
constexpr int kSeqVars = 16;

// The tables the sound library needs: the envelope's attack multiplier per tick and sustain levels in tenths of a decibel (128 of
// each), and the decibel gain and pan tables (seq_math.h). The values are the game's; they are never committed. `from_game_code`
// reads them from the player's own code.bin (addresses in docs/sequencer.md). `defaults` is for tests and tools only: its steepest
// 18 attack steps are an approximation (the real ones are never committed) and its other tables are rebuilt from their
// definitions, so nothing that plays for a player may use it; play paths take the tables from `from_game_code` or play nothing.
struct SeqTables {
    float attack_rate[128];
    int16_t sustain_level[128];
    SoundTables snd;
    static SeqTables defaults();
    static bool from_game_code(const uint8_t* code, size_t size, SeqTables* out);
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
    // The envelope in decibels (game 0x56A148): an attack with no rate is full level, otherwise a tenth of the value.
    float db() const { return (state_ == Attack && attack_rate_ == 0.0f) ? 0.0f : value_ * game_float(0x3DCCCCCDu); }
    float amplitude() const { return t_ ? game_db_gain(t_->snd, db()) : 0.0f; }
    // The release is over (game 0x41CE60): below -90.4 dB, compared as the bits of the float.
    bool finished() const { uint32_t b; const float d = db(); std::memcpy(&b, &d, 4); return state_ == Release && b > 0xC2B4CCCDu; }

private:
    const SeqTables* t_ = nullptr;
    State state_ = Attack;
    float value_ = -904.0f, attack_rate_ = 0, decay_rate_ = 65535.0f, release_rate_ = 65535.0f;
    uint8_t sustain_ = 127;
    uint16_t hold_ticks_ = 0, hold_left_ = 0;
};

// What plays the voices.
// A voice's whole mix as the game leaves it: the 12 gains (the volume folded in: main, effect bus A, effect bus B, each front left, front
// right, rear left, rear right) and the voice's two filters.
struct SeqVoiceMix {
    float gain[12];
    VoiceFilter filter;
};

class SeqSink {
public:
    virtual ~SeqSink() {}
    // A voice for the wave `wave_index` of the wave archive item `archive_item`; 0 if none could be had.
    virtual uint32_t voice_start(uint32_t archive_item, uint32_t wave_index, int priority) = 0;
    // Once per frame while the voice sounds: pitch as a ratio of the wave's own rate, and the gains of the left and right output
    // (the volume, pan curve and sends already folded in, as the game's mix matrix leaves them).
    virtual void voice_update(uint32_t handle, float pitch, float gain_left, float gain_right) = 0;
    // The same with everything the game's voice carries: the effect sends and the filters. A sink that takes only two gains keeps this.
    virtual void voice_update_mix(uint32_t handle, float pitch, const SeqVoiceMix& m) { voice_update(handle, pitch, m.gain[0], m.gain[1]); }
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
        // The sound player's byte +0x2E when the sequence starts (command 0x0B, sound_player.h SoundParams::track_byte):
        // each track takes it as it is made (+0x79, 0x0041BF28), each voice from its track (0x00417A08).
        uint8_t track_byte = 0;
        OutputMode output = OutputMode::Stereo;   // the console's sound setting (not checked: the game's byte 0x7A3AA9 is set elsewhere)
    };

    Sequencer();
    bool start(const Config& c);
    // One audio frame (160 samples): the ticks that fit, then the envelopes and voices.
    void run_frame();
    void stop();
    // The sound's command 8 as 0x0040FC8C copies it into the sequence player (sound_command.h): its pitch (+0x18), pan
    // (+0x1C), surround pan (+0x20), one-pole filter value (+0x24), biquad value and kind (+0x28, +0x2C as a byte), main
    // send (+0x30) and effect sends (+0x38, +0x3C), taken at each track's push. Its volume is the voices' gain's.
    void set_player_command(const SoundCommand& c);
    // Command 0x0B's byte (the player's +0x2E), which a track takes when it is opened (0x0041BF28).
    void set_track_byte(uint8_t b) { track_byte_ = b; }
    // Command 0x11 (0x0040FDA8): the player's +0x64, which the tempo is multiplied by.
    void set_tempo_ratio(float r) { ratio_ = r; }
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
        float tune = 1.0f, base_volume = 1.0f, pan = 0;   // the channel's +0x178, +0x16C, +0x170
        int length = -1;            // ticks left, -1 for none
        bool ignore_note_off = false;
        int track = -1;             // the track it belongs to, -1 once the track closed
        int bank = 0;
        Porta porta;                // +0x160, +0x164, +0x168, +0x133
        Lfo lfo[4];                 // +0xAC, 0x20 apart
        uint8_t lfo_type[4] = {0, 0, 0, 0};   // +0x12C: 0 pitch, 1 volume, 2 pan
        ChannelPush push;           // what the track last pushed (+0x138 ...)
        uint8_t curve_byte = 0;     // the voice's pan curve byte +0x23, from its track's +0x79
        Voice() {
            push.volume = 1.0f; push.bend = 0.0f; push.rate = 1.0f; push.pan = 0.0f; push.span = 0.0f; push.f148 = 0.0f;
            push.lowpass = 0.0f; push.send_main = 0.0f; push.send[0] = push.send[1] = 0.0f; push.biquad_type = 0;
        }
    };
    struct Frame { uint32_t cursor; uint8_t type, count; };   // type 0 call, 1 loop
    struct Track {
        bool active = false, cond = false, note_wait = true, tie = false, mono = false, porta = false, pedal = false, mute = false;
        bool wait_note = false;
        uint32_t cursor = 0;
        int wait = 0, program = 0, bank_sel = 0;
        int transpose = 0, bend_range = 2, priority = 64, velocity_range = 127, pan_init = 0, porta_time = 0;
        int last_key = 0x3C;        // +0xF6: the key the last note started on (the glide's start)
        int attack = 0xFF, decay = 0xFF, sustain = 0xFF, release = 0xFF, hold = 0xFF;
        Sweep vol = {127, 127, 0, 0}, vol2 = {127, 127, 0, 0};   // a track starts at full volume (not checked in the game's code)
        Sweep pan, bend, span;
        int send_main = 127, send_a = 0, send_b = 0, biquad_type = 0;   // +0xFF, +0x100, +0x101, +0xFE
        float f104 = 0.0f, lowpass = 0.0f;                              // +0x104, +0x108
        LfoSlot lfo[4];             // +0xAC, 16 bytes each
        uint8_t lfo_type[4] = {0, 0, 0, 0};   // +0xEC
        float sweep_pitch = 0;      // +0x88: a semitone offset that dies away over the note
        Frame stack[kSeqCallDepth];
        int depth = 0;
        int16_t vars[kSeqVars];
        uint8_t byte79 = 0;         // +0x79: the player's +0x2E when the sequence started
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
    void push_track(int ti);
    bool voice_frame(Voice& v, float* pitch, SeqVoiceMix* mix);
    void porta_start(Track& t, Voice& v, int key, int len);

    Config c_;
    SeqGlobals own_globals_;
    SeqGlobals* globals_ = &own_globals_;
    Track tracks_[kSeqTracks];
    std::vector<Voice> voices_;
    int16_t vars_[kSeqVars];
    uint32_t tempo_ = 120, timebase_ = 48;
    Sweep player_vol_ = {127, 127, 0, 0};   // the player's volume sweep (+0x78)
    PlayerIn player_in_;                    // the sound's command 8 (set_player_command)
    uint8_t track_byte_ = 0;                // the player's +0x2E
    float carry_ = 0.0f, ratio_ = 1.0f;
    bool running_ = false;
    uint32_t frame_ticks_ = 0;
    SeqStats stats_;
};

}  // namespace albw_audio
