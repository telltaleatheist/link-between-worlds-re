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
    size_t sounds() const { return sounds_.size(); }

    const Csar& archive() const { return csar_; }

private:
    struct Asset;
    // `owner`: the sound it belongs to (0: one play_by_name started); `scale`: its own volume before the sound's ramps;
    // `voice_track`: each voice's stream track (0 for anything else).
    struct Playing {
        std::vector<int> voices; std::shared_ptr<Asset> asset; uint32_t seq_handle = 0; int channels = 0;
        SoundRef owner = 0; float scale = 1.0f; std::vector<int> voice_track;
    };
    struct Sound {
        SoundRef ref = 0;
        Ramp volume, fade;
        Ramp track[4];
        uint32_t tracks = 1;      // the stream's tracks as a mask (nw::snd's +0x2C2C); 1 for a wave or a sequence
        bool stream = false, stopping = false;
        float player_volume = 1.0f;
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
