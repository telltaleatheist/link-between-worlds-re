// Tests of src/platform/gfx/texture. Every texture here is built by hand from the format's published layout and every expected
// pixel is worked out on paper (the arithmetic is in the comments); nothing is printed by the code under test and copied back.
// No game bytes. `texture_tests local_dump` is the one local check against a real dump named by ALBW_DUMP: it reads a few BFLIM
// files through the RomFS reader and prints formats and dimensions only; it saves nothing and is not a registered test.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "../../src/platform/fs/romfs.h"
#include "../../src/platform/gfx/texture/texture.h"
#include "../native/quiet_faults.h"

using namespace albw_gfx;
typedef std::vector<uint8_t> Bytes;

static int g_checks = 0, g_failed = 0;
#define CHECK(cond, what)                                                          \
    do {                                                                           \
        g_checks++;                                                                \
        if (!(cond)) {                                                             \
            g_failed++;                                                            \
            printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, what);                \
        }                                                                          \
    } while (0)

struct Px { unsigned r, g, b, a; };

// Decodes into an exactly sized output; returns the status.
static DecodeStatus run(TexFormat f, const Bytes& data, uint32_t w, uint32_t h, Bytes* out) {
    out->assign((size_t)w * h * 4, 0xCD);
    return decode(f, data.data(), data.size(), w, h, out->data(), out->size());
}
static bool is(const Bytes& img, uint32_t w, uint32_t x, uint32_t y, Px p) {
    const uint8_t* d = &img[((size_t)y * w + x) * 4];
    return d[0] == p.r && d[1] == p.g && d[2] == p.b && d[3] == p.a;
}
// A texture of `size` zero bytes with `put` applied, decoded as 8x8.
static Bytes decode8(TexFormat f, const Bytes& data) {
    Bytes out;
    CHECK(run(f, data, 8, 8, &out) == DecodeStatus::Ok, "an 8x8 texture decodes");
    return out;
}

// ------------------------------------------------------------------------------------------------------------ tests

static void test_formats_and_sizes() {
    struct S { TexFormat f; const char* name; int bits; size_t size8; };
    const S t[] = {
        {TexFormat::RGBA8, "RGBA8", 32, 256}, {TexFormat::RGB8, "RGB8", 24, 192}, {TexFormat::RGB5A1, "RGB5A1", 16, 128},
        {TexFormat::RGB565, "RGB565", 16, 128}, {TexFormat::RGBA4, "RGBA4", 16, 128}, {TexFormat::LA8, "LA8", 16, 128},
        {TexFormat::HILO8, "HILO8", 16, 128}, {TexFormat::L8, "L8", 8, 64}, {TexFormat::A8, "A8", 8, 64},
        {TexFormat::LA4, "LA4", 8, 64}, {TexFormat::L4, "L4", 4, 32}, {TexFormat::A4, "A4", 4, 32},
        {TexFormat::ETC1, "ETC1", 4, 32}, {TexFormat::ETC1A4, "ETC1A4", 8, 64},
    };
    for (const S& s : t) {
        CHECK(bits_per_texel(s.f) == s.bits, "bits per texel");
        CHECK(encoded_size(s.f, 8, 8) == s.size8, "an 8x8 level's size");
        CHECK(encoded_size(s.f, 16, 8) == 2 * s.size8 && encoded_size(s.f, 8, 24) == 3 * s.size8, "size scales with the tile count");
        CHECK(!strcmp(format_name(s.f), s.name), "the name");
        TexFormat back;
        CHECK(format_from_code((int)s.f, &back) && back == s.f, "the register code maps to the format");
    }
    CHECK((int)TexFormat::RGBA8 == 0 && (int)TexFormat::LA8 == 5 && (int)TexFormat::HILO8 == 6 && (int)TexFormat::L4 == 10 && (int)TexFormat::ETC1A4 == 13, "the codes are the PICA200's (0 RGBA8, 5 LA8, 6 HILO8, 10 L4, 13 ETC1A4)");
    TexFormat x;
    CHECK(!format_from_code(14, &x) && !format_from_code(-1, &x) && !format_from_code(255, &x), "codes past 13 are not formats");
    CHECK(encoded_size(TexFormat::RGBA8, 1024, 1024) == 4u * 1024 * 1024, "the largest level");
    CHECK(encoded_size(TexFormat::RGBA8, 0, 8) == 0 && encoded_size(TexFormat::RGBA8, 12, 8) == 0 && encoded_size(TexFormat::RGBA8, 1032, 8) == 0 &&
          encoded_size(TexFormat::RGBA8, 8, 1032) == 0 && encoded_size(TexFormat::RGBA8, 4, 8) == 0, "dimensions that are not valid have no size");
}

