// Plays the game's wave, streamed and sequence sounds through the mixer by name. Not wired into the game: a tiny API for the
// code that will answer the game's own sound calls (docs/sound.md). A sequence sound runs on the sequencer (sequencer.h): its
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

class SoundPlayer {
public:
    explicit SoundPlayer(mixer::Mixer* mixer);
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

    const Csar& archive() const { return csar_; }

private:
    struct Asset;
    struct Playing { std::vector<int> voices; std::shared_ptr<Asset> asset; uint32_t seq_handle = 0; int channels = 0; };
    struct SeqPlay;
    class MixerSink;
    static void on_drop(void* user, int voice);
    // Builds the voices for a wave: one per channel. `pan` -1..1 spreads a mono wave; a stereo wave keeps its sides.
    PlayStatus build(const WaveInfo& info, const uint8_t* file, size_t size, float volume, float pitch, float pan, int priority, Playing* out,
                     const std::vector<CsarStreamTrack>* tracks = nullptr);
    PlayStatus start(const WaveInfo& info, const uint8_t* file, size_t size, uint8_t volume, float pitch,
                     const std::vector<CsarStreamTrack>* tracks = nullptr);
    PlayStatus start_sequence(const CsarSound& s);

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
};

}  // namespace albw_audio
