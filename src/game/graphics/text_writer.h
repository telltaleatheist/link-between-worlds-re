// nw::font's text writing (NintendoWare's font library, linked into the game): the display string buffer a text box
// lays its characters out into, the CharWriter that places one glyph, the TextWriter that walks a string (line
// breaks, alignment, the width limit) and the TagProcessor that handles its control characters (docs/text.md). The
// class names are NintendoWare's, read from how the code uses each part; the binary has no type names.
#ifndef ALBW_GAME_GRAPHICS_TEXT_WRITER_H
#define ALBW_GAME_GRAPHICS_TEXT_WRITER_H

#include <cstddef>
#include <cstdint>

#include "game/graphics/res_font.h"

namespace nw {
namespace font {

// One character laid out (0x20 bytes, from the buffer's +0x44), written by 0x0041E368.
struct DispChar {
    int16_t width = 0;            // +0x00: the glyph's width times the scale, in sixteenths
    int16_t height = 0;           // +0x02
    int16_t x = 0;                // +0x04: in quarters
    int16_t y = 0;                // +0x06
    uint32_t colors[2] = {};      // +0x08: the writer's two colors
    int16_t tex[4] = {};          // +0x10: the cell's corners in the sheet, times 16384
    const TextureObject* texture = nullptr;   // +0x18: the font's texture object
    int16_t italic = 0;           // +0x1C: the font's width times the italic ratio and the scale
    uint16_t sheet = 0;           // +0x1E: the sheet's number, bit 15 the font's linear filter
};

// The draw's settings 0x0041F270 copies into the buffer when given (0x1C bytes on 0x00405810's stack): a shadow's two
// colors, its offset and scale, and its italic offset.
struct ShadowParams {
    uint32_t colors[2] = {};      // +0x00
    float offset[2] = {};         // +0x08
    float scale[2] = {};          // +0x10
    float italic = 0.0f;          // +0x18
};

// The display string buffer (0x44 bytes, then 0x20 per character, then a byte per eight characters rounded up to 4;
// 0x00420500 sets one up in a block of 0x0041E728's size): the characters laid out, and the GPU commands drawing them
// (0x0041E948) in a buffer of its own.
struct DispStringBuffer {
    // 0x0041E728: the block's size for `n` characters.
    static uint32_t blockSize(uint32_t n) { return (((n + 7) >> 3) + 3 & ~3u) + (n << 5) + 0x44; }
    // 0x0041E710: the command buffer's size for `n` characters.
    static uint32_t commandBufferSize(uint32_t n) { return (n * 78 + 15 & ~3u) << 2; }
    // Our object's size for `n` characters: the header, the characters and the bits.
    static std::size_t hostSize(uint32_t n);
    // 0x0041E6F0 over 0x00420500: the buffer made in `block` (null: none) for `n` characters, its commands in
    // `commands` (`commandBytes` of them).
    static DispStringBuffer* make(void* block, uint32_t n, uint32_t* commands, uint32_t commandBytes);

    uint32_t charCountMax = 0;          // +0x00
    uint16_t charCount = 0;             // +0x04
    uint8_t drawn = 0;                  // +0x06: set by 0x0041F270
    uint8_t m07 = 0;                    // +0x07: bit 1, the commands flushed (0x0041E948)
    uint8_t* bits = nullptr;            // +0x08: a bit per character, placed (after the characters)
    uint32_t commandCount = 0;          // +0x0C: in words
    uint32_t* commands = nullptr;       // +0x10
    const uint32_t* m14 = nullptr;      // +0x14: the list called in place of `commands`, by m07's bit 2
    uint32_t commandWords = 0;          // +0x18: the command buffer's size in words
    uint32_t colors[2] = {};            // +0x1C: the writer's, at the print's start (0x0041E61C)
    uint32_t shadowColors[2] = {};      // +0x24: a shadow's, from 0x0041F270's settings
    float shadowOffset[2] = {};         // +0x2C
    float shadowScale[2] = {};          // +0x34
    int16_t italic = 0;                 // +0x3C: the font's width times the italic ratio and the scale
    int16_t shadowItalic = 0;           // +0x3E: the settings' italic, cut to an integer
    uint8_t flags = 0;                  // +0x40: bit 0, a shadow
    uint8_t drawFlags = 0;              // +0x41: what 0x0041F270 is given
    DispChar* chars = nullptr;          // +0x44: the characters, in the block itself (ours: where they are)
    uint32_t commandBytes = 0;          // ours: the command buffer's size in bytes, which the commands stop at (FIX (A))
    // Ours, for the tests' image: what has been written since the buffer was made: by a print's start (+0x3C,
    // +0x40), by a command build (+0x41), with a shadow (+0x2C to +0x3B, +0x3E), and how many bytes of the bits.
    bool printed = false;
    bool built = false;
    bool shadowSet = false;
    uint32_t bitsWritten = 0;
};

class TextWriter;

// What the tag processor is given (on the print's stack): the writer, where the string is and ends, the line's start
// and the writer's scale, and the previous character.
struct PrintContext {
    TextWriter* writer = nullptr;       // +0x00
    const uint16_t* str = nullptr;      // +0x04: just past the control character
    const uint16_t* strEnd = nullptr;   // +0x08
    float xOrigin = 0.0f;               // +0x0C
    float yOrigin = 0.0f;               // +0x10
    float scale[2] = {};                // +0x14: the writer's +0x08 and +0x0C
    uint32_t flags = 0;                 // +0x1C: 1 when the character before was not a printed one
    uint16_t prevCode = 0;              // +0x20
};

// A rectangle: left, top, right, bottom.
struct Rect {
    float left = 0.0f, top = 0.0f, right = 0.0f, bottom = 0.0f;
};

// What a control character does to the line (the tag processor's answers).
enum Operation : int32_t { kOpDefault = 0, kOpNoCharSpace = 1, kOpCharSpace = 2, kOpNextLine = 3, kOpEndDraw = 4 };

// nw::font::TagProcessor (vtable 0x006F0A50; the default object 0x00725968, made by the static initializer
// 0x005EFB5C through 0x00680960): a tab moves the pen to the next tab stop, a newline to the next line.
class TagProcessor {
public:
    TagProcessor() = default;   // 0x00680960
    virtual ~TagProcessor() = default;
    // Slot +0x0C (0x00680708).
    virtual Operation process(uint16_t code, PrintContext* context);
    // Slot +0x10 (0x006807B0): as process, the rectangle the character takes into `rect`.
    virtual Operation calcRect(Rect* rect, uint16_t code, PrintContext* context);
    virtual void beginPrint(PrintContext*) {}   // slot +0x14, 0x00680704
    virtual void endPrint(PrintContext*) {}     // slot +0x18, 0x0068095C

