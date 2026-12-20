// Plays the game's wave, streamed and sequence sounds through the mixer: by name (the viewer), or by the archive's item
// for the game's own sound library (game_sound_library.h; docs/sound.md, "The sounds played"). A sequence sound runs on
// the sequencer (sequencer.h): its
// commands advance once per audio frame in `run_frame`, which the caller makes before each mixer frame, and each note becomes
// mixer voices (docs/sequencer.md).
//
// When every voice is in use the mixer takes back the oldest one (docs/audio.md); the sound that owned it stops, whole.
//
// A stream or wave becomes one mixer voice per channel (the DSP's ADPCM is mono), the left channel to the front left and the
// right to the front right. A looping sound is two buffers on each voice: the part before the loop start, then the loop, which
// the mixer repeats, restoring the stored ADPCM history at the loop start so the seam is exact.
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "csar.h"
#include "ctr_bank.h"
#include "ctr_seq.h"
#include "ctr_wave.h"
#include "sequencer.h"
#include "mixer/mixer.h"

namespace albw_audio {

enum class PlayStatus {
    Ok, NoArchive, UnknownName, NotASound, BadSequence, NoTables, MissingFile, BadFile, UnsupportedEncoding, NoVoice
};

// Fetches an external file (a stream) by the archive's path for it, e.g. "stream/<name>.bcstm", whole.
using ExternalFileFn = bool (*)(void* user, const std::string& path, std::vector<uint8_t>* out);

// nw::snd's MoveValue<float, int> (16 bytes on the 3DS: origin, target, frames, count), which a sound's fade, volume and
// stream track volumes move by: a straight line from `origin` to `target` over `frames` steps of the sound's update.
struct Ramp {
    float origin = 1.0f, target = 1.0f;
    int32_t frames = 0, count = 0;
    // 0x00111EA8: the target once `count` reaches `frames`, else origin + (target - origin) * count / frames, in that order.
    float value() const {
        if (count >= frames) return target;
        return (target - origin) * float(count) / float(frames) + origin;
    }
    // As 0x0040E1BC and 0x0040ECC8 set one: from where it is now to `to` over `over` steps.
    void move(float to, int32_t over) {
        origin = value();
        target = to;
        frames = over;
        count = 0;
    }
    // 0x0040D8C8: one step, until the frames are reached.
    void step() {
        if (count < frames) count++;
    }
};

// A sound started by start_item: 0 is none. A reference is never reused while the player lives.
using SoundRef = uint32_t;

// What a start is given (nw::snd's StartInfo, as far as the game fills it: docs/sound.md, "The library on the PC").
struct StartParams {
    uint32_t start_sample = 0;   // a wave or stream starts this many samples in (0: from the start)
};

// The sound's own parameters the game sets (nw::snd's BasicSound +0xD0 to +0xE4; docs/sound.md, "The sound's parameters").
// Each is added to what the voices are given at the next update(), as the update's command 8 (0x0040D65C) carries them.
struct SoundParams {
    float lowpass = 0.0f;           // +0xD0 (0x0040D5E4): added to the voices' one-pole filter value
    float main_send = 0.0f;         // +0xD8 (0x0040D5EC): added to the main send
    float fx_send[2] = {0.0f, 0.0f};   // +0xDC, +0xE0 (0x0040E1B0): added to the sends to effect buses A and B
    float surround_pan = 0.0f;      // +0xE4 (0x0040D8C0): added to the surround pan (heard only in surround output)
    // Command 0x0B's byte (0x0040D864, set at the start from the sound info's optional value 0x11, 0x0040AD9C): the sequence
    // player keeps it (+0x2E, 0x0040FC7C) and gives it to each track it opens (+0x79, 0x0041BF28), whose voices take it as
    // the pan curve's byte +0x23 (0x00417A08, 0x004143C0): with it set, surround output uses the first curve set.
    uint8_t track_byte = 0;
};

// What a stream says about itself (the game's StreamInfo, read by 0x0056A1A4 through 0x0056D5AC).
struct StreamDetail {
    bool loop = false;
    uint32_t sample_rate = 0, loop_start = 0, loop_end = 0;
};

class SoundPlayer {
public:
    // `effects`: put the game's two effects on the mixer's buses, as its start-up sets them (the viewer); the game's own
    // library leaves them to the game's calls (game_sound_library.h).
    explicit SoundPlayer(mixer::Mixer* mixer, bool effects = true);
    ~SoundPlayer();

    // Parses the archive; `data` must stay alive as long as the player. Replaces any archive before it.
    CsarStatus load_archive(const uint8_t* data, size_t size);
    void set_external_files(ExternalFileFn fn, void* user) { ext_ = fn; ext_user_ = user; }

