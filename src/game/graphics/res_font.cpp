// nw::font's ResFont (res_font.h), decompiled by hand.
#include "game/graphics/res_font.h"

#include "game/common/not_ported.h"
#include "game/sdk/gx.h"
#include "platform/ctr/le_bytes.h"
#include "platform/gfx/record/draw_record.h"

namespace nw {
namespace font {

namespace {

using albw_ctr::le16;
using albw_ctr::le32;
using albw_ctr::putLe32;

// The file's bytes at `offset`, `n` of them. FIX (A): the original reads past the file into whatever the heap holds
// after it; ours stops at the instruction that would (docs/fixes.md).
const uint8_t* at(const FontFile& f, uint32_t offset, uint32_t n, uint32_t reader) {
    if (uint64_t(offset) + n > f.size)
        albw::originalFaults(reader, "a font file's block or offset past the file's end");
    return f.bytes + offset;
}

uint32_t blockAfter(const FontFile& f, uint32_t block, uint32_t reader) {
    return block + le32(at(f, block + 4, 4, reader));
}

// The first block of kind `magic`, from the header's end, among the header's count: its body's offset, or 0.
uint32_t findBlock(const FontFile& f, uint32_t magic, uint32_t readMagic, uint32_t readSize) {
    const uint8_t* h = at(f, 0, 0x14, readMagic);
    const uint32_t count = le16(h + 0x10);
    uint32_t block = le16(h + 6);
    for (uint32_t i = 0; i < count; ++i) {
        if (le32(at(f, block, 4, readMagic)) == magic)
            return block + 8;
        block = blockAfter(f, block, readSize);
    }
    return 0;
}

}  // namespace

// 0x003E6600
bool isValidBinaryFile(const uint8_t* header, uint32_t magic, uint32_t version, uint32_t minBlocks) {
    if (le32(header) != magic || le16(header + 4) != 0xFEFF)
        return false;
    const uint32_t v = le32(header + 8);
    if (version >> 24 != v >> 24)
        return false;
    if ((version >> 16 & 0xFF) < (v >> 16 & 0xFF))
        return false;
    if ((version & 0xFF) > (v & 0xFF))
        return false;
    return le32(header + 0xC) >= 0x14 + 8 * minBlocks && le16(header + 0x10) >= minBlocks;
}

// 0x0042128C
void TextureObject::set(uint32_t handle_, uint32_t address3ds, uint8_t format_, uint16_t width_, uint16_t height_,
                        uint16_t sheets_, uint32_t sheetSize, uint8_t m0F_) {
    handle = handle_;
    physical = address3ds ? nn::gx::virtualToPhysical(address3ds) >> 3 : 0;   // 0x001139F8
    format = format_;
    size8 = sheetSize >> 3;
    width = width_;
    height = height_;
    sheets = sheets_;
    m0F = m0F_;
}

// 0x00420308, after nw::font::Font's constructor (0x00420EE0: +0x04 and +0x05 1).
ResFontBase::ResFontBase() { texture.set(0, 0, 8, 0, 0, 0, 0, 1); }

// 0x004203E0
ResFontBase::~ResFontBase() { texture.set(0, 0, 8, 0, 0, 0, 0, 1); }

// 0x0042125C
ResFont::~ResFont() {
    if (file.bytes)
        takeFile();
}

// 0x004202DC
FontFile ResFontBase::takeFile() {
    texture.handle = 0;
    const FontFile had = file;
    file = FontFile{};
    infoOffset = 0;
    infoIsCopy = false;
    kerningOffset = 0;
    return had;
}

// 0x0042021C
void ResFontBase::setResourceBuffer(const FontFile& file_, uint32_t infoOffset_, uint32_t kerningOffset_) {
    file = file_;
    infoOffset = infoOffset_;
    kerningOffset = kerningOffset_;
    const uint8_t* f = at(file, infoOffset_, 0x18, 0x00420238);
    if (le32(file.bytes) == kMagicCfnu) {
        info.fontType = f[0];
        info.height = f[0x14];
        info.width = f[0x15];
        info.ascent = f[0x16];
        info.linefeed = int8_t(f[1]);
        info.alterCharIndex = le16(f + 2);
        info.defaultWidth = le16(f + 4);
        info.defaultAdvance = f[6];
        info.encoding = f[7];
        info.glyphs = le32(f + 8);
        info.widths = le32(f + 0xC);
        info.maps = le32(f + 0x10);
        const uint8_t* g = at(file, info.glyphs, 0xA, 0x0042029C);
        sheets = le16(g + 8);
        baseline = int8_t(g[2]);
        infoIsCopy = true;
        return;
    }
    const uint8_t* g = at(file, le32(at(file, infoOffset_ + 0xC, 4, 0x004202BC)), 0xA, 0x004202C0);
    sheets = g[2];
    baseline = int16_t(le16(g + 8));
}

// 0x004201B8: the glyphs' block is at the information's +0x0C, in the copy or the file alike.
void ResFontBase::initTextureObject() {
    const uint32_t glyphs = infoIsCopy ? info.glyphs : le32(at(file, infoOffset + 0xC, 4, 0x004201C8));
    const uint8_t* g = at(file, glyphs, 0x18, 0x004201D8);
    const uint16_t count = sheetCount();
    texture.set(0, file.address3ds + le32(g + 0x14), uint8_t(le16(g + 0xA)), le16(g + 0x10), le16(g + 0x12), count,
                le32(g + 4), 1);
    // Ours: the sheets are the GPU's to read from here on. The game flushes all its memory each frame (AppFramework) and doesn't say so here.
    const uint32_t bytes = count * le32(g + 4), sheetsAt = le32(g + 0x14);
    if (file.address3ds && uint64_t(sheetsAt) + bytes <= file.size)
        albw_gfx::record::tell_changed(file.bytes + sheetsAt, nn::gx::virtualToPhysical(file.address3ds + sheetsAt), bytes);
}

FontInformation ResFontBase::information(uint32_t reader) const {
    if (infoIsCopy)
        return info;
    const uint8_t* f = at(file, infoOffset, 0x18, reader);
    FontInformation i;
    i.fontType = f[0];
    i.height = f[1];
    i.width = f[2];
    i.ascent = f[3];
    i.linefeed = int16_t(le16(f + 4));
    i.alterCharIndex = le16(f + 6);
    i.defaultWidth = le16(f + 8);
    i.defaultAdvance = f[0xA];
    i.encoding = f[0xB];
    i.glyphs = le32(f + 0xC);
    i.widths = le32(f + 0x10);
    i.maps = le32(f + 0x14);
    return i;
}

int32_t ResFontBase::getWidth() const { return information(0x0056F87C).width; }
int32_t ResFontBase::getHeight() const { return information(0x0056F894).height; }
int32_t ResFontBase::getAscent() const { return information(0x0056F888).ascent; }
int32_t ResFontBase::getLineFeed() const { return information(0x0056F564).linefeed; }
int32_t ResFontBase::getEncoding() const { return information(0x0056F6FC).encoding; }
bool ResFontBase::isLinearFilter() const { return information(0x0056F864).fontType == 2; }

// 0x0056F56C
int32_t ResFontBase::getCharWidth(uint16_t c) const { return getCharWidths(c).charWidth; }

// 0x0056F600
uint16_t ResFontBase::findGlyphIndex(uint16_t c) const {
    uint32_t map = information(0x0056F604).maps;
    while (map) {
        const uint8_t* m = at(file, map, 0xC, 0x0056F610);
        if (c >= le16(m) && c <= le16(m + 2))
            break;
        map = le32(m + 8);
    }
    if (!map)
        return 0xFFFF;
    const uint8_t* m = at(file, map, 0xE, 0x0056F640);
    const uint16_t begin = le16(m);
    switch (le16(m + 4)) {
    case 0: return uint16_t(le16(m + 0xC) + (c - begin));
    case 1: return le16(at(file, map + 0xC + 2 * uint32_t(c - begin), 2, 0x0056F664));
    case 2: {
        // Pairs of (code, index) from +0x0E, searched between the first and the last by their byte places.
        int64_t lo = int64_t(map) + 0xE;
        int64_t hi = int64_t(map) + 0xC + 4 * int64_t(le16(m + 0xC)) - 2;
        while (lo <= hi) {
            const int64_t mid = lo + ((hi - lo) / 4 / 2) * 4;
            const uint8_t* e = at(file, uint32_t(mid), 4, 0x0056F6A0);
            const uint16_t code = le16(e);
            if (code == c)
                return le16(e + 2);
            if (code > c)
                hi = mid - 4;
            else
                lo = mid + 4;
        }
        return 0xFFFF;
    }
    default: return 0xFFFF;
    }
}

namespace {

CharWidths defaultWidths(const FontInformation& i) {
    return CharWidths{int8_t(i.defaultWidth & 0xFF), uint8_t(i.defaultWidth >> 8), i.defaultAdvance};
}

}  // namespace

// 0x0056F854
CharWidths ResFontBase::getDefaultCharWidths() const { return defaultWidths(information(0x0056F858)); }

// 0x0056F588
CharWidths ResFontBase::getCharWidths(uint16_t c) const {
    const FontInformation i = information(0x0056F598);
    uint16_t index = findGlyphIndex(c);
    if (index == 0xFFFF)
        index = i.alterCharIndex;
    for (uint32_t w = i.widths; w;) {
        const uint8_t* b = at(file, w, 8, 0x0056F5B4);
        if (le16(b) <= index && index <= le16(b + 2)) {
            const uint8_t* e = at(file, w + 8 + 3 * uint32_t(index - le16(b)), 3, 0x0056F5F0);
            return CharWidths{int8_t(e[0]), e[1], e[2]};
        }
        w = le32(b + 4);
    }
    return defaultWidths(i);
}

// 0x0056F70C
void ResFontBase::getGlyph(Glyph* glyph, uint16_t c) const {
    uint16_t index = findGlyphIndex(c);
    if (index == 0xFFFF)
        index = information(0x0056F730).alterCharIndex;
    getGlyphFromIndex(glyph, index);
}

// 0x0056F744. The runtime's unsigned divide (0x00110710) gives the sheet and the cell in it, then the cell's line and
// column. FIX (A): a font whose sheets hold no cells divides by 0, which the runtime answers in a way not modelled
// here; ours stops (docs/fixes.md).
void ResFontBase::getGlyphFromIndex(Glyph* glyph, uint16_t index) const {
    const FontInformation i = information(0x0056F750);
    const uint8_t* g = at(file, i.glyphs, 0x18, 0x0056F758);
    const uint32_t row = le16(g + 0xC), perSheet = row * le16(g + 0xE);
    if (perSheet == 0)
        albw::originalFaults(0x0056F76C, "a font whose sheets hold no cells: divided by 0");
    const uint32_t sheet = index / perSheet, cell = index % perSheet;
    glyph->texture3ds = file.address3ds + le32(g + 0x14) + le32(g + 4) * sheet;
    CharWidths w{int8_t(i.defaultWidth & 0xFF), uint8_t(i.defaultWidth >> 8), i.defaultAdvance};
    for (uint32_t b = i.widths; b;) {
        const uint8_t* h = at(file, b, 8, 0x0056F794);
        if (le16(h) <= index && index <= le16(h + 2)) {
            const uint8_t* e = at(file, b + 8 + 3 * uint32_t(index - le16(h)), 3, 0x0056F7D0);
            w = CharWidths{int8_t(e[0]), e[1], e[2]};
            break;
        }
        b = le32(h + 4);
    }
    glyph->widths = w;
    glyph->textureObject = &texture;
    glyph->sheetNo = uint16_t(sheet);
    glyph->height = g[1];
    glyph->texFormat = uint8_t(le16(g + 0xA));
    glyph->texWidth = le16(g + 0x10);
    glyph->texHeight = le16(g + 0x12);
    glyph->cellX = uint16_t((g[0] + 1) * (cell % row) + 1);
    glyph->cellY = uint16_t((g[1] + 1) * (cell / row) + 1);
}

// 0x0056F490: two binary searches over halfword pairs, each between 0 and the count, ending when the middle repeats.
int32_t ResFontBase::getKerning(uint16_t c0, uint16_t c1) const {
    if (!kerningOffset || !m04)
        return 0;
    auto search = [&](uint32_t table, uint16_t key, uint32_t readCount, uint32_t readEntry) -> int64_t {
        uint32_t lo = 0, hi = le16(at(file, table, 2, readCount));
        for (;;) {
            const uint32_t mid = (lo + hi) >> 1;
            const uint16_t k = le16(at(file, table + 2 + 4 * mid, 4, readEntry));
            if (k == key)
                return table + 2 + 4 * mid;
            if (k < key) {
                if (lo == mid)
                    return -1;
                lo = mid;
            } else {
                if (hi == mid)
                    return -1;
                hi = mid;
            }
        }
    };
    const int64_t first = search(kerningOffset, c0, 0x0056F4A8, 0x0056F4C0);
    if (first < 0)
        return 0;
    const uint32_t second = kerningOffset + 2 * uint32_t(le16(at(file, uint32_t(first) + 2, 2, 0x0056F4D4)));
    const int64_t e = search(second, c1, 0x0056F4DC, 0x0056F4EC);
    if (e < 0)
        return 0;
    return int16_t(le16(at(file, uint32_t(e) + 2, 2, 0x0056F4FC)));
}

// 0x004210B4
uint32_t rebuild(FontFile& file) {
    const uint8_t* h = at(file, 0, 0x14, 0x004210C0);
    const bool cfnt = le32(h) == kMagicCfnt;
    const uint32_t count = le16(h + 0x10);
    uint32_t block = le16(h + 6);
    uint32_t infoBody = 0;
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t magic = le32(at(file, block, 4, 0x004210F0));
        // The words the original converts (each 0 left as it is but the TGLP's sheet and the FINF's glyphs): ours
        // reads them as offsets, so it only makes sure they are in the file.
        switch (magic) {
        case kBlockFinf:
            infoBody = block + 8;
            at(file, block + 8, 0x18, cfnt ? 0x0042114C : 0x0042117C);
            break;
        case kBlockCwdh: at(file, block + 0xC, 4, 0x004211BC); break;
        case kBlockCmap: at(file, block + 0x10, 4, 0x004211D4); break;
        case kBlockTglp: at(file, block + 0x1C, 4, 0x004211AC); break;
        case kBlockKrng: case kBlockGlgr: break;
        default: return 0;   // the file left as it is (0x00421130)
        }
        block = blockAfter(file, block, 0x004211EC);
    }
    putLe32(file.bytes, cfnt ? kMagicCfnu : kMagicFfnu);   // 0x00421210
    return infoBody;
}

// 0x00420F0C
bool ResFont::setResource(const FontFile& file_) {
    if (file.bytes)
        return false;
    FontFile f = file_;
    const uint8_t* h = at(f, 0, 0x14, 0x00420F24);
    const uint32_t magic = le32(h);
    uint32_t infoBody;
    if (magic == kMagicCfnu || magic == kMagicFfnu) {
        infoBody = findBlock(f, kBlockFinf, 0x00420F54, 0x00420F60);
    } else if (magic == kMagicCfnt) {
        if (!isValidBinaryFile(h, kMagicCfnt, 0x03000000, 2))
            return false;
        infoBody = rebuild(f);
    } else {
        if (!isValidBinaryFile(h, kMagicFfnt, 0x04000000, 2))
            return false;
        infoBody = rebuild(f);
    }
    if (!infoBody)
        return false;
    const uint32_t kerning = findBlock(f, kBlockKrng, 0x00421048, 0x00421064);
    setResourceBuffer(f, infoBody, kerning);   // 0x0042021C
    initTextureObject();                       // 0x004201B8
    return true;
}

}  // namespace font
}  // namespace nw
