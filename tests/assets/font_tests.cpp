// Tests of the font reader and the layout helper (src/platform/assets: font, font_layout). Every font here is made from
// nothing by build_font() below (no game bytes); every expected number is worked out by hand from the layout in
// docs/fonts.md. `font_tests local_dump` is the local check against a real dump named by ALBW_DUMP: it reads every font in the
// dump, decodes every sheet and looks up every character, printing counts only (it is not a registered test).
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include <SDL3/SDL.h>

#include "../../src/platform/assets/font.h"
#include "../../src/platform/assets/font_layout.h"
#include "../../src/platform/fs/game_files.h"
#include "../../src/platform/fs/sarc.h"
#include "../../src/platform/fs/yaz0.h"
#include "../native/quiet_faults.h"

static int g_checks = 0, g_failed = 0;
#define CHECK(cond, what)                                                     \
    do {                                                                      \
        g_checks++;                                                           \
        if (!(cond)) {                                                        \
            g_failed++;                                                       \
            printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, what);           \
        }                                                                     \
    } while (0)

using namespace albw_assets;
typedef std::vector<uint8_t> Bytes;

static void p16(Bytes& b, size_t o, uint32_t v) { b[o] = (uint8_t)v; b[o + 1] = (uint8_t)(v >> 8); }
static void p32(Bytes& b, size_t o, uint32_t v) { p16(b, o, v & 0xFFFF); p16(b, o + 2, v >> 16); }
static uint32_t g32(const Bytes& b, size_t o) { return b[o] | b[o + 1] << 8 | b[o + 2] << 16 | (uint32_t)b[o + 3] << 24; }

// ----------------------------------------------------------------------------------------------------------- the made-up font
//
// Cells 10 x 12 (pitch 11 x 13), 5 columns and 2 rows of 64 x 32 A4 sheets (5 * 11 = 55 <= 64, 2 * 13 = 26 <= 32), two sheets:
// 10 glyphs a sheet, glyph indices 0 to 19. Widths of glyph i: left (i % 4) - 1, glyph width 5 + i % 3, advance glyph + 2,
// in two CWDH blocks (0 to 9 and 10 to 19). Line feed 14, replacement glyph 1, default widths (0, 4, 4).
// Maps, chained in this order:
//   1 direct   codes 0x41..0x45 ('A'..'E')  index = code - 0x41 + 2          (A 2, B 3, C 4, D 5, E 6)
//   2 table    codes 0x61..0x65 ('a'..'e')  [10, none, 12, 13, none]         (a 10, c 12, d 13)
//   3 scan     0x62 'b' -> 14, 0x65 'e' -> 15, 0x3042 -> 19                   (b 14, e 15, U+3042 19)
struct FontOpt {
    uint32_t sheets = 2, columns = 5, rows = 2, cell_w = 10, cell_h = 12, sheet_w = 64, sheet_h = 32, format = 11;
    uint32_t sheet_size = 1024;
    uint32_t version = 0x04000000, bom = 0xFEFF, header_size = 0x14, blocks_override = 0;
    uint32_t alter = 1;
    uint32_t cwdh0_next_delta = 0;      // added to the first CWDH's next pointer
    uint32_t cmap_scan_codes_swap = 0;  // 1: the scan map's codes are not ascending
    uint32_t direct_offset = 2;
    uint32_t table_index_a = 10;
    uint32_t scan_index_b = 14;
    uint32_t cmap1_method = 0;
    uint32_t cmap_next_loop = 0;        // 1: the last map points back at the first
    bool skip_finf = false;
};
struct FontBuilt { Bytes b; size_t finf, tglp, cwdh0, cwdh1, cmap1, cmap2, cmap3, sheet0; };