    // Starts the wave, stream or sequence sound called `name`. Everything else is refused with the reason.
    PlayStatus play_by_name(const std::string& name);

    // The sound tables (envelopes, decibel gains, pan curves: sequencer.h). There is no default: until tables are set, every sound
    // is refused with NoTables. The program reads them from the player's own code.bin; if it cannot, this says so on stderr and returns false.
    // Affects sequences started afterwards. (Tests and tools may pass SeqTables::defaults() to set_sequence_tables.)
    bool set_sequence_tables_from_code(const uint8_t* code, size_t size);
    void set_sequence_tables(const SeqTables& t) { tables_ = t; have_tables_ = true; }
    // How the pan curves fill the output channels (the game's output mode; stereo until set).
    void set_output_mode(OutputMode m) { output_ = m; }
    // Advances every playing sequence by one audio frame (160 samples) and drops the ones that have finished.
    void run_frame();
    size_t sequences_playing() const { return seqs_.size(); }

    // Frees the voices of sounds that have finished (a looping sound never does). Call it now and then.
    void reap();
    void stop_all();
    size_t playing() const { return playing_.size(); }

    // The sounds the game starts and holds (docs/sound.md, "The library on the PC"). Each follows nw::snd's BasicSound:
    // its loudness is its volume ramp times its fade ramp (times a stream track's ramp, for that track's voices), the
    // ramps step once per update(), and a stop with a fade ends the sound on the update its fade reaches 0.
    //
    // Starts the archive's sound `item` (an item id of type sound). Ok with *out set, or the reason it was refused.
    PlayStatus start_item(uint32_t item, const StartParams& params, SoundRef* out);
    // Whether `ref` is still playing (not ended, stopped or taken back by the mixer).
    bool alive(SoundRef ref) const;
    // 0x001110BC (BasicSound::Stop): at once with 0 frames; otherwise its fade moves from where it is to 0 over `frames`
    // times that level (truncated), and the sound ends when it gets there.
    void stop(SoundRef ref, int32_t frames);
    // 0x0040E1BC (BasicSound::SetVolume): below 0 is 0; the volume moves there over `frames`.
    void set_volume(SoundRef ref, float volume, int32_t frames);
    // 0x0040ECC8 (StreamSound::SetTrackVolume): each of the stream's tracks (up to four) in `mask` moves to `volume` (below
    // 0 is 0) over `frames`. Nothing for a sound that is not a stream.
    void set_track_volume(SoundRef ref, uint32_t mask, float volume, int32_t frames);
    // The volume of the game's sound player `ref` plays on (its +0x3C), which its loudness is multiplied by (0x0040D69C).
    void set_player_volume(SoundRef ref, float volume);
    // The sound's own parameters, taken by its voices at the next update().
    void set_params(SoundRef ref, const SoundParams& params);
    // 0x0040DA3C (BasicSound::Pause): `on` fades the sound out over `frames` times where its pause ramp is (truncated, at
    // least 1) and then pauses its voices; off resumes the voices at the next update and fades back in over `frames` times
    // the rest. A pause while already paused, or a resume while playing, does nothing.
    void pause(SoundRef ref, bool on, int32_t frames);
    // The pause state (+0x9D): 0 playing, 1 fading to the pause, 2 paused, 3 fading back in; 0 for an unknown sound.
    uint8_t pause_state(SoundRef ref) const;
    // The commands 0x2C and 0x2D (0x0041A294, 0x0041AA08): the stream's tracks in `mask` (as far as it has tracks) given
    // a pan or a surround pan, added to the track's own at the next update. Nothing for a sound that is not a stream.
    void set_track_pan(SoundRef ref, uint32_t mask, float pan);
    void set_track_span(SoundRef ref, uint32_t mask, float span);
    // A stream's detail (false for any other sound), and where it is playing in samples (-1 for a sound that is not a
    // stream or has no voice left).
    bool stream_detail(SoundRef ref, StreamDetail* out) const;
    int32_t stream_position(SoundRef ref) const;
    // nw::snd's SoundArchivePlayer::Update (0x0040BE08), once per game frame: each sound's ramps step (0x0040D8C8,
    // 0x0040ED7C), its voices take the loudness (0x0040D65C), and a sound whose fade-out is done or whose voices have all
    // finished ends.
    void update();
    // The sounds that ended since the last call, oldest first (the library detaches their handles).
    std::vector<SoundRef> take_ended();
    // A sound's loudness now (volume times fade), its track's ramp for `track`, and its tracks as a mask: for the tests.
    float loudness(SoundRef ref) const;
    float track_volume(SoundRef ref, int track) const;
    uint32_t track_mask(SoundRef ref) const;
    // The sound's parameters, and a stream track's pan and surround pan (0x2C, 0x2D): for the tests. Null, or 0, for a
    // sound not there.
    const SoundParams* params(SoundRef ref) const;
    float track_pan(SoundRef ref, int track) const;
    float track_span(SoundRef ref, int track) const;
    size_t sounds() const { return sounds_.size(); }

