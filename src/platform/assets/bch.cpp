#include "bch.h"
#include "bch_view.h"

#include <algorithm>
#include <cstring>

namespace albw_assets {
namespace {
uint32_t le32(const uint8_t* p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
bool in_range(uint64_t off, uint64_t len, uint64_t limit) { return off <= limit && len <= limit - off; }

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
    case BchStatus::BadModel: return "a model does not fit";
    case BchStatus::BadMaterial: return "a material does not fit";
    case BchStatus::BadMesh: return "a mesh does not fit";
    case BchStatus::BadSkeleton: return "a skeleton does not fit or loops";
    case BchStatus::BadAnimation: return "an animation does not fit";
    }
    return "?";
}

bool bch_is(const uint8_t* d, size_t n) { return n >= 8 && !memcmp(d, "BCH", 4); }

// The header and the relocation table are read by BchView (bch_view.cpp); this reads the contents: fifteen {table pointer, count, name
// tree}, of which the textures are the fourth.
BchStatus bch_read(const uint8_t* d, size_t n, BchInfo* out) {
    BchView r;
    BchInfo info;
    const BchStatus st = r.open(d, n, &info);
    if (st != BchStatus::Ok) { *out = BchInfo(); return st; }
    if (!in_range(0, 15 * 12, r.cont_length())) return BchStatus::BadContents;
    for (int i = 0; i < 15; i++) info.counts[i] = le32(d + r.cont() + (size_t)i * 12 + 4);
    const uint32_t tcount = info.counts[3];
    const uint32_t ttable = r.word(r.cont() + 3 * 12);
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
        const bool in_raw = t.offset >= r.raw() && in_range(t.offset - r.raw(), t.size, r.raw_length());
        const bool in_ext = r.ext_length() && t.offset >= r.ext() && in_range(t.offset - r.ext(), t.size, r.ext_length());
        if (!in_raw && !in_ext) return BchStatus::BadTexture;
        const uint32_t name = r.word(obj + 0x1C);
        if (name && !r.cstr(name, &t.name)) return BchStatus::BadTexture;
        info.textures.push_back(std::move(t));
    }
    *out = std::move(info);
    return BchStatus::Ok;
}

}  // namespace albw_assets
