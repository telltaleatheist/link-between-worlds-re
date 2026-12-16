#include "font_layout.h"

#include <algorithm>

namespace albw_assets {

bool utf8_next(const char* t, size_t n, size_t* pos, uint32_t* cp) {
    if (*pos >= n) return false;
    const uint8_t* s = (const uint8_t*)t + *pos;
    const size_t left = n - *pos;
    const uint8_t c = s[0];
    size_t len = 0;
    uint32_t v = 0, min = 0;
    if (c < 0x80) { *cp = c; *pos += 1; return true; }
    if (c >= 0xC2 && c <= 0xDF) { len = 2; v = c & 0x1F; min = 0x80; }
    else if (c >= 0xE0 && c <= 0xEF) { len = 3; v = c & 0x0F; min = 0x800; }
    else if (c >= 0xF0 && c <= 0xF4) { len = 4; v = c & 0x07; min = 0x10000; }
    bool ok = len && left >= len;
    for (size_t i = 1; ok && i < len; i++) {
        if ((s[i] & 0xC0) != 0x80) ok = false;
        else v = v << 6 | (s[i] & 0x3F);
    }
    if (ok && (v < min || v > 0x10FFFF || (v >= 0xD800 && v <= 0xDFFF))) ok = false;
    if (!ok) { *cp = 0xFFFD; *pos += 1; return true; }
    *cp = v;
    *pos += len;
    return true;
}

TextLayout layout_utf8(const Font& font, const char* text, size_t length, size_t max_quads) {
    TextLayout out;
    int64_t pen = 0, y = 0, widest = 0;
    out.lines = 1;
    size_t pos = 0;
    uint32_t cp;
    while (utf8_next(text, length, &pos, &cp)) {
        if (cp == '\r') continue;
        if (cp == '\n') {
            widest = std::max(widest, pen);
            pen = 0;
            y += font.line_feed;
            out.lines++;
            continue;
        }
        const Glyph g = font.find(cp);
        if (g.widths.glyph > 0) {
            if (out.quads.size() >= max_quads) { out.truncated = true; break; }
            GlyphQuad q;
            q.code_point = cp;
            q.index = g.index;
            q.sheet = g.sheet;
            q.src_x = g.src_x; q.src_y = g.src_y; q.src_w = g.src_w; q.src_h = g.src_h;
            q.dst_x = (int32_t)(pen + g.widths.left);
            q.dst_y = (int32_t)y;
            q.dst_w = (int32_t)g.src_w;
            q.dst_h = (int32_t)g.src_h;
            q.replacement = g.replacement;
            out.quads.push_back(q);
        }
        pen += g.widths.advance;
    }
    widest = std::max(widest, pen);
    out.width = (int32_t)widest;
    out.height = (int32_t)(out.lines * (uint32_t)font.line_feed);
    return out;
}

}  // namespace albw_assets
