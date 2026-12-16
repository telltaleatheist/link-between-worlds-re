# Texture decoding

`src/platform/gfx/texture/texture.*` turns a texture as the 3DS stores it into RGBA8 pixels: every PICA200 format, with the
8x8 tiling undone. It is a pure function (no GPU code, no game wiring), so whichever way the renderer is cut, every texture
is decoded the same way.

    decode(TexFormat::ETC1A4, data, size, width, height, out_rgba8, out_size);   // DecodeStatus::Ok, or why not

The output is R, G, B, A bytes, **row 0 = the top of the picture, as stored** (the first row of tiles in memory is the top;
see "Orientation" for what that rests on). A renderer that wants OpenGL's bottom row first flips on upload.

## Sources

| tag | what | used for |
|---|---|---|
| **albw-native** | `native/render/texdecode.c` and `texdecode.h` in spacestate1/albw-native (GPL-2.0-or-later), read as the base and written out again here, credited in `THIRD-PARTY.md` | the layout, every channel order, the ETC1 block rules |
| **Khronos** | the OES_compressed_ETC1_RGB8_texture extension text (registry.khronos.org) | the ETC1 block's bits, the modifier table, the sub-block shapes, clamping |
| **Azahar** | `texture_decode.cpp`, `etc1.cpp`, `color.h`, `utils.h` (GPL-2.0-or-later), **a cross-check only**: read, none of it copied | a second opinion on every rule |
| **3dbrew** | not reachable from here (it refuses automated reads) | nothing; the hardware size limit below is marked accordingly |

## The layout (all formats)

- The image is cut into **8x8 tiles**, stored left to right, then the next row of tiles. A tile is `64 * bits / 8` bytes.
- Inside a tile the texels are in **Morton (Z) order**: the offset's bits, lowest first, are x0 y0 x1 y1 x2 y2 of the
  in-tile x and y (y counted from the top). So (1,0) is 1, (0,1) is 2, (2,0) is 4, (0,2) is 8, (4,0) is 16, (0,4) is 32 and
  (7,7) is 63. (albw-native and Azahar's lookup tables agree; a test where every texel is different checks twelve of them
  and that all 64 positions are distinct.)
- Multi-byte values are **little-endian**. Nothing here depends on the machine's byte order.
- A level is exactly `width * height * bits / 8` bytes. Bytes after it (a smaller level) are not read.

## The formats

| code | name | bits | stored as | expansion to RGBA8 |
|---|---|---|---|---|
| 0 | RGBA8 | 32 | bytes A, B, G, R | as is |
| 1 | RGB8 | 24 | bytes B, G, R | alpha 255 |
| 2 | RGB5A1 | 16 | R5 G5 B5 A1, bits 15..0 | each 5 bits `(v << 3) \| (v >> 2)`; alpha 1 bit to 0 or 255 |
| 3 | RGB565 | 16 | R5 G6 B5 | 5 bits as above, 6 bits `(v << 2) \| (v >> 4)`; alpha 255 |
| 4 | RGBA4 | 16 | R4 G4 B4 A4 | each nibble `v * 17` (the nibble twice) |
| 5 | LA8 | 16 | bytes A, L | R = G = B = L |
| 6 | HILO8 | 16 | bytes G, R | B 0, alpha 255 |
| 7 | L8 | 8 | L | R = G = B = L, alpha 255 |
| 8 | A8 | 8 | A | R = G = B = 0 |
| 9 | LA4 | 8 | L in the high nibble, A in the low | each nibble `v * 17`, R = G = B = L |
| 10 | L4 | 4 | two texels a byte, the **even** texel in the **low** nibble | `v * 17`, alpha 255 |
| 11 | A4 | 4 | the same | R = G = B = 0, alpha `v * 17` |
| 12 | ETC1 | 4 | four 8-byte blocks a tile | below |
| 13 | ETC1A4 | 8 | four 16-byte blocks a tile | below |

The register's codes are the PICA200's; the SDK's own names differ (I8 for L8, IA8 for LA8, RG8 for HILO8 in Azahar).

### ETC1 and ETC1A4

A tile holds four 4x4 blocks: top-left, top-right, bottom-left, bottom-right. A block is 64 bits **little-endian**, so
Khronos's first byte (q0, the most significant) is the last byte in memory. In the 64-bit value:

