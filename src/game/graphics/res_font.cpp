// nw::font's ResFont (res_font.h), decompiled by hand.
#include "game/graphics/res_font.h"

#include "game/common/not_ported.h"
#include "game/sdk/gx.h"
#include "platform/ctr/le_bytes.h"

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