static FontBuilt build_font(const FontOpt& o = FontOpt()) {
    FontBuilt r;
    Bytes b(0x14, 0);
    memcpy(&b[0], "FFNT", 4);
    p16(b, 4, o.bom); p16(b, 6, o.header_size); p32(b, 8, o.version);
    auto block = [&](const char* magic, size_t body) {
        size_t at = b.size();
        b.resize(at + 8 + body, 0);
        memcpy(&b[at], magic, 4);
        p32(b, at + 4, (uint32_t)(8 + body));
        return at;
    };
    size_t nblocks = 0;
    r.finf = block("FINF", 0x18); nblocks++;
    r.tglp = block("TGLP", 0x18);
    // sheets live after the TGLP block, aligned to 0x20 here; the block's size is its header and fields, the data comes after the
    // other blocks in this builder: CWDH, CMAP first, then the sheets at the end
    r.cwdh0 = block("CWDH", 8 + 10 * 3 + 2);
    r.cwdh1 = block("CWDH", 8 + 10 * 3 + 2);
    r.cmap1 = block("CMAP", 12 + 4);
    r.cmap2 = block("CMAP", 12 + 5 * 2 + 2);
    r.cmap3 = block("CMAP", 12 + 2 + 3 * 4 + 2);
    nblocks = 7;
    while (b.size() % 0x20) b.push_back(0);
    r.sheet0 = b.size();
    b.resize(r.sheet0 + (size_t)o.sheets * o.sheet_size, 0xA5);
    // header
    p32(b, 12, (uint32_t)b.size());
    p16(b, 0x10, o.blocks_override ? o.blocks_override : (uint32_t)nblocks);
    // FINF body: type, height, width, ascent, line feed, replacement, default widths, encoding, tglp, cwdh, cmap
    size_t f = r.finf + 8;
    b[f] = 2; b[f + 1] = 12; b[f + 2] = 10; b[f + 3] = 10;
    p16(b, f + 4, 14); p16(b, f + 6, o.alter);
    b[f + 8] = 0; b[f + 9] = 4; b[f + 10] = 4; b[f + 11] = 1;
    p32(b, f + 12, (uint32_t)(r.tglp + 8)); p32(b, f + 16, (uint32_t)(r.cwdh0 + 8)); p32(b, f + 20, (uint32_t)(r.cmap1 + 8));
    // TGLP body
    size_t t = r.tglp + 8;
    b[t] = (uint8_t)o.cell_w; b[t + 1] = (uint8_t)o.cell_h; b[t + 2] = (uint8_t)o.sheets; b[t + 3] = 10;
    p32(b, t + 4, o.sheet_size); p16(b, t + 8, 10); p16(b, t + 10, o.format);
    p16(b, t + 12, o.columns); p16(b, t + 14, o.rows); p16(b, t + 16, o.sheet_w); p16(b, t + 18, o.sheet_h);
    p32(b, t + 20, (uint32_t)r.sheet0);
    // CWDH
    for (int k = 0; k < 2; k++) {
        size_t w = (k ? r.cwdh1 : r.cwdh0) + 8;
        p16(b, w, k * 10); p16(b, w + 2, k * 10 + 9);
        p32(b, w + 4, k ? 0 : (uint32_t)(r.cwdh1 + 8 + o.cwdh0_next_delta));
        for (int i = 0; i < 10; i++) {
            int gi = k * 10 + i;
            b[w + 8 + i * 3] = (uint8_t)(int8_t)((gi % 4) - 1);
            b[w + 9 + i * 3] = (uint8_t)(5 + gi % 3);
            b[w + 10 + i * 3] = (uint8_t)(5 + gi % 3 + 2);
        }
    }
    // CMAP 1: direct
    size_t m = r.cmap1 + 8;
    p16(b, m, 0x41); p16(b, m + 2, 0x45); p16(b, m + 4, o.cmap1_method); p32(b, m + 8, (uint32_t)(r.cmap2 + 8));
    p16(b, m + 12, o.direct_offset);
    // CMAP 2: table
    m = r.cmap2 + 8;
    p16(b, m, 0x61); p16(b, m + 2, 0x65); p16(b, m + 4, 1); p32(b, m + 8, (uint32_t)(r.cmap3 + 8));
    const uint16_t tab[5] = {(uint16_t)o.table_index_a, 0xFFFF, 12, 13, 0xFFFF};
    for (int i = 0; i < 5; i++) p16(b, m + 12 + i * 2, tab[i]);
    // CMAP 3: scan, codes 0x62, 0x65, 0x3042
    m = r.cmap3 + 8;
    p16(b, m, 0); p16(b, m + 2, 0xFFFF); p16(b, m + 4, 2); p32(b, m + 8, o.cmap_next_loop ? (uint32_t)(r.cmap1 + 8) : 0);
    p16(b, m + 12, 3);
    uint16_t codes[3] = {0x62, 0x65, 0x3042}, idx[3] = {(uint16_t)o.scan_index_b, 15, 19};
    if (o.cmap_scan_codes_swap) std::swap(codes[0], codes[1]);
    for (int i = 0; i < 3; i++) { p16(b, m + 14 + i * 4, codes[i]); p16(b, m + 16 + i * 4, idx[i]); }
    if (o.skip_finf) memcpy(&b[r.finf], "FINX", 4);
    r.b = b;
    return r;
}
static FontStatus rd(const Bytes& b, Font* f = nullptr) {
    Font local;
    return font_read(b.data(), b.size(), f ? f : &local);
}

// ----------------------------------------------------------------------------------------------------------- tests

static void test_font_reads() {
    FontBuilt fb = build_font();
    Font f;
    CHECK(rd(fb.b, &f) == FontStatus::Ok, "the made-up font reads");
    CHECK(f.type == 2 && f.height == 12 && f.width == 10 && f.ascent == 10 && f.line_feed == 14 && f.replacement_index == 1, "FINF fields");
    CHECK(f.default_width.left == 0 && f.default_width.glyph == 4 && f.default_width.advance == 4 && f.encoding == 1, "default widths and encoding");
    CHECK(f.cell_w == 10 && f.cell_h == 12 && f.sheet_count == 2 && f.columns == 5 && f.rows == 2 && f.sheet_w == 64 && f.sheet_h == 32 && f.baseline == 10, "TGLP fields");
    CHECK(f.sheet_format == albw_gfx::TexFormat::A4 && f.sheet_size == 1024 && f.sheet_offset == fb.sheet0, "sheet format, size and offset");
    CHECK(f.glyphs_per_sheet() == 10 && f.glyph_capacity() == 20, "ten glyphs a sheet, twenty in all");
    uint64_t sz;
    CHECK(f.sheet_span(1, &sz) == fb.sheet0 + 1024 && sz == 1024, "sheet 1 starts one sheet size after sheet 0");
    CHECK(f.width_ranges.size() == 2 && f.width_ranges[0].first == 0 && f.width_ranges[0].last == 9 && f.width_ranges[1].first == 10 && f.width_ranges[1].last == 19 && f.width_count() == 20, "the CWDH chain: two ranges, 0 to 19");
    CHECK(f.maps.size() == 3 && f.maps[0].method == Font::Direct && f.maps[1].method == Font::Table && f.maps[2].method == Font::Scan, "the CMAP chain: direct, table, scan");
    // the sheets decode: the whole A4 sheet through ALBW-41's decoder
    std::vector<uint8_t> px(64 * 32 * 4);
    uint64_t off = f.sheet_span(1, &sz);
    CHECK(albw_gfx::decode(f.sheet_format, fb.b.data() + off, (size_t)sz, f.sheet_w, f.sheet_h, px.data(), px.size()) == albw_gfx::DecodeStatus::Ok, "a sheet decodes");
}