- bit 33 = differential, bit 32 = flip; bits 39..37 the first table codeword, 36..34 the second;
- individual mode: R1 R2 G1 G2 B1 B2 are four bits each from bit 63 down; each is widened by repeating the nibble;
- differential mode: five-bit R1, G1, B1 at bits 63, 55 and 47 with a three-bit two's-complement delta under each; the second
  base is `base + delta`, then both are widened `(v << 3) | (v >> 2)`;
- bits 31..16 are the pixels' sign bits and bits 15..0 their size bits; **pixel (x, y) is bit x * 4 + y** (a column at a time);
  (msb, lsb) 00 adds the table's small value, 01 the large, 10 subtracts the small, 11 the large;
- the table is `{2,8} {5,17} {9,29} {13,42} {18,60} {24,80} {33,106} {47,183}`; the first sub-block uses the first codeword;
  flip 0 splits the block into the left two columns and the right two, flip 1 into the top two rows and the bottom two;
- the modifier is added to all three channels and each is clamped to 0..255.

ETC1A4 puts 64 alpha bits in front of each block's color bytes: pixel (x, y)'s nibble is at bit `4 * (x * 4 + y)`, widened
`v * 17`. ETC1 alpha is 255.

## Refused input

`decode` refuses, and writes nothing, for: a format code that is not 0 to 13; a width or height that is 0, not a multiple of
8, or over **1024**; a null buffer; fewer input bytes than the level needs; an output buffer under `width * height * 4`.
Nothing is ever read past `size` or written past `out_size`; a test runs the largest size with buffers of exactly that
length, and the whole test program was also run once under the address and undefined-behavior sanitizers. The 1024 limit is
the hardware's texture size limit as I know it; I could not read 3dbrew from here and did not read Azahar's register
definition, so **the limit itself is not checked**. A larger side would not be wrong to decode, only unusual.

## Orientation

The first row of tiles in memory is the **top** of the picture, and in-tile y counts from the top. This is albw-native's
statement (`texdecode.c`); it flips to put the top row last for OpenGL. Azahar's decoder returns texels in memory order and
flips elsewhere (not read), so it agrees only in the order within a tile. **Not checked against a real picture**: I did not
render a game texture to look at it, because the task says to save no pixels. The first piece of renderer code that shows a
texture will settle it; if the picture is upside down, flip in one place, the caller.

## Where the sources disagree

| | albw-native | Azahar | Khronos | followed |
|---|---|---|---|---|
| output row order | bottom row first (OpenGL) | memory order | not applicable | memory order (top first): a flip belongs to the caller that knows its API |
| differential sum past 0..31 | wraps in five bits | adds in an 8-bit value with no wrap before widening, so the results differ (for example a sum of 34 widens to 24 there and 16 here) | "undefined for all pixels in the 4x4 block" | wraps (albw-native), a plausible five-bit adder; hardware unknown |
| blue delta of the second base | uses dB | uses dB | the formula says dG, its bit table and example say dB | dB, the table's |
| byte order of a block | little-endian u64 | little-endian u64 | big-endian bytes q0..q7 | little-endian (the 3DS stores it reversed) |
| the alpha-off option | none | `disable_alpha` shows luminance and alpha as red and green | none | not ours: a renderer's choice |

Agreed by all that read it: the Morton bits, the channel orders above, `x * 17` and the bit-repeat widenings, the nibble order
in L4 and A4, the ETC1 sub-block order in a tile, the pixel bit `x * 4 + y`, and the alpha nibble position.

## Not settled without hardware

- the differential overflow case (above) and the real hardware's clamping when a modifier takes a channel out of range (the
  Khronos clamp is used);
- whether any real texture has a differential block that overflows (none was looked for);
- the texture size limit (above) and whether the hardware rounds a non-multiple-of-8 level (the game's own files are
  expected to be multiples of 8; a real file that is not would be refused, and would show up as a refusal in the first
  loader).

## The local check against the dump

`texture_tests local_dump` with `ALBW_DUMP` set (read-only; prints counts only; saves nothing). It reads every `.bflim` in
the reference dump through the RomFS reader and takes the format byte and size from the file's footer (the `FLIM` header
and its `imag` section at the end). The footer's format code is a different numbering from the PICA's (the test has a small
map). On 2026-12-16: **30 BFLIM files**; 27 are **ETC1A4** (3 of 256 x 32, 18 of 256 x 64 and 6 of 512 x 64), and in all 27
the file's size minus the 0x28-byte footer is exactly the size this module computes for that format and size, and the data
decodes. The other 3 (each 128 x 32, 2,088 bytes) carry the footer format byte 19, which the map does not know: their size is
that of a 4-bit format, and they were not decoded. No BCH was read. No pixel was kept or looked at.
