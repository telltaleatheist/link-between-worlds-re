// The game's fonts (BFFNT, magic "FFNT", version 4): header, glyph sheets, width tables and character maps, read from the
// player's own copy without changing it. docs/fonts.md has the layout, its sources and the places they disagree.
#pragma once
#include <cstdint>
#include <vector>

#include "../gfx/texture/texture.h"

namespace albw_assets {

enum class FontStatus { Ok, TooShort, NotFont, Unsupported, BadHeader, BadBlock, BadInfo, BadSheets, BadWidths, BadMap };
const char* font_status_text(FontStatus s);

struct FontWidth {          // CWDH entry: where the glyph's pixels start, how many there are, and how far the pen moves
    int8_t left = 0;
    uint8_t glyph = 0;
    uint8_t advance = 0;
};

// Where a glyph is in the sheets and how it is placed.
struct Glyph {
    uint32_t index = 0;                 // glyph index
    uint32_t sheet = 0;
    uint32_t src_x = 0, src_y = 0;      // of the glyph's pixels in the decoded sheet
    uint32_t src_w = 0, src_h = 0;      // the glyph's width (from the width table) and the cell height
    FontWidth widths;
    bool replacement = false;           // the character was not in the font: this is the font's replacement glyph
};

struct Font {
    // FINF
    uint8_t type = 0, height = 0, width = 0, ascent = 0;
    uint16_t line_feed = 0, replacement_index = 0;
    FontWidth default_width;
    uint8_t encoding = 0;               // 1: UTF-16 (the only one in the dump)
    // TGLP
    uint32_t cell_w = 0, cell_h = 0, sheet_count = 0, max_char_width = 0, sheet_size = 0;
    uint32_t baseline = 0, sheet_w = 0, sheet_h = 0, columns = 0, rows = 0;
    albw_gfx::TexFormat sheet_format = albw_gfx::TexFormat::A4;
    uint64_t sheet_offset = 0;          // of sheet 0 in the file; sheet k is at sheet_offset + k * sheet_size
    // CWDH: ranges of glyph indices, each with its entries
    struct WidthRange { uint32_t first = 0, last = 0; std::vector<FontWidth> entries; };
    std::vector<WidthRange> width_ranges;
    // CMAP, in the order the file chains them
    enum Method { Direct = 0, Table = 1, Scan = 2 };
    struct Map {
        uint32_t first = 0, last = 0;
        Method method = Direct;
        uint32_t index_offset = 0;                       // Direct
        std::vector<uint16_t> table;                     // Table: one index per code, 0xFFFF for none
        std::vector<std::pair<uint16_t, uint16_t>> scan; // Scan: (code, index), codes ascending
    };
    std::vector<Map> maps;

    uint32_t glyphs_per_sheet() const { return columns * rows; }
    uint64_t glyph_capacity() const { return (uint64_t)columns * rows * sheet_count; }
    // The glyph index for a UTF-16 code unit: the first map that covers it and has it. False when no map has it.
    bool glyph_index(uint32_t code, uint32_t* index) const;
    // The glyph for a Unicode code point; a character the font lacks (or any code over 0xFFFF) gives the replacement glyph.
    Glyph find(uint32_t code_point) const;
    // The glyph for an index (widths from the table, or the default widths when no range holds it).
    Glyph glyph(uint32_t index) const;
    // Number of glyph indices the width tables cover (the largest last + 1).
    uint32_t width_count() const;
    uint64_t sheet_span(uint32_t sheet, uint64_t* size) const;   // file offset of a sheet, its size in *size
};

// Reads a font. The file is not changed and the Font keeps nothing of it but numbers: decode a sheet from the file's bytes
// at sheet_span() with albw_gfx::decode (format sheet_format, sheet_w x sheet_h). Every number is range-checked first.
FontStatus font_read(const uint8_t* data, size_t n, Font* out);

}  // namespace albw_assets
