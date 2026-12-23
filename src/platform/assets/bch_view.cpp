#include "bch_view.h"

#include <algorithm>
#include <cstring>
#include "../ctr/le_bytes.h"

namespace albw_assets {
namespace {
using albw_ctr::le32;
using albw_ctr::le16;
bool in_range(uint64_t off, uint64_t len, uint64_t limit) { return off <= limit && len <= limit - off; }
}  // namespace

uint32_t BchView::word(uint64_t off) const {
    uint32_t v = le32(d_ + off);
    auto it = std::lower_bound(relocs_.begin(), relocs_.end(), (uint32_t)off, [](const Reloc& r, uint32_t o) { return r.at < o; });
    for (; it != relocs_.end() && it->at == (uint32_t)off; ++it) {
        v += it->add;
        if (it->bit31) v |= 0x80000000u;
    }
    return v;
}

int BchView::relocation(uint64_t off) const {
    auto it = std::lower_bound(relocs_.begin(), relocs_.end(), off, [](const Reloc& r, uint64_t o) { return r.at < o; });
    return it != relocs_.end() && it->at == off ? it->type : -1;
}

bool BchView::cstr(uint64_t off, std::string* out) const {
    if (off == 0 || off >= n_) return false;
    const void* z = memchr(d_ + off, 0, n_ - (size_t)off);
    if (!z || (const uint8_t*)z - (d_ + off) > 255) return false;
    out->assign((const char*)d_ + off, (const char*)z);
    return true;
}

// Header (little-endian): "BCH\0", u8 backward compatibility, u8 forward compatibility, u16 converter version, then
//   0x21: offsets of contents, strings, commands, raw data, raw ext, relocations (u32 each from 8), the six lengths, u32 length
//         of uninitialized data, u32 of uninitialized commands, u16 flags, u16 address count (0x44 bytes)
//   0x20: the same without raw ext: five offsets, five lengths, the two uninitialized lengths, flags, address count (0x3C bytes)
// A relocation entry: bits 0..24 the location (in words, or bytes when the target is the string section), bits 25..28 the
// target, bits 29..31 the source section; the word at the source section's start + location gets the target's base added.
BchStatus BchView::open(const uint8_t* d, size_t n, BchInfo* out) {
    *out = BchInfo();
    if (n < 8) return BchStatus::TooShort;
    if (memcmp(d, "BCH", 4)) return BchStatus::NotBch;
    const uint8_t ver = d[4];
    if (ver != 0x20 && ver != 0x21) return BchStatus::BadVersion;
    // 0x21 has a raw-ext section; 0x20 has five sections and a header of 0x3C bytes. Versions 6 and 8 (seven files in the dump) are
    // not read: their header is shorter and no layout for them was worked out (docs/texture-files.md, "BCH versions").
    const size_t hsize = ver == 0x21 ? 0x44 : 0x3C;
    if (n < hsize) return BchStatus::TooShort;
    d_ = d;
    n_ = n;
    relocs_.clear();
    const uint8_t* h = d + 8;
    if (ver == 0x21) {
        cont_ = le32(h); str_ = le32(h + 4); cmd_ = le32(h + 8); raw_ = le32(h + 12); ext_ = le32(h + 16); rel_ = le32(h + 20);
        cont_l_ = le32(h + 24); str_l_ = le32(h + 28); cmd_l_ = le32(h + 32); raw_l_ = le32(h + 36); ext_l_ = le32(h + 40); rel_l_ = le32(h + 44);
    } else {
        cont_ = le32(h); str_ = le32(h + 4); cmd_ = le32(h + 8); raw_ = le32(h + 12); rel_ = le32(h + 16); ext_ = raw_;
        cont_l_ = le32(h + 20); str_l_ = le32(h + 24); cmd_l_ = le32(h + 28); raw_l_ = le32(h + 32); rel_l_ = le32(h + 36); ext_l_ = 0;
    }
    BchInfo& info = *out;
    info.version = ver;
    info.forward = d[5];
    info.converter = (uint16_t)le16(d + 6);
    info.flags = (uint16_t)le16(d + hsize - 4);
    info.address_count = (uint16_t)le16(d + hsize - 2);
    uint32_t* const offs[6] = {&cont_, &str_, &cmd_, &raw_, &ext_, &rel_};
    uint32_t* const lens[6] = {&cont_l_, &str_l_, &cmd_l_, &raw_l_, &ext_l_, &rel_l_};
    for (int i = 0; i < 6; i++) {
        if (*offs[i] > n) return BchStatus::BadHeader;
        if (*lens[i] > n - *offs[i]) {
            if (i == 5) return BchStatus::BadHeader;
            *lens[i] = (uint32_t)(n - *offs[i]);
            info.cut_sections++;
        }
    }
    if (rel_l_ & 3) return BchStatus::BadHeader;
    const uint32_t base[16] = {cont_, str_, cmd_, cmd_, raw_, raw_, raw_, raw_, raw_, ext_, ext_, ext_, ext_, ext_, raw_, raw_};
    const uint32_t src_base[8] = {cont_, str_, cmd_, cmd_, raw_, raw_, raw_, raw_};
    const uint32_t src_len[8] = {cont_l_, str_l_, cmd_l_, cmd_l_, raw_l_, raw_l_, raw_l_, raw_l_};
    info.relocations = rel_l_ / 4;
    relocs_.reserve(info.relocations);
    for (uint32_t i = 0; i < info.relocations; i++) {
        const uint32_t v = le32(d + rel_ + (size_t)i * 4);
        uint64_t loc = v & 0x1FFFFFF;
        const uint32_t tgt = (v >> 25) & 0xF, src = v >> 29;
        if (tgt != 1) loc <<= 2;
        if (!in_range(loc, 4, src_len[src])) return BchStatus::BadRelocation;
        relocs_.push_back({(uint32_t)(src_base[src] + loc), base[tgt], tgt == 7 || tgt == 12, (uint8_t)tgt});
    }
    std::stable_sort(relocs_.begin(), relocs_.end(), [](const Reloc& a, const Reloc& b) { return a.at < b.at; });
    return BchStatus::Ok;
}

}  // namespace albw_assets