static void test_font_lookup() {
    Font f;
    CHECK(rd(build_font().b, &f) == FontStatus::Ok, "reads");
    uint32_t i = 99;
    CHECK(f.glyph_index('A', &i) && i == 2 && f.glyph_index('E', &i) && i == 6, "direct map: A 2, E 6");
    CHECK(f.glyph_index('C', &i) && i == 4, "direct map: C 4 (code - 0x41 + 2)");
    CHECK(!f.glyph_index('F', &i), "F is in no map");
    CHECK(f.glyph_index('a', &i) && i == 10 && f.glyph_index('c', &i) && i == 12 && f.glyph_index('d', &i) && i == 13, "table map: a 10, c 12, d 13");
    CHECK(f.glyph_index('b', &i) && i == 14, "b is a hole in the table, so the next map (scan) gives 14");
    CHECK(f.glyph_index('e', &i) && i == 15, "e is a hole in the table, so the scan map gives 15");
    CHECK(f.glyph_index(0x3042, &i) && i == 19, "scan map: U+3042 is 19");
    CHECK(!f.glyph_index(0x3043, &i) && !f.glyph_index(' ', &i) && !f.glyph_index(0xFFFF, &i), "codes in no map");
    // glyph rectangles by hand: pitch 11 x 13, one pixel border. Index 2: sheet 0, column 2, row 0: x = 2 * 11 + 1 = 23, y = 1.
    Glyph g = f.glyph(2);
    CHECK(g.sheet == 0 && g.src_x == 23 && g.src_y == 1 && g.src_w == 7 && g.src_h == 12 && g.widths.left == 1 && g.widths.glyph == 7 && g.widths.advance == 9 && !g.replacement, "glyph 2: sheet 0, (23,1) 7x12, widths 1/7/9");
    g = f.glyph(12);    // sheet 1, local 2: column 2, row 0: (23, 1); widths: left (12 % 4) - 1 = -1, glyph 5 + 0 = 5, advance 7
    CHECK(g.sheet == 1 && g.src_x == 23 && g.src_y == 1 && g.widths.left == -1 && g.widths.glyph == 5 && g.widths.advance == 7, "glyph 12: sheet 1, (23,1), widths -1/5/7");
    g = f.glyph(15);    // sheet 1, local 5: column 0, row 1: (1, 14); left (15 % 4) - 1 = 2, glyph 5 + 0 = 5, advance 7
    CHECK(g.sheet == 1 && g.src_x == 1 && g.src_y == 14 && g.widths.left == 2 && g.widths.glyph == 5 && g.widths.advance == 7, "glyph 15: sheet 1, (1,14), widths 2/5/7");
    g = f.glyph(19);    // sheet 1, local 9: column 4, row 1: (45, 14); left 2, glyph 5 + 1 = 6, advance 8
    CHECK(g.sheet == 1 && g.src_x == 45 && g.src_y == 14 && g.widths.left == 2 && g.widths.glyph == 6 && g.widths.advance == 8, "glyph 19: sheet 1, (45,14), widths 2/6/8");
    g = f.glyph(9);     // sheet 0, local 9: column 4, row 1: (45, 14)
    CHECK(g.sheet == 0 && g.src_x == 45 && g.src_y == 14, "glyph 9 is the last of sheet 0");
    g = f.glyph(10);    // sheet 1, local 0: (1, 1)
    CHECK(g.sheet == 1 && g.src_x == 1 && g.src_y == 1, "glyph 10 is the first of sheet 1");
    g = f.glyph(20);
    CHECK(g.src_w == 0 && g.src_h == 0, "a glyph past the sheets has no pixels");
    // find(): the replacement for a missing character is glyph 1: sheet 0, column 1: x = 12, y = 1; left 0, glyph 6, advance 8
    g = f.find('F');
    CHECK(g.replacement && g.index == 1 && g.src_x == 12 && g.src_y == 1 && g.widths.left == 0 && g.widths.glyph == 6 && g.widths.advance == 8, "a missing character gives the replacement glyph");
    CHECK(f.find(0x1F600).replacement && f.find(0x1F600).index == 1, "a code point over 0xFFFF is a missing character");
    CHECK(!f.find('A').replacement && f.find('A').index == 2, "A is found");
    // a glyph in no width range uses the default widths
    FontOpt o;
    Bytes b = build_font(o).b;
    Font f2;
    CHECK(rd(b, &f2) == FontStatus::Ok, "reads");
    f2.width_ranges.pop_back();      // drop 10..19
    g = f2.glyph(14);
    CHECK(g.widths.left == 0 && g.widths.glyph == 4 && g.widths.advance == 4 && g.src_w == 4, "no width range holds glyph 14: the default widths");
    // a glyph width over the cell width is cropped to the cell
    f2.default_width.glyph = 200;
    CHECK(f2.glyph(14).src_w == 10, "a glyph wider than its cell is cropped to the cell width");
}