// The texel at in-tile (x, y) is at Morton index x0 y0 x1 y1 x2 y2 (x0 the lowest bit).
static void test_morton_order() {
    Bytes d(256);
    for (int i = 0; i < 64; i++) { d[i * 4] = 255; d[i * 4 + 1] = (uint8_t)(100 + i); d[i * 4 + 2] = (uint8_t)(200 - i); d[i * 4 + 3] = (uint8_t)i; }   // A, B, G, R = 255, 200-i... see below
    // RGBA8 is stored A, B, G, R: byte 0 is A (255), byte 1 is B (100 + i), byte 2 is G (200 - i), byte 3 is R (i).
    Bytes o = decode8(TexFormat::RGBA8, d);
    struct C { uint32_t x, y; unsigned idx; };
    // (1,0) = x0 = 1; (0,1) = y0 = 2; (1,1) = 3; (2,0) = x1 = 4; (0,2) = y1 = 8; (4,0) = x2 = 16; (0,4) = y2 = 32; (7,7) = 63;
    // (3,5): x0 + x1 = 1 + 4, y0 + y2 = 2 + 32, so 39; (5,2): x0 + x2 = 1 + 16, y1 = 8, so 25; (6,3): x1 + x2 = 4 + 16, y0 + y1 = 2 + 8, so 30.
    const C cs[] = {{0, 0, 0}, {1, 0, 1}, {0, 1, 2}, {1, 1, 3}, {2, 0, 4}, {0, 2, 8}, {4, 0, 16}, {0, 4, 32}, {7, 7, 63}, {3, 5, 39}, {5, 2, 25}, {6, 3, 30}};
    for (const C& c : cs) CHECK(is(o, 8, c.x, c.y, {c.idx, 200 - c.idx, 100 + c.idx, 255}), "a texel is where the Morton order puts it, with its own R, G, B and A");
    bool seen[64] = {false};
    int distinct = 0;
    for (uint32_t y = 0; y < 8; y++)
        for (uint32_t x = 0; x < 8; x++) {
            unsigned r = o[((size_t)y * 8 + x) * 4];
            if (r < 64 && !seen[r]) { seen[r] = true; distinct++; }
        }
    CHECK(distinct == 64, "all 64 texels land on 64 different positions");
}

// Tiles go left to right, then the next row of tiles; the first row of tiles is the top.
static void test_tile_order() {
    Bytes d(4 * 256, 0);
    for (int k = 0; k < 4; k++) d[(size_t)k * 256 + 3] = (uint8_t)(10 + k);   // texel 0 of tile k: R = 10 + k
    Bytes o;
    CHECK(run(TexFormat::RGBA8, d, 16, 16, &o) == DecodeStatus::Ok, "a 16x16 texture decodes");
    CHECK(is(o, 16, 0, 0, {10, 0, 0, 0}) && is(o, 16, 8, 0, {11, 0, 0, 0}) && is(o, 16, 0, 8, {12, 0, 0, 0}) && is(o, 16, 8, 8, {13, 0, 0, 0}),
          "tile 1 is to the right of tile 0, tile 2 is below it");
    Bytes d2(2 * 256, 0);
    d2[3] = 50; d2[256 + 3] = 60;
    CHECK(run(TexFormat::RGBA8, d2, 8, 16, &o) == DecodeStatus::Ok && is(o, 8, 0, 0, {50, 0, 0, 0}) && is(o, 8, 0, 8, {60, 0, 0, 0}),
          "an 8 wide, 16 high texture has its second tile below the first");
    Bytes d3(2 * 256, 0);
    d3[3] = 70; d3[256 + 3] = 80;
    CHECK(run(TexFormat::RGBA8, d3, 16, 8, &o) == DecodeStatus::Ok && is(o, 16, 0, 0, {70, 0, 0, 0}) && is(o, 16, 8, 0, {80, 0, 0, 0}),
          "a 16 wide, 8 high texture has its second tile to the right");
}

