// The 3DS's texture formats decoded to RGBA8, with the PICA200's tiled layout undone. No GPU code, no game wiring: a pure
// function from the stored bytes to pixels, so every renderer design starts from the same decoded image. docs/texture.md has
// the rules, their sources and where the sources disagree.
//
// Layout (the same for every format): the image is cut into 8x8 tiles, stored left to right and then the next row of tiles,
// the first row in memory being the TOP of the picture; inside a tile the texels are in Morton (Z) order, bits x0 y0 x1 y1
// x2 y2 of the in-tile coordinates, y counted from the top. ETC1 and ETC1A4 hold four 4x4 blocks in a tile (top-left,
// top-right, bottom-left, bottom-right). Multi-byte values are little-endian. The output is row 0 = top, as stored; an upload
// that wants the bottom row first (OpenGL's t = 0) flips it.
#pragma once
#include <cstddef>
#include <cstdint>

namespace albw_gfx {

// The PICA200's texture format codes (texture-unit format register), with the SDK's names in brackets.
enum class TexFormat : uint8_t {
    RGBA8 = 0, RGB8 = 1, RGB5A1 = 2, RGB565 = 3, RGBA4 = 4, LA8 = 5, HILO8 = 6, L8 = 7, A8 = 8, LA4 = 9, L4 = 10, A4 = 11,
    ETC1 = 12, ETC1A4 = 13,
};
constexpr int kTexFormatCount = 14;

// The most a side may be (the hardware's limit, 3dbrew: not checked here; docs/texture.md) and the tile size.
constexpr uint32_t kMaxTextureSide = 1024;
constexpr uint32_t kTileSide = 8;

enum class DecodeStatus {
    Ok,
    BadFormat,       // a format code that is not one of the fourteen
    BadDimensions,   // a side that is 0, not a multiple of 8, or past kMaxTextureSide
    ShortData,       // fewer stored bytes than the dimensions need
    ShortOutput,     // an output buffer smaller than width x height x 4
    NullBuffer,      // a null input or output pointer
};
const char* status_text(DecodeStatus s);

// The format for a register code, or false when the code is not a format.
bool format_from_code(int code, TexFormat* out);
const char* format_name(TexFormat f);
// Bits per texel as stored: 32, 24, 16, 16, 16, 16, 16, 8, 8, 8, 4, 4, 4, 8 (ETC1 is 4, ETC1A4 is 8).
int bits_per_texel(TexFormat f);
// Bytes of one level of width x height (both multiples of 8, within the limit), or 0 when the dimensions are not valid.
size_t encoded_size(TexFormat f, uint32_t width, uint32_t height);

// Decodes one level into `out` (width x height x 4 bytes, R G B A, row 0 = top). Never reads past `size` bytes of `data` or
// writes past `out_size` bytes of `out`; extra bytes after the level (a mip chain) are ignored. Anything wrong gives a status
// and writes nothing.
DecodeStatus decode(TexFormat f, const uint8_t* data, size_t size, uint32_t width, uint32_t height, uint8_t* out, size_t out_size);
// The same from a raw format code.
DecodeStatus decode_code(int code, const uint8_t* data, size_t size, uint32_t width, uint32_t height, uint8_t* out, size_t out_size);

}  // namespace albw_gfx
