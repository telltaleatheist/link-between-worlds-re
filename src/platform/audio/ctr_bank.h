// The 3DS's instrument bank (CBNK), read from the player's own files: a program number and a note's key and velocity give a
// region, and the region gives the wave (an archive and the wave's index), root key, volume, pan, tuning, the note-off flags and
// the envelope. The search follows the game's own: the program table, then a key selector, then a velocity selector (each a
// direct reference, a list of upper keys, or an index range). Layouts, addresses in the game's code and what is not checked:
// docs/sequencer.md.
//
// Every number in a file is treated as hostile: each offset is range-checked with wrap-safe 64-bit arithmetic and a refusal
// clears everything.
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace albw_audio {

enum class BankStatus { Ok, Truncated, BadMagic, BadBom, BadBlock, BadInfo };

struct BankRegion {
    uint32_t wave_archive_item = 0;   // an item id (type wave archive in the top byte)
    uint32_t wave_index = 0;          // the wave inside that archive
    float tune = 1.0f;                // a pitch ratio; 1.0 is the wave's own
    uint8_t root_key = 60, volume = 127, pan = 64;
    bool ignore_note_off = false;     // the note plays out its wave however short it is held
    uint8_t flag_b = 0, flag_c = 0;   // the other two bytes of that field, kept whole
    uint8_t attack = 0, decay = 0, sustain = 0, hold = 0, release = 0;   // the envelope, 0..127 each
};

class Bank {
public:
    // `data` must outlive the Bank.
    BankStatus parse(const uint8_t* data, size_t size);
    void clear();
    bool valid() const { return d_ != nullptr; }
    uint32_t program_count() const { return programs_; }
    uint32_t wave_count() const { return waves_; }

    // The region for a note, false when the program, key or velocity has none, or anything points out of the file.
    bool find(uint32_t program, uint32_t key, uint32_t velocity, BankRegion* out) const;

private:
    const uint8_t* d_ = nullptr;
    size_t n_ = 0;
    uint64_t info_ = 0;            // the INFO block's payload
    uint64_t programs_at_ = 0, waves_at_ = 0;
    uint32_t programs_ = 0, waves_ = 0;
    bool has(uint64_t off, uint64_t len) const { return off <= n_ && len <= n_ - off; }
    uint16_t u16(uint64_t o) const { return (uint16_t)(d_[o] | d_[o + 1] << 8); }
    uint32_t u32(uint64_t o) const { return (uint32_t)d_[o] | (uint32_t)d_[o + 1] << 8 | (uint32_t)d_[o + 2] << 16 | (uint32_t)d_[o + 3] << 24; }
    // Follows one selector: `ref` is a {type u16, pad, offset} reference; returns the node (a reference) it picks for `value`.
    bool select(uint64_t ref, uint32_t value, uint64_t* node) const;
};

}  // namespace albw_audio
