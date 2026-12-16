// A UTF-8 string laid out as glyph quads from a font's own numbers: no drawing, no kerning (the dump's fonts carry none).
#pragma once
#include <string>
#include <vector>

#include "font.h"

namespace albw_assets {

struct GlyphQuad {
    uint32_t code_point = 0;
    uint32_t index = 0;           // glyph index
    uint32_t sheet = 0;
    uint32_t src_x = 0, src_y = 0, src_w = 0, src_h = 0;   // pixels in the decoded sheet
    int32_t dst_x = 0, dst_y = 0, dst_w = 0, dst_h = 0;    // in text space: the origin is the first line's top left
    bool replacement = false;
};

struct TextLayout {
    std::vector<GlyphQuad> quads;
    int32_t width = 0;            // the widest line's advance
    int32_t height = 0;           // lines times the font's line feed
    uint32_t lines = 0;
    bool truncated = false;       // stopped at max_quads
};

// A quad's top is the line's top; its left is the pen plus the glyph's left offset; the pen then moves by the glyph's advance.
// A line feed ('\n') returns the pen to x = 0 and moves down by the font's line feed; '\r' is skipped. Bad UTF-8 and
// code points over 0xFFFF give the font's replacement glyph. A glyph with no pixels (width 0) moves the pen and makes no quad.
TextLayout layout_utf8(const Font& font, const char* text, size_t length, size_t max_quads = 1u << 20);

// Decodes the next code point; false at the end. Bad sequences give 0xFFFD and advance one byte.
bool utf8_next(const char* text, size_t length, size_t* pos, uint32_t* code_point);

}  // namespace albw_assets