static void test_uncompressed_formats() {
    Bytes d, o;
    // RGBA8: stored A, B, G, R. Texel 0 bytes 11 22 33 44 are A = 0x11, B = 0x22, G = 0x33, R = 0x44.
    d.assign(256, 0); d[0] = 0x11; d[1] = 0x22; d[2] = 0x33; d[3] = 0x44;
    o = decode8(TexFormat::RGBA8, d);
    CHECK(is(o, 8, 0, 0, {0x44, 0x33, 0x22, 0x11}), "RGBA8 is stored A B G R");
    // RGB8: stored B, G, R, no alpha (255). 01 02 03 is B = 1, G = 2, R = 3.
    d.assign(192, 0); d[0] = 1; d[1] = 2; d[2] = 3;
    o = decode8(TexFormat::RGB8, d);
    CHECK(is(o, 8, 0, 0, {3, 2, 1, 255}) && is(o, 8, 1, 0, {0, 0, 0, 255}), "RGB8 is stored B G R, alpha 255");
    // RGB5A1: 16 bits R5 G5 B5 A1, little-endian. 0xF801 = 11111 00000 00000 1: R 31 -> 255, A 1 -> 255.
    // 0x07C0 = 00000 11111 00000 0: G 31 -> 255, A 0. 0x0842 = 00001 00001 00001 0: each 1 -> (1 << 3) | (1 >> 2) = 8, A 0.
    // 0x0001 = all color 0, alpha bit 1 -> (0,0,0,255). 0x8000 = R 10000 = 16 -> (16 << 3) | (16 >> 2) = 132, alpha bit 0.
    d.assign(128, 0); d[0] = 0x01; d[1] = 0xF8; d[2] = 0xC0; d[3] = 0x07; d[4] = 0x42; d[5] = 0x08; d[6] = 0x01; d[7] = 0x00; d[8] = 0x00; d[9] = 0x80;
    o = decode8(TexFormat::RGB5A1, d);
    CHECK(is(o, 8, 1, 1, {0, 0, 0, 255}) && is(o, 8, 2, 0, {132, 0, 0, 0}), "RGB5A1: the alpha is bit 0, not bit 15 (0x0001 and 0x8000)");
    CHECK(is(o, 8, 0, 0, {255, 0, 0, 255}) && is(o, 8, 1, 0, {0, 255, 0, 0}) && is(o, 8, 0, 1, {8, 8, 8, 0}), "RGB5A1: 0xF801, 0x07C0 and 0x0842 (Morton index 2 is (0,1))");
    // RGB565: R5 G6 B5. 0xF81F = 11111 000000 11111: R 255, G 0, B 255. 0x07E0: G = 63 -> (63 << 2) | (63 >> 4) = 255.
    // 0x0821 = 00001 000001 00001: R 8, G (1 << 2) | 0 = 4, B 8.
    d.assign(128, 0); d[0] = 0x1F; d[1] = 0xF8; d[2] = 0xE0; d[3] = 0x07; d[4] = 0x21; d[5] = 0x08;
    o = decode8(TexFormat::RGB565, d);
    CHECK(is(o, 8, 0, 0, {255, 0, 255, 255}) && is(o, 8, 1, 0, {0, 255, 0, 255}) && is(o, 8, 0, 1, {8, 4, 8, 255}), "RGB565 with alpha 255");
    // RGBA4: R4 G4 B4 A4. 0x1234: R 1 -> 17, G 2 -> 34, B 3 -> 51, A 4 -> 68.
    d.assign(128, 0); d[0] = 0x34; d[1] = 0x12;
    o = decode8(TexFormat::RGBA4, d);
    CHECK(is(o, 8, 0, 0, {17, 34, 51, 68}), "RGBA4 widens each nibble by repeating it");
    // LA8: stored A then L. 80 40 is A = 0x80, L = 0x40.
    d.assign(128, 0); d[0] = 0x80; d[1] = 0x40;
    o = decode8(TexFormat::LA8, d);
    CHECK(is(o, 8, 0, 0, {0x40, 0x40, 0x40, 0x80}), "LA8 is stored alpha, luminance; luminance fills R G B");
    // HILO8: two bytes, the second is R, the first G; B 0, alpha 255.
    d.assign(128, 0); d[0] = 0x10; d[1] = 0x20;
    o = decode8(TexFormat::HILO8, d);
    CHECK(is(o, 8, 0, 0, {0x20, 0x10, 0, 255}), "HILO8: second byte R, first byte G, B 0, alpha 255");
    // L8 and A8
    d.assign(64, 0); d[0] = 0x7F;
    o = decode8(TexFormat::L8, d);
    CHECK(is(o, 8, 0, 0, {0x7F, 0x7F, 0x7F, 255}) && is(o, 8, 1, 0, {0, 0, 0, 255}), "L8: luminance in R G B, alpha 255");
    o = decode8(TexFormat::A8, d);
    CHECK(is(o, 8, 0, 0, {0, 0, 0, 0x7F}) && is(o, 8, 1, 0, {0, 0, 0, 0}), "A8: R G B 0, the byte is the alpha");
    // LA4: one byte, luminance in the high nibble, alpha in the low. 0xA5: L = 0xA -> 170, A = 5 -> 85.
    d.assign(64, 0); d[0] = 0xA5;
    o = decode8(TexFormat::LA4, d);
    CHECK(is(o, 8, 0, 0, {170, 170, 170, 85}), "LA4: luminance high nibble, alpha low nibble");
    // L4 and A4: two texels a byte, the first (even Morton index) in the LOW nibble. 0xB3: texel 0 = 3 -> 51, texel 1 = 0xB -> 187.
    d.assign(32, 0); d[0] = 0xB3;
    o = decode8(TexFormat::L4, d);
    CHECK(is(o, 8, 0, 0, {51, 51, 51, 255}) && is(o, 8, 1, 0, {187, 187, 187, 255}) && is(o, 8, 0, 1, {0, 0, 0, 255}), "L4: the low nibble is the even texel");
    o = decode8(TexFormat::A4, d);
    CHECK(is(o, 8, 0, 0, {0, 0, 0, 51}) && is(o, 8, 1, 0, {0, 0, 0, 187}), "A4: the low nibble is the even texel, R G B 0");
    // The second byte holds texels 2 and 3, at (0,1) and (1,1).
    d[1] = 0x1F;
    o = decode8(TexFormat::L4, d);
    CHECK(is(o, 8, 0, 1, {255, 255, 255, 255}) && is(o, 8, 1, 1, {17, 17, 17, 255}), "L4: byte 1 holds Morton texels 2 and 3");
}

