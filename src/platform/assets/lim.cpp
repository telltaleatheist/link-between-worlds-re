#include "lim.h"

#include <cstring>

namespace albw_assets {
namespace {
uint32_t le32(const uint8_t* p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
uint32_t le16(const uint8_t* p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }
}  // namespace

const char* lim_status_text(LimStatus s) {
    switch (s) {
    case LimStatus::Ok: return "ok";
    case LimStatus::TooShort: return "shorter than a footer";
    case LimStatus::NoFooter: return "no FLIM header where the data size puts it";
    case LimStatus::BadHeader: return "the FLIM header is not one the game accepts";
    case LimStatus::NoImag: return "no usable imag block";
    case LimStatus::BadFormat: return "an unknown format code";
    case LimStatus::BadDimensions: return "a width or height that is 0 or too large";
    case LimStatus::BadSize: return "the data size does not fit the texture";
    }
    return "?";
}

bool lim_format(int code, albw_gfx::TexFormat* out) {
    using albw_gfx::TexFormat;
    static const TexFormat tab[12] = {TexFormat::L8,   TexFormat::A8,     TexFormat::LA4,   TexFormat::LA8,
                                      TexFormat::HILO8, TexFormat::RGB565, TexFormat::RGB8,  TexFormat::RGB5A1,
                                      TexFormat::RGBA4, TexFormat::RGBA8,  TexFormat::ETC1,  TexFormat::ETC1A4};
    if (code >= 0 && code < 12) { *out = tab[code]; return true; }
    if (code == 0x12) { *out = TexFormat::L4; return true; }
    if (code == 0x13) { *out = TexFormat::A4; return true; }
    return false;
}

// The game finds the footer from the last word of the file (the imag block's data size) rounded up to 4, not from the file's
// size minus 0x28; for every file in the dump the two are the same place, and a file where they differ is refused here.
LimStatus lim_read(const uint8_t* d, size_t n, TextureInfo* info, uint8_t* flags) {
    *info = TextureInfo();
    if (n < 0x28) return LimStatus::TooShort;
    const uint64_t data_size = le32(d + n - 4);
    const uint64_t hdr = (data_size + 3) & ~(uint64_t)3;
    if (hdr > n || n - hdr < 0x14) return LimStatus::NoFooter;
    const uint8_t* h = d + hdr;
    const size_t avail = n - (size_t)hdr;   // bytes from the FLIM header to the end of the file
    if (memcmp(h, "FLIM", 4)) return LimStatus::NoFooter;
    // 003E6600: the byte-order mark reads 0xFEFF (little-endian), the version's top byte is 3 and the next is 0, the file
    // size is at least 0x14 + 8 and there is at least one block.
    if (le16(h + 4) != 0xFEFF) return LimStatus::BadHeader;
    const uint32_t ver = le32(h + 8);
    if ((ver >> 24) != 3 || ((ver >> 16) & 0xFF) != 0) return LimStatus::BadHeader;
    const uint32_t hdr_size = le16(h + 6), file_size = le32(h + 12), blocks = le16(h + 0x10);
    if (blocks < 1) return LimStatus::BadHeader;
    if (file_size != n) return LimStatus::BadHeader;   // ours: the header's file size is the whole file, as in the dump
    if (hdr_size < 0x14 || hdr_size > avail) return LimStatus::BadHeader;
    // 003E6680: the first block is at the header size; each next one at the previous one's size; none may pass the end.
    uint64_t at = hdr_size;
    const uint8_t* imag = nullptr;
    for (uint32_t i = 0; i < blocks; i++) {
        if (at + 8 > avail) return LimStatus::NoImag;
        const uint32_t bsize = le32(h + at + 4);
        if (bsize < 8 || bsize > avail - at) return LimStatus::NoImag;
        if (!memcmp(h + at, "imag", 4)) {
            if (bsize < 0x10 || avail - at < 0x14) return LimStatus::NoImag;
            imag = h + at;
            break;
        }
        at += bsize;
    }
    if (!imag) return LimStatus::NoImag;
    // 003FD738: width u16 at +8, height u16 at +0xA, alignment u16 at +0xC, format byte at +0xE, flags byte at +0xF, data size at +0x10.
    const uint32_t w = le16(imag + 8), ht = le16(imag + 10);
    const int code = imag[14];
    albw_gfx::TexFormat fmt;
    if (!lim_format(code, &fmt)) return LimStatus::BadFormat;
    if (!w || !ht) return LimStatus::BadDimensions;
    // The stored size is each side rounded up to a power of two, at least 8 (the game starts from the table's 8 and doubles).
    uint32_t sw = 8, sh = 8;
    while (sw < w) sw <<= 1;
    while (sh < ht) sh <<= 1;
    const size_t need = albw_gfx::encoded_size(fmt, sw, sh);   // 0 for a side over the decoder's limit
    if (!need) return LimStatus::BadDimensions;
    // The footer was found from the data size, so the texture's bytes are the first `data_size` of the file; they must hold the texture.
    if (data_size < need) return LimStatus::BadSize;
    info->format = fmt;
    info->width = sw;
    info->height = sh;
    info->visible_width = w;
    info->visible_height = ht;
    info->mips = 1;
    info->offset = 0;
    info->size = need;
    info->level_size.assign(1, need);
    if (flags) *flags = imag[15];
    return LimStatus::Ok;
}

}  // namespace albw_assets
