// Plays the game's wave and streamed sounds through the mixer by name. Not wired into the game: a tiny API for the code that
// will answer the game's own sound calls (docs/sound.md). Sequence sounds are named and listed but not played (no sequencer).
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
#include "ctr_wave.h"
#include "mixer/mixer.h"

namespace albw_audio {

enum class PlayStatus {
    Ok, NoArchive, UnknownName, NotASound, SequenceNotPlayed, MissingFile, BadFile, UnsupportedEncoding, NoVoice
};

// Fetches an external file (a stream) by the archive's path for it, e.g. "stream/<name>.bcstm", whole.
using ExternalFileFn = bool (*)(void* user, const std::string& path, std::vector<uint8_t>* out);

class SoundPlayer {
public:
    explicit SoundPlayer(mixer::Mixer* mixer) : mixer_(mixer) {}
    ~SoundPlayer() { stop_all(); }

    // Parses the archive; `data` must stay alive as long as the player. Replaces any archive before it.
    CsarStatus load_archive(const uint8_t* data, size_t size);
    void set_external_files(ExternalFileFn fn, void* user) { ext_ = fn; ext_user_ = user; }

    // Starts the wave or stream sound called `name`. Everything else is refused with the reason.
    PlayStatus play_by_name(const std::string& name);

    // Frees the voices of sounds that have finished (a looping sound never does). Call it now and then.
    void reap();
    void stop_all();
    size_t playing() const { return playing_.size(); }

    const Csar& archive() const { return csar_; }

private:
    struct Asset;
    struct Playing { std::vector<int> voices; std::shared_ptr<Asset> asset; };
    static void on_drop(void* user, int voice);
    PlayStatus start(const WaveInfo& info, const uint8_t* file, size_t size, uint8_t volume, float pitch);

    mixer::Mixer* mixer_;
    Csar csar_;
    bool have_ = false;
    ExternalFileFn ext_ = nullptr;
    void* ext_user_ = nullptr;
    std::vector<Playing> playing_;
};

}  // namespace albw_audio