// A 64-bit ETC1 block as eight little-endian bytes.
static void put64(Bytes& b, size_t at, uint64_t v) { for (int i = 0; i < 8; i++) b[at + i] = (uint8_t)(v >> (8 * i)); }
// Khronos's fields at their bit positions (bit 63 is the top of q0).
static uint64_t individual(unsigned r1, unsigned r2, unsigned g1, unsigned g2, unsigned b1, unsigned b2, unsigned t1, unsigned t2, unsigned flip,
                           uint32_t msb, uint32_t lsb) {
    return ((uint64_t)r1 << 60) | ((uint64_t)r2 << 56) | ((uint64_t)g1 << 52) | ((uint64_t)g2 << 48) | ((uint64_t)b1 << 44) | ((uint64_t)b2 << 40) |
           ((uint64_t)t1 << 37) | ((uint64_t)t2 << 34) | ((uint64_t)flip << 32) | ((uint64_t)msb << 16) | lsb;
}
static uint64_t differential(unsigned r, unsigned dr, unsigned g, unsigned dg, unsigned b, unsigned db, unsigned t1, unsigned t2, unsigned flip,
                             uint32_t msb, uint32_t lsb) {
    return ((uint64_t)r << 59) | ((uint64_t)dr << 56) | ((uint64_t)g << 51) | ((uint64_t)dg << 48) | ((uint64_t)b << 43) | ((uint64_t)db << 40) |
           ((uint64_t)t1 << 37) | ((uint64_t)t2 << 34) | (1ull << 33) | ((uint64_t)flip << 32) | ((uint64_t)msb << 16) | lsb;
}
static Bytes etc_tile4(uint64_t b0, uint64_t b1, uint64_t b2, uint64_t b3) {
    Bytes d(32);
    put64(d, 0, b0); put64(d, 8, b1); put64(d, 16, b2); put64(d, 24, b3);
    return d;
}
static uint32_t bit(int x, int y) { return 1u << (x * 4 + y); }   // pixel (x, y) is bit x * 4 + y

static void test_etc1_individual_and_flip() {
    // R1 1 -> 17, R2 2 -> 34, G1 3 -> 51, G2 4 -> 68, B1 5 -> 85, B2 6 -> 102 (a four-bit value twice). Tables: 0 (2, 8) for the first
    // sub-block, 7 (47, 183) for the second. Index bits (msb, lsb): 00 = +a, 01 = +b, 10 = -a, 11 = -b.
    const uint32_t msb = bit(0, 1) | bit(3, 3), lsb = bit(2, 0) | bit(3, 3);
    // flip 0: the first sub-block is the left two columns.
    Bytes o = decode8(TexFormat::ETC1, etc_tile4(individual(1, 2, 3, 4, 5, 6, 0, 7, 0, msb, lsb), 0, 0, 0));
    CHECK(is(o, 8, 0, 0, {19, 53, 87, 255}) && is(o, 8, 1, 3, {19, 53, 87, 255}), "individual: the left two columns are 17+2, 51+2, 85+2");
    CHECK(is(o, 8, 3, 0, {81, 115, 149, 255}) && is(o, 8, 2, 3, {81, 115, 149, 255}), "individual: the right two columns are 34+47, 68+47, 102+47");
    CHECK(is(o, 8, 0, 1, {15, 49, 83, 255}), "msb 1, lsb 0 subtracts the small value: 17-2, 51-2, 85-2");
    CHECK(is(o, 8, 2, 0, {217, 251, 255, 255}), "lsb 1, msb 0 adds the large value, clamped at 255: 34+183, 68+183, 102+183 -> 217, 251, 255");
    CHECK(is(o, 8, 3, 3, {0, 0, 0, 255}), "msb 1, lsb 1 subtracts the large value, clamped at 0");
    // flip 1: the first sub-block is the top two rows. (2,0) is in it with table 0: lsb 1 -> +8.
    o = decode8(TexFormat::ETC1, etc_tile4(individual(1, 2, 3, 4, 5, 6, 0, 7, 1, msb, lsb), 0, 0, 0));
    CHECK(is(o, 8, 3, 0, {19, 53, 87, 255}) && is(o, 8, 0, 1, {15, 49, 83, 255}), "flip: the top two rows are the first sub-block (+2, -2)");
    CHECK(is(o, 8, 2, 0, {25, 59, 93, 255}), "flip: (2,0) is in the first sub-block, lsb 1 adds 8: 17+8, 51+8, 85+8");
    CHECK(is(o, 8, 0, 2, {81, 115, 149, 255}) && is(o, 8, 3, 3, {0, 0, 0, 255}), "flip: the bottom two rows are the second sub-block");
}

