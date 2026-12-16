#include "ctpk.h"

#include <cstring>

namespace albw_assets {
namespace {
uint32_t le32(const uint8_t* p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
uint32_t le16(const uint8_t* p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }
bool in_range(uint64_t off, uint64_t len, uint64_t limit) { return off <= limit && len <= limit - off; }
}  // namespace

const char* ctpk_status_text(CtpkStatus s) {
    switch (s) {
    case CtpkStatus::Ok: return "ok";
    case CtpkStatus::TooShort: return "shorter than a header";
    case CtpkStatus::NotCtpk: return "not a CTPK";
    case CtpkStatus::BadHeader: return "the header's version, count or offsets are not valid";
    case CtpkStatus::BadRecord: return "a texture record is not valid";
    case CtpkStatus::BadSpan: return "a texture's data does not fit";
    }
    return "?";
}

// Header (0x20): "CTPK", u16 version (1), u16 texture count, u32 texture section offset, u32 texture section size, u32 hash
// section offset, u32 conversion-info offset, two reserved words. Records follow at 0x20, 0x20 bytes each: u32 name offset,
// u32 data size (all levels), u32 data offset (from the texture section), u32 format, u16 width, u16 height, u8 level count,
// u8 type, u16 cube direction, u32 level-size-table field, u32 time stamp. After the records come the level sizes (one u32 per
// level, texture after texture), then the NUL-terminated names.
CtpkStatus ctpk_read(const uint8_t* d, size_t n, std::vector<TextureInfo>* out) {
    out->clear();
    if (n < 0x20) return CtpkStatus::TooShort;
    if (memcmp(d, "CTPK", 4)) return CtpkStatus::NotCtpk;
    const uint32_t version = le16(d + 4), count = le16(d + 6);
    const uint64_t tex_off = le32(d + 8), tex_size = le32(d + 12);
    if (version != 1 || count == 0) return CtpkStatus::BadHeader;
    if (!in_range(tex_off, tex_size, n)) return CtpkStatus::BadHeader;
    const uint64_t rec_end = 0x20 + (uint64_t)count * 0x20;
    if (rec_end > n || rec_end > tex_off) return CtpkStatus::BadHeader;
    // The level-size table starts after the records; it grows by each texture's level count.
    uint64_t sizes_at = rec_end;
    std::vector<TextureInfo> v;
    for (uint32_t i = 0; i < count; i++) {
        const uint8_t* r = d + 0x20 + (size_t)i * 0x20;
        TextureInfo t;
        const uint64_t name_off = le32(r), dsize = le32(r + 4), doff = le32(r + 8);
        if (!albw_gfx::format_from_code((int)le32(r + 12), &t.format)) return CtpkStatus::BadRecord;
        t.width = le16(r + 16);
        t.height = le16(r + 18);
        t.visible_width = t.width;
        t.visible_height = t.height;
        t.mips = r[20];
        if (!t.mips || t.mips > 16 || !t.width || !t.height) return CtpkStatus::BadRecord;
        if (t.width % 8 || t.height % 8 || t.width > albw_gfx::kMaxTextureSide || t.height > albw_gfx::kMaxTextureSide) return CtpkStatus::BadRecord;
        if (name_off >= n) return CtpkStatus::BadRecord;
        const void* z = memchr(d + name_off, 0, n - (size_t)name_off);
        if (!z || (const uint8_t*)z - (d + name_off) > 255) return CtpkStatus::BadRecord;
        t.name.assign((const char*)d + name_off, (const char*)z);
        // The stated level sizes.
        if (!in_range(sizes_at, (uint64_t)t.mips * 4, n)) return CtpkStatus::BadSpan;
        uint64_t sum = 0;
        for (uint32_t l = 0; l < t.mips; l++) {
            const uint32_t s = le32(d + sizes_at + (size_t)l * 4);
            t.level_size.push_back(s);
            sum += s;
        }
        sizes_at += (uint64_t)t.mips * 4;
        if (sum != dsize) return CtpkStatus::BadSpan;
        t.size = dsize;
        if (!in_range(doff, dsize, tex_size)) return CtpkStatus::BadSpan;
        t.offset = tex_off + doff;
        // Each level must be what its dimensions and format need.
        for (uint32_t l = 0; l < t.mips; l++) {
            uint32_t w, h;
            level_dims(t.width, t.height, l, &w, &h);
            if (albw_gfx::encoded_size(t.format, w, h) != t.level_size[l]) return CtpkStatus::BadSpan;
        }
        v.push_back(std::move(t));
    }
    out->swap(v);
    return CtpkStatus::Ok;
}

}  // namespace albw_assets
