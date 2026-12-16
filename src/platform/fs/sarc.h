// SARC archives (the contents of a .szs after Yaz0, and plain .arc files), read-only and hostile-input safe. The archive owns
// (a share of) the bytes it was given and hands out views into them; nothing is copied per file and nothing is written.
// Everything the header and tables state is range-checked with wrap-safe 64-bit arithmetic before it is used: a bad number
// gives a message in error() and an object that holds nothing. Names are UTF-8 and matched exactly (case included), as the
// game's own hash lookup does. docs/assets.md has the layout, the checks and the sources.
#pragma once
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace albw_fs {

struct SarcEntry {
    std::string name;     // UTF-8, may hold '/' (a path inside the archive); empty when the archive keeps no name for it
    bool named = false;
    uint32_t hash = 0;    // the SFAT hash as stored
    uint64_t offset = 0;  // from the start of the archive's bytes
    uint64_t size = 0;
};

class Sarc {
public:
    bool is_open() const { return open_; }
    const std::string& error() const { return error_; }

    // Parses `buf` (kept alive by this object). Returns false with error() set when it is not a well-formed archive.
    bool open(std::shared_ptr<const std::vector<uint8_t>> buf);

    const std::vector<SarcEntry>& entries() const { return entries_; }   // in the archive's order
    // By exact name (a leading '/' is optional). An entry the archive keeps no name for is found by the hash of the name, as the
    // game does; of several unnamed entries with one hash the first is returned.
    const SarcEntry* find(const std::string& name) const;
    bool big_endian() const { return big_; }
    uint32_t hash_key() const { return key_; }
    // How many entries' stored hash is not the hash of their name (the game could not find these by name).
    size_t hash_mismatches() const { return mismatches_; }
    size_t unnamed_count() const { return unnamed_by_hash_.size(); }
    std::shared_ptr<const std::vector<uint8_t>> bytes() const { return buf_; }
    const uint8_t* data(const SarcEntry& e) const { return buf_->data() + e.offset; }

private:
    std::shared_ptr<const std::vector<uint8_t>> buf_;
    std::vector<SarcEntry> entries_;
    std::map<std::string, size_t> by_name_;
    std::multimap<uint32_t, size_t> unnamed_by_hash_;
    bool open_ = false, big_ = false;
    uint32_t key_ = 0;
    size_t mismatches_ = 0;
    std::string error_;
    bool fail(const std::string& why);
};

// The name hash: h = h * key + (signed byte), 32-bit wrap, a byte at a time.
uint32_t sarc_hash(const std::string& name, uint32_t key);
bool sarc_is(const uint8_t* data, size_t n);

}  // namespace albw_fs