static void test_etc1_differential() {
    // R 10 -> (10 << 3) | (10 >> 2) = 82, G 20 -> 160 | 5 = 165, B 30 -> 240 | 7 = 247. dR +3 -> 13 -> 104 | 3 = 107; dG 110 = -2 -> 18 -> 144 | 4 = 148;
    // dB 100 = -4 -> 26 -> 208 | 6 = 214. Table 1 (5, 17) for the first sub-block, 2 (9, 29) for the second.
    const uint32_t msb = bit(3, 0), lsb = bit(0, 0) | bit(3, 0);
    Bytes o = decode8(TexFormat::ETC1, etc_tile4(differential(10, 3, 20, 6, 30, 4, 1, 2, 0, msb, lsb), 0, 0, 0));
    CHECK(is(o, 8, 1, 1, {87, 170, 252, 255}), "differential: first sub-block 82+5, 165+5, 247+5");
    CHECK(is(o, 8, 2, 1, {116, 157, 223, 255}), "differential: second sub-block 107+9, 148+9, 214+9");
    CHECK(is(o, 8, 0, 0, {99, 182, 255, 255}), "differential: lsb 1 adds 17, 247+17 clamps to 255");
    CHECK(is(o, 8, 3, 0, {78, 119, 185, 255}), "differential: msb 1, lsb 1 subtracts 29 from 107, 148, 214");
    // Past 0..31 the sum is undefined in Khronos's text; here it wraps in five bits. R 31 + 3 = 34 -> 2 -> 16; with +2 that is 18 (the first
    // sub-block is R 31 -> 255, +2 clamped to 255). R 2 - 4 = -2 -> 30 -> (30 << 3) | (30 >> 2) = 247, plus 2 is 249; the first sub-block is
    // R 2 -> 16, plus 2 is 18. G and B are 0 plus the modifier 2.
    Bytes o2 = decode8(TexFormat::ETC1, etc_tile4(differential(31, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0), differential(2, 4, 0, 0, 0, 0, 0, 0, 0, 0, 0), 0, 0));
    CHECK(is(o2, 8, 0, 0, {255, 2, 2, 255}) && is(o2, 8, 2, 0, {18, 2, 2, 255}), "a sum past 31 wraps: 31 + 3 -> 2 -> 16, plus 2");
    CHECK(is(o2, 8, 4, 0, {18, 2, 2, 255}) && is(o2, 8, 6, 0, {249, 2, 2, 255}), "a sum below 0 wraps: 2 - 4 -> 30 -> 247, plus 2");
}