    const Csar& archive() const { return csar_; }

private:
    struct Asset;
    // `owner`: the sound it belongs to (0: one play_by_name started); `scale`: its own volume before the sound's ramps;
    // `voice_track`: each voice's stream track (0 for anything else).
    // What one voice's mix is made from (build): its stream track's input, its index in the track, and whether it is a
    // channel of a stream with no tracks (alternating left and right) or one no track holds (silent).
    struct VoiceIn {
        SoundTrackIn ti;
        int j = 0;
        int alternate = -1;   // 0 or 1: the side a trackless stream's channel goes to
        bool silent = false;
        int track = 0;        // the stream track it is on
    };
    struct Playing {
        std::vector<int> voices; std::shared_ptr<Asset> asset; uint32_t seq_handle = 0; int channels = 0;
        SoundRef owner = 0; float scale = 1.0f; std::vector<int> voice_track;
        std::vector<VoiceIn> voice_in;   // empty for a sequence's voices (the sequencer mixes them)
        uint32_t start = 0;              // the sample the first buffer starts at
        SoundPlayerIn base;              // the sound's own input before its parameters
    };
    struct Sound {
        SoundRef ref = 0;
        Ramp volume, fade;
        Ramp pause;               // +0x74
        Ramp track[4];
        uint32_t tracks = 1;      // the stream's tracks as a mask (nw::snd's +0x2C2C); 1 for a wave or a sequence
        size_t track_count = 0;   // the stream's tracks in its entry
        float track_pan[4] = {}, track_span[4] = {};
        bool stream = false, stopping = false;
        uint8_t pause_state = 0;  // +0x9D
        bool resume = false;      // +0x9F: the voices resume at the next update
        float player_volume = 1.0f;
        SoundParams params;
        StreamDetail detail;
    };
    struct SeqPlay;
    class MixerSink;
    static void on_drop(void* user, int voice);
    // Builds the voices for a wave: one per channel. `pan` -1..1 spreads a mono wave; a stereo wave keeps its sides. `from`:
    // the sample it starts at.
    PlayStatus build(const WaveInfo& info, const uint8_t* file, size_t size, float volume, float pitch, float pan, int priority, Playing* out,
                     const CsarSound* snd = nullptr, uint32_t from = 0);
    PlayStatus start(const WaveInfo& info, const uint8_t* file, size_t size, uint8_t volume, float pitch, const CsarSound* snd, SoundRef owner,
                     uint32_t from);
    PlayStatus start_sequence(const CsarSound& s, SoundRef owner);
    PlayStatus start_id(uint32_t id, const StartParams& params, SoundRef owner);
    Sound* find_sound(SoundRef ref);
    const Sound* find_sound(SoundRef ref) const;
    // The gain the sound's ramps give a voice on `track` now: 1 for a voice no sound owns.
    float gain(SoundRef owner, int track) const;
    // Frees everything `ref` plays (its voices, its sequence) and records it as ended.
    void end_sound(SoundRef ref);
    void apply_gain(Playing& p);
    // A voice's gains and filters from its input and the sound's parameters (the sound's own, or none for 0).
    void voice_mix(const VoiceIn& in, const SoundPlayerIn& pi, const Sound* s, float gains[mixer::kMixGains], VoiceFilter* flt) const;
    void apply_params(Playing& p, const Sound& s);
    void set_voices_paused(SoundRef ref, bool paused);

    mixer::Mixer* mixer_;
    Csar csar_;
    bool have_ = false;
    ExternalFileFn ext_ = nullptr;
    void* ext_user_ = nullptr;
    std::vector<Playing> playing_;
    SeqTables tables_;
    bool have_tables_ = false;
    OutputMode output_ = OutputMode::Stereo;
    SeqGlobals seq_globals_;
    std::vector<std::unique_ptr<SeqPlay>> seqs_;
    uint32_t next_handle_ = 1;
    std::vector<Sound> sounds_;
    std::vector<SoundRef> ended_;
    SoundRef next_ref_ = 1;
};

}  // namespace albw_audio
