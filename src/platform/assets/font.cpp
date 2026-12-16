#include "font.h"

#include <algorithm>
#include <cstring>
#include <set>

namespace albw_assets {
namespace {
uint32_t le32(const uint8_t* p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
uint32_t le16(const uint8_t* p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }

struct Block { char magic[5]; uint64_t at, size; };

const Block* block_at(const std::vector<Block>& bs, uint64_t body_off, const char* magic) {
    if (body_off < 8) return nullptr;
    for (const Block& b : bs)
        if (b.at == body_off - 8) return memcmp(b.magic, magic, 4) ? nullptr : &b;
    return nullptr;
}
}  // namespace

const char* font_status_text(FontStatus s) {
    switch (s) {
    case FontStatus::Ok: return "ok";
    case FontStatus::TooShort: return "shorter than a font header";
    case FontStatus::NotFont: return "not a font file";
    case FontStatus::Unsupported: return "a font kind that is not read (CFNT; none in the dump)";
    case FontStatus::BadHeader: return "the font header is not one the game accepts";
    case FontStatus::BadBlock: return "a block that does not fit the file";
    case FontStatus::BadInfo: return "a missing or inconsistent FINF block";
    case FontStatus::BadSheets: return "a missing or inconsistent TGLP block";
    case FontStatus::BadWidths: return "a bad CWDH block";
    case FontStatus::BadMap: return "a bad CMAP block";
    }
    return "?";
}

uint32_t Font::width_count() const {
    uint32_t n = 0;
    for (const WidthRange& r : width_ranges) n = std::max(n, r.last + 1);
    return n;
}

uint64_t Font::sheet_span(uint32_t sheet, uint64_t* size) const {
    *size = sheet_size;
    return sheet_offset + (uint64_t)sheet * sheet_size;
}

bool Font::glyph_index(uint32_t code, uint32_t* index) const {
    for (const Map& m : maps) {
        if (code < m.first || code > m.last) continue;
        switch (m.method) {
        case Direct: *index = code - m.first + m.index_offset; return true;
        case Table: {
            const uint16_t t = m.table[code - m.first];
            if (t != 0xFFFF) { *index = t; return true; }
            break;
        }
        case Scan: {
            size_t lo = 0, hi = m.scan.size();
            while (lo < hi) {
                const size_t mid = (lo + hi) / 2;
                if (m.scan[mid].first < code) lo = mid + 1;
                else hi = mid;
            }
            if (lo < m.scan.size() && m.scan[lo].first == code) { *index = m.scan[lo].second; return true; }
            break;
        }
        }
    }
    return false;
}

Glyph Font::glyph(uint32_t index) const {
    Glyph g;
    g.index = index;
    g.widths = default_width;
    for (const WidthRange& r : width_ranges)
        if (index >= r.first && index <= r.last) { g.widths = r.entries[index - r.first]; break; }
    const uint64_t per = (uint64_t)columns * rows;
    if (index >= glyph_capacity()) return g;   // outside the sheets: no pixels (a font read here never maps to one)
    g.sheet = (uint32_t)(index / per);
    const uint32_t local = (uint32_t)(index % per), col = local % columns, row = local / columns;
    g.src_x = col * (cell_w + 1) + 1;
    g.src_y = row * (cell_h + 1) + 1;
    g.src_w = std::min<uint32_t>(g.widths.glyph, cell_w);
    g.src_h = cell_h;
    return g;
}

Glyph Font::find(uint32_t cp) const {
    uint32_t idx;
    if (cp <= 0xFFFF && glyph_index(cp, &idx)) return glyph(idx);
    Glyph g = glyph(replacement_index);
    g.replacement = true;
    return g;
}

FontStatus font_read(const uint8_t* d, size_t n, Font* out) {
    *out = Font();
    if (n < 0x14) return FontStatus::TooShort;
    if (!memcmp(d, "CFNT", 4)) return FontStatus::Unsupported;
    if (memcmp(d, "FFNT", 4)) return FontStatus::NotFont;
    // 003E6600 (called from 00420F0C with the version 0x04000000 for FFNT): byte-order mark 0xFEFF, version top byte 4, next 0.
    if (le16(d + 4) != 0xFEFF) return FontStatus::BadHeader;
    const uint32_t ver = le32(d + 8);
    if ((ver >> 24) != 4 || ((ver >> 16) & 0xFF) != 0) return FontStatus::BadHeader;
    const uint64_t hsize = le16(d + 6), fsize = le32(d + 12), count = le16(d + 0x10);
    if (hsize < 0x14 || fsize < hsize || fsize > n || count < 1 || count > 64) return FontStatus::BadHeader;
    // The block walk (00420F0C): from the header size, each next block at the previous one's size.
    std::vector<Block> bs;
    uint64_t pos = hsize;
    for (uint64_t i = 0; i < count; i++) {
        if (pos > fsize || fsize - pos < 8) return FontStatus::BadBlock;
        Block b;
        memcpy(b.magic, d + pos, 4);
        b.magic[4] = 0;
        b.at = pos;
        b.size = le32(d + pos + 4);
        if (b.size < 8 || b.size > fsize - pos) return FontStatus::BadBlock;
        bs.push_back(b);
        pos += b.size;
    }
    const Block* finf = nullptr;
    for (const Block& b : bs)
        if (!memcmp(b.magic, "FINF", 4)) { finf = &b; break; }
    if (!finf || finf->size < 0x20) return FontStatus::BadInfo;
    const uint8_t* f = d + finf->at + 8;
    Font& o = *out;
    o.type = f[0]; o.height = f[1]; o.width = f[2]; o.ascent = f[3];
    o.line_feed = (uint16_t)le16(f + 4);
    o.replacement_index = (uint16_t)le16(f + 6);
    o.default_width.left = (int8_t)f[8]; o.default_width.glyph = f[9]; o.default_width.advance = f[10];
    o.encoding = f[11];
    const uint32_t tglp_off = le32(f + 12), cwdh_off = le32(f + 16), cmap_off = le32(f + 20);
    const Block* tg = block_at(bs, tglp_off, "TGLP");
    if (!tg) return FontStatus::BadInfo;
    // TGLP
    if (tg->size < 8 + 0x18) return FontStatus::BadSheets;
    const uint8_t* t = d + tg->at + 8;
    o.cell_w = t[0]; o.cell_h = t[1]; o.sheet_count = t[2]; o.max_char_width = t[3];
    o.sheet_size = le32(t + 4);
    o.baseline = le16(t + 8);
    if (!albw_gfx::format_from_code((int)le16(t + 10), &o.sheet_format)) return FontStatus::BadSheets;
    o.columns = le16(t + 12); o.rows = le16(t + 14);
    o.sheet_w = le16(t + 16); o.sheet_h = le16(t + 18);
    o.sheet_offset = le32(t + 20);
    if (!o.cell_w || !o.cell_h || !o.sheet_count || !o.columns || !o.rows) return FontStatus::BadSheets;
    // Each cell has a one-pixel border on its left and top (the pitch is the cell size plus one): the grid must fit.
    if ((uint64_t)o.columns * (o.cell_w + 1) > o.sheet_w || (uint64_t)o.rows * (o.cell_h + 1) > o.sheet_h) return FontStatus::BadSheets;
    const size_t need = albw_gfx::encoded_size(o.sheet_format, o.sheet_w, o.sheet_h);
    if (!need || need != o.sheet_size) return FontStatus::BadSheets;
    if (o.sheet_offset > fsize || (uint64_t)o.sheet_count * o.sheet_size > fsize - o.sheet_offset) return FontStatus::BadSheets;
    if (o.replacement_index >= o.glyph_capacity()) return FontStatus::BadInfo;
    // CWDH chain
    std::set<uint64_t> seen;
    uint64_t off = cwdh_off;
    while (off) {
        const Block* b = block_at(bs, off, "CWDH");
        if (!b || !seen.insert(off).second) return FontStatus::BadWidths;
        if (b->size < 8 + 8) return FontStatus::BadWidths;
        const uint8_t* w = d + b->at + 8;
        Font::WidthRange r;
        r.first = le16(w); r.last = le16(w + 2);
        if (r.first > r.last) return FontStatus::BadWidths;
        const uint64_t cnt = (uint64_t)r.last - r.first + 1;
        if (8 + cnt * 3 > b->size - 8) return FontStatus::BadWidths;
        for (uint64_t i = 0; i < cnt; i++) {
            FontWidth fw;
            fw.left = (int8_t)w[8 + i * 3]; fw.glyph = w[9 + i * 3]; fw.advance = w[10 + i * 3];
            r.entries.push_back(fw);
        }
        o.width_ranges.push_back(std::move(r));
        off = le32(w + 4);
    }
    // CMAP chain
    seen.clear();
    off = cmap_off;
    while (off) {
        const Block* b = block_at(bs, off, "CMAP");
        if (!b || !seen.insert(off).second) return FontStatus::BadMap;
        if (b->size < 8 + 12) return FontStatus::BadMap;
        const uint8_t* m = d + b->at + 8;
        const uint64_t body = b->size - 8;
        Font::Map mp;
        mp.first = le16(m); mp.last = le16(m + 2);
        const uint32_t method = le16(m + 4);
        if (mp.first > mp.last || method > 2) return FontStatus::BadMap;
        mp.method = (Font::Method)method;
        const uint8_t* data = m + 12;
        const uint64_t room = body - 12;
        const uint64_t span = (uint64_t)mp.last - mp.first + 1;
        if (mp.method == Font::Direct) {
            if (room < 2) return FontStatus::BadMap;
            mp.index_offset = le16(data);
            if ((uint64_t)mp.index_offset + span - 1 >= o.glyph_capacity()) return FontStatus::BadMap;
        } else if (mp.method == Font::Table) {
            if (span * 2 > room) return FontStatus::BadMap;
            for (uint64_t i = 0; i < span; i++) {
                const uint16_t v = (uint16_t)le16(data + i * 2);
                if (v != 0xFFFF && v >= o.glyph_capacity()) return FontStatus::BadMap;
                mp.table.push_back(v);
            }
        } else {
            if (room < 2) return FontStatus::BadMap;
            const uint64_t cnt = le16(data);
            if (2 + cnt * 4 > room) return FontStatus::BadMap;
            int prev = -1;
            for (uint64_t i = 0; i < cnt; i++) {
                const uint16_t code = (uint16_t)le16(data + 2 + i * 4), idx = (uint16_t)le16(data + 4 + i * 4);
                if ((int)code <= prev || code < mp.first || code > mp.last || idx >= o.glyph_capacity()) return FontStatus::BadMap;
                prev = code;
                mp.scan.push_back({code, idx});
            }
        }
        o.maps.push_back(std::move(mp));
        off = le32(m + 8);
    }
    return FontStatus::Ok;
}

}  // namespace albw_assets