static void test_etc1_blocks_and_alpha() {
    // Four gray blocks, R1 = R2 = G = B = k (k = 1..4), table 0, every index 00 (+2): gray 17k + 2 = 19, 36, 53, 70.
    auto gray = [](unsigned k) { return individual(k, k, k, k, k, k, 0, 0, 0, 0, 0); };
    Bytes o = decode8(TexFormat::ETC1, etc_tile4(gray(1), gray(2), gray(3), gray(4)));
    CHECK(is(o, 8, 0, 0, {19, 19, 19, 255}) && is(o, 8, 3, 3, {19, 19, 19, 255}), "block 0 is the top-left 4x4");
    CHECK(is(o, 8, 4, 0, {36, 36, 36, 255}) && is(o, 8, 7, 3, {36, 36, 36, 255}), "block 1 is the top-right");
    CHECK(is(o, 8, 0, 4, {53, 53, 53, 255}) && is(o, 8, 3, 7, {53, 53, 53, 255}), "block 2 is the bottom-left");
    CHECK(is(o, 8, 4, 4, {70, 70, 70, 255}) && is(o, 8, 7, 7, {70, 70, 70, 255}), "block 3 is the bottom-right");
    // ETC1A4: each block is 8 bytes of alpha (a nibble a pixel, pixel (x, y) at bit 4 * (x * 4 + y)) and then the 8 color bytes.
    Bytes d(64, 0);
    const uint64_t a0 = (0x9ull << (4 * (1 * 4 + 2))) | (0xFull << (4 * (3 * 4 + 3)));   // (1,2) = 9 -> 153, (3,3) = F -> 255
    put64(d, 0, a0); put64(d, 8, gray(1));
    put64(d, 16, 0x5555555555555555ull); put64(d, 24, gray(2));
    put64(d, 32, 0); put64(d, 40, gray(3));
    put64(d, 48, 0xFFFFFFFFFFFFFFFFull); put64(d, 56, gray(4));
    o = decode8(TexFormat::ETC1A4, d);
    CHECK(is(o, 8, 1, 2, {19, 19, 19, 153}) && is(o, 8, 3, 3, {19, 19, 19, 255}) && is(o, 8, 0, 0, {19, 19, 19, 0}), "ETC1A4: the alpha nibble of pixel (x, y) is at 4 * (x * 4 + y), column by column");
    CHECK(is(o, 8, 2, 1, {19, 19, 19, 0}) && is(o, 8, 1, 3, {19, 19, 19, 0}), "ETC1A4: no other pixel of block 0 has alpha");
    CHECK(is(o, 8, 4, 0, {36, 36, 36, 85}) && is(o, 8, 7, 3, {36, 36, 36, 85}), "ETC1A4: alpha 5 is 85, and the color follows the alpha in the block");
    CHECK(is(o, 8, 0, 4, {53, 53, 53, 0}) && is(o, 8, 7, 7, {70, 70, 70, 255}), "ETC1A4: blocks 2 and 3 in the bottom row");
}

// Every table codeword: gray 8 -> 8 * 17 = 136 in every channel; pixel (0,0) lsb -> +b, (1,0) +a, (0,1) msb+lsb -> -b, (1,1) msb -> -a.
static void test_etc1_tables() {
    const int a[8] = {2, 5, 9, 13, 18, 24, 33, 47}, b[8] = {8, 17, 29, 42, 60, 80, 106, 183};
    const uint32_t msb = bit(0, 1) | bit(1, 1), lsb = bit(0, 0) | bit(0, 1);
    Bytes d(64, 0), o;
    for (int t = 0; t < 8; t++) put64(d, (size_t)t * 8, individual(8, 8, 8, 8, 8, 8, t, t, 0, msb, lsb));
    // blocks 0..3 are the first tile, 4..7 the second (to the right in a 16 x 8 texture)
    CHECK(run(TexFormat::ETC1, d, 16, 8, &o) == DecodeStatus::Ok, "a 16x8 ETC1 texture decodes");
    for (int t = 0; t < 8; t++) {
        uint32_t bx = (t >> 2) * 8 + (t & 1) * 4, by = ((t >> 1) & 1) * 4;
        int p = 136 + b[t], pa = 136 + a[t], n = 136 - b[t], na = 136 - a[t];
        p = p > 255 ? 255 : p; n = n < 0 ? 0 : n;
        CHECK(is(o, 16, bx, by, {(unsigned)p, (unsigned)p, (unsigned)p, 255}) && is(o, 16, bx + 1, by, {(unsigned)pa, (unsigned)pa, (unsigned)pa, 255}) &&
              is(o, 16, bx, by + 1, {(unsigned)n, (unsigned)n, (unsigned)n, 255}) && is(o, 16, bx + 1, by + 1, {(unsigned)na, (unsigned)na, (unsigned)na, 255}),
              "each table codeword's small and large values, added and subtracted");
    }
}

// Tiles of ETC1 go left to right, then down, like the other formats.
static void test_etc1_tiles() {
    auto gray = [](unsigned k) { return individual(k, k, k, k, k, k, 0, 0, 0, 0, 0); };
    Bytes d(4 * 32, 0), o;
    for (unsigned t = 0; t < 4; t++) put64(d, (size_t)t * 32, gray(t + 1));   // the first block of tile t: gray 19, 36, 53, 70
    CHECK(run(TexFormat::ETC1, d, 16, 16, &o) == DecodeStatus::Ok, "a 16x16 ETC1 texture decodes");
    CHECK(is(o, 16, 0, 0, {19, 19, 19, 255}) && is(o, 16, 8, 0, {36, 36, 36, 255}) && is(o, 16, 0, 8, {53, 53, 53, 255}) && is(o, 16, 8, 8, {70, 70, 70, 255}),
          "ETC1 tiles go left to right, then the next row");
    Bytes d2(4 * 64, 0);
    for (unsigned t = 0; t < 4; t++) put64(d2, (size_t)t * 64 + 8, gray(t + 1));
    CHECK(run(TexFormat::ETC1A4, d2, 16, 16, &o) == DecodeStatus::Ok && is(o, 16, 8, 0, {36, 36, 36, 0}) && is(o, 16, 0, 8, {53, 53, 53, 0}), "and ETC1A4 tiles are 64 bytes");
}

