// The sound library's own arithmetic, each piece a small function with the address of the game's code it follows: the pitch to
// rate conversion, the decibel gain table, the pan curves and the mix matrix that turn a voice's pan and sends into the gains of
// the output channels, the low frequency oscillator (LFO), the portamento offset, the byte sweeps, a track's push of its volume,
// pan and pitch to its channels, and the exact tick clock. docs/sequencer.md lists the addresses and how each was checked: every
// function here is run against the original in Unicorn on sweeps of inputs (tests/differential/test_seq_math.py).
//
// The tables are the game's and never committed: `SoundTables::from_game_code` reads them from the player's own code.bin;
// `defaults` rebuilds them from their definitions (to a rounding in a few entries) for tests and tools only.
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace albw_audio {

inline float game_float(uint32_t bits) { float f; std::memcpy(&f, &bits, 4); return f; }

// The game's output mode (the byte at 0x7A3AA9, set by the console's sound setting): how the pan curves fill the output channels.
enum class OutputMode : uint8_t { Mono = 0, Stereo = 1, Surround = 2 };

constexpr int kAmplitudeEntries = 965;   // tenths of a decibel from -90.4 to 6.0, and one past
constexpr int kPanEntries = 257;

// The tables behind a voice's two filters (game 0x413810, 0x3E2230, and the five biquad presets): all read from the player's code.bin.
struct FilterTables {
    bool valid = false;                     // false for `defaults()`: the filters are then not applied
    uint16_t cutoff_hz[23];                 // 0x6BB410: the one-pole filter's cut-off by step of the voice's value
    float cos_table[256][4];                // 0x6A6D54: {sin, cos, d sin, d cos} for each 256th of a turn
    int16_t biquad[5][122][5];              // presets 1..5: 0x6BF08C (112 rows), 0x6BF4EC (97), 0x6BF8B6 (122), 0x6BFD7A (93), 0x6C011C (93); {b0, b1, b2, a1, a2}
};
constexpr int kBiquadRows[5] = {112, 97, 122, 93, 93};

struct SoundTables {
    float amplitude[kAmplitudeEntries];     // game 0x6BB870
    float pan[2][3][kPanEntries];           // [set][curve]: 0x6BC784, 0x6BCF8C, 0x6BD794 and the surround set 0x6BCB88, 0x6BD390, 0x6BDB98
    FilterTables filter;
    static SoundTables defaults();
    static bool from_game_code(const uint8_t* code, size_t size, SoundTables* out);
};

// The game's signed divide (0x1104E4): truncates toward zero.
int32_t game_sdiv(int32_t a, int32_t b);
// The VFP's float to integer conversions (vcvt): truncate toward zero, saturate, and a number that is not a number gives 0.
int32_t game_f2i32(float x);
uint32_t game_f2u32(float x);

// The game's random generator (0x4137E4): a linear congruential step on a 32-bit state, the high 16 bits out. The state starts at
// 0x12345678 (the data word at 0x7164D8).
struct SeqRandom {
    uint32_t state = 0x12345678u;
    uint32_t next() { state = state * 0x0019660Du + 0x3C6EF35Fu; return state >> 16; }
};

// Pitch to rate (game 0x4139B0): the ratio 2^(x / 3072) for x in 256ths of a semitone, built as the game builds it: powers of two
// by repeated multiplication, then the semitone and fine tables (float(2^(i/12)) and float(2^(j/3072)), checked entry by entry).
float game_pitch_ratio(int32_t x);

// A gain in decibels to linear (game 0x413ADC): clamped to -90.4..6.0, the table entry at tenths of a decibel.
float game_db_gain(const SoundTables& t, float db);

// ---- pan curves and the mix matrix (game 0x4138A8, 0x413BA4, 0x414038) ------------------------------------------------------------
// A voice's pan curve byte (0..8) selects a curve, whether the curve is normalized to its center, and how far the pan may reach.
struct PanCurve {
    uint8_t curve = 0, normalize = 0, narrow = 0;   // narrow: pans limited to -1..1 (otherwise -1..2)
    uint8_t first_set = 0;                          // the voice byte 0x23: always the first table set
    static PanCurve from_byte(uint8_t b, uint8_t byte23 = 0);
};
float game_pan_gain(const SoundTables& t, const PanCurve& c, OutputMode m, float pan);     // 0x4138A8
float game_rear_gain(const SoundTables& t, const PanCurve& c, float x);                    // 0x413BA4

struct VoiceMix {
    float pan = 0.0f, span = 0.0f;                  // voice +0x30, +0x34
    float send_main = 1.0f, send_a = 0.0f, send_b = 0.0f;   // +0x44, +0x48, +0x4C
    int channels = 1;                               // +0x08: the voice's source channels (1 mono, 2 stereo)
    uint8_t stereo_source = 0;                      // +0x2C
    PanCurve curve;                                 // bytes +0x2D and +0x23
};
// The 12 gains of one source channel (`index`): four output channels for each of the three buses, game 0x414038. Stereo output uses
// out[0] (left) and out[1] (right) of the main bus.
void game_mix_matrix(const SoundTables& t, const VoiceMix& v, OutputMode m, int index, float out[12]);

// ---- the low frequency oscillator (game 0x40FA80, 0x41D66C, 0x41D698, 0x56F090) --------------------------------------------------
struct LfoSlot {                  // a track's slot (16 bytes in the game, defaults from 0x40FA80)
    float depth = 0.0f, speed = 6.25f;
    uint32_t delay = 0;
    uint8_t range = 1, curve = 0, phase = 0;
};
struct Lfo {
    LfoSlot cfg;
    uint32_t counter = 0;         // the delay counter (+0x10)
    float acc = 0.0f, cached = 1.0f;
    bool started = false, wrapped = false;
    void start(const LfoSlot& s);                 // sets the slot, then restart()
    void restart();                               // 0x41D66C: the delay counter, phase and flags back to the beginning (the slot is the caller's)
    void step(uint32_t ms);                       // 0x41D698
    float value(SeqRandom& rng);                  // 0x56F090
    static float curve(uint8_t mode, float x, SeqRandom& rng);   // the curve functions the table at 0x7A3578 points to
};

// ---- sweeps: the game's linear ramps between two bytes over a number of ticks -------------------------------------------------------
// start + (target - start) * elapsed / duration with the game's signed divide, the result a byte (unsigned or signed); once elapsed
// reaches duration it is the target (game 0x417244 and its twins).
uint8_t game_sweep_u8(uint8_t start, uint8_t target, int16_t duration, int16_t elapsed);
int8_t game_sweep_s8(int8_t start, int8_t target, int16_t duration, int16_t elapsed);

// ---- portamento (game 0x41CACC, 0x41CF84, 0x41D0B0) -------------------------------------------------------------------------------
struct Porta {
    float offset = 0.0f;              // +0x160: semitones at the start
    int32_t total = 0, elapsed = 0;   // +0x168, +0x164 (milliseconds)
    bool running = false;             // +0x133
    float pitch() const;              // the semitone offset now
    void step(int ms);                // 0x41D0B0: the audio frame's step (five), only while a glide runs
    void advance(int n);              // 0x41CA24: elapsed time up by n, held at the total (a sweep's per-tick step)
};

// ---- the tick clock (game 0x41B66C) -------------------------------------------------------------------------------------------------
// Float to unsigned 64-bit by truncation (game 0x6920B0) and back (0x691F28).
uint64_t game_f2u64(float x);
// One frame's budget (160 samples of the DSP clock, 1310720000 in the game's units) is paid out in ticks. `carry` is the fraction
// of a tick carried between frames (player +0x68). The tick rate (milliseconds per tick, from timebase * tempo * ratio) is read
// again after every tick, as the game does. Returns false once `tick` reports that no track is left (the game then ends the player
// at once, leaving the carry alone).
constexpr uint64_t kClockBudget = 1310720000u;   // game 0x41B6B8
struct TickRate {
    uint32_t timebase_times_tempo = 0;   // the byte at +0x75 times the 16 bits at +0x76
    float ratio = 1.0f;                  // +0x64
    float first() const;                 // 0x41B69C: (n * ratio) * (1/60000)
    float later() const;                 // 0x41B7BC: (n * (1/60000)) * ratio
};
template <class Rate, class Tick>
bool game_clock_frame(float* carry, Rate rate, Tick tick, uint32_t* ticks_run) {
    uint32_t n = 0;
    bool alive = true;
    const float k = game_float(0x4D7FB0FFu), inv = game_float(0x3180278Du);    // game 0x41B83C, 0x41B840
    float per_ms = rate(true);
    if (per_ms != 0.0f) {
        const uint64_t owed = game_f2u64((*carry * k) / per_ms);
        uint64_t budget = kClockBudget;
        if (owed >= budget) {
            *carry = (float)(owed - budget) * per_ms * inv;
        } else {
            budget -= owed;
            while (true) {
                n++;
                if (!tick()) { alive = false; break; }
                per_ms = rate(false);
                if (per_ms == 0.0f) break;
                const uint64_t cost = game_f2u64(k / per_ms);
                if (cost < budget) { budget -= cost; continue; }
                *carry = (float)(cost - budget) * per_ms * inv;
                break;
            }
        }
    }
    if (ticks_run) *ticks_run = n;
    return alive;
}

// ---- a track's push of its state to its channels (game 0x417200) ---------------------------------------------------------------
struct TrackIn {
    float vol_f = 1.0f, rate_f = 1.0f, pan = 0.0f, span = 0.0f, pan_range = 1.0f;   // track +0x08, +0x0C, +0x10, +0x14, +0x18
    uint8_t vol_a = 127, vol_b = 127;           // the volume sweeps' current values (+0x8C, +0x92)
    int8_t pan_sweep = 0, span_sweep = 0, bend_sweep = 0;   // +0x98, +0x9E, +0xA4
    uint8_t bend_range = 2, send_main_byte = 0x7F, send_byte[2] = {0, 0};   // +0xF1, +0xFF, +0x100, +0x101
    float f104 = 0.0f, lowpass = 0.0f;          // +0x104, +0x108
    int8_t biquad_type = 0;                     // +0xFE
};
struct PlayerIn {
    float volume = 1.0f, pitch = 1.0f, pan = 0.0f, span = 0.0f, f24 = 0.0f, lowpass = 0.0f, send_main = 0.0f, pan_range = 1.0f;   // +0x14 .. +0x30, +0x60
    float send[2] = {0.0f, 0.0f};               // +0x38, +0x3C
    int8_t biquad_type = -1;                    // +0x2C (-1: the track's)
    uint8_t volume_sweep = 127;                 // the player's volume sweep's current value (+0x78)
};
struct ChannelPush {
    float volume, bend, rate, pan, span, f148, lowpass, send_main, send[2];
    int8_t biquad_type;
};
void game_track_push(const TrackIn& t, const PlayerIn& p, ChannelPush* out);


// ---- a wave or stream sound's track to its voices (game 0x41A728; the setters 0x414F54, 0x414EF4, 0x413ECC, 0x414428, 0x413F7C,
// 0x414F18, 0x414C18, 0x414404 store and clamp) ---------------------------------------------------------------------------------------
// A sound has up to four tracks of one or two channels; each channel is a voice. The track's bytes come from the sound's own entry in
// the archive (a stream's tracks, `CsarSound::tracks`); a wave sound has one track of its wave's channels with the defaults.
struct SoundTrackIn {
    uint8_t channels = 1;                                   // +0xC: voices on this track
    uint8_t volume = 127, pan = 64, span = 0;               // +0xD, +0xE, +0xF
    uint8_t send_main = 127, send[2] = {0, 0}, send_c = 0;  // +0x10, +0x11, +0x12, +0x13
    uint8_t biquad = 0, lowpass = 0;                        // +0x14, +0x15
    float volume_f = 1.0f, pan_f = 0.0f, span_f = 0.0f;     // +0x18, +0x1C, +0x20
};
struct SoundPlayerIn {   // the sound's own fields
    float volume = 1.0f, pitch = 1.0f, pan = 0.0f, span = 0.0f, f24 = 0.0f, lowpass = 0.0f, send_main = 0.0f;   // +0x14 .. +0x30
    float send[2] = {0.0f, 0.0f};                                                                               // +0x38, +0x3C
    float pitch2 = 1.0f;                                                                                        // +0xF4
    int8_t biquad = -1;                                                                                         // +0x2C (-1: the track's)
    uint8_t send_main_byte = 127, send_byte[2] = {0, 0};                                                        // +0xF8, +0xF9, +0xFA
};
struct SoundVoiceOut {   // the voice's fields after the game's setters (0x24, 0x28, 0x30, 0x34, 0x38, 0x3C, 0x22, 0x44, 0x48, 0x4C)
    float volume, pitch, pan, span, send_off, lowpass, send_main, send[2];
    int8_t biquad;
    bool pan_set;   // false for a track of more than two channels: the game sets no pan
};
void game_sound_voice(const SoundTrackIn& t, const SoundPlayerIn& p, int channel, SoundVoiceOut* out);

// ---- a voice's filters (game 0x414730 applies them; 0x413810, 0x3DE458 and the preset functions form them) -----------------------------
// The one-pole filter's cut-off in Hz for a voice's value (+0x38; 1.0 and above is open, 0 to about 0.1356 is 80 Hz): 0x413810.
uint32_t game_lowpass_hz(const FilterTables& f, float x);
// The cosine the SDK uses (0x3E2230): the angle in 256ths of a turn, the table's value and slope.
float game_cos_turn(const FilterTables& f, float x);
// The one-pole coefficients for a cut-off (0x3DE458): y = b0 x + a1 y1 in Q15, the 16-bit values the DSP is given.
void game_mono_filter(const FilterTables& f, uint32_t hz, int16_t* b0, int16_t* a1);
// A biquad preset's coefficients (types 1..5: lowpass, highpass and three band-passes; the functions at 0x56A9DC, 0x56A988, 0x56BB80,
// 0x56C524 and 0x56C588): false for a type the game has no filter for.
bool game_biquad(const FilterTables& f, int type, float x, int16_t out[5]);
struct VoiceFilter {
    bool mono = false;           // the one-pole filter is on
    int16_t mono_b0 = 0, mono_a1 = 0;
    bool biquad = false;
    int16_t bq[5] = {0, 0, 0, 0, 0};
};
// What 0x414730 gives the DSP for a voice's value (+0x38), lowpass value (+0x3C) and biquad type (+0x22).
void game_voice_filter(const FilterTables& f, float value, float lowpass, uint8_t type, VoiceFilter* out);

}  // namespace albw_audio
