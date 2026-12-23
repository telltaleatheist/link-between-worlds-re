#include "game/graphics/text_writer.h"

#include <new>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "game/common/not_ported.h"
#include "game/crt/runtime_leaves.h"
#include "platform/gfx/record/draw_record.h"

namespace nw {
namespace font {

namespace {


// The writer's width limit is "set" when its bits, as a signed word, are below FLT_MAX's (0x0067FB90, 0x0068010C
// compare them as integers): a negative limit counts, FLT_MAX, infinity and a positive NaN do not.
bool limited(const TextWriter& w) { return albw_f32_bits_s(w.widthLimit) < 0x7F7FFFFF; }

// 0x0056F89C: the font's character reader. Only a UTF-16 font (encoding 1) has one (0x004204D8: the next halfword);
// for any other the reader's function is null, and the first read calls address 0. FIX (A): ours stops there, with no
// font, and at a read past the end of the text's buffer when the writer knows it (docs/fixes.md).
struct CharReader {
    CharReader(const TextWriter& w, const uint16_t* text, uint32_t site)
        : pos(text), limit(w.readLimit), site_(site) {
        if (!w.font)
            albw::originalFaults(0x0056F8A8, "a text measured with no font: its vtable read through null");
        utf16 = w.font->getEncoding() == 1;
    }

    uint16_t next() {
        if (!utf16)
            albw::originalFaults(0, "a font whose encoding is not UTF-16: its character reader is null, and called");
        if (limit && pos >= limit)
            albw::originalFaults(site_, "the text read past the end of its buffer");
        return *pos++;   // 0x004204D8
    }