static void test_font_layout() {
    Font f;
    CHECK(rd(build_font().b, &f) == FontStatus::Ok, "reads");
    // "Ab\nA": A (index 2: left 1, glyph 7, advance 9), b (scan 14: left (14 % 4) - 1 = 1, glyph 5 + 2 = 7, advance 9),
    // a line feed of 14, then A again.
    const char* s = "Ab\nA";
    TextLayout t = layout_utf8(f, s, strlen(s));
    CHECK(t.quads.size() == 3 && t.lines == 2, "three quads on two lines");
    if (t.quads.size() == 3) {
        const GlyphQuad &a = t.quads[0], &b2 = t.quads[1], &c = t.quads[2];
        CHECK(a.code_point == 'A' && a.index == 2 && a.sheet == 0 && a.src_x == 23 && a.src_y == 1 && a.src_w == 7 && a.src_h == 12, "quad 0 source");
        CHECK(a.dst_x == 1 && a.dst_y == 0 && a.dst_w == 7 && a.dst_h == 12, "quad 0 destination: pen 0 + left 1");
        CHECK(b2.index == 14 && b2.sheet == 1 && b2.src_x == 45 && b2.src_y == 1 && b2.src_w == 7, "quad 1 source: glyph 14, sheet 1, local 4 -> (45, 1)");
        CHECK(b2.dst_x == 9 + 1 && b2.dst_y == 0 && b2.dst_w == 7, "quad 1 destination: pen 9 + left 1");
        CHECK(c.dst_x == 1 && c.dst_y == 14, "quad 2 is on the second line: pen back to 0, y 14");
    }
    CHECK(t.width == 18 && t.height == 28, "width: the widest line (9 + 9); height: two lines of 14");
    // a missing character (space): glyph 1 (left 0, glyph 6, advance 8): quad at the pen with source (12, 1)
    t = layout_utf8(f, "A F", 3);
    CHECK(t.quads.size() == 3 && t.quads[1].replacement && t.quads[1].dst_x == 9 + 0 && t.quads[1].src_x == 12 && t.quads[1].src_w == 6, "a space is the replacement glyph, at the pen + 0");
    CHECK(t.quads[2].dst_x == 9 + 8 + 0 && t.quads[2].replacement, "F follows the replacement's advance of 8 (glyph 1: left 0)");
    CHECK(t.width == 9 + 8 + 8, "width is the sum of the advances");
    // an empty string and a bare line feed
    t = layout_utf8(f, "", 0);
    CHECK(t.quads.empty() && t.width == 0 && t.height == 14 && t.lines == 1, "an empty string is one empty line");
    t = layout_utf8(f, "\n\n", 2);
    CHECK(t.quads.empty() && t.lines == 3 && t.height == 42, "two line feeds make three lines");
    t = layout_utf8(f, "A\r\nA", 4);
    CHECK(t.quads.size() == 2 && t.quads[1].dst_y == 14 && t.quads[1].dst_x == 1, "a carriage return is skipped");
    // UTF-8: U+3042 is E3 81 82 and gives glyph 19 (left 2, glyph 6, advance 8)
    const char* jp = "\xE3\x81\x82";
    t = layout_utf8(f, jp, 3);
    CHECK(t.quads.size() == 1 && t.quads[0].code_point == 0x3042 && t.quads[0].index == 19 && t.quads[0].dst_x == 2 && t.quads[0].sheet == 1 && t.quads[0].src_x == 45 && t.quads[0].src_y == 14, "a three-byte UTF-8 character");
    CHECK(t.width == 8, "its advance is 8");
    // bad UTF-8 gives U+FFFD (not in the font: the replacement), one byte at a time
    t = layout_utf8(f, "\xFF\xC0\x80", 3);
    CHECK(t.quads.size() == 3 && t.quads[0].replacement && t.quads[0].code_point == 0xFFFD, "three bad bytes are three replacements");
    t = layout_utf8(f, "\xE3\x81", 2);
    CHECK(t.quads.size() == 2, "a cut sequence: each byte is a replacement");
    t = layout_utf8(f, "\xED\xA0\x80", 3);
    CHECK(t.quads.size() == 3, "a surrogate in UTF-8 is not a character");
    t = layout_utf8(f, "\xF0\x9F\x98\x80", 4);
    CHECK(t.quads.size() == 1 && t.quads[0].code_point == 0x1F600 && t.quads[0].replacement, "a four-byte character over 0xFFFF is the replacement, one quad");
    // the quad cap
    t = layout_utf8(f, "AAAAA", 5, 3);
    CHECK(t.quads.size() == 3 && t.truncated, "stops at the quad cap");
    // glyphs with no pixels move the pen but make no quad: make glyph 1's width 0
    Font g = f;
    g.width_ranges[0].entries[1].glyph = 0;
    t = layout_utf8(g, "A F", 3);
    CHECK(t.quads.size() == 1 && t.width == 9 + 8 + 8, "a glyph of width 0 makes no quad but the pen moves");
    // utf8_next
    size_t pos = 0; uint32_t cp;
    const char* mix = "a\xC3\xA9\xE2\x82\xAC";
    CHECK(utf8_next(mix, 6, &pos, &cp) && cp == 'a' && utf8_next(mix, 6, &pos, &cp) && cp == 0xE9 && utf8_next(mix, 6, &pos, &cp) && cp == 0x20AC && !utf8_next(mix, 6, &pos, &cp), "UTF-8 decoding: a, e acute, euro sign");
    pos = 0; CHECK(utf8_next("\xC0\xAF", 2, &pos, &cp) && cp == 0xFFFD && pos == 1, "an overlong two-byte sequence is bad");
    pos = 0; CHECK(utf8_next("\xE0\x80\xAF", 3, &pos, &cp) && cp == 0xFFFD, "an overlong three-byte sequence is bad");
    pos = 0; CHECK(utf8_next("\xF4\x90\x80\x80", 4, &pos, &cp) && cp == 0xFFFD, "a code point over 0x10FFFF is bad");
}

