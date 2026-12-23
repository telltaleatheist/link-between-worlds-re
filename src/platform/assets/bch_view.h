// The container of a BCH file, opened for reading: the header, the six sections and the relocation table, with the file left as it is.
// bch_read (textures) and the material reader both stand on this. The layout and its sources are in docs/texture-files.md.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "bch.h"

namespace albw_assets {

class BchView {
public:
    // Reads the header and the relocation table. Everything `bch_read` checks before the contents table is checked here, in the same order.
    // `info` gets the header fields (not the textures). The view keeps a pointer to `d`, which must outlive it.
    BchStatus open(const uint8_t* d, size_t n, BchInfo* info);

    const uint8_t* data() const { return d_; }
    size_t size() const { return n_; }
    bool has(uint64_t off, uint64_t len) const { return off <= n_ && len <= n_ - off; }
    // The word at file offset `off` as the game's loader would leave it: the stored word plus the base of every relocation that
    // targets it (bit 31 set for the 16-bit-index kinds). The caller has checked that the four bytes lie inside the file.
    uint32_t word(uint64_t off) const;
    // How the relocation that targets the word at `off` is stored (docs/bch.md, "The relocation": 2 the commands, 4 to 8 the data, 9 to 13 its
    // extension), or -1 when none does.
    int relocation(uint64_t off) const;
    // A zero-ended string of at most 255 bytes at `off` (false for offset 0, past the end, or no end).
    bool cstr(uint64_t off, std::string* out) const;
    // Section starts and lengths (the commands and raw lengths may have been cut to the file).
    uint32_t cont() const { return cont_; }
    uint32_t cont_length() const { return cont_l_; }
    uint32_t commands() const { return cmd_; }
    uint32_t raw() const { return raw_; }
    uint32_t raw_length() const { return raw_l_; }
    uint32_t ext() const { return ext_; }
    uint32_t ext_length() const { return ext_l_; }

private:
    struct Reloc { uint32_t at; uint32_t add; bool bit31; uint8_t type; };
    const uint8_t* d_ = nullptr;
    size_t n_ = 0;
    uint32_t cont_ = 0, str_ = 0, cmd_ = 0, raw_ = 0, ext_ = 0, rel_ = 0;
    uint32_t cont_l_ = 0, str_l_ = 0, cmd_l_ = 0, raw_l_ = 0, ext_l_ = 0, rel_l_ = 0;
    std::vector<Reloc> relocs_;   // sorted by `at`
};

}  // namespace albw_assets