    const uint16_t* pos;
    const uint16_t* limit;
    bool utf16 = false;
    uint32_t site_;
};

// The rectangle's sides put in order (0x006807B0's ends): swapped unless right - left (bottom - top) is 0 or more, so
// a NaN difference swaps.
void normalize(Rect* r) {
    if (!albw_fcmp_ge(r->right - r->left, 0.0f)) {
        const float t = r->left;
        r->left = r->right;
        r->right = t;
    }
    if (!albw_fcmp_ge(r->bottom - r->top, 0.0f)) {
        const float t = r->top;
        r->top = r->bottom;
        r->bottom = t;
    }
}

// The pen moved to the next tab stop from the line's start (0x00680708 and 0x006807B0 for code 9): the stops are
// tabWidth times the font's width (the fixed width when one is used) apart.
void tab(TextWriter* w, const PrintContext* context) {
    const int32_t n = w->tabWidth;
    if (n <= 0)
        return;
    const float r = w->useFixedWidth ? w->fixedWidth : w->fontWidth();   // 0x0056F3E4
    const float k = float(n) * r;
    const int32_t i = int32_t(uint32_t(albw_f32_to_s32((w->cursorX - context->xOrigin) / k)) + 1u);
    w->cursorX = albw_vfp_mla(context->xOrigin, k, float(i));
}

// A copy of the writer for measuring, its pen at 0 (0x0067FB14's copy).
TextWriter measuringCopy(const TextWriter& w) {
    TextWriter copy = w;
    copy.cursorX = 0.0f;
    copy.cursorY = 0.0f;
    return copy;
}

}  // namespace

std::size_t DispStringBuffer::hostSize(uint32_t n) {
    return sizeof(DispStringBuffer) + std::size_t(n) * sizeof(DispChar) + ((n + 7) >> 3);
}

// 0x0041E6F0 over 0x00420500
DispStringBuffer* DispStringBuffer::make(void* block, uint32_t n, uint32_t* commands, uint32_t commandBytes) {
    if (!block)
        return nullptr;
    auto* b = new (block) DispStringBuffer;
    if (albw_gfx::record::told)   // ours: not the text that was here before
        albw_gfx::record::told->forget_object(b);
    b->charCountMax = n;
    b->colors[0] = b->colors[1] = 0xFFFFFFFF;               // 0x003E6760, twice
    b->shadowColors[0] = b->shadowColors[1] = 0xFFFFFFFF;
    b->chars = new (b + 1) DispChar[n];
    b->bits = reinterpret_cast<uint8_t*>(b->chars + n);      // +0x44 + 0x20 per character on the 3DS
    b->commandWords = commandBytes >> 2;
    b->commands = commands;
    b->commandBytes = commandBytes;
    return b;
}

TagProcessor& TagProcessor::defaultInstance() {
    static TagProcessor instance;   // 0x00725968, made by 0x005EFB5C
    return instance;
}

// 0x00680708
Operation TagProcessor::process(uint16_t code, PrintContext* context) {
    TextWriter* w = context->writer;
    if (code == 9) {
        tab(w, context);
        return kOpNoCharSpace;
    }
    if (code != 10)
        return kOpDefault;
    const float x = context->xOrigin;
    const float h = w->lineHeight();
    w->cursorX = x;
    w->cursorY = h + w->cursorY;
    return kOpNextLine;
}

// 0x006807B0
Operation TagProcessor::calcRect(Rect* rect, uint16_t code, PrintContext* context) {
    if (code == 9) {
        TextWriter* w = context->writer;
        rect->left = w->cursorX;
        tab(w, context);
        rect->right = w->cursorX;
        rect->top = w->cursorY;
        rect->bottom = w->fontHeight() + rect->top;   // 0x0056F43C
        normalize(rect);
        return kOpNoCharSpace;
    }
    if (code != 10)
        return kOpDefault;
    TextWriter* w = context->writer;
    rect->right = w->cursorX;
    rect->top = w->cursorY;
    const float x = context->xOrigin;
    const float h = w->lineHeight();
    w->cursorX = x;
    w->cursorY = h + w->cursorY;
    rect->left = w->cursorX;
    rect->bottom = w->fontHeight() + w->cursorY;
    normalize(rect);
    return kOpNextLine;
}

// 0x0041E694
void CharWriter::setFontSize(float width, float height) {
    const float w = float(font->getWidth());
    scaleX = width / w;
    scaleY = height / float(font->getHeight());
}

// 0x0041E61C
void CharWriter::startPrint() {
    m2C = 1;
    if (!buffer)   // FIX (A): the original writes the buffer's count through null
        albw::originalFaults(0x0041E634, "a print with no display buffer");
    buffer->charCount = 0;
    buffer->drawn = 0;
    buffer->flags = 0;
    buffer->printed = true;
    if (!font)   // FIX (A): the original calls through a null font
        albw::originalFaults(0x0041E650, "a print with no font");
    const int32_t width = font->getWidth();
    buffer->italic = albw_f32_to_s16(float(width) * (italicRatio * scaleX));
    buffer->colors[0] = colors[0];
    buffer->colors[1] = colors[1];
}

// 0x0041E2D8
float CharWriter::print(const Glyph& glyph) {
    const float left = float(int32_t(glyph.widths.left));
    const float width = float(uint32_t(glyph.widths.charWidth));
    float advance, offset;
    if (useFixedWidth) {
        advance = fixedWidth;
        offset = albw_vfp_mla(albw_vfp_mls(fixedWidth, width, scaleX) * 0.5f, left, scaleX);
    } else {
        advance = width * scaleX;
        offset = left * scaleX;
    }
    printGlyph(cursorX + offset, glyph);
    cursorX = cursorX + advance;
    return advance;
}

// 0x0041E368. A font with its +0x05 set takes the glyph's cell half a texel larger on every side and its quad one
// texel larger, drawn half a texel up and left.
void CharWriter::printGlyph(float x, const Glyph& glyph) {
    const uint32_t gw = glyph.widths.glyphWidth, gh = glyph.height;
    const uint32_t cx = glyph.cellX, cy = glyph.cellY;
    const float texW = float(uint32_t(glyph.texWidth)), texH = float(uint32_t(glyph.texHeight));
    float y = cursorY;
    float u0, v0, u1, v1, w, h;
    if (font->m05) {
        x = albw_vfp_mls(x, scaleX, 0.5f);
        y = albw_vfp_mls(y, scaleY, 0.5f);
        v0 = 1.0f - (float(cy) - 0.5f) / texH;
        u0 = (float(cx) - 0.5f) / texW;
        v1 = 1.0f - (float(cy + gh) + 0.5f) / texH;
        u1 = (float(cx + gw) + 0.5f) / texW;
        w = (float(gw) + 1.0f) * scaleX;
        h = (float(gh) + 1.0f) * scaleY;
    } else {
        v1 = 1.0f - float(cy + gh) / texH;
        v0 = 1.0f - float(cy) / texH;
        u0 = float(cx) / texW;
        u1 = float(cx + gw) / texW;
        w = float(gw) * scaleX;
        h = float(gh) * scaleY;
    }
    DispStringBuffer* b = buffer;
    const uint16_t i = b->charCount;
    if (b->charCountMax <= i)
        return;
    b->charCount = uint16_t(i + 1);
    DispChar& c = b->chars[i];
    c.width = albw_f32_to_s16(w * 16.0f);
    c.height = albw_f32_to_s16(h * 16.0f);
    c.x = albw_f32_to_s16(x * 4.0f);
    c.y = albw_f32_to_s16(y * 4.0f);
    c.colors[0] = colors[0];
    c.colors[1] = colors[1];
    c.tex[0] = albw_f32_to_s16(u0 * 16384.0f);
    c.tex[1] = albw_f32_to_s16(v0 * 16384.0f);
    c.tex[2] = albw_f32_to_s16(u1 * 16384.0f);
    c.tex[3] = albw_f32_to_s16(v1 * 16384.0f);
    const int32_t fontWidth = font->getWidth();
    c.italic = albw_f32_to_s16(float(fontWidth) * (italicRatio * scaleX));
    c.sheet = uint16_t((c.sheet & 0x8000) | (glyph.sheetNo & 0x7FFF));
    c.texture = glyph.textureObject;
    c.sheet = uint16_t((c.sheet & 0x7FFF) | (font->isLinearFilter() ? 0x8000 : 0));
}

// 0x0069141C
float TextWriter::lineHeight() const {
    const int32_t n = font ? font->getLineFeed() : 0;
    return albw_vfp_mla(lineSpace, float(n), scaleY);
}

// 0x006800B0
float TextWriter::print(const uint16_t* text, int32_t length) {
    TextWriter copy = *this;
    const float width = copy.printImpl(text, length);
    cursorX = copy.cursorX;
    cursorY = copy.cursorY;
    return width;
}

// 0x0067F944
float TextWriter::adjustCursor(float* x, float* y, const uint16_t* text, int32_t length) {
    float width = 0.0f, height = 0.0f;
    const uint32_t a = drawFlag & (kVerticalMask | kHorizontalMask | kLineMask);
    if (a != kBaseline && a != 0) {
        Rect bounds;
        TextWriter copy = *this;
        copy.calcStringRectImpl(&bounds, text, length);
        width = bounds.left + bounds.right;
        height = bounds.top + bounds.bottom;
    }
    switch (drawFlag & kHorizontalMask) {
    case kCenter: *x = *x - albw::game_ceilf(width * 0.5f); break;
    case kRight: *x = *x - width; break;
    default: break;
    }
    switch (drawFlag & kVerticalMask) {
    case kMiddle: *y = *y - albw::game_ceilf(height * 0.5f); break;
    case kBottom: *y = *y - height; break;
    default: break;
    }
    switch (drawFlag & kLineMask) {
    case kLineCenter: {
        const float line = calcLineWidth(text, length);
        const float half = width * 0.5f, lineHalf = line * 0.5f;
        const float a0 = albw::game_ceilf(half);
        cursorX = *x + (a0 - albw::game_ceilf(lineHalf));
        break;
    }
    case kLineRight: {
        const float line = calcLineWidth(text, length);
        cursorX = *x + (width - line);
        break;
    }
    default: cursorX = *x; break;
    }
    if ((drawFlag & kVerticalMask) == kBaseline)
        cursorY = *y;
    else
        cursorY = fontAscent() + *y;   // 0x0056F410
    return width;
}

// 0x00691454
void TextWriter::calcStringRect(Rect* rect, const uint16_t* text, int32_t length) const {
    TextWriter copy = *this;
    copy.calcStringRectImpl(rect, text, length);
}

// 0x0067FFC8
void TextWriter::calcStringRectImpl(Rect* rect, const uint16_t* text, int32_t length) {
    const uint16_t* const end = text + length;
    const uint16_t* cursor = text;
    *rect = Rect{};
    cursorX = 0.0f;
    cursorY = 0.0f;
    do {
        Rect line;
        calcLineRectImpl(&line, &cursor, length);
        length = int32_t(end - cursor);
        rect->left = rect->left > line.left ? line.left : rect->left;
        rect->top = rect->top > line.top ? line.top : rect->top;
        rect->right = rect->right < line.right ? line.right : rect->right;
        rect->bottom = rect->bottom < line.bottom ? line.bottom : rect->bottom;
    } while (length > 0);
}

// 0x0067FB14
float TextWriter::calcLineWidth(const uint16_t* text, int32_t length) const {
    Rect rect;
    TextWriter copy = measuringCopy(*this);
    copy.calcLineRectImpl(&rect, &text, length);
    return rect.right - rect.left;
}

// 0x0067FB90. Each control character's rectangle comes from the tag processor; a printed one's is its advance (the
// character space before it once one was printed, its width or the fixed width, its kerning after the one before).
// With a width limit, a character (a control one only when its rectangle has width) that would end past it breaks the
// line before it, once the line has one character.
int32_t TextWriter::calcLineRectImpl(Rect* rect, const uint16_t** text, int32_t length) {
    const bool isLimited = limited(*this);
    const uint16_t* const start = *text;
    const uint16_t* const end = start + length;
    PrintContext context;
    context.writer = this;
    context.str = start;
    context.strEnd = end;
    context.scale[0] = scaleX;
    context.scale[1] = scaleY;
    int32_t broken = 0;
    bool spaced = false;              // r8: a printed character before, so the character space goes in
    const uint16_t* last = nullptr;   // sl: where the character being looked at starts, once the line has one
    float x = 0.0f;
    CharReader reader(*this, start, 0x0067FC9C);
    const float lineSpace_ = lineSpace;
    const float h = albw_vfp_mla(lineSpace_, float(font ? font->getLineFeed() : 0), scaleY) - lineSpace_;
    rect->left = 0.0f;
    rect->right = 0.0f;
    rect->top = albw_fcmp_lo(h, 0.0f) ? h : 0.0f;
    rect->bottom = albw_fcmp_le(h, 0.0f) ? 0.0f : h;
    uint16_t code = reader.next();
    while (reader.pos <= end) {
        if (code < 0x20) {
            Rect r{x, 0.0f, 0.0f, 0.0f};
            context.flags = spaced ? 0 : 1;
            context.str = reader.pos;
            cursorX = x;
            if (isLimited && code != 10 && last) {
                TextWriter copy = *this;
                PrintContext c2 = context;
                c2.writer = &copy;
                Rect r2;
                tagProcessor->calcRect(&r2, code, &c2);
                if (albw_fcmp_gt(r2.right - r2.left, 0.0f) && albw_fcmp_gt(copy.cursorX - context.xOrigin, widthLimit)) {
                    broken = 1;
                    context.prevCode = 0;
                    code = 10;
                    reader.pos = last;
                    continue;
                }
            }
            const Operation op = tagProcessor->calcRect(&r, code, &context);
            reader.pos = context.str;
            if (albw_fcmp_gt(rect->left, r.left))
                rect->left = r.left;
            if (albw_fcmp_gt(rect->top, r.top))
                rect->top = r.top;
            if (!albw_fcmp_hs(rect->right, r.right))
                rect->right = r.right;
            if (!albw_fcmp_hs(rect->bottom, r.bottom))
                rect->bottom = r.bottom;
            x = cursorX;
            if (op == kOpEndDraw) {
                *text = *text + length;
                return 0;
            }
            if (op == kOpNoCharSpace)
                spaced = false;
            else if (op == kOpCharSpace)
                spaced = true;
            else if (op == kOpNextLine)
                break;
        } else {
            float next = x;
            if (spaced)
                next = charSpace + next;
            if (useFixedWidth)
                next = fixedWidth + next;
            else
                next = albw_vfp_mla(next, float(font->getCharWidth(code)), scaleX);
            next = albw_vfp_mla(next, float(font->getKerning(context.prevCode, code)), scaleX);
            if (isLimited && last && albw_fcmp_gt(next - 0.0f, widthLimit)) {
                broken = 1;
                context.prevCode = 0;
                code = 10;
                reader.pos = last;
                continue;
            }
            x = next;
            spaced = true;
            if (albw_fcmp_gt(rect->left, x))
                rect->left = x;
            if (albw_fcmp_lo(rect->right, x))
                rect->right = x;
            context.prevCode = code;
        }
        if (isLimited)
            last = reader.pos;
        code = reader.next();
    }
    *text = reader.pos;
    return broken;
}

// 0x0068010C. As 0x0067FB90 walks a line, this walks the text: each printed character placed at the pen (moved by its
// kerning, the character space and the font's baseline) through 0x0041E2D8, each control character given to the tag
// processor; a new line restarts the pen at the line's start for the line alignment. The text's width is the widest
// line's.
float TextWriter::printImpl(const uint16_t* text, int32_t length) {
    float xOrigin = cursorX;
    const float yStart = cursorY;
    float yOrigin = yStart;
    const bool isLimited = limited(*this);
    float width = adjustCursor(&xOrigin, &yOrigin, text, length);
    const float yAdjust = yStart - cursorY;
    PrintContext context;
    context.writer = this;
    context.str = text;
    context.strEnd = text + length;
    context.xOrigin = xOrigin;
    context.yOrigin = yOrigin;
    context.scale[0] = scaleX;
    context.scale[1] = scaleY;
    CharReader reader(*this, text, 0x0068020C);
    tagProcessor->beginPrint(&context);
    uint16_t code = reader.next();
    bool spaced = false;                  // r5
    const uint16_t* last = text;          // sl: where the character being looked at starts
    const uint16_t* lineStart = text;     // fp: where the line started
    float right = 0.0f;                   // s16: the pen's place from the line's start, after the last character
    while ((reader.pos - text) <= length) {
        if (code < 0x20) {
            context.flags = spaced ? 0 : 1;
            context.str = reader.pos;
            if (isLimited && code != 10 && last != lineStart) {
                TextWriter copy = *this;
                PrintContext c2 = context;
                c2.writer = &copy;
                Rect r;
                tagProcessor->calcRect(&r, code, &c2);
                if (albw_fcmp_gt(r.right - r.left, 0.0f) && albw_fcmp_gt(copy.cursorX - context.xOrigin, widthLimit)) {
                    context.prevCode = 0;
                    code = 10;
                    reader.pos = last;
                    continue;
                }
            }
            const Operation op = tagProcessor->process(code, &context);
            const float x = cursorX;
            right = x - xOrigin;
            if (op == kOpNextLine) {
                const uint32_t line = drawFlag & kLineMask;
                if (line == kLineCenter || line == kLineRight) {
                    const uint16_t* pos = context.str;
                    const int32_t left = length - int32_t(context.str - text);
                    Rect r;
                    TextWriter copy = measuringCopy(*this);
                    copy.calcLineRectImpl(&r, &pos, left);
                    const float lineWidth = r.right - r.left;
                    if (line == kLineCenter) {
                        const float a0 = albw::game_ceilf(width * 0.5f);
                        cursorX = context.xOrigin + (a0 - albw::game_ceilf(lineWidth * 0.5f));
                    } else {
                        cursorX = context.xOrigin + (width - lineWidth);
                    }
                } else {
                    cursorX = context.xOrigin;
                    const float d = x - context.xOrigin;
                    width = albw_fcmp_le(d, width) ? width : d;
                }
                if (isLimited)
                    lineStart = reader.pos;
                spaced = false;
            } else if (op == kOpNoCharSpace) {
                spaced = false;
            } else if (op == kOpCharSpace) {
                spaced = true;
            } else if (op == kOpEndDraw) {
                break;
            }
            reader.pos = context.str;
        } else {
            const float y = cursorY;
            const float kerning = float(font->getKerning(context.prevCode, code)) * scaleX;
            Glyph glyph;   // 0x00420F00 clears its +0x11
            font->getGlyph(&glyph, code);
            float next = right;
            if (spaced)
                next = charSpace + next;
            if (useFixedWidth)
                next = fixedWidth + next;
            else
                next = albw_vfp_mla(next, float(uint32_t(glyph.widths.charWidth)), scaleX);
            next = next + kerning;
            if (isLimited && last != lineStart && albw_fcmp_gt(next - 0.0f, widthLimit)) {
                code = 10;
                context.prevCode = 0;
                reader.pos = last;
                continue;
            }
            right = next;
            if (spaced)
                cursorX = cursorX + charSpace;
            cursorX = cursorX + kerning;
            spaced = true;
            const int32_t baseline = font->getBaselineOffset();
            cursorY = cursorY + float(int32_t(0u - uint32_t(baseline))) * scaleY;
            CharWriter::print(glyph);
            cursorY = y;
            context.prevCode = code;
        }
        if (isLimited)
            last = reader.pos;
        code = reader.next();
    }
    const float d = cursorX - context.xOrigin;
    if (albw_fcmp_lo(width, d))
        width = d;
    const uint32_t v = drawFlag & kVerticalMask;
    if (v == kMiddle || v == kBottom)
        cursorY = yStart;
    else
        cursorY = cursorY + yAdjust;
    tagProcessor->endPrint(&context);
    return width;
}

}  // namespace font
}  // namespace nw