static void test_font_refused() {
    FontBuilt fb = build_font();
    Font f; f.line_feed = 99;
    CHECK(rd(Bytes(0x13, 0), &f) == FontStatus::TooShort && f.line_feed == 0, "under 0x14 bytes (and the output is cleared)");
    { Bytes b = fb.b; b[0] = 'X'; CHECK(rd(b) == FontStatus::NotFont, "not a font"); }
    { Bytes b = fb.b; memcpy(&b[0], "CFNT", 4); CHECK(rd(b) == FontStatus::Unsupported, "CFNT is not read"); }
    { FontOpt o; o.bom = 0xFFFE; CHECK(rd(build_font(o).b) == FontStatus::BadHeader, "big-endian byte-order mark"); }
    { FontOpt o; o.version = 0x03000000; CHECK(rd(build_font(o).b) == FontStatus::BadHeader, "version 3"); }
    { FontOpt o; o.version = 0x05000000; CHECK(rd(build_font(o).b) == FontStatus::BadHeader, "version 5"); }
    { FontOpt o; o.version = 0x04010000; CHECK(rd(build_font(o).b) == FontStatus::BadHeader, "version 4.1"); }
    { FontOpt o; o.version = 0x04000007; CHECK(rd(build_font(o).b) == FontStatus::Ok, "the low byte of the version is not looked at"); }
    { FontOpt o; o.header_size = 0x13; CHECK(rd(build_font(o).b) == FontStatus::BadHeader, "a header under 0x14"); }
    { Bytes b = fb.b; p32(b, 12, (uint32_t)b.size() + 1); CHECK(rd(b) == FontStatus::BadHeader, "a file size past the file"); }
    { Bytes b = fb.b; p32(b, 12, 0x10); CHECK(rd(b) == FontStatus::BadHeader, "a file size under the header"); }
    { FontOpt o; o.blocks_override = 0; Bytes b = fb.b; p16(b, 0x10, 0); CHECK(rd(b) == FontStatus::BadHeader, "no blocks"); }
    { Bytes b = fb.b; p16(b, 0x10, 65); CHECK(rd(b) == FontStatus::BadHeader, "65 blocks"); }
    { Bytes b = fb.b; p16(b, 0x10, 20); CHECK(rd(b) == FontStatus::BadBlock, "a block count that walks past the end of the file"); }
    { Bytes b = fb.b; p32(b, fb.finf + 4, 7); CHECK(rd(b) == FontStatus::BadBlock, "a block size under 8"); }
    { Bytes b = fb.b; p32(b, fb.cmap3 + 4, 0x7FFFFFFF); CHECK(rd(b) == FontStatus::BadBlock, "a block size past the file"); }
    { Bytes b = fb.b; p32(b, fb.cwdh0 + 4, 0xFFFFFFFF); CHECK(rd(b) == FontStatus::BadBlock, "a block size that wraps"); }
    { FontOpt o; o.skip_finf = true; CHECK(rd(build_font(o).b) == FontStatus::BadInfo, "no FINF block"); }
    { Bytes b = fb.b; p32(b, fb.finf + 4, 0x10); CHECK(rd(b) != FontStatus::Ok, "a FINF block too small"); }
    { Bytes b = fb.b; p32(b, fb.finf + 8 + 12, (uint32_t)fb.cwdh0 + 8); CHECK(rd(b) == FontStatus::BadInfo, "the TGLP offset points at a CWDH block"); }
    { Bytes b = fb.b; p32(b, fb.finf + 8 + 12, (uint32_t)fb.tglp + 9); CHECK(rd(b) == FontStatus::BadInfo, "the TGLP offset points inside a block"); }
    { Bytes b = fb.b; p32(b, fb.finf + 8 + 12, 3); CHECK(rd(b) == FontStatus::BadInfo, "the TGLP offset under 8"); }
    { FontOpt o; o.alter = 20; CHECK(rd(build_font(o).b) == FontStatus::BadInfo, "a replacement glyph past the sheets"); }
    { FontOpt o; o.alter = 19; CHECK(rd(build_font(o).b) == FontStatus::Ok, "the last glyph is a valid replacement"); }
    // sheets
    { FontOpt o; o.format = 14; CHECK(rd(build_font(o).b) == FontStatus::BadSheets, "format 14"); }
    { FontOpt o; o.sheets = 0; CHECK(rd(build_font(o).b) == FontStatus::BadSheets, "no sheets"); }
    { FontOpt o; o.columns = 0; CHECK(rd(build_font(o).b) == FontStatus::BadSheets, "no columns"); }
    { FontOpt o; o.rows = 0; CHECK(rd(build_font(o).b) == FontStatus::BadSheets, "no rows"); }
    { FontOpt o; o.cell_w = 0; CHECK(rd(build_font(o).b) == FontStatus::BadSheets, "cell width 0"); }
    { FontOpt o; o.columns = 6; CHECK(rd(build_font(o).b) == FontStatus::BadSheets, "6 columns of pitch 11 do not fit in 64 (66 > 64)"); }
    { FontOpt o; o.rows = 3; CHECK(rd(build_font(o).b) == FontStatus::BadSheets, "3 rows of pitch 13 do not fit in 32 (39 > 32)"); }
    { FontOpt o; o.sheet_size = 1023; CHECK(rd(build_font(o).b) == FontStatus::BadSheets, "a sheet size that is not the format's"); }
    { FontOpt o; o.sheet_w = 60; CHECK(rd(build_font(o).b) == FontStatus::BadSheets, "a sheet width that is not a multiple of 8"); }
    { FontOpt o; o.sheet_w = 2048; o.columns = 5; o.sheet_size = 2048 * 32 / 2; CHECK(rd(build_font(o).b) == FontStatus::BadSheets, "a sheet width over the limit"); }
    { Bytes b = fb.b; p32(b, fb.tglp + 8 + 20, (uint32_t)b.size() - 1000); CHECK(rd(b) == FontStatus::BadSheets, "sheet data that runs past the file"); }
    { Bytes b = fb.b; p32(b, fb.tglp + 8 + 20, 0xFFFFFFF0u); CHECK(rd(b) == FontStatus::BadSheets, "a sheet offset that wraps"); }
    { Bytes b = fb.b; b[fb.tglp + 8 + 2] = 255; CHECK(rd(b) == FontStatus::BadSheets, "255 sheets: the data runs past the file"); }
    { Bytes b = fb.b; p32(b, fb.tglp + 4, 8 + 0x17); CHECK(rd(b) != FontStatus::Ok, "a TGLP block too small"); }
    // widths
    { Bytes b = fb.b; p16(b, fb.cwdh0 + 8, 9); p16(b, fb.cwdh0 + 10, 3); CHECK(rd(b) == FontStatus::BadWidths, "a range whose first is over its last"); }
    { Bytes b = fb.b; p16(b, fb.cwdh0 + 10, 40); CHECK(rd(b) == FontStatus::BadWidths, "a range whose entries run past the block"); }
    { Bytes b = fb.b; p16(b, fb.cwdh0 + 10, 0xFFFF); CHECK(rd(b) == FontStatus::BadWidths, "a range of 65536 entries"); }
    { FontOpt o; o.cwdh0_next_delta = 1; CHECK(rd(build_font(o).b) == FontStatus::BadWidths, "a next pointer into the middle of a block"); }
    { Bytes b = fb.b; p32(b, fb.cwdh0 + 8 + 4, (uint32_t)fb.cwdh0 + 8); CHECK(rd(b) == FontStatus::BadWidths, "a CWDH that chains to itself"); }
    { Bytes b = fb.b; p32(b, fb.cwdh1 + 8 + 4, (uint32_t)fb.cwdh0 + 8); CHECK(rd(b) == FontStatus::BadWidths, "a CWDH chain that loops back"); }
    { Bytes b = fb.b; p32(b, fb.cwdh0 + 8 + 4, (uint32_t)fb.cmap1 + 8); CHECK(rd(b) == FontStatus::BadWidths, "a CWDH next pointer at a CMAP block"); }
    { Bytes b = fb.b; p32(b, fb.finf + 8 + 16, (uint32_t)fb.cmap1 + 8); CHECK(rd(b) == FontStatus::BadWidths, "the FINF width offset at a CMAP block"); }
    // maps
    { FontOpt o; o.cmap_next_loop = 1; CHECK(rd(build_font(o).b) == FontStatus::BadMap, "a CMAP chain that loops back"); }
    { Bytes b = fb.b; p32(b, fb.cmap1 + 8 + 8, (uint32_t)fb.cmap1 + 8); CHECK(rd(b) == FontStatus::BadMap, "a CMAP that chains to itself"); }
    { Bytes b = fb.b; p32(b, fb.cmap1 + 8 + 8, (uint32_t)fb.cwdh0 + 8); CHECK(rd(b) == FontStatus::BadMap, "a CMAP next pointer at a CWDH block"); }
    { Bytes b = fb.b; p32(b, fb.cmap1 + 8 + 8, (uint32_t)fb.cmap2 + 3); CHECK(rd(b) == FontStatus::BadMap, "a CMAP next pointer into the middle of a block"); }
    { Bytes b = fb.b; p32(b, fb.cmap1 + 8 + 8, 0xFFFFFFFF); CHECK(rd(b) == FontStatus::BadMap, "a CMAP next pointer far past the file"); }
    { FontOpt o; o.cmap1_method = 3; CHECK(rd(build_font(o).b) == FontStatus::BadMap, "map method 3"); }
    { Bytes b = fb.b; p16(b, fb.cmap1 + 8, 0x50); CHECK(rd(b) == FontStatus::BadMap, "a map whose first code is over its last"); }
    { FontOpt o; o.direct_offset = 17; CHECK(rd(build_font(o).b) == FontStatus::BadMap, "a direct map whose last glyph (17 + 4 = 21) is past the 20 glyphs"); }
    { FontOpt o; o.direct_offset = 15; CHECK(rd(build_font(o).b) == FontStatus::Ok, "a direct map ending on glyph 19 is fine"); }
    { FontOpt o; o.table_index_a = 20; CHECK(rd(build_font(o).b) == FontStatus::BadMap, "a table entry past the glyphs"); }
    { FontOpt o; o.scan_index_b = 40; CHECK(rd(build_font(o).b) == FontStatus::BadMap, "a scan entry past the glyphs"); }
    { FontOpt o; o.cmap_scan_codes_swap = 1; CHECK(rd(build_font(o).b) == FontStatus::BadMap, "scan codes that are not ascending"); }
    { Bytes b = fb.b; p16(b, fb.cmap3 + 8 + 12, 200); CHECK(rd(b) == FontStatus::BadMap, "a scan count that runs past the block"); }
    { Bytes b = fb.b; p16(b, fb.cmap3 + 8 + 12, 0xFFFF); CHECK(rd(b) == FontStatus::BadMap, "a scan count of 65535"); }
    { Bytes b = fb.b; p16(b, fb.cmap3 + 8 + 12, 4); p16(b, fb.cmap3 + 8 + 26, 0x3050); p16(b, fb.cmap3 + 8 + 28, 3); CHECK(rd(b) == FontStatus::BadMap, "a scan count one over, the extra pair lying past the block in plausible bytes"); }
    { Bytes b = fb.b; p16(b, fb.cmap2 + 8 + 2, 0x67); CHECK(rd(b) == FontStatus::BadMap, "a table range one entry longer than its block, the extra entry past the block"); }
    { Bytes b = fb.b; p16(b, fb.cmap2 + 8 + 2, 0xFFFF); CHECK(rd(b) == FontStatus::BadMap, "a table map whose range is longer than its block"); }
    { Bytes b = fb.b; p16(b, fb.cmap3 + 8 + 14, 0x20); p16(b, fb.cmap3 + 8 + 0, 0x40); CHECK(rd(b) == FontStatus::BadMap, "a scan code below the map's first code"); }
    { Bytes b = fb.b; p32(b, fb.cmap1 + 4, 8 + 11); CHECK(rd(b) == FontStatus::BadMap || rd(b) == FontStatus::BadBlock, "a CMAP block too small"); }
    // cut at every length
    for (size_t cut = 0; cut < fb.b.size(); cut += 5) {
        Bytes b(fb.b.begin(), fb.b.begin() + cut);
        Font x;
        FontStatus s = font_read(b.data(), b.size(), &x);
        if (cut < fb.sheet0 + 2048) { if (s == FontStatus::Ok) { CHECK(false, "a cut font read"); break; } }
    }
    CHECK(true, "every cut font is refused or ends cleanly");
}

