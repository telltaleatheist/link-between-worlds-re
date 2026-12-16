// PICA200 texture decoding to RGBA8. The layout, the channel orders and the ETC1 block rules follow albw-native's
// native/render/texdecode.c (GPL-2.0-or-later), written out again here with the Khronos ETC1 text and Azahar's decoder read as
// cross-checks; docs/texture.md lists the sources and the places they disagree.
#include "texture.h"

namespace albw_gfx {

namespace {

const int kBits[kTexFormatCount] = {32, 24, 16, 16, 16, 16, 16, 8, 8, 8, 4, 4, 4, 8};
const char* const kNames[kTexFormatCount] = {"RGBA8", "RGB8", "RGB5A1", "RGB565", "RGBA4", "LA8", "HILO8",
                                             "L8", "A8", "LA4", "L4", "A4", "ETC1", "ETC1A4"};

// Offset of (x, y) in an 8x8 tile: bits x0 y0 x1 y1 x2 y2.
unsigned morton(unsigned x, unsigned y) {
    return (x & 1) | ((y & 1) << 1) | ((x & 2) << 1) | ((y & 2) << 2) | ((x & 4) << 2) | ((y & 4) << 3);
}

uint8_t x4(unsigned v) { return (uint8_t)(v * 17); }                            // 4 bits to 8: the nibble twice
uint8_t x5(unsigned v) { return (uint8_t)((v << 3) | (v >> 2)); }               // 5 bits to 8: the top three bits again
uint8_t x6(unsigned v) { return (uint8_t)((v << 2) | (v >> 4)); }               // 6 bits to 8: the top two bits again

void put(uint8_t* d, unsigned r, unsigned g, unsigned b, unsigned a) {
    d[0] = (uint8_t)r;
    d[1] = (uint8_t)g;
    d[2] = (uint8_t)b;
    d[3] = (uint8_t)a;
}

// One texel of a format that is not ETC1: `t` is the tile's first byte and `i` the texel's Morton index.
void texel(TexFormat f, const uint8_t* t, unsigned i, uint8_t* d) {
    switch (f) {
    case TexFormat::RGBA8: { const uint8_t* s = t + i * 4; put(d, s[3], s[2], s[1], s[0]); break; }
    case TexFormat::RGB8: { const uint8_t* s = t + i * 3; put(d, s[2], s[1], s[0], 255); break; }
    case TexFormat::RGB5A1: {
        unsigned v = t[i * 2] | (t[i * 2 + 1] << 8);
        put(d, x5((v >> 11) & 31), x5((v >> 6) & 31), x5((v >> 1) & 31), (v & 1) * 255);
        break;
    }
    case TexFormat::RGB565: {
        unsigned v = t[i * 2] | (t[i * 2 + 1] << 8);
        put(d, x5((v >> 11) & 31), x6((v >> 5) & 63), x5(v & 31), 255);
        break;
    }
    case TexFormat::RGBA4: {
        unsigned v = t[i * 2] | (t[i * 2 + 1] << 8);
        put(d, x4((v >> 12) & 15), x4((v >> 8) & 15), x4((v >> 4) & 15), x4(v & 15));
        break;
    }
    case TexFormat::LA8: { const uint8_t* s = t + i * 2; put(d, s[1], s[1], s[1], s[0]); break; }
    case TexFormat::HILO8: { const uint8_t* s = t + i * 2; put(d, s[1], s[0], 0, 255); break; }
    case TexFormat::L8: put(d, t[i], t[i], t[i], 255); break;
    case TexFormat::A8: put(d, 0, 0, 0, t[i]); break;
    case TexFormat::LA4: { unsigned l = x4(t[i] >> 4), a = x4(t[i] & 15); put(d, l, l, l, a); break; }
    case TexFormat::L4: { unsigned v = (t[i / 2] >> ((i & 1) ? 4 : 0)) & 15; put(d, x4(v), x4(v), x4(v), 255); break; }
    case TexFormat::A4: { unsigned v = (t[i / 2] >> ((i & 1) ? 4 : 0)) & 15; put(d, 0, 0, 0, x4(v)); break; }
    default: break;
    }
}

// ------------------------------------------------------------------------------------------------------------ ETC1

// Khronos's intensity modifier table: the small value ("a") then the large ("b"), each added or subtracted.
const int kEtcModifier[8][2] = {{2, 8}, {5, 17}, {9, 29}, {13, 42}, {18, 60}, {24, 80}, {33, 106}, {47, 183}};

int clamp255(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }

uint64_t le64(const uint8_t* p) {
    uint64_t v = 0;
    for (int i = 7; i >= 0; i--) v = (v << 8) | p[i];
    return v;
}

// A 4x4 ETC1 block as the 64-bit little-endian value stored. Its bits are Khronos's: 33 = differential, 32 = flip, 39..37 and
// 36..34 the two table codewords, 31..16 the modifier's sign bits and 15..0 its size bits, one per pixel, pixel (x, y) being
// bit x * 4 + y (a column at a time). Individual mode has four-bit R1 R2 G1 G2 B1 B2 from bit 60 down; differential mode has
// five-bit R1 G1 B1 at bits 63, 55 and 47 and three-bit signed deltas below each. out[y][x] is RGB, y from the top.
void etc1_block(uint64_t v, uint8_t out[4][4][3]) {
    const unsigned hi = (unsigned)(v >> 32), lo = (unsigned)v;
    const int diff = (hi >> 1) & 1, flip = hi & 1;
    const int cw[2] = {(int)((hi >> 5) & 7), (int)((hi >> 2) & 7)};
    int c[2][3];
    if (diff) {
        const int base[3] = {(int)((hi >> 27) & 31), (int)((hi >> 19) & 31), (int)((hi >> 11) & 31)};
        const int dlt[3] = {(int)((hi >> 24) & 7), (int)((hi >> 16) & 7), (int)((hi >> 8) & 7)};
        for (int k = 0; k < 3; k++) {
            const int d = dlt[k] >= 4 ? dlt[k] - 8 : dlt[k];   // three-bit two's complement
            c[0][k] = x5((unsigned)base[k]);
            c[1][k] = x5((unsigned)((base[k] + d) & 31));      // past 0..31 Khronos says undefined; the five-bit sum wraps
        }
    } else {
        c[0][0] = x4((hi >> 28) & 15); c[1][0] = x4((hi >> 24) & 15);
        c[0][1] = x4((hi >> 20) & 15); c[1][1] = x4((hi >> 16) & 15);
        c[0][2] = x4((hi >> 12) & 15); c[1][2] = x4((hi >> 8) & 15);
    }
    for (int x = 0; x < 4; x++)
        for (int y = 0; y < 4; y++) {
            const int i = x * 4 + y;
            const int sub = flip ? (y >= 2) : (x >= 2);
            const int msb = (lo >> (16 + i)) & 1, lsb = (lo >> i) & 1;
            int m = kEtcModifier[cw[sub]][lsb];
            if (msb) m = -m;
            for (int k = 0; k < 3; k++) out[y][x][k] = (uint8_t)clamp255(c[sub][k] + m);
        }
}

// One 8x8 tile of ETC1 or ETC1A4 (four blocks, 8 or 16 bytes each; an ETC1A4 block is its 64 alpha bits and then the colors,
// alpha nibble of pixel (x, y) at bit 4 * (x * 4 + y)).
void etc_tile(bool alpha, const uint8_t* t, uint8_t* dst, uint32_t w, uint32_t tx, uint32_t ty) {
    const size_t bs = alpha ? 16 : 8;
    for (int sb = 0; sb < 4; sb++) {
        const uint8_t* b = t + sb * bs;
        const uint64_t a = alpha ? le64(b) : 0;
        uint8_t rgb[4][4][3];
        etc1_block(le64(b + (alpha ? 8 : 0)), rgb);
        const uint32_t ox = (sb & 1) * 4, oy = (sb >> 1) * 4;
        for (uint32_t y = 0; y < 4; y++)
            for (uint32_t x = 0; x < 4; x++) {
                uint8_t* d = dst + ((size_t)(ty * 8 + oy + y) * w + tx * 8 + ox + x) * 4;
                const unsigned al = alpha ? x4((unsigned)((a >> (4 * (x * 4 + y))) & 15)) : 255;
                put(d, rgb[y][x][0], rgb[y][x][1], rgb[y][x][2], al);
            }
    }
}

}  // namespace

const char* status_text(DecodeStatus s) {
    switch (s) {
    case DecodeStatus::Ok: return "ok";
    case DecodeStatus::BadFormat: return "not a texture format code";
    case DecodeStatus::BadDimensions: return "width and height must be multiples of 8, from 8 to 1024";
    case DecodeStatus::ShortData: return "fewer bytes than the texture needs";
    case DecodeStatus::ShortOutput: return "the output buffer is too small";
    case DecodeStatus::NullBuffer: return "a null buffer";
    }
    return "?";
}

bool format_from_code(int code, TexFormat* out) {
    if (code < 0 || code >= kTexFormatCount) return false;
    *out = (TexFormat)code;
    return true;
}
const char* format_name(TexFormat f) { return (int)f < kTexFormatCount ? kNames[(int)f] : "?"; }
int bits_per_texel(TexFormat f) { return (int)f < kTexFormatCount ? kBits[(int)f] : 0; }

static bool side_ok(uint32_t s) { return s >= kTileSide && s <= kMaxTextureSide && s % kTileSide == 0; }

size_t encoded_size(TexFormat f, uint32_t w, uint32_t h) {
    if ((int)f >= kTexFormatCount || !side_ok(w) || !side_ok(h)) return 0;
    return (size_t)w * h * (size_t)kBits[(int)f] / 8;
}

DecodeStatus decode(TexFormat f, const uint8_t* data, size_t size, uint32_t w, uint32_t h, uint8_t* out, size_t out_size) {
    if ((int)f >= kTexFormatCount) return DecodeStatus::BadFormat;
    if (!side_ok(w) || !side_ok(h)) return DecodeStatus::BadDimensions;
    if (!data || !out) return DecodeStatus::NullBuffer;
    if (size < encoded_size(f, w, h)) return DecodeStatus::ShortData;
    if (out_size < (size_t)w * h * 4) return DecodeStatus::ShortOutput;
    const size_t tile_bytes = (size_t)64 * kBits[(int)f] / 8;
    const bool etc = f == TexFormat::ETC1 || f == TexFormat::ETC1A4;
    for (uint32_t ty = 0; ty < h / 8; ty++)
        for (uint32_t tx = 0; tx < w / 8; tx++) {
            const uint8_t* t = data + ((size_t)ty * (w / 8) + tx) * tile_bytes;
            if (etc) {
                etc_tile(f == TexFormat::ETC1A4, t, out, w, tx, ty);
                continue;
            }
            for (uint32_t y = 0; y < 8; y++)
                for (uint32_t x = 0; x < 8; x++)
                    texel(f, t, morton(x, y), out + ((size_t)(ty * 8 + y) * w + tx * 8 + x) * 4);
        }
    return DecodeStatus::Ok;
}

DecodeStatus decode_code(int code, const uint8_t* data, size_t size, uint32_t w, uint32_t h, uint8_t* out, size_t out_size) {
    TexFormat f;
    if (!format_from_code(code, &f)) return DecodeStatus::BadFormat;
    return decode(f, data, size, w, h, out, out_size);
}

}  // namespace albw_gfx