static void test_refusals() {
    Bytes d(256, 0), o(256, 0xAB);
    CHECK(decode(TexFormat::RGBA8, d.data(), d.size(), 8, 8, o.data(), o.size()) == DecodeStatus::Ok, "the exact size is accepted");
    Bytes keep(256, 0xAB);
    o = keep;
    CHECK(decode(TexFormat::RGBA8, d.data(), 255, 8, 8, o.data(), 256) == DecodeStatus::ShortData && o == keep, "one byte short is refused and writes nothing");
    CHECK(decode(TexFormat::RGBA8, d.data(), 0, 8, 8, o.data(), 256) == DecodeStatus::ShortData, "no data is refused");
    CHECK(decode(TexFormat::ETC1, d.data(), 31, 8, 8, o.data(), 256) == DecodeStatus::ShortData && decode(TexFormat::ETC1A4, d.data(), 63, 8, 8, o.data(), 256) == DecodeStatus::ShortData, "ETC1 and ETC1A4 short by one byte");
    CHECK(decode(TexFormat::L4, d.data(), 31, 8, 8, o.data(), 256) == DecodeStatus::ShortData, "4-bit short by one byte");
    o = keep;
    CHECK(decode(TexFormat::RGBA8, d.data(), 256, 8, 8, o.data(), 255) == DecodeStatus::ShortOutput && o == keep, "an output one byte short is refused");
    CHECK(decode(TexFormat::RGBA8, nullptr, 256, 8, 8, o.data(), 256) == DecodeStatus::NullBuffer && decode(TexFormat::RGBA8, d.data(), 256, 8, 8, nullptr, 256) == DecodeStatus::NullBuffer, "null buffers");
    for (uint32_t bad : {0u, 1u, 4u, 7u, 9u, 12u, 1031u, 1032u, 2048u, 0xFFFFFFF8u})
        CHECK(decode(TexFormat::RGBA8, d.data(), d.size(), bad, 8, o.data(), o.size()) == DecodeStatus::BadDimensions &&
              decode(TexFormat::RGBA8, d.data(), d.size(), 8, bad, o.data(), o.size()) == DecodeStatus::BadDimensions, "a width or height that is 0, not a multiple of 8 or past 1024 is refused");
    CHECK(decode_code(14, d.data(), d.size(), 8, 8, o.data(), o.size()) == DecodeStatus::BadFormat && decode_code(-3, d.data(), d.size(), 8, 8, o.data(), o.size()) == DecodeStatus::BadFormat, "a format code past 13 is refused");
    CHECK(decode_code(0, d.data(), d.size(), 8, 8, o.data(), o.size()) == DecodeStatus::Ok, "and code 0 is RGBA8");
    CHECK(decode((TexFormat)200, d.data(), d.size(), 8, 8, o.data(), o.size()) == DecodeStatus::BadFormat, "a bad format value is refused");
    // extra bytes after the level (a mip chain) are not read as part of it; bytes before the limit are all that is touched.
    Bytes big(4096, 0);
    big[3] = 9;
    big[256 + 3] = 77;
    CHECK(decode(TexFormat::RGBA8, big.data(), big.size(), 8, 8, o.data(), o.size()) == DecodeStatus::Ok && o[0] == 9, "more bytes than needed are fine");
    // the largest side, with buffers of exactly the size: nothing outside is read or written (under a sanitizer this is the proof)
    Bytes huge((size_t)1024 * 1024 * 4, 0);
    Bytes outh((size_t)1024 * 1024 * 4, 0);
    CHECK(decode(TexFormat::RGBA8, huge.data(), huge.size(), 1024, 1024, outh.data(), outh.size()) == DecodeStatus::Ok, "1024 x 1024 with exact buffers");
    Bytes et((size_t)1024 * 1024 / 2, 0);
    CHECK(decode(TexFormat::ETC1, et.data(), et.size(), 1024, 1024, outh.data(), outh.size()) == DecodeStatus::Ok, "1024 x 1024 ETC1 with exact buffers");
    CHECK(decode(TexFormat::ETC1, et.data(), et.size() - 1, 1024, 1024, outh.data(), outh.size()) == DecodeStatus::ShortData, "and one byte short");
    // every format with a random-looking buffer of exactly the size decodes (no value of any byte is refused or crashes)
    for (int f = 0; f < kTexFormatCount; f++) {
        size_t n = encoded_size((TexFormat)f, 24, 16);
        std::vector<uint8_t> in(n), out2((size_t)24 * 16 * 4);
        for (size_t i = 0; i < n; i++) in[i] = (uint8_t)(i * 131 + 7);
        CHECK(decode((TexFormat)f, in.data(), in.size(), 24, 16, out2.data(), out2.size()) == DecodeStatus::Ok, "every format decodes any bytes of the exact size");
    }
}