    static TagProcessor& defaultInstance();   // 0x00725968
};

// nw::font::CharWriter (0x30 bytes; 0x0041E750).
class CharWriter {
public:
    CharWriter() = default;   // 0x0041E750: white, a scale of 1, the pen at 0

    // 0x0041E694: the scale for glyphs `width` by `height` from the font's own size.
    void setFontSize(float width, float height);
    // 0x0041E61C: the buffer emptied for a print, its colors and italic offset the writer's.
    void startPrint();
    // 0x0041E744
    void endPrint() { m2C = 0; }
    // 0x0041E2D8: `glyph` placed at the pen (centred in the fixed width when one is used), the pen moved on; the
    // advance.
    float print(const Glyph& glyph);
    // 0x0041E368: `glyph` laid out at `x` into the next character of the buffer, while it has room.
    void printGlyph(float x, const Glyph& glyph);

    // 0x0056F3E4, 0x0056F43C, 0x0056F410: the font's width, height and ascent times the scale.
    float fontWidth() const { return float(font->getWidth()) * scaleX; }
    float fontHeight() const { return float(font->getHeight()) * scaleY; }
    float fontAscent() const { return float(font->getAscent()) * scaleY; }

    uint32_t colors[2] = {0xFFFFFFFF, 0xFFFFFFFF};   // +0x00
    float scaleX = 1.0f;                // +0x08
    float scaleY = 1.0f;                // +0x0C
    float cursorX = 0.0f;               // +0x10
    float cursorY = 0.0f;               // +0x14
    float cursorZ = 0.0f;               // +0x18
    float fixedWidth = 0.0f;            // +0x1C
    float italicRatio = 0.0f;           // +0x20
    const Font* font = nullptr;         // +0x24
    DispStringBuffer* buffer = nullptr; // +0x28
    uint8_t m2C = 0;                    // +0x2C: set by startPrint, cleared by endPrint
    uint8_t useFixedWidth = 0;          // +0x2D
    uint8_t m2E = 0;                    // +0x2E
};

// nw::font::TextWriter (0x48 bytes; 0x006806AC).
class TextWriter : public CharWriter {
public:
    // The alignment flags (+0x40).
    static constexpr uint32_t kLineCenter = 1, kLineRight = 2, kLineMask = 3, kCenter = 0x10, kRight = 0x20,
                              kHorizontalMask = 0x30, kMiddle = 0x100, kBottom = 0x200, kBaseline = 0x300,
                              kVerticalMask = 0x300;

    TextWriter() = default;   // 0x006806AC

    // 0x0069141C: the line's height (the font's line feed times the scale, plus the line space).
    float lineHeight() const;
    // 0x006800B0: `text` (`length` characters) printed from the pen, the pen's place kept after; the text's width.
    float print(const uint16_t* text, int32_t length);
    // 0x0068010C: the print itself, on this writer.
    float printImpl(const uint16_t* text, int32_t length);
    // 0x0067F944: the pen moved to where the text starts for the alignment, from `x` and `y` (moved to the block's
    // corner); the text's width.
    float adjustCursor(float* x, float* y, const uint16_t* text, int32_t length);
    // 0x0067FFC8: the rectangle `text` takes, line by line.
    void calcStringRectImpl(Rect* rect, const uint16_t* text, int32_t length);
    // 0x00691454: the same, this writer left as it is.
    void calcStringRect(Rect* rect, const uint16_t* text, int32_t length) const;
    // 0x0067FB14: the width of the first line of `text`.
    float calcLineWidth(const uint16_t* text, int32_t length) const;
    // 0x0067FB90: the rectangle of the line from `*text` (at most `length` characters), `*text` moved past it; 1 when
    // the line was broken at the width limit.
    int32_t calcLineRectImpl(Rect* rect, const uint16_t** text, int32_t length);

    float widthLimit = 3.402823466e38f;   // +0x30
    float charSpace = 0.0f;               // +0x34
    float lineSpace = 0.0f;               // +0x38
    int32_t tabWidth = 4;                 // +0x3C
    uint32_t drawFlag = 0;                // +0x40
    TagProcessor* tagProcessor = &TagProcessor::defaultInstance();   // +0x44
    // Ours: the end of the buffer the text being written is in, past which a read stops the port (FIX (A)); null
    // when the text is known to end in its buffer.
    const uint16_t* readLimit = nullptr;
};

}  // namespace font
}  // namespace nw

#endif
