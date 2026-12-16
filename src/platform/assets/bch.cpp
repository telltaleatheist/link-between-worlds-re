#include "bch.h"

#include <algorithm>
#include <cstring>

namespace albw_assets {
namespace {
uint32_t le32(const uint8_t* p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
uint32_t le16(const uint8_t* p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }
bool in_range(uint64_t off, uint64_t len, uint64_t limit) { return off <= limit && len <= limit - off; }

struct Reloc { uint32_t at; uint32_t add; bool bit31; };

struct Reader {
    const uint8_t* d;
    size_t n;
    uint32_t cont, str, cmd, raw, ext, rel;
    uint32_t cont_l, str_l, cmd_l, raw_l, ext_l, rel_l;
    std::vector<Reloc> relocs;   // sorted by `at`

    bool has(uint64_t off, uint64_t len) const { return in_range(off, len, n); }
    // The word at file offset `off` as the game's loader would leave it: the stored word plus the base of every relocation
    // that targets it (bit 31 set for the 16-bit-index kinds).
    uint32_t word(uint64_t off) const {
        uint32_t v = le32(d + off);
        auto it = std::lower_bound(relocs.begin(), relocs.end(), (uint32_t)off, [](const Reloc& r, uint32_t o) { return r.at < o; });
        for (; it != relocs.end() && it->at == (uint32_t)off; ++it) {
            v += it->add;
            if (it->bit31) v |= 0x80000000u;
        }
        return v;
    }
    bool cstr(uint64_t off, std::string* out) const {
        if (off == 0 || off >= n) return false;
        const void* z = memchr(d + off, 0, n - (size_t)off);
        if (!z || (const uint8_t*)z - (d + off) > 255) return false;
        out->assign((const char*)d + off, (const char*)z);
        return true;
    }
};
}  // namespace

const char* bch_status_text(BchStatus s) {
    switch (s) {
    case BchStatus::Ok: return "ok";
    case BchStatus::TooShort: return "shorter than a header";
    case BchStatus::NotBch: return "not a BCH";
    case BchStatus::BadVersion: return "a version this reader does not handle";
    case BchStatus::BadHeader: return "a section runs past the file";
    case BchStatus::BadRelocation: return "a relocation entry points outside its section";
    case BchStatus::BadContents: return "a content table does not fit";
    case BchStatus::BadTexture: return "a texture does not fit";
    }
    return "?";
}

bool bch_is(const uint8_t* d, size_t n) { return n >= 8 && !memcmp(d, "BCH", 4); }

// Header (little-endian): "BCH\0", u8 backward compatibility, u8 forward compatibility, u16 converter version, then
//   0x21: offsets of contents, strings, commands, raw data, raw ext, relocations (u32 each from 8), the six lengths, u32 length
//         of uninitialized data, u32 of uninitialized commands, u16 flags, u16 address count (0x44 bytes)
//   0x20: the same without raw ext: five offsets, five lengths, the two uninitialized lengths, flags, address count (0x3C bytes)
// A relocation entry: bits 0..24 the location (in words, or bytes when the target is the string section), bits 25..28 the
// target, bits 29..31 the source section; the word at the source section's start + location gets the target's base added.
BchStatus bch_read(const uint8_t* d, size_t n, BchInfo* out) {
    *out = BchInfo();
    if (n < 8) return BchStatus::TooShort;
    if (memcmp(d, "BCH", 4)) return BchStatus::NotBch;
    const uint8_t ver = d[4];
    if (ver != 0x20 && ver != 0x21) return BchStatus::BadVersion;
    // 0x21 has a raw-ext section; 0x20 has five sections and a header of 0x3C bytes. Versions 6 and 8 (seven files in the dump) are
    // not read: the game's own loader refuses every file whose forward-compatibility byte is under 0x21 (USA 003FCD74), and
    // their texture addresses are relocated with a target the loader does not give a raw base.
    const size_t hsize = ver == 0x21 ? 0x44 : 0x3C;
    if (n < hsize) return BchStatus::TooShort;
    Reader r;
    r.d = d;
    r.n = n;
    const uint8_t* h = d + 8;
    if (ver == 0x21) {
        r.cont = le32(h); r.str = le32(h + 4); r.cmd = le32(h + 8); r.raw = le32(h + 12); r.ext = le32(h + 16); r.rel = le32(h + 20);
        r.cont_l = le32(h + 24); r.str_l = le32(h + 28); r.cmd_l = le32(h + 32); r.raw_l = le32(h + 36); r.ext_l = le32(h + 40); r.rel_l = le32(h + 44);
    } else {
        r.cont = le32(h); r.str = le32(h + 4); r.cmd = le32(h + 8); r.raw = le32(h + 12); r.rel = le32(h + 16); r.ext = r.raw;
        r.cont_l = le32(h + 20); r.str_l = le32(h + 24); r.cmd_l = le32(h + 28); r.raw_l = le32(h + 32); r.rel_l = le32(h + 36); r.ext_l = 0;
    }
    BchInfo info;
    info.version = ver;
    info.forward = d[5];
    info.converter = (uint16_t)le16(d + 6);
    info.flags = (uint16_t)le16(d + hsize - 4);
    info.address_count = (uint16_t)le16(d + hsize - 2);
    // A section must start inside the file. A length that runs past the end is cut to the file (four files in the dump say a raw
    // length a few bytes over the end, with no data in it); the cut sections are counted. The relocation table is not cut.
    uint32_t* const offs[6] = {&r.cont, &r.str, &r.cmd, &r.raw, &r.ext, &r.rel};
    uint32_t* const lens[6] = {&r.cont_l, &r.str_l, &r.cmd_l, &r.raw_l, &r.ext_l, &r.rel_l};
    for (int i = 0; i < 6; i++) {
        if (*offs[i] > n) return BchStatus::BadHeader;
        if (*lens[i] > n - *offs[i]) {
            if (i == 5) return BchStatus::BadHeader;
            *lens[i] = (uint32_t)(n - *offs[i]);
            info.cut_sections++;
        }
    }
    if (r.rel_l & 3) return BchStatus::BadHeader;
    // The relocation table.
    const uint32_t base[16] = {r.cont, r.str, r.cmd, r.cmd, r.raw, r.raw, r.raw, r.raw, r.raw, r.ext, r.ext, r.ext, r.ext, r.ext, r.raw, r.raw};
    const uint32_t src_base[8] = {r.cont, r.str, r.cmd, r.cmd, r.raw, r.raw, r.raw, r.raw};
    const uint32_t src_len[8] = {r.cont_l, r.str_l, r.cmd_l, r.cmd_l, r.raw_l, r.raw_l, r.raw_l, r.raw_l};
    info.relocations = r.rel_l / 4;
    r.relocs.reserve(info.relocations);
    for (uint32_t i = 0; i < info.relocations; i++) {
        const uint32_t v = le32(d + r.rel + (size_t)i * 4);
        uint64_t loc = v & 0x1FFFFFF;
        const uint32_t tgt = (v >> 25) & 0xF, src = v >> 29;
        if (tgt != 1) loc <<= 2;
        if (!in_range(loc, 4, src_len[src])) return BchStatus::BadRelocation;
        r.relocs.push_back({(uint32_t)(src_base[src] + loc), base[tgt], tgt == 7 || tgt == 12});
    }
    std::stable_sort(r.relocs.begin(), r.relocs.end(), [](const Reloc& a, const Reloc& b) { return a.at < b.at; });
    // The contents: fifteen {table pointer, count, name tree}; the textures are the fourth.
    if (!in_range(0, 15 * 12, r.cont_l)) return BchStatus::BadContents;
    for (int i = 0; i < 15; i++) info.counts[i] = le32(d + r.cont + (size_t)i * 12 + 4);
    const uint32_t tcount = info.counts[3];
    const uint32_t ttable = r.word(r.cont + 3 * 12);
    if (tcount && !r.has(ttable, (uint64_t)tcount * 4)) return BchStatus::BadContents;
    for (uint32_t i = 0; i < tcount; i++) {
        const uint32_t obj = r.word(ttable + (size_t)i * 4);
        if (!r.has(obj, 0x20)) return BchStatus::BadTexture;
        TextureInfo t;
        // The record: a command blob {pointer, word count} for each of three units (the first is the texture's), u8 format
        // at 0x18, u8 level count at 0x19, name pointer at 0x1C.
        const uint32_t blob = r.word(obj), words = le32(d + obj + 4);
        if (!r.has(blob, (uint64_t)words * 4)) return BchStatus::BadTexture;
        uint32_t dim = 0, addr = 0, fmt = 0;
        bool have_fmt = false;
        uint32_t k = 0;
        while (k + 1 < words) {
            const uint32_t p0 = r.word(blob + (size_t)k * 4), hd = le32(d + blob + (size_t)k * 4 + 4);
            const uint32_t reg = hd & 0xFFFF, extra = (hd >> 20) & 0xFF, cons = hd >> 31;
            if (k + 2 + extra > words) return BchStatus::BadTexture;
            for (uint32_t j = 0; j <= extra; j++) {
                const uint32_t v = j == 0 ? p0 : r.word(blob + (size_t)(k + 2 + j - 1) * 4);
                const uint32_t rg = (j == 0 || !cons) ? reg : reg + j;
                if (rg == 0x82) dim = v;
                else if (rg == 0x85) addr = v;
                else if (rg == 0x8E) { fmt = v; have_fmt = true; }
            }
            k += 2 + extra;
            if (k & 1) k++;
        }
        t.width = (dim >> 16) & 0x7FF;
        t.height = dim & 0x7FF;
        t.record_format = d[obj + 0x18];
        t.register_format = have_fmt ? (int)(fmt & 0xF) : -1;
        int code = t.record_format;
        if (code >= albw_gfx::kTexFormatCount) code = t.register_format;
        if (!albw_gfx::format_from_code(code, &t.format)) return BchStatus::BadTexture;
        t.mips = d[obj + 0x19] ? d[obj + 0x19] : 1;
        t.visible_width = t.width;
        t.visible_height = t.height;
        if (!t.width || !t.height || t.width % 8 || t.height % 8 || t.width > albw_gfx::kMaxTextureSide || t.height > albw_gfx::kMaxTextureSide)
            return BchStatus::BadTexture;
        if (!compute_levels(&t)) return BchStatus::BadTexture;
        t.offset = addr & 0x0FFFFFFF;
        // The data must lie inside the raw section or the raw-ext one (the sections the converter puts texture data in).
        const bool in_raw = t.offset >= r.raw && in_range(t.offset - r.raw, t.size, r.raw_l);
        const bool in_ext = r.ext_l && t.offset >= r.ext && in_range(t.offset - r.ext, t.size, r.ext_l);
        if (!in_raw && !in_ext) return BchStatus::BadTexture;
        const uint32_t name = r.word(obj + 0x1C);
        if (name && !r.cstr(name, &t.name)) return BchStatus::BadTexture;
        info.textures.push_back(std::move(t));
    }
    *out = std::move(info);
    return BchStatus::Ok;
}

}  // namespace albw_assets
