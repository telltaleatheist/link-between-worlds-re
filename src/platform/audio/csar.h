// The game's sound archive (CSAR), read from the player's own copy: the string table and name lookup, the info tables (sounds,
// sound groups, banks, wave archives, groups, players, files), the files stored inside it or in its groups, and the wave sound
// data (CWSD) a wave sound names its wave through, and a sequence sound's start, tracks, priority and banks. The sequences
// (CSEQ) and banks (CBNK) themselves are read by ctr_seq.h and ctr_bank.h.
// Layouts, how each field was checked and which are not: docs/sound.md. The bytes stay in the caller's buffer.
//
// Every number is treated as hostile: offsets and sizes are range-checked with wrap-safe 64-bit arithmetic, counts are capped,
// chains are bounded, and a refusal clears everything.
#pragma once
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace albw_audio {

enum class CsarStatus { Ok, Truncated, BadMagic, BadBom, BadSection, BadStrings, BadInfo, TooBig };

enum class SoundKind : uint8_t { Stream = 1, Wave = 2, Sequence = 3 };

// An item's id: its type in the top byte, its index in the table of that type below.
constexpr uint32_t item_type(uint32_t id) { return id >> 24; }
constexpr uint32_t item_index(uint32_t id) { return id & 0xFFFFFF; }
enum ItemType : uint32_t { kItemSound = 1, kItemSoundGroup = 2, kItemBank = 3, kItemPlayer = 4, kItemWaveArchive = 5, kItemGroup = 6 };

// One track of a stream sound (docs/sound.md): the stream's channels are split into up to four tracks of one or two channels, each with
// its own volume, pan and span bytes and sends. The stream file itself carries none (all of this game's streams are version 2.2).
struct CsarStreamTrack {
    uint8_t volume = 127, pan = 64, span = 0, send_main = 127;
    uint8_t send_a = 0, send_b = 0;                             // the sends to the two effect buses
    uint8_t lowpass_freq = 64, biquad_type = 0, biquad_value = 0;   // the track's +0x14..+0x16 (64 is the one-pole filter open)
    std::vector<uint8_t> channels;   // the stream's channel numbers on this track (one or two)
};

struct CsarSound {
    SoundKind kind = SoundKind::Wave;
    uint32_t file_id = 0;        // the entry of the file table: a stream's external file, or the file holding a wave sound's CWSD
    uint32_t player_id = 0;      // an item id of type player
    uint8_t volume = 0;          // 0..127
    uint32_t flags = 0;          // the word at +0x14, kept whole (docs/sound.md): a bit for each optional value after it
    // Optional value 31, the user parameter (read as the game reads it, 0x0056D40C), when its bit is set.
    bool has_user_param = false;
    uint32_t user_param = 0;
    // Optional value 30, the second user parameter (0x005699DC with 1 reads bit 0x1E, by the table at 0x006BB3D8), 0 without it.
    uint32_t user_word = 0;
    // Optional value 2: its low byte the player priority (0x0056B9D0; 0x40 without it), its second the actor player
    // (0x0056B998; 0 without it).
    uint8_t player_priority = 0x40, actor_player = 0;
    // Optional value 8: where the sound's 3D information is, from the start of its info (0x0056B970), and the 10
    // bytes there (0x0056CD54): a flags word, a float, two bytes.
    bool has_3d = false;
    uint32_t d3_flags = 0;
    float d3_ratio = 0.0f;
    uint8_t d3_curve = 0, d3_m09 = 0;
    uint32_t detail = 0;         // Wave: the index of the entry in the CWSD file; Stream: 0 (not decoded)
    // Sequence sounds (docs/sequencer.md): where the sequence starts in its CSEQ's data, the tracks it may open (a bit per track),
    // its priority, the release flag, and the banks (item ids) its instruments come from.
    uint32_t seq_start = 0, seq_alloc_mask = 0;
    uint8_t seq_priority = 0;
    // Bit 0 of the optional value 0x11 (0x0056B928; 0 without it), which the start sends as command 0x0B (0x0040ADA4).
    uint8_t track_byte = 0;
    bool seq_release_fix = false;
    std::vector<uint32_t> seq_banks;
    // Stream sounds: the tracks (empty when the entry has none that can be read), and the sound's own sends (main, A, B).
    std::vector<CsarStreamTrack> tracks;
    uint8_t send_main = 127, send_a = 0, send_b = 0;
};

struct CsarFile {
    enum Kind : uint8_t { InGroup, Internal, External } kind = InGroup;   // InGroup: stored only inside a group (CGRP) file
    uint64_t offset = 0, size = 0;   // Internal: into the archive file
    std::string path;                // External: the path under the sound folder
};

struct CsarItem { uint32_t file_id = 0xFFFFFFFFu; };

// A sound player's entry (type 0x2209), as nw::snd reads it for the archive player's setup (0x0040A180): how many sounds it
// may play at once (+0, 0x0056CD24) and its player heap's size (the flags word at +4's optional value 1, 0x0056AED8; 0 when
// it has none).
struct CsarPlayer {
    uint32_t playable = 0;
    uint32_t heap_size = 0;
};

// The archive player's info (type 0x220B, the info block's eighth reference; 0x0056D38C reads its seven halfwords). Three
// are known by their use (0x0040C38C): how many sequence, stream and wave sounds the archive player keeps.
struct CsarPlayerInfo {
    uint16_t values[7] = {};
    uint16_t sequence_sounds() const { return values[0]; }   // +0x0
    uint16_t stream_sounds() const { return values[2]; }     // +0x4
    uint16_t wave_sounds() const { return values[5]; }       // +0xA
};   // banks, wave archives and groups: the file holding them

struct CsarFileView { const uint8_t* data = nullptr; size_t size = 0; };

// One wave sound resolved: where its wave is and its own pitch and pan.
struct CsarWaveRef {
    uint32_t archive_index = 0;   // index into wave_archives
    uint32_t wave_index = 0;      // the wave inside that archive
    float pitch = 1.0f;           // the entry's pitch (1.0 is the wave's own)
    uint8_t pan = 64;             // 0 left .. 127 right, 64 center
};

class Csar {
public:
    // The archive stays referenced: `data` must outlive the Csar and what it hands out.
    CsarStatus parse(const uint8_t* data, size_t size);
    void clear();

    const std::vector<CsarSound>& sounds() const { return sounds_; }
    const std::vector<CsarItem>& sound_groups() const { return sound_groups_; }
    const std::vector<CsarItem>& banks() const { return banks_; }
    const std::vector<CsarItem>& wave_archives() const { return wave_archives_; }
    const std::vector<CsarItem>& groups() const { return groups_; }
    size_t player_count() const { return players_.size(); }
    const std::vector<CsarPlayer>& players() const { return players_; }
    // The archive player's info, when the info block has it.
    const CsarPlayerInfo* player_info() const { return have_player_info_ ? &player_info_ : nullptr; }
    const std::vector<CsarFile>& files() const { return files_; }
    size_t string_count() const { return strings_; }
    size_t group_files_found() const { return group_files_; }   // files located inside groups

    // A name's item id (type in the top byte), 0xFFFFFFFF when absent. Names are the archive's labels.
    uint32_t find(const std::string& name) const;
    // A sound's name ("" if it has none).
    const std::string& sound_name(size_t index) const;
    // The label the archive's string tree gives item `id` (any type), null when it has none (0x0056CADC).
    const char* label(uint32_t id) const;

    // The bytes of file `file_id`: an internal file straight from the archive, a group-held file from inside its group. False for
    // an external file or one not found.
    bool file_view(uint32_t file_id, CsarFileView* out) const;

    // Resolves a wave sound (its CWSD entry) to the wave archive, wave index, pitch and pan. False if any link is out of range.
    bool resolve_wave(const CsarSound& s, CsarWaveRef* out) const;
    // The CWAV bytes of a resolved wave (a slice of its wave archive file).
    bool wave_view(const CsarWaveRef& r, CsarFileView* out) const;

private:
    const uint8_t* d_ = nullptr;
    size_t n_ = 0;
    std::vector<CsarSound> sounds_;
    std::vector<CsarItem> sound_groups_, banks_, wave_archives_, groups_;
    size_t strings_ = 0, group_files_ = 0;
    std::vector<CsarPlayer> players_;
    CsarPlayerInfo player_info_;
    bool have_player_info_ = false;
    std::vector<CsarFile> files_;
    std::map<std::string, uint32_t> names_;
    std::map<uint32_t, std::string> labels_;
    std::vector<std::string> sound_names_;
    std::map<uint32_t, CsarFileView> group_held_;   // file id -> bytes inside a group file
};

// The wave sound data file (CWSD): the table of wave ids and entry `index`'s own wave (as an index into that table), pitch and
// pan. Returns false on a refusal or an index past the entries.
struct CwsdWave { uint32_t archive_item = 0, wave_index = 0; float pitch = 1.0f; uint8_t pan = 64; };
bool cwsd_read_entry(const uint8_t* file, size_t size, uint32_t index, CwsdWave* out);
// How many entries a CWSD file holds (0 on a refusal).
uint32_t cwsd_entry_count(const uint8_t* file, size_t size);

}  // namespace albw_audio
