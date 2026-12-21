// nw::font's ResFont (NintendoWare's font library, linked into the game): a font made from a loaded .bffnt or .bcfnt
// file, its information and glyph sheets read from the file's blocks (docs/fonts.md, "The game's own reader"). The
// class names are NintendoWare's, read from how the code uses each part; the binary has no type names.
//
// In native objects the file is kept as read: where the original turns each block's offsets into addresses in place
// (0x004210B4), ours marks the file converted (its magic, as the original does) and reads every offset from the file's
// start; the tests write the original's words from the offsets (tests/objects/e_image.h).
#ifndef ALBW_GAME_GRAPHICS_RES_FONT_H
#define ALBW_GAME_GRAPHICS_RES_FONT_H

#include <cstdint>

namespace sead {
class LoadedResource;
}

namespace nw {
namespace font {

// The file's magic words (CFNT and FFNT as read; CFNU and FFNU once converted) and its blocks'.
constexpr uint32_t kMagicCfnt = 0x544E4643, kMagicCfnu = 0x554E4643, kMagicFfnt = 0x544E4646, kMagicFfnu = 0x554E4646;
constexpr uint32_t kBlockFinf = 0x464E4946, kBlockTglp = 0x504C4754, kBlockCwdh = 0x48445743, kBlockCmap = 0x50414D43,
                   kBlockKrng = 0x474E524B, kBlockGlgr = 0x52474C47;

// 0x003E6600 (nw::ut's binary file check): the header's magic, a byte order of 0xFEFF, a version of the same major
// number whose second byte is at most the supported one's and whose last byte at least its, a file size room for the
// header and `minBlocks` block headers, and at least that many blocks.
bool isValidBinaryFile(const uint8_t* header, uint32_t magic, uint32_t version, uint32_t minBlocks);

// A font file in memory: its bytes, how many were read and where the original's copy is (for the sheet's address).
struct FontFile {
    uint8_t* bytes = nullptr;
    uint32_t size = 0;
    uint32_t address3ds = 0;
};

// What 0x0042128C fills (the font's texture object, +0x10 of the font): no GPU object is made here.
struct TextureObject {
    // 0x0042128C: the sheet's physical address in eight-byte units (0 for no sheet), its format, size and count.
    void set(uint32_t handle_, uint32_t address3ds, uint8_t format_, uint16_t width_, uint16_t height_,
             uint16_t sheets_, uint32_t sheetSize, uint8_t m0F_);

    uint32_t handle = 0;     // +0x00
    uint32_t physical = 0;   // +0x04: nn::gx::virtualToPhysical of the sheet's address, shifted right by 3
    uint16_t height = 0;     // +0x08
    uint16_t width = 0;      // +0x0A
    uint16_t sheets = 0;     // +0x0C
    uint8_t format = 0;      // +0x0E
    uint8_t m0F = 0;         // +0x0F
    uint32_t size8 = 0;      // +0x10: a sheet's size in eight-byte units
};

// The font information a .bcfnt font copies into itself (+0x2C), laid out as NintendoWare's run-time FontInformation:
// the file's fields reordered, its three offsets kept.
struct FontInformation {
    uint8_t fontType = 0;          // +0x00: the file's +0x00
    uint8_t height = 0;            // +0x01: +0x14
    uint8_t width = 0;             // +0x02: +0x15
    uint8_t ascent = 0;            // +0x03: +0x16
    int16_t linefeed = 0;          // +0x04: +0x01, signed
    uint16_t alterCharIndex = 0;   // +0x06: +0x02
    uint16_t defaultWidth = 0;     // +0x08: +0x04 (left and glyph width)
    uint8_t defaultAdvance = 0;    // +0x0A: +0x06
    uint8_t encoding = 0;          // +0x0B: +0x07
    uint32_t glyphs = 0;           // +0x0C: the TGLP's offset in the file (+0x08)
    uint32_t widths = 0;           // +0x10: the first CWDH's (+0x0C), 0 for none
    uint32_t maps = 0;             // +0x14: the first CMAP's (+0x10), 0 for none
};

// nw::font::Font (vtable 0x006F0A74, 0x00420EE0).
class Font {
public:
    Font() = default;
    virtual ~Font() = default;
    Font(const Font&) = delete;
    Font& operator=(const Font&) = delete;

    uint8_t m04 = 1;   // +0x04
    uint8_t m05 = 1;   // +0x05
};

// nw::font::ResFontBase (vtable 0x006F09A4, 0x00420308).
class ResFontBase : public Font {
public:
    // 0x00420308: no file, the texture object empty with format 8, +0x24 6. Its branch for a font that has a file
    // (from 0x00420370) is never taken: the file was cleared just before.
    ResFontBase();

    // Slot +0x7C, 0x0056F704: the sheets' count.
    virtual uint16_t sheetCount() const { return sheets; }

    // 0x0042021C: the file, its information (the FINF block's body, at `infoOffset`) and its kerning (0 for none)
    // kept; a .bcfnt font's information copied into the font (+0x2C) and kept from there, its sheets' count and
    // baseline from the glyphs' block. A .bffnt font's are read from the glyphs' block too.
    void setResourceBuffer(const FontFile& file_, uint32_t infoOffset, uint32_t kerningOffset);
    // 0x004201B8: the texture object set from the glyphs' block: the sheet, its format, width, height and size, and
    // the sheets' count.
    void initTextureObject();

    // Where the information is read (+0x0C): in the file (a .bffnt font) or the copy (a .bcfnt one). The three
    // offsets (glyphs, widths, maps) sit at +0x0C of either.
    bool infoInFont() const { return infoIsCopy; }

    FontFile file;                // +0x08: the file's bytes (null before setResource)
    uint32_t infoOffset = 0;      // +0x0C: the information's place in the file, when not the copy
    bool infoIsCopy = false;      // +0x0C: the copy at +0x2C instead
    TextureObject texture;        // +0x10
    uint32_t m24 = 6;             // +0x24
    uint32_t kerningOffset = 0;   // +0x28: the KRNG block's body, 0 for none
    FontInformation info;         // +0x2C: a .bcfnt font's copy
    uint16_t sheets = 0;          // +0x44
    int16_t baseline = 0;         // +0x46
};

// nw::font::ResFont (vtable 0x006F0AF8, 0x00421244, 0x48 bytes).
class ResFont : public ResFontBase {
public:
    static constexpr uint32_t k3dsSize = 0x48;

    ResFont() = default;

    // 0x00420F0C: the font made from the loaded file `file_`: false when the font has one already, when the file is
    // not a font this reader takes, or when it has no FINF block. A .bcfnt (version 3) or .bffnt (version 4) file is
    // converted first (0x004210B4); a converted one (CFNU, FFNU) is taken as it is. The first KRNG block is its kerning.
    bool setResource(const FontFile& file_);
};

// 0x004210B4: the blocks' offsets the original turns into addresses (FINF's three, CWDH's and CMAP's next, TGLP's
// sheet), the file then marked converted; the FINF block's body (the last one's), or 0 when there is none or a block of
// a kind it does not know stops it (the file then left unmarked, the blocks before it converted on the 3DS).
uint32_t rebuild(FontFile& file);

}  // namespace font
}  // namespace nw

#endif