// ----------------------------------------------------------------------------------------------------------- the local check

static bool ends(const std::string& s, const char* e) { size_t n = strlen(e); return s.size() >= n && s.compare(s.size() - n, n, e) == 0; }

static int local_dump() {
    const char* path = getenv("ALBW_DUMP");
    if (!path) { printf("ALBW_DUMP is not set\n"); return 2; }
    albw_fs::RomFs fs;
    if (!fs.open(path)) { printf("cannot open the dump: %s\n", fs.error().c_str()); return 1; }
    long found = 0, failures = 0;
    auto one = [&](const std::string& where, const Bytes& b) {
        if (b.size() < 4 || (memcmp(b.data(), "FFNT", 4) && memcmp(b.data(), "CFNT", 4))) return;
        found++;
        Font f;
        FontStatus st = font_read(b.data(), b.size(), &f);
        printf("font %s: %zu bytes: %s\n", where.c_str(), b.size(), font_status_text(st));
        if (st != FontStatus::Ok) { failures++; return; }
        printf("  type %u, height %u, width %u, ascent %u, line feed %u, replacement glyph %u, default widths %d/%u/%u, encoding %u\n",
               f.type, f.height, f.width, f.ascent, f.line_feed, f.replacement_index, f.default_width.left, f.default_width.glyph, f.default_width.advance, f.encoding);
        printf("  sheets %u of %ux%u, format %s, cell %ux%u, %ux%u cells a sheet (%llu glyph slots), baseline %u, max advance %u\n", f.sheet_count, f.sheet_w, f.sheet_h,
               albw_gfx::format_name(f.sheet_format), f.cell_w, f.cell_h, f.columns, f.rows, (unsigned long long)f.glyph_capacity(), f.baseline, f.max_char_width);
        printf("  glyph widths %u in %zu range(s); character maps %zu:", f.width_count(), f.width_ranges.size(), f.maps.size());
        for (const Font::Map& m : f.maps) printf(" [%s %04X-%04X]", m.method == Font::Direct ? "direct" : m.method == Font::Table ? "table" : "scan", m.first, m.last);
        printf("\n");
        // every sheet decodes
        long sheets_ok = 0;
        for (uint32_t s = 0; s < f.sheet_count; s++) {
            uint64_t sz, off = f.sheet_span(s, &sz);
            std::vector<uint8_t> px((size_t)f.sheet_w * f.sheet_h * 4);
            if (albw_gfx::decode(f.sheet_format, b.data() + off, (size_t)sz, f.sheet_w, f.sheet_h, px.data(), px.size()) == albw_gfx::DecodeStatus::Ok) sheets_ok++;
            else { failures++; printf("  sheet %u did not decode\n", s); }
        }
        printf("  sheets decoded %ld of %u\n", sheets_ok, f.sheet_count);
        // every UTF-16 code unit looked up; ranges of mapped characters
        std::map<std::string, long> blocks;
        long mapped = 0, used_glyphs = 0;
        std::vector<char> used(f.glyph_capacity() + 1, 0);
        long bad_width = 0;
        struct R { uint32_t a, b; const char* n; };
        static const R names[] = {{0x20, 0x7E, "Basic Latin"}, {0xA0, 0xFF, "Latin-1 Supplement"}, {0x100, 0x17F, "Latin Extended-A"}, {0x180, 0x24F, "Latin Extended-B"},
                                  {0x370, 0x3FF, "Greek"}, {0x400, 0x4FF, "Cyrillic"}, {0x2000, 0x206F, "General Punctuation"}, {0x20A0, 0x20CF, "Currency"}, {0x2190, 0x21FF, "Arrows"},
                                  {0x2200, 0x22FF, "Math"}, {0x2500, 0x25FF, "Boxes and shapes"}, {0x2600, 0x26FF, "Symbols"}, {0x3000, 0x303F, "CJK punctuation"}, {0x3040, 0x309F, "Hiragana"},
                                  {0x30A0, 0x30FF, "Katakana"}, {0x4E00, 0x9FFF, "CJK ideographs"}, {0xFF00, 0xFFEF, "Fullwidth forms"}};
        for (uint32_t c = 0; c <= 0xFFFF; c++) {
            uint32_t idx;
            if (!f.glyph_index(c, &idx)) continue;
            mapped++;
            if (!used[idx]) { used[idx] = 1; used_glyphs++; }
            for (const R& r : names) if (c >= r.a && c <= r.b) blocks[r.n]++;
            Glyph g = f.find(c);
            if (g.src_w > f.cell_w || g.replacement || g.src_x + g.src_w > f.sheet_w || g.src_y + g.src_h > f.sheet_h) bad_width++;
        }
        printf("  characters mapped %ld (to %ld distinct glyphs); ranges:", mapped, used_glyphs);
        for (auto& k : blocks) printf(" %s %ld;", k.first.c_str(), k.second);
        printf("\n  glyphs placed outside their sheet or cell, or found as the replacement: %ld\n", bad_width);
        failures += bad_width;
        // the accented letters of the European languages and the usual punctuation
        const char* want[][2] = {{"French", "\xC3\xA0\xC3\xA2\xC3\xA7\xC3\xA9\xC3\xA8\xC3\xAA\xC3\xAB\xC3\xAE\xC3\xAF\xC3\xB4\xC3\xB9\xC3\xBB\xC3\xBC\xC3\xBF\xC5\x93\xC3\xA6\xC3\x80\xC3\x82\xC3\x87\xC3\x89\xC3\x88\xC3\x8A\xC3\x8B\xC3\x8E\xC3\x8F\xC3\x94\xC3\x99\xC3\x9B\xC3\x9C\xC5\xB8\xC5\x92\xC3\x86"},
                                 {"German", "\xC3\xA4\xC3\xB6\xC3\xBC\xC3\x9F\xC3\x84\xC3\x96\xC3\x9C"},
                                 {"Spanish", "\xC3\xA1\xC3\xAD\xC3\xB3\xC3\xBA\xC3\xB1\xC2\xBF\xC2\xA1\xC3\x81\xC3\x8D\xC3\x93\xC3\x9A\xC3\x91"},
                                 {"Italian", "\xC3\xA0\xC3\xA8\xC3\xA9\xC3\xAC\xC3\xB2\xC3\xB9"},
                                 {"Portuguese", "\xC3\xA3\xC3\xB5\xC3\x83\xC3\x95"},
                                 {"punctuation", "\xE2\x80\x99\xE2\x80\x9C\xE2\x80\x9D\xE2\x80\xA6\xE2\x80\x93\xE2\x80\x94\xC2\xB7\xE2\x82\xAC\xC2\xA3"}};
        for (auto& w : want) {
            size_t pos = 0; uint32_t cp; long have = 0, total = 0;
            std::string miss;
            while (utf8_next(w[1], strlen(w[1]), &pos, &cp)) {
                total++;
                if (!f.find(cp).replacement) have++;
                else { char buf[16]; snprintf(buf, sizeof buf, " U+%04X", cp); miss += buf; }
            }
            printf("  %s characters: %ld of %ld present%s%s\n", w[0], have, total, miss.empty() ? "" : "; missing", miss.c_str());
        }
    };
    std::vector<std::string> list;
    fs.for_each_file([&](const std::string& p, uint64_t) { list.push_back(p); });
    for (const std::string& p : list) {
        auto f = fs.open_file(p);
        if (!f) continue;
        Bytes raw((size_t)f->size());
        f->read_at(0, raw.data(), raw.size());
        if (ends(p, ".bffnt") || ends(p, ".bcfnt")) { one(p, raw); continue; }
        if (!ends(p, ".szs") && !ends(p, ".arc")) continue;
        Bytes plain = raw;
        if (albw_fs::yaz0_is(raw.data(), raw.size()) && albw_fs::yaz0_decompress(raw.data(), raw.size(), 1u << 29, &plain) != albw_fs::Yaz0Status::Ok) continue;
        albw_fs::Sarc s;
        if (!s.open(std::make_shared<const Bytes>(plain))) continue;
        for (const albw_fs::SarcEntry& e : s.entries()) {
            Bytes b(s.data(e), s.data(e) + e.size);
            char tag[64];
            snprintf(tag, sizeof tag, "#%08x", (unsigned)e.hash);
            one(p + (e.named ? "#" + e.name : std::string(tag)), b);
        }
    }
    printf("fonts found: %ld; failures: %ld\n", found, failures);
    return failures || !found ? 1 : 0;
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    SDL_Init(0);
    if (argc > 1 && !strcmp(argv[1], "local_dump")) return local_dump();
    struct T { const char* name; void (*fn)(); };
    static const T tests[] = {
        {"font_reads", test_font_reads},
        {"font_lookup", test_font_lookup},
        {"font_layout", test_font_layout},
        {"font_refused", test_font_refused},
    };
    for (const T& t : tests) {
        bool want = argc < 2;
        for (int i = 1; i < argc; i++) want = want || !strcmp(argv[i], t.name);
        if (!want) continue;
        printf("test %s\n", t.name);
        t.fn();
    }
    printf("font_tests: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