// ------------------------------------------------------------------------------------------------------------ the local check

static unsigned rd16(const Bytes& b, size_t o) { return b[o] | (b[o + 1] << 8); }

// BFLIM's format byte -> ours (0 L8, 1 A8, 2 LA4, 3 LA8, 4 HILO8, 5 RGB565, 6 RGB8, 7 RGB5A1, 8 RGBA4, 9 RGBA8, 10 ETC1, 11 ETC1A4, 12 L4, 13 A4).
static const int kBflimToCode[14] = {7, 8, 9, 5, 6, 3, 1, 2, 4, 0, 12, 13, 10, 11};

static int local_dump() {
    const char* path = getenv("ALBW_DUMP");
    if (!path) { printf("ALBW_DUMP is not set\n"); return 2; }
    albw_fs::RomFs fs;
    if (!fs.open(path)) { printf("cannot open the dump: %s\n", fs.error().c_str()); return 1; }
    int tried = 0, ok = 0, mismatch = 0, unusable = 0;
    std::map<std::string, int> seen;   // "FORMAT W x H" -> count
    fs.for_each_file([&](const std::string& p, uint64_t size) {
        if (p.size() < 6 || p.compare(p.size() - 6, 6, ".bflim") != 0 || size < 0x28 || size > 64u << 20) return;
        std::unique_ptr<albw_fs::RomFile> f = fs.open_file(p);
        if (!f) return;
        Bytes tail(0x28), all((size_t)size);
        f->read_at(0, all.data(), all.size());
        memcpy(tail.data(), &all[all.size() - 0x28], 0x28);
        // the footer ends with "FLIM" header (0x14) after the image data, and the "imag" section before it
        size_t flim = all.size() - 0x28 + 0;
        if (memcmp(&all[flim], "FLIM", 4) != 0) return;
        if (memcmp(&all[flim + 0x14], "imag", 4) != 0) return;
        unsigned w = rd16(all, flim + 0x1C), h = rd16(all, flim + 0x1E), fmt = all[flim + 0x22];
        tried++;
        if (fmt > 13 || w == 0 || h == 0) { unusable++; printf("unusable: format byte %u, %u x %u, file size %llu\n", fmt, w, h, (unsigned long long)size); return; }
        size_t data_len = all.size() - 0x28;
        TexFormat tf = (TexFormat)kBflimToCode[fmt];
        // BFLIM stores dimensions padded to a power of two when its alignment says so; the check is only whether the sizes agree
        size_t want = encoded_size(tf, w, h);
        if (want == 0 || want != data_len) { mismatch++; return; }
        std::vector<uint8_t> out((size_t)w * h * 4);
        if (decode(tf, all.data(), data_len, w, h, out.data(), out.size()) == DecodeStatus::Ok) ok++;
        seen[std::string(format_name(tf)) + " " + std::to_string(w) + " x " + std::to_string(h)]++;
    });
    for (const auto& kv : seen) printf("%s: %d\n", kv.first.c_str(), kv.second);
    printf("BFLIM files read %d, decoded %d, size disagreed %d, format byte or size unusable %d\n", tried, ok, mismatch, unusable);
    return 0;
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    if (argc > 1 && !strcmp(argv[1], "local_dump")) return local_dump();
    struct T { const char* name; void (*fn)(); };
    static const T tests[] = {
        {"formats_and_sizes", test_formats_and_sizes},
        {"morton_order", test_morton_order},
        {"tile_order", test_tile_order},
        {"uncompressed_formats", test_uncompressed_formats},
        {"etc1_individual_and_flip", test_etc1_individual_and_flip},
        {"etc1_differential", test_etc1_differential},
        {"etc1_blocks_and_alpha", test_etc1_blocks_and_alpha},
        {"etc1_tables", test_etc1_tables},
        {"etc1_tiles", test_etc1_tiles},
        {"refusals", test_refusals},
    };
    for (const T& t : tests) {
        bool want = argc < 2;
        for (int i = 1; i < argc; i++) want = want || !strcmp(argv[i], t.name);
        if (!want) continue;
        printf("test %s\n", t.name);
        t.fn();
    }
    printf("texture_tests: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
