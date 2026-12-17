// Tests of the texture-file readers (src/platform/assets: lim, ctpk, bch, texture_info). Every file here is made from nothing
// by the builders below (no game bytes) and every expected number is worked out by hand in the comments from the formats in
// docs/texture-files.md. `texture_files_tests local_dump` is the local check against a real dump named by ALBW_DUMP: it reads
// every texture file in the dump and decodes every level, printing counts only (it is not a registered test).
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include <SDL3/SDL.h>

#include "../../src/platform/assets/bch.h"
#include "../../src/platform/assets/ctpk.h"
#include "../../src/platform/assets/lim.h"
#include "../../src/platform/assets/texture_info.h"
#include "../../src/platform/fs/game_files.h"
#include "../../src/platform/fs/sarc.h"
#include "../../src/platform/fs/yaz0.h"
#include "../native/quiet_faults.h"

static int g_checks = 0, g_failed = 0;
#define CHECK(cond, what)                                                          \
    do {                                                                           \
        g_checks++;                                                                \
        if (!(cond)) {                                                             \
            g_failed++;                                                            \
            printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, what);                \
        }                                                                          \
    } while (0)

using namespace albw_assets;
using albw_gfx::TexFormat;
typedef std::vector<uint8_t> Bytes;

static void p16(Bytes& b, size_t o, uint32_t v) { b[o] = (uint8_t)v; b[o + 1] = (uint8_t)(v >> 8); }
static void p32(Bytes& b, size_t o, uint32_t v) { p16(b, o, v & 0xFFFF); p16(b, o + 2, v >> 16); }
static uint32_t g32(const Bytes& b, size_t o) { return b[o] | b[o + 1] << 8 | b[o + 2] << 16 | (uint32_t)b[o + 3] << 24; }
static void put_str(Bytes& b, size_t o, const char* s) { memcpy(&b[o], s, strlen(s) + 1); }

// ---------------------------------------------------------------------------------------------------------- BFLIM builder

struct FlimOpt {
    uint32_t w = 8, h = 8;
    int code = 9;               // RGBA8
    uint32_t data_size = 256;   // the imag block's data size, and the texture bytes before the footer (8x8 RGBA8 = 256)
    uint8_t flags = 4;
    uint32_t file_size = 0;     // 0: the real size
    uint32_t version = 0x03000000;
    uint32_t bom = 0xFEFF;
    uint32_t blocks = 1;
    uint32_t hdr_size = 0x14;
    uint32_t imag_size = 0x10;
    uint32_t imag_data_size = 0xFFFFFFFF;   // the word in the block when it differs from data_size
    bool magic = true, imag_magic = true;
};
static Bytes build_flim(const FlimOpt& o) {
    const size_t body = (o.data_size + 3) & ~3u;
    Bytes b(body + 0x28, 0);
    for (size_t i = 0; i < o.data_size; i++) b[i] = (uint8_t)(i * 7 + 1);
    size_t f = body;
    memcpy(&b[f], o.magic ? "FLIM" : "FLIX", 4);
    p16(b, f + 4, o.bom);
    p16(b, f + 6, o.hdr_size);
    p32(b, f + 8, o.version);
    p32(b, f + 12, o.file_size ? o.file_size : (uint32_t)b.size());
    p16(b, f + 0x10, o.blocks);
    memcpy(&b[f + 0x14], o.imag_magic ? "imag" : "imaX", 4);
    p32(b, f + 0x18, o.imag_size);
    p16(b, f + 0x1C, o.w);
    p16(b, f + 0x1E, o.h);
    p16(b, f + 0x20, 0x80);
    b[f + 0x22] = (uint8_t)o.code;
    b[f + 0x23] = o.flags;
    p32(b, f + 0x24, o.imag_data_size == 0xFFFFFFFF ? o.data_size : o.imag_data_size);
    return b;
}
static LimStatus lim(const Bytes& b, TextureInfo* t = nullptr, uint8_t* fl = nullptr) {
    TextureInfo local;
    return lim_read(b.data(), b.size(), t ? t : &local, fl);
}

// ---------------------------------------------------------------------------------------------------------- BFLIM tests

static void test_lim_formats() {
    // each code, with a 16x16 image: its bytes by hand: RGBA8 1024, RGB8 768, 16 bit 512, 8 bit 256, 4 bit 128, ETC1 128, ETC1A4 256
    struct C { int code; TexFormat f; uint32_t bytes; } tab[] = {
        {0, TexFormat::L8, 256},     {1, TexFormat::A8, 256},       {2, TexFormat::LA4, 256},    {3, TexFormat::LA8, 512},
        {4, TexFormat::HILO8, 512},  {5, TexFormat::RGB565, 512},   {6, TexFormat::RGB8, 768},   {7, TexFormat::RGB5A1, 512},
        {8, TexFormat::RGBA4, 512},  {9, TexFormat::RGBA8, 1024},   {10, TexFormat::ETC1, 128},  {11, TexFormat::ETC1A4, 256},
        {0x12, TexFormat::L4, 128},  {0x13, TexFormat::A4, 128},
    };
    for (const C& c : tab) {
        FlimOpt o; o.w = 16; o.h = 16; o.code = c.code; o.data_size = c.bytes;
        TextureInfo t; uint8_t fl = 0;
        char msg[100];
        snprintf(msg, sizeof msg, "code %d reads", c.code);
        CHECK(lim(build_flim(o), &t, &fl) == LimStatus::Ok, msg);
        snprintf(msg, sizeof msg, "code %d is format %d, 16x16, %u bytes, one level at 0", c.code, (int)c.f, c.bytes);
        CHECK(t.format == c.f && t.width == 16 && t.height == 16 && t.size == c.bytes && t.offset == 0 && t.mips == 1 && t.level_size.size() == 1 && fl == 4, msg);
    }
    // the visible size is the stated one; the stored size is each side rounded up to a power of two, at least 8:
    // 100x30 is stored 128x32 (A4: 128 * 32 / 2 = 2048 bytes: the same size as the three 128x32 files with code 0x13)
    FlimOpt o; o.w = 100; o.h = 30; o.code = 0x13; o.data_size = 2048; o.flags = 8;
    TextureInfo t; uint8_t fl = 0;
    CHECK(lim(build_flim(o), &t, &fl) == LimStatus::Ok && t.width == 128 && t.height == 32 && t.visible_width == 100 && t.visible_height == 30 && t.size == 2048 && fl == 8, "100x30 is stored 128x32");
    FlimOpt s; s.w = 1; s.h = 3; s.code = 0; s.data_size = 64;
    CHECK(lim(build_flim(s), &t) == LimStatus::Ok && t.width == 8 && t.height == 8 && t.visible_width == 1 && t.visible_height == 3 && t.size == 64, "sides under 8 are stored as 8");
    FlimOpt e; e.w = 9; e.h = 8; e.code = 0; e.data_size = 16 * 8;
    CHECK(lim(build_flim(e), &t) == LimStatus::Ok && t.width == 16 && t.height == 8, "9 wide is stored 16");
    // the footer is found from the data size rounded up to 4, so odd data sizes work: 2049 bytes of data, 3 of padding
    FlimOpt odd; odd.w = 128; odd.h = 32; odd.code = 0x13; odd.data_size = 2049;
    Bytes ob = build_flim(odd);
    CHECK(ob.size() == 2052 + 0x28 && lim(ob, &t) == LimStatus::Ok && t.size == 2048, "data 2049 bytes: the footer starts at 2052; the texture is the first 2048");
    // a texture the decoder can use: an A4 8x8 image whose bytes are all 0xF0: even texels alpha 0, odd texels 255 (low nibble first)
    FlimOpt d; d.w = 8; d.h = 8; d.code = 0x13; d.data_size = 32;
    Bytes db = build_flim(d);
    for (int i = 0; i < 32; i++) db[i] = 0xF0;
    CHECK(lim(db, &t) == LimStatus::Ok, "A4 8x8");
    uint8_t px[8 * 8 * 4];
    CHECK(albw_gfx::decode(t.format, db.data() + t.offset, (size_t)t.size, t.width, t.height, px, sizeof px) == albw_gfx::DecodeStatus::Ok, "decodes");
    // Morton order: texel (0,0) is the low nibble of byte 0 (0: alpha 0), texel (1,0) the high nibble (0xF: alpha 255)
    CHECK(px[3] == 0 && px[7] == 255, "the first two texels of an A4 image: alpha 0 then 255");
}

static void test_lim_refused() {
    FlimOpt base;
    CHECK(lim(build_flim(base)) == LimStatus::Ok, "the base file reads");
    TextureInfo t; t.width = 99;
    CHECK(lim(Bytes(0x27, 0), &t) == LimStatus::TooShort && t.width == 0, "under 0x28 bytes (and the output is cleared)");
    CHECK(lim(Bytes(), &t) == LimStatus::TooShort, "empty");
    { FlimOpt o; o.magic = false; CHECK(lim(build_flim(o)) == LimStatus::NoFooter, "no FLIM magic"); }
    { FlimOpt o; o.bom = 0xFFFE; CHECK(lim(build_flim(o)) == LimStatus::BadHeader, "big-endian byte-order mark"); }
    { FlimOpt o; o.bom = 0; CHECK(lim(build_flim(o)) == LimStatus::BadHeader, "no byte-order mark"); }
    { FlimOpt o; o.version = 0x02000000; CHECK(lim(build_flim(o)) == LimStatus::BadHeader, "version 2"); }
    { FlimOpt o; o.version = 0x04000000; CHECK(lim(build_flim(o)) == LimStatus::BadHeader, "version 4"); }
    { FlimOpt o; o.version = 0x03010000; CHECK(lim(build_flim(o)) == LimStatus::BadHeader, "version 3.1"); }
    { FlimOpt o; o.version = 0x03000007; CHECK(lim(build_flim(o)) == LimStatus::Ok, "the low byte of the version is not looked at"); }
    { FlimOpt o; o.file_size = 0x1B; CHECK(lim(build_flim(o)) == LimStatus::BadHeader, "a file size under 0x1C"); }
    { FlimOpt o; o.file_size = 300; CHECK(lim(build_flim(o)) == LimStatus::BadHeader, "a file size that is not the file"); }
    { FlimOpt o; o.blocks = 0; CHECK(lim(build_flim(o)) == LimStatus::BadHeader, "no blocks"); }
    { FlimOpt o; o.hdr_size = 0x13; CHECK(lim(build_flim(o)) == LimStatus::BadHeader, "a header smaller than 0x14"); }
    { FlimOpt o; o.hdr_size = 0x40; CHECK(lim(build_flim(o)) == LimStatus::BadHeader, "a header that runs past the file"); }
    { FlimOpt o; o.imag_magic = false; CHECK(lim(build_flim(o)) == LimStatus::NoImag, "the block is not imag"); }
    { FlimOpt o; o.imag_size = 7; CHECK(lim(build_flim(o)) == LimStatus::NoImag, "an imag block under 8 bytes"); }
    { FlimOpt o; o.imag_size = 0x0F; CHECK(lim(build_flim(o)) == LimStatus::NoImag, "an imag block under 0x10"); }
    { FlimOpt o; o.imag_size = 0x20; CHECK(lim(build_flim(o)) == LimStatus::NoImag, "an imag block larger than the footer holds"); }
    { FlimOpt o; o.imag_size = 0x400; CHECK(lim(build_flim(o)) == LimStatus::NoImag, "an imag block that runs past the file"); }
    { FlimOpt o; o.blocks = 2; Bytes b = build_flim(o);   // the one block is imag; a second does not matter once it is found
      CHECK(lim(b) == LimStatus::Ok, "the second block is never reached"); }
    for (int code : {12, 13, 14, 15, 16, 17, 0x14, 0x20, 0x80, 0xFF}) {
        FlimOpt o; o.code = code; char msg[60]; snprintf(msg, sizeof msg, "format code %d", code);
        CHECK(lim(build_flim(o)) == LimStatus::BadFormat, msg);
    }
    { FlimOpt o; o.w = 0; CHECK(lim(build_flim(o)) == LimStatus::BadDimensions, "width 0"); }
    { FlimOpt o; o.h = 0; CHECK(lim(build_flim(o)) == LimStatus::BadDimensions, "height 0"); }
    { FlimOpt o; o.w = 1025; o.data_size = 4; CHECK(lim(build_flim(o)) == LimStatus::BadDimensions, "1025 is stored 2048, over the limit"); }
    { FlimOpt o; o.w = 0xFFFF; o.data_size = 4; CHECK(lim(build_flim(o)) == LimStatus::BadDimensions, "65535 wide"); }
    { FlimOpt o; o.w = 1024; o.h = 8; o.code = 0; o.data_size = 8192; CHECK(lim(build_flim(o)) == LimStatus::Ok, "1024 is the largest side"); }
    { FlimOpt o; o.data_size = 255; CHECK(lim(build_flim(o)) == LimStatus::BadSize, "data one byte short of an 8x8 RGBA8 texture"); }
    { FlimOpt o; o.imag_data_size = 128; CHECK(lim(build_flim(o)) == LimStatus::NoFooter, "the last word says 128, so the footer is looked for at 128 and is not there"); }
    // the footer's position comes from the last word: a last word that points past the file, or into the footer, is refused
    { Bytes b = build_flim(FlimOpt()); p32(b, b.size() - 4, 0xFFFFFFF0u); CHECK(lim(b) == LimStatus::NoFooter, "a data size that wraps (0xFFFFFFF0 + 3 would wrap in 32 bits)"); }
    { Bytes b = build_flim(FlimOpt()); p32(b, b.size() - 4, 0x10000); CHECK(lim(b) == LimStatus::NoFooter, "a data size past the file"); }
    { Bytes b = build_flim(FlimOpt()); p32(b, b.size() - 4, 8000); CHECK(lim(b) == LimStatus::NoFooter, "a data size that leaves no room for a footer"); }
    // only the whole thing is looked at: a valid footer in the middle of a file is not found
    { Bytes b = build_flim(FlimOpt()); b.insert(b.end(), 16, 0); CHECK(lim(b) == LimStatus::NoFooter, "bytes after the footer: the last word is no longer the data size"); }
}

// ---------------------------------------------------------------------------------------------------------- CTPK builder

struct CtpkTex {
    std::string name = "t.tga";
    uint32_t format = 9;            // LA4
    uint32_t w = 8, h = 8;
    std::vector<uint32_t> levels;   // the level sizes; empty: computed for one level by hand by the caller
    uint32_t mips = 0;              // 0: levels.size()
    int name_off_delta = 0;         // for tests
};
struct CtpkOpt {
    uint32_t version = 1;
    int count_delta = 0;
    uint32_t tex_off_delta = 0;     // added to the texture section offset
    uint32_t tex_size_delta = 0;    // added to the texture section size
    int sum_delta = 0;              // added to every record's data size
};
static Bytes build_ctpk(const std::vector<CtpkTex>& ts, const CtpkOpt& op = CtpkOpt()) {
    const size_t n = ts.size();
    size_t sizes_at = 0x20 + n * 0x20, nl = 0;
    for (const CtpkTex& t : ts) nl += t.levels.size();
    size_t names_at = sizes_at + nl * 4;
    size_t names_len = 0;
    for (const CtpkTex& t : ts) names_len += t.name.size() + 1;
    size_t tex_off = (names_at + names_len + 0x7F) / 0x80 * 0x80;
    size_t data_len = 0;
    for (const CtpkTex& t : ts) for (uint32_t l : t.levels) data_len += l;
    Bytes b(tex_off + data_len, 0);
    memcpy(&b[0], "CTPK", 4);
    p16(b, 4, op.version);
    p16(b, 6, (uint32_t)((int)n + op.count_delta));
    p32(b, 8, (uint32_t)tex_off + op.tex_off_delta);
    p32(b, 12, (uint32_t)data_len + op.tex_size_delta);
    size_t si = sizes_at, ni = names_at, di = 0;
    for (size_t i = 0; i < n; i++) {
        const CtpkTex& t = ts[i];
        size_t r = 0x20 + i * 0x20;
        uint32_t total = 0;
        for (uint32_t l : t.levels) { p32(b, si, l); si += 4; total += l; }
        p32(b, r, (uint32_t)(ni + t.name_off_delta));
        p32(b, r + 4, (uint32_t)((int)total + op.sum_delta));
        p32(b, r + 8, (uint32_t)di);
        p32(b, r + 12, t.format);
        p16(b, r + 16, t.w);
        p16(b, r + 18, t.h);
        b[r + 20] = (uint8_t)(t.mips ? t.mips : t.levels.size());
        b[r + 21] = 2;
        put_str(b, ni, t.name.c_str());
        ni += t.name.size() + 1;
        for (size_t k = 0; k < total; k++) b[tex_off + di + k] = (uint8_t)(i * 31 + k);
        di += total;
    }
    return b;
}
static CtpkStatus ctpk(const Bytes& b, std::vector<TextureInfo>* v = nullptr) {
    std::vector<TextureInfo> local;
    return ctpk_read(b.data(), b.size(), v ? v : &local);
}

static void test_ctpk_reads() {
    // two textures: 8x16 LA4 (8 bits: 128 bytes) with one level, and 32x16 ETC1A4 (8 bits: 512 bytes) with levels
    // 32x16 (512), 16x8 (128) and 8x8 (64): 704 bytes in all
    CtpkTex a; a.name = "SlitL.tga"; a.format = 9; a.w = 8; a.h = 16; a.levels = {128};
    CtpkTex b; b.name = "b"; b.format = 13; b.w = 32; b.h = 16; b.levels = {512, 128, 64};
    Bytes f = build_ctpk({a, b});
    std::vector<TextureInfo> v;
    CHECK(ctpk(f, &v) == CtpkStatus::Ok && v.size() == 2, "two textures");
    CHECK(v[0].name == "SlitL.tga" && v[0].format == TexFormat::LA4 && v[0].width == 8 && v[0].height == 16 && v[0].mips == 1 && v[0].size == 128, "the first");
    CHECK(v[1].name == "b" && v[1].format == TexFormat::ETC1A4 && v[1].width == 32 && v[1].height == 16 && v[1].mips == 3 && v[1].size == 704, "the second");
    CHECK(v[1].level_size == std::vector<uint64_t>({512, 128, 64}), "its level sizes");
    // the data section starts at the next 0x80 after the names; the second texture's data follows the first's 128 bytes
    uint64_t tex_off = g32(f, 8);
    CHECK(tex_off % 0x80 == 0 && v[0].offset == tex_off && v[1].offset == tex_off + 128, "data offsets are the section's start plus each record's offset");
    uint64_t o, s;
    CHECK(level_span(v[1], 2, &o, &s) && o == tex_off + 128 + 512 + 128 && s == 64 && !level_span(v[1], 3, &o, &s), "level 2 starts after levels 0 and 1");
    CHECK(f[v[1].offset] == (uint8_t)(1 * 31 + 0), "the bytes at the offset are the texture's own");
    // every format code 0..13 is accepted; 14 and above are not (below)
    for (uint32_t code = 0; code < 14; code++) {
        CtpkTex t; t.format = code; t.w = 8; t.h = 8;
        const uint32_t bits[] = {32, 24, 16, 16, 16, 16, 16, 8, 8, 8, 4, 4, 4, 8};
        uint32_t bytes = code == 12 ? 32 : 64 * bits[code] / 8;   // ETC1 8x8 is 32 bytes
        if (code == 13) bytes = 64;
        t.levels = {bytes};
        char msg[60]; snprintf(msg, sizeof msg, "format code %u", code);
        CHECK(ctpk(build_ctpk({t}), &v) == CtpkStatus::Ok && v[0].format == (TexFormat)code, msg);
    }
}

static void test_ctpk_refused() {
    CtpkTex a; a.levels = {64};
    const Bytes base = build_ctpk({a});
    std::vector<TextureInfo> v;
    CHECK(ctpk(base, &v) == CtpkStatus::Ok, "the base file reads");
    CHECK(ctpk(Bytes(0x1F, 0)) == CtpkStatus::TooShort, "under 0x20 bytes");
    { Bytes b = base; b[0] = 'X'; CHECK(ctpk(b, &v) == CtpkStatus::NotCtpk && v.empty(), "not CTPK (output cleared)"); }
    { CtpkOpt o; o.version = 2; CHECK(ctpk(build_ctpk({a}, o)) == CtpkStatus::BadHeader, "version 2"); }
    { CtpkOpt o; o.version = 0; CHECK(ctpk(build_ctpk({a}, o)) == CtpkStatus::BadHeader, "version 0"); }
    { CtpkOpt o; o.count_delta = -1; CHECK(ctpk(build_ctpk({a}, o)) == CtpkStatus::BadHeader, "no textures"); }
    { CtpkOpt o; o.count_delta = 1000; CHECK(ctpk(build_ctpk({a}, o)) == CtpkStatus::BadHeader, "a count that runs the records past the file"); }
    { CtpkOpt o; o.count_delta = 1; CHECK(ctpk(build_ctpk({a}, o)) != CtpkStatus::Ok, "a count of one too many"); }
    { CtpkOpt o; o.tex_off_delta = 0x100000; CHECK(ctpk(build_ctpk({a}, o)) == CtpkStatus::BadHeader, "a texture section past the file"); }
    { CtpkOpt o; o.tex_size_delta = 1; CHECK(ctpk(build_ctpk({a}, o)) == CtpkStatus::BadHeader, "a texture section one byte longer than the file"); }
    { Bytes b = base; p32(b, 8, 0xFFFFFFF0u); p32(b, 12, 0x20); CHECK(ctpk(b) == CtpkStatus::BadHeader, "a texture section whose offset and size wrap"); }
    { Bytes b = base; p32(b, 8, 0x30); CHECK(ctpk(b) == CtpkStatus::BadHeader, "a texture section inside the records"); }
    { CtpkTex t = a; t.format = 14; CHECK(ctpk(build_ctpk({t})) == CtpkStatus::BadRecord, "format code 14"); }
    { CtpkTex t = a; t.format = 0x100; CHECK(ctpk(build_ctpk({t})) == CtpkStatus::BadRecord, "format code 256"); }
    { CtpkTex t = a; t.w = 0; CHECK(ctpk(build_ctpk({t})) == CtpkStatus::BadRecord, "width 0"); }
    { CtpkTex t = a; t.h = 12; CHECK(ctpk(build_ctpk({t})) == CtpkStatus::BadRecord, "height 12, not a multiple of 8"); }
    { CtpkTex t = a; t.w = 2048; CHECK(ctpk(build_ctpk({t})) == CtpkStatus::BadRecord, "2048 wide"); }
    { CtpkTex t = a; t.mips = 0; t.levels = {}; Bytes b = build_ctpk({t}); CHECK(ctpk(b) == CtpkStatus::BadRecord, "no levels"); }
    { CtpkTex t = a; t.levels = std::vector<uint32_t>(17, 64); t.w = 8; t.h = 8; CHECK(ctpk(build_ctpk({t})) == CtpkStatus::BadRecord, "17 levels"); }
    { CtpkTex t = a; t.name_off_delta = 100000; CHECK(ctpk(build_ctpk({t})) == CtpkStatus::BadRecord, "a name offset past the file"); }
    { Bytes b = base; size_t n_at = g32(b, 0x20); for (size_t i = n_at; i < b.size(); i++) if (b[i] == 0) { b[i] = 'x'; } CHECK(ctpk(b) == CtpkStatus::BadRecord, "a name with no end in the file"); }
    { CtpkTex t = a; t.name = std::string(300, 'n'); CHECK(ctpk(build_ctpk({t})) == CtpkStatus::BadRecord, "a name over 255 bytes"); }
    { CtpkTex x = a, y = a; x.levels = {64}; y.levels = {64}; Bytes b = build_ctpk({x, y}); p32(b, 0x20 + 4, 72);
      CHECK(ctpk(b) == CtpkStatus::BadSpan, "the first texture's data size 8 more than its level sizes, the data still inside the section"); }
    { CtpkOpt o; o.sum_delta = 1; CHECK(ctpk(build_ctpk({a}, o)) == CtpkStatus::BadSpan, "a data size that is not the sum of the levels"); }
    { CtpkTex t = a; t.levels = {32}; CHECK(ctpk(build_ctpk({t})) == CtpkStatus::BadSpan, "a level size that is not the format's size (32 for an 8x8 LA4)"); }
    { CtpkTex t = a; t.levels = {64, 64}; CHECK(ctpk(build_ctpk({t})) == CtpkStatus::Ok, "an 8x8 texture with two levels: the second is also stored 8x8 (64 bytes)"); }
    { Bytes b = base; p32(b, 0x20 + 8, 0x1000); CHECK(ctpk(b) == CtpkStatus::BadSpan, "a data offset past the texture section"); }
    { Bytes b = base; p32(b, 0x20 + 8, 0xFFFFFFFFu); CHECK(ctpk(b) == CtpkStatus::BadSpan, "a data offset that wraps"); }
    { Bytes b = base; p32(b, 0x20 + 4, 0xFFFFFFFFu); p32(b, 0x20 + 0x40, 0); CHECK(ctpk(b) == CtpkStatus::BadSpan, "a data size of 4 GiB"); }
    { Bytes b = base; b.resize(0x20 + 0x20 + 2); CHECK(ctpk(b) != CtpkStatus::Ok, "cut in the middle of the level sizes"); }
    // two textures: the second's level table must be where the first's ends
    { CtpkTex x = a; x.levels = {64}; CtpkTex y = a; y.levels = {64}; Bytes b = build_ctpk({x, y}); CHECK(ctpk(b) == CtpkStatus::Ok, "two textures"); p32(b, 0x20 + 0x40, 32); CHECK(ctpk(b) == CtpkStatus::BadSpan, "the first texture's level size is read from the table at the records' end, not from the second"); }
}

// ---------------------------------------------------------------------------------------------------------- BCH builder

// A BCH made as the converter makes one, in the file's order: header, contents, strings, commands, raw, relocations. The
// contents hold the fifteen {table, count, tree} entries, the texture table and the texture records. Each pointer is stored
// as an offset in its section, with a relocation entry that adds the section's base: that is how the game's loader leaves it
// to be read, and what bch_read has to undo without writing.
struct BchTex {
    std::string name = "tex";
    uint32_t w = 8, h = 8;
    int record_format = 12, register_format = 12;   // ETC1
    uint32_t mips = 1;
    uint32_t data_bytes = 32;       // the raw bytes for the texture (8x8 ETC1)
    int style = 0;                  // 0: separate register writes; 1: the format as a consecutive write
    bool no_dim = false, no_addr = false, no_fmt = false;
};
struct BchOpt {
    uint8_t version = 0x21;
    uint32_t extra_raw = 0;         // bytes added to the raw section's stated length
    uint32_t reloc_loc_add = 0;     // added to the location of every relocation
    int blob_words_delta = 0;
    uint32_t addr_add = 0;          // added to every stored texture address
    uint32_t dim_override = 0;      // when not 0, the size register for every texture
    uint32_t table_count_override = 0xFFFFFFFF;
    uint32_t name_ptr_override = 0xFFFFFFFF;
    bool relocate_names = true;
};
struct BchLayout { size_t cont = 0, str = 0, cmd = 0, raw = 0, ext = 0, rel = 0, cont_l = 0, str_l = 0, cmd_l = 0, raw_l = 0, rel_l = 0, rec0 = 0, table = 0, blob0 = 0; };
static Bytes build_bch(const std::vector<BchTex>& ts, const BchOpt& op = BchOpt(), BchLayout* lay_out = nullptr) {
    const size_t n = ts.size();
    const bool v21 = op.version == 0x21;
    const size_t hsize = v21 ? 0x44 : 0x3C;
    BchLayout L;
    L.cont = hsize;
    L.table = L.cont + 15 * 12;
    L.rec0 = L.table + n * 4;
    L.cont_l = 15 * 12 + n * 4 + n * 0x20;
    // strings
    Bytes strs(1, 0);   // offset 0 is "no name"
    std::vector<uint32_t> name_off(n, 0);
    for (size_t i = 0; i < n; i++) { name_off[i] = (uint32_t)strs.size(); for (char c : ts[i].name) strs.push_back((uint8_t)c); strs.push_back(0); }
    L.str = L.cont + L.cont_l;
    L.str_l = strs.size();
    // commands: one blob per texture of 6 words (padded to even), each in its own 0x30 bytes
    L.cmd = (L.str + L.str_l + 15) / 16 * 16;
    L.cmd_l = n * 0x30;
    L.raw = (L.cmd + L.cmd_l + 0x7F) / 0x80 * 0x80;
    L.blob0 = L.cmd;
    std::vector<uint32_t> raw_off(n);
    size_t rawl = 0;
    for (size_t i = 0; i < n; i++) { raw_off[i] = (uint32_t)rawl; rawl += (ts[i].data_bytes + 0x7F) / 0x80 * 0x80; }
    L.raw_l = rawl + op.extra_raw;
    if (v21) L.ext = L.raw + L.raw_l; else L.ext = L.raw;
    // relocation entries
    std::vector<uint32_t> rel;
    auto R = [&](uint32_t src, uint32_t tgt, size_t loc_bytes) {
        uint32_t loc = (uint32_t)(tgt == 1 ? loc_bytes : loc_bytes / 4) + op.reloc_loc_add;
        rel.push_back(loc | tgt << 25 | src << 29);
    };
    L.rel = (v21 ? L.ext : L.raw + L.raw_l);
    Bytes b(L.rel, 0);   // grown below
    memcpy(&b[0], "BCH", 4);
    b[4] = op.version; b[5] = op.version;
    p16(b, 6, 0x1234);
    // contents
    p32(b, L.cont + 3 * 12, (uint32_t)(L.table - L.cont)); R(0, 0, 3 * 12);
    p32(b, L.cont + 3 * 12 + 4, op.table_count_override == 0xFFFFFFFF ? (uint32_t)n : op.table_count_override);
    for (size_t i = 0; i < n; i++) {
        const BchTex& t = ts[i];
        size_t tab = L.table + i * 4, rec = L.rec0 + i * 0x20, blob = L.blob0 + i * 0x30;
        p32(b, tab, (uint32_t)(rec - L.cont)); R(0, 0, tab - L.cont);
        p32(b, rec, (uint32_t)(blob - L.cmd)); R(0, 2, rec - L.cont);
        p32(b, rec + 4, (uint32_t)(6 + op.blob_words_delta));
        b[rec + 0x18] = (uint8_t)t.record_format;
        b[rec + 0x19] = (uint8_t)t.mips;
        p32(b, rec + 0x1C, op.name_ptr_override == 0xFFFFFFFF ? name_off[i] : op.name_ptr_override);
        if (op.relocate_names) R(0, 1, rec + 0x1C - L.cont);
        // the blob: (size, reg 0x82), (address, reg 0x85), (format, reg 0x8E); style 1 writes the format as the second value of a
        // consecutive write starting at 0x8D
        uint32_t dim = op.dim_override ? op.dim_override : (t.w << 16 | t.h);
        size_t w = blob;
        uint32_t words[6] = {dim, 0x000F0082, raw_off[i] + op.addr_add, 0x000F0085, (uint32_t)t.register_format, 0x000F008E};
        if (t.style == 1) { words[4] = 0; words[5] = 0x8D | 0xF << 16 | 1u << 20 | 1u << 31; }
        if (t.style == 2) { words[2] = 0; words[3] = 0x84 | 0xF << 16 | 1u << 20 | 1u << 31; }
        if (t.no_dim) words[1] = 0x000F0083;
        if (t.no_addr) words[3] = 0x000F0086;
        if (t.no_fmt) words[5] = 0x000F008F;
        if (t.style == 2) {   // [0][h84 +1 consecutive][address (reg 0x85)][pad][dim][h82][format][h8E]
            p32(b, w, 0); p32(b, w + 4, words[3]); p32(b, w + 8, raw_off[i] + op.addr_add); p32(b, w + 12, 0);
            p32(b, w + 16, words[0]); p32(b, w + 20, 0x000F0082); p32(b, w + 24, (uint32_t)t.register_format); p32(b, w + 28, 0x000F008E);
            p32(b, rec + 4, 8);
        }
        else if (t.style == 0) { for (int k = 0; k < 6; k++) p32(b, w + k * 4, words[k]); }
        else {   // [dim,h82][addr,h85][0 (reg 0x8D), header with one extra][format (reg 0x8E)][pad]
            p32(b, w, words[0]); p32(b, w + 4, words[1]); p32(b, w + 8, words[2]); p32(b, w + 12, words[3]);
            p32(b, w + 16, 0); p32(b, w + 20, words[5]); p32(b, w + 24, (uint32_t)t.register_format); p32(b, w + 28, 0);
            p32(b, rec + 4, 8 + op.blob_words_delta);
        }
        R(2, 5, (blob + 8) - L.cmd);   // style 2 keeps the address word at the same place (its extra value)   // the address word, in the commands section, relocated against the raw data
        for (size_t k = 0; k < t.data_bytes; k++) { /* raw data written after the buffer is resized */ }
    }
    memcpy(&b[L.str], strs.data(), strs.size());
    L.rel_l = rel.size() * 4;
    b.resize(L.rel + L.rel_l);
    for (size_t i = 0; i < rel.size(); i++) p32(b, L.rel + i * 4, rel[i]);
    for (size_t i = 0; i < n; i++) for (size_t k = 0; k < ts[i].data_bytes; k++) b[L.raw + raw_off[i] + k] = (uint8_t)(i * 17 + k);
    // header
    size_t h = 8;
    if (v21) {
        uint32_t vs[12] = {(uint32_t)L.cont, (uint32_t)L.str, (uint32_t)L.cmd, (uint32_t)L.raw, (uint32_t)L.ext, (uint32_t)L.rel,
                           (uint32_t)L.cont_l, (uint32_t)L.str_l, (uint32_t)L.cmd_l, (uint32_t)L.raw_l, 0, (uint32_t)L.rel_l};
        for (int i = 0; i < 12; i++) p32(b, h + i * 4, vs[i]);
        p16(b, 0x40, 0); p16(b, 0x42, (uint32_t)n);
    } else {
        uint32_t vs[10] = {(uint32_t)L.cont, (uint32_t)L.str, (uint32_t)L.cmd, (uint32_t)L.raw, (uint32_t)L.rel,
                           (uint32_t)L.cont_l, (uint32_t)L.str_l, (uint32_t)L.cmd_l, (uint32_t)L.raw_l, (uint32_t)L.rel_l};
        for (int i = 0; i < 10; i++) p32(b, h + i * 4, vs[i]);
        p16(b, 0x38, 0); p16(b, 0x3A, (uint32_t)n);
    }
    if (lay_out) *lay_out = L;
    return b;
}
static BchStatus bch(const Bytes& b, BchInfo* i = nullptr) {
    BchInfo local;
    return bch_read(b.data(), b.size(), i ? i : &local);
}

static void test_bch_reads() {
    BchTex a; a.name = "wall"; a.w = 16; a.h = 16; a.record_format = 12; a.register_format = 12; a.mips = 2; a.data_bytes = 128 + 32;   // ETC1 16x16 = 128, 8x8 = 32
    BchTex b; b.name = "floor"; b.w = 8; b.h = 32; b.record_format = 7; b.register_format = 7; b.mips = 1; b.data_bytes = 256;      // L8 8x32 = 256
    BchTex c; c.name = ""; c.w = 8; c.h = 8; c.record_format = 14; c.register_format = 13; c.style = 1; c.data_bytes = 64;          // format from the register: ETC1A4
    for (uint8_t ver : {0x21, 0x20}) {
        BchOpt op; op.version = ver;
        Bytes f = build_bch({a, b, c}, op);
        Bytes copy = f;
        BchInfo info;
        char msg[200];
        snprintf(msg, sizeof msg, "version 0x%02X: three textures read", ver);
        BchStatus st3 = bch(f, &info); if (st3 != BchStatus::Ok) printf("  (status: %s)\n", bch_status_text(st3));
        CHECK(st3 == BchStatus::Ok && info.textures.size() == 3 && info.version == ver && info.counts[3] == 3, msg);
        if (info.textures.size() != 3) continue;
        const TextureInfo& x = info.textures[0];
        snprintf(msg, sizeof msg, "version 0x%02X: wall is ETC1 16x16 with two levels (128 and 32)", ver);
        CHECK(x.name == "wall" && x.format == TexFormat::ETC1 && x.width == 16 && x.height == 16 && x.mips == 2 && x.size == 160 && x.level_size == std::vector<uint64_t>({128, 32}), msg);
        snprintf(msg, sizeof msg, "version 0x%02X: floor is L8 8x32, no second level", ver);
        CHECK(info.textures[1].name == "floor" && info.textures[1].format == TexFormat::L8 && info.textures[1].width == 8 && info.textures[1].height == 32 && info.textures[1].size == 256, msg);
        snprintf(msg, sizeof msg, "version 0x%02X: a record format of 14 falls back to the register's (ETC1A4), the format as a consecutive write", ver);
        CHECK(info.textures[2].format == TexFormat::ETC1A4 && info.textures[2].record_format == 14 && info.textures[2].register_format == 13 && info.textures[2].name.empty(), msg);
        // the data: the offsets are in the raw section, each texture's bytes 128-aligned there, and the bytes are the builder's
        BchLayout lay; build_bch({a, b, c}, op, &lay);
        snprintf(msg, sizeof msg, "version 0x%02X: data offsets are the raw section's base plus 0, 256, 512 (each texture padded to 128)", ver);
        CHECK(x.offset == lay.raw && info.textures[1].offset == lay.raw + 256 && info.textures[2].offset == lay.raw + 256 + 256, msg);
        CHECK(f[x.offset] == 0 && f[x.offset + 5] == 5 && f[info.textures[1].offset + 3] == (uint8_t)(1 * 17 + 3), "the bytes there are the texture's own");
        snprintf(msg, sizeof msg, "version 0x%02X: the file is not changed", ver);
        CHECK(f == copy, msg);
        CHECK(info.relocations > 8 && info.flags == 0, "the relocation table was counted and the relocated flag is clear");
    }
    // the header flag word is reported: bit 1 is the game's "already relocated"
    { Bytes f = build_bch({a}); p16(f, 0x40, 2); BchInfo i; CHECK(bch(f, &i) == BchStatus::Ok && (i.flags & 2) && i.address_count == 1, "the flag word and the address count are reported"); }
    // no textures
    { Bytes f = build_bch({}); BchInfo i; CHECK(bch(f, &i) == BchStatus::Ok && i.textures.empty() && i.counts[3] == 0, "a file with no textures reads"); }
    // a raw section whose stated length runs past the end of the file is cut to it, counted, and the textures still read
    { Bytes f = build_bch({a}); p32(f, 8 + 9 * 4, g32(f, 8 + 9 * 4) + 0x10000); BchInfo i;
      CHECK(bch(f, &i) == BchStatus::Ok && i.cut_sections == 1 && i.textures.size() == 1 && i.textures[0].size == 160, "a raw length past the end of the file is cut to it"); }
    { BchOpt o; o.extra_raw = 0; BchInfo i; CHECK(bch(build_bch({a}, o), &i) == BchStatus::Ok && i.cut_sections == 0, "and a file whose sections fit is not counted"); }
}

static void test_bch_refused() {
    BchTex a; a.name = "w"; a.w = 16; a.h = 16; a.record_format = 12; a.register_format = 12; a.data_bytes = 128; a.mips = 1;
    Bytes base = build_bch({a});
    BchLayout lay; build_bch({a}, BchOpt(), &lay);
    BchInfo info;
    CHECK(bch(base, &info) == BchStatus::Ok, "the base file reads");
    CHECK(bch(Bytes(7, 0)) == BchStatus::TooShort, "7 bytes");
    { Bytes b = base; b[0] = 'X'; CHECK(bch(b, &info) == BchStatus::NotBch && info.textures.empty(), "not BCH (output cleared)"); }
    { Bytes b = base; b[4] = 0x22; CHECK(bch(b) == BchStatus::BadVersion, "version 0x22"); }
    { Bytes b = base; b[4] = 0x10; CHECK(bch(b) == BchStatus::BadVersion, "version 0x10"); }
    { Bytes b = base; b[4] = 0x06; CHECK(bch(b) == BchStatus::BadVersion, "version 6 (the dump's older files, not read)"); }
    { Bytes b = base; b[4] = 0x08; CHECK(bch(b) == BchStatus::BadVersion, "version 8"); }
    { Bytes b = base; b.resize(0x30); CHECK(bch(b) == BchStatus::TooShort, "a 0x21 file shorter than its header"); }
    // header fields: each section's offset past the file, the relocation table's length not a whole word, a cut relocation table
    for (int i = 0; i < 6; i++) { Bytes b = base; p32(b, 8 + i * 4, (uint32_t)b.size() + 1); char m[60]; snprintf(m, sizeof m, "section %d starting past the file", i); CHECK(bch(b) == BchStatus::BadHeader, m); }
    { Bytes b = base; p32(b, 8 + 11 * 4, (uint32_t)lay.rel_l + 2); CHECK(bch(b) == BchStatus::BadHeader, "a relocation table length that is not a whole number of words"); }
    { Bytes b = base; p32(b, 8 + 11 * 4, (uint32_t)lay.rel_l + 0x1000); CHECK(bch(b) == BchStatus::BadHeader, "a relocation table that runs past the file (it is not cut)"); }
    { Bytes b = base; p32(b, 8 + 11 * 4, 0xFFFFFFFCu); CHECK(bch(b) == BchStatus::BadHeader, "a relocation table length that wraps"); }
    // a relocation that points outside its source section
    { BchOpt o; o.reloc_loc_add = 0x1000; CHECK(bch(build_bch({a}, o)) == BchStatus::BadRelocation, "every relocation's location moved 4 KiB"); }
    { Bytes b = base; p32(b, lay.rel, g32(b, lay.rel) | 0x1FFFFFFu); CHECK(bch(b) == BchStatus::BadRelocation, "a location of 0x1FFFFFF words"); }
    { Bytes b = base; p32(b, lay.rel, 0x10000u | 7u << 29); CHECK(bch(b) == BchStatus::BadRelocation, "source section 7 (raw), location 0x10000 words: past the raw section's length"); }
    // content tables
    { BchOpt o; o.table_count_override = 70000; CHECK(bch(build_bch({a}, o)) == BchStatus::BadContents, "a texture count of 70000"); }
    { BchOpt o; o.table_count_override = 2000; CHECK(bch(build_bch({a}, o)) == BchStatus::BadContents, "a texture count whose table runs past the file"); }
    { Bytes b = base; p32(b, lay.cont + 3 * 12, 0xFFFFFFF0u); CHECK(bch(b) != BchStatus::Ok, "a texture table pointer that wraps (the relocated word is the offset, so this is past the file)"); }
    // the record, the blob, the registers, the data
    { BchOpt o; o.blob_words_delta = 1000; CHECK(bch(build_bch({a}, o)) == BchStatus::BadTexture, "a blob word count that runs past the file"); }
    { BchOpt o; o.blob_words_delta = -4; CHECK(bch(build_bch({a}, o)) == BchStatus::BadTexture, "a blob cut so that the address and format are missing"); }
    { BchTex t = a; t.no_dim = true; CHECK(bch(build_bch({t})) == BchStatus::BadTexture, "no size register"); }
    { BchTex t = a; t.no_addr = true; CHECK(bch(build_bch({t})) == BchStatus::BadTexture, "no address register"); }
    { BchTex t = a; t.no_fmt = true; CHECK(bch(build_bch({t}), &info) == BchStatus::Ok && info.textures[0].register_format == -1, "no format register is fine when the record has the format"); }
    { BchTex t = a; t.no_fmt = true; t.record_format = 99; CHECK(bch(build_bch({t})) == BchStatus::BadTexture, "no format register and a record format of 99"); }
    { BchTex t = a; t.record_format = 14; t.register_format = 14; CHECK(bch(build_bch({t})) == BchStatus::BadTexture, "format 14 in both"); }
    { BchTex t = a; t.record_format = 15; t.register_format = 0x1F; CHECK(bch(build_bch({t})) == BchStatus::BadTexture, "format 15 in the record and 15 in the register's low bits"); }
    { BchTex t = a; t.w = 0; CHECK(bch(build_bch({t})) == BchStatus::BadTexture, "width 0"); }
    { BchTex t = a; t.h = 12; CHECK(bch(build_bch({t})) == BchStatus::BadTexture, "height not a multiple of 8"); }
    { BchTex t = a; t.w = 2048; CHECK(bch(build_bch({t})) == BchStatus::BadTexture, "2048 wide"); }
    { BchOpt o; o.dim_override = 0xFFFFFFFF; CHECK(bch(build_bch({a}, o)) == BchStatus::BadTexture, "a size register of all ones (2047 x 2047)"); }
    { BchTex t = a; t.mips = 17; CHECK(bch(build_bch({t})) == BchStatus::BadTexture, "17 levels"); }
    { BchTex t = a; t.mips = 0; CHECK(bch(build_bch({t}), &info) == BchStatus::Ok && info.textures[0].mips == 1, "0 levels in the record means 1"); }
    { BchTex t = a; t.mips = 3; t.data_bytes = 128; CHECK(bch(build_bch({t})) == BchStatus::BadTexture, "three levels (192 bytes) where the raw section holds 128: the data must lie inside the raw section"); }
    { BchOpt o; o.addr_add = 0x100000; CHECK(bch(build_bch({a}, o)) == BchStatus::BadTexture, "an address past the file"); }
    { BchOpt o; o.addr_add = 0x0FFFFFF0u; CHECK(bch(build_bch({a}, o)) == BchStatus::BadTexture, "an address near 2^28 (the mask), with a size that would wrap in 32 bits"); }
    { BchOpt o; o.name_ptr_override = 0x100000; o.relocate_names = false; CHECK(bch(build_bch({a}, o)) == BchStatus::BadTexture, "a name pointer past the file"); }
    { Bytes b = base; for (size_t i = lay.str; i < lay.str + lay.str_l; i++) b[i] = 'x'; for (size_t i = lay.str + lay.str_l; i < b.size(); i++) b[i] = 'x'; CHECK(bch(b) != BchStatus::Ok, "a name with no end before the end of the file"); }
    { BchTex t = a; t.name = std::string(300, 'n'); CHECK(bch(build_bch({t})) == BchStatus::BadTexture, "a name over 255 bytes"); }
    // a record that reaches past the file: cut the file in the records
    { Bytes b = base; b.resize(lay.rec0 + 0x10); CHECK(bch(b) != BchStatus::Ok, "the file ends in the middle of a record"); }
}

static void test_bch_guards() {
    BchTex a; a.w = 16; a.h = 16; a.data_bytes = 128;
    BchLayout lay; Bytes base = build_bch({a}, BchOpt(), &lay);
    BchInfo info;
    { Bytes b = base; p32(b, 8 + 11 * 4, (uint32_t)lay.rel_l - 2); CHECK(bch(b) == BchStatus::BadHeader, "a relocation table length that is not a whole number of words, inside the file"); }
    { Bytes b = base; p32(b, 8 + 6 * 4, 0x10); p32(b, 8 + 11 * 4, 0); CHECK(bch(b) == BchStatus::BadContents, "a contents section too small for its fifteen entries"); }
    { Bytes b = base; p32(b, lay.table, 0x100000); CHECK(bch(b) == BchStatus::BadTexture, "a texture table entry pointing past the file"); }
    { Bytes b = base; size_t blob = lay.blob0; p32(b, blob + 12, g32(b, blob + 12) | 3u << 20); p32(b, blob + 24, (uint32_t)lay.raw); CHECK(bch(b) == BchStatus::BadTexture, "an address write whose extra values run past the blob (the word after it holds a valid address)"); }
    { BchTex t = a; t.style = 2; Bytes b = build_bch({t}, BchOpt(), &lay);
      CHECK(bch(b, &info) == BchStatus::Ok && info.textures[0].offset == lay.raw, "the address as the extra value of a consecutive write is relocated like any other word"); }
    { BchTex t = a; t.record_format = 14; t.register_format = 0x1C; CHECK(bch(build_bch({t}), &info) == BchStatus::Ok && info.textures[0].format == TexFormat::ETC1 && info.textures[0].register_format == 12, "the register's format is its low 4 bits"); }
    { BchOpt o; o.addr_add = 0xF0000000u; BchLayout l; Bytes b = build_bch({a}, o, &l);
      CHECK(bch(b, &info) == BchStatus::Ok && info.textures[0].offset == l.raw, "the top four bits of an address are not part of the offset"); }
}

static void test_guards_without_a_visible_result() {
    // These guards stop an out-of-bounds read; a plain build cannot see them, so the break check runs them under the sanitizer.
    { CtpkTex a; a.levels = {64}; Bytes b = build_ctpk({a}); b.resize(0x48); for (size_t i = 0x40; i < 0x48; i++) b[i] = 0; p32(b, 8, 0x40); p32(b, 12, 0); p32(b, 0x20, 0x44); p32(b, 0x20 + 4, 0); p32(b, 0x20 + 8, 0); b[0x20 + 20] = 16;
      CHECK(ctpk(b) == CtpkStatus::BadSpan, "16 levels whose size table would run past the end of the file"); }
    { uint32_t w, h; level_dims(16, 16, 40, &w, &h); CHECK(w == 8 && h == 8, "a level number over 31 is not shifted by that much"); }
}

static void test_texture_info() {
    uint32_t w, h;
    level_dims(256, 128, 0, &w, &h); CHECK(w == 256 && h == 128, "level 0 is the stored size");
    level_dims(256, 128, 3, &w, &h); CHECK(w == 32 && h == 16, "level 3 halves three times");
    level_dims(256, 128, 5, &w, &h); CHECK(w == 8 && h == 8, "level 5 of 256x128 is 8x4, stored 8x8");
    level_dims(16, 16, 2, &w, &h); CHECK(w == 8 && h == 8, "a level under 8 is stored 8");
    level_dims(16, 16, 40, &w, &h); CHECK(w == 8 && h == 8, "a huge level number does not shift out of range");
    level_dims(24, 24, 1, &w, &h); CHECK(w == 16 && h == 16, "12 is rounded up to 16");
    TextureInfo t; t.format = TexFormat::ETC1A4; t.width = 32; t.height = 32; t.mips = 3;
    // ETC1A4 is 8 bits a texel: 32x32 1024, 16x16 256, 8x8 64
    CHECK(compute_levels(&t) && t.level_size == std::vector<uint64_t>({1024, 256, 64}) && t.size == 1344, "32x32 ETC1A4 with 3 levels");
    t.mips = 0; CHECK(!compute_levels(&t), "0 levels");
    t.mips = 17; CHECK(!compute_levels(&t), "17 levels");
    t.mips = 1; t.width = 0; CHECK(!compute_levels(&t), "width 0");
    t.width = 2048; CHECK(!compute_levels(&t), "over the limit");
    uint64_t o, s; TextureInfo u; u.offset = 100; u.level_size = {10, 20, 30};
    CHECK(level_span(u, 0, &o, &s) && o == 100 && s == 10 && level_span(u, 2, &o, &s) && o == 130 && s == 30 && !level_span(u, 3, &o, &s), "level spans");
}

// ---------------------------------------------------------------------------------------------------------- the local check

static bool ends(const std::string& s, const char* e) { size_t n = strlen(e); return s.size() >= n && s.compare(s.size() - n, n, e) == 0; }

static int local_dump() {
    const char* path = getenv("ALBW_DUMP");
    if (!path) { printf("ALBW_DUMP is not set\n"); return 2; }
    albw_fs::RomFs fs;
    if (!fs.open(path)) { printf("cannot open the dump: %s\n", fs.error().c_str()); return 1; }
    albw_fs::GameFiles gf(&fs);
    std::map<std::string, long> fails, fmt, sizes, kinds;
    long files = 0, textures = 0, levels = 0, decoded = 0, mip_levels_extra = 0, unnamed_flim_tried = 0, overlaps = 0, cut = 0, fmt_disagree = 0;
    unsigned long long pixels = 0;
    auto decode_all = [&](const char* kind, const std::string& where, const Bytes& b, const std::vector<TextureInfo>& ts) {
        for (const TextureInfo& t : ts) {
            textures++;
            fmt[std::string(kind) + " " + albw_gfx::format_name(t.format)]++;
            sizes[std::string(kind) + " " + std::to_string(t.width) + "x" + std::to_string(t.height)]++;
            if (t.mips > 1) mip_levels_extra += t.mips - 1;
            if (t.record_format >= 0 && t.register_format >= 0 && t.record_format != t.register_format) fmt_disagree++;
            for (uint32_t l = 0; l < t.mips; l++) {
                levels++;
                uint64_t off, sz;
                uint32_t w, h;
                if (!level_span(t, l, &off, &sz) || off > b.size() || sz > b.size() - off) { fails["a level span outside the file"]++; continue; }
                level_dims(t.width, t.height, l, &w, &h);
                std::vector<uint8_t> out((size_t)w * h * 4);
                albw_gfx::DecodeStatus st = albw_gfx::decode(t.format, b.data() + off, (size_t)sz, w, h, out.data(), out.size());
                if (st != albw_gfx::DecodeStatus::Ok) { fails[std::string("decode: ") + albw_gfx::status_text(st)]++; continue; }
                decoded++;
                pixels += (unsigned long long)w * h;
            }
        }
        (void)where;
    };
    auto one = [&](const std::string& where, const Bytes& b, int hint) {   // hint: 1 named .bflim, 2 unnamed entry, 0 other
        if (b.size() >= 4 && !memcmp(b.data(), "BCH", 4)) {
            files++; kinds["BCH"]++;
            BchInfo bi;
            BchStatus st = bch_read(b.data(), b.size(), &bi);
            if (st == BchStatus::BadVersion) { kinds["BCH not read: version " + std::to_string(b[4]) + ""]++; return; }
            if (st != BchStatus::Ok) { fails[std::string("BCH: ") + bch_status_text(st)]++; return; }
            kinds["BCH version " + std::to_string(bi.version)]++;
            if (bi.cut_sections) cut++;
            std::vector<std::pair<uint64_t, uint64_t>> sp;
            for (const TextureInfo& t : bi.textures) sp.push_back({t.offset, t.size});
            std::sort(sp.begin(), sp.end());
            for (size_t i = 1; i < sp.size(); i++) if (sp[i - 1].first + sp[i - 1].second > sp[i].first) { overlaps++; break; }
            decode_all("BCH", where, b, bi.textures);
        } else if (b.size() >= 4 && !memcmp(b.data(), "CTPK", 4)) {
            files++; kinds["CTPK"]++;
            std::vector<TextureInfo> v;
            CtpkStatus st = ctpk_read(b.data(), b.size(), &v);
            if (st != CtpkStatus::Ok) { fails[std::string("CTPK: ") + ctpk_status_text(st)]++; return; }
            decode_all("CTPK", where, b, v);
        } else if (hint) {
            TextureInfo t; uint8_t fl;
            LimStatus st = lim_read(b.data(), b.size(), &t, &fl);
            if (st != LimStatus::Ok) { if (hint == 2) unnamed_flim_tried++; else fails[std::string("BFLIM: ") + lim_status_text(st)]++; return; }
            files++; kinds["BFLIM"]++;
            decode_all("BFLIM", where, b, {t});
        }
    };
    std::vector<std::string> list;
    fs.for_each_file([&](const std::string& p, uint64_t) { list.push_back(p); });
    for (const std::string& p : list) {
        auto f = fs.open_file(p);
        if (!f) continue;
        const bool archive = ends(p, ".szs") || ends(p, ".arc");
        const bool tex = ends(p, ".bch") || ends(p, ".ctpk") || ends(p, ".bflim");
        if (!archive && !tex) continue;
        Bytes raw((size_t)f->size());
        f->read_at(0, raw.data(), raw.size());
        if (tex) { one(p, raw, ends(p, ".bflim") ? 1 : 0); continue; }
        Bytes plain = raw;
        if (albw_fs::yaz0_is(raw.data(), raw.size()) && albw_fs::yaz0_decompress(raw.data(), raw.size(), 1u << 29, &plain) != albw_fs::Yaz0Status::Ok) { fails["archive decompress"]++; continue; }
        albw_fs::Sarc s;
        if (!s.open(std::make_shared<const Bytes>(plain))) { fails["archive open"]++; continue; }
        for (const albw_fs::SarcEntry& e : s.entries()) {
            Bytes b(s.data(e), s.data(e) + e.size);
            one(p + "#" + e.name, b, e.named ? (ends(e.name, ".bflim") ? 1 : 0) : 2);
        }
    }
    printf("texture files read: %ld; textures %ld; levels %ld (of which below the first: %ld); levels decoded %ld; pixels %llu\n", files, textures, levels, mip_levels_extra, decoded, pixels);
    for (auto& k : kinds) printf("  file kind %-20s %ld\n", k.first.c_str(), k.second);
    for (auto& k : fmt) printf("  format %-22s %ld\n", k.first.c_str(), k.second);
    for (auto& k : sizes) printf("  size %-22s %ld\n", k.first.c_str(), k.second);
    printf("BCH files with a section cut to the file: %ld; BCH files with overlapping texture spans: %ld; textures whose record and register formats differ: %ld; unnamed entries that are not BFLIM: %ld\n", cut, overlaps, fmt_disagree, unnamed_flim_tried);
    long total_fail = 0;
    for (auto& k : fails) { printf("  FAILED %-50s %ld\n", k.first.c_str(), k.second); total_fail += k.second; }
    printf("failures: %ld\n", total_fail);
    return total_fail ? 1 : 0;
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    SDL_Init(0);
    if (argc > 1 && !strcmp(argv[1], "local_dump")) return local_dump();
    struct T { const char* name; void (*fn)(); };
    static const T tests[] = {
        {"lim_formats", test_lim_formats},
        {"lim_refused", test_lim_refused},
        {"ctpk_reads", test_ctpk_reads},
        {"ctpk_refused", test_ctpk_refused},
        {"bch_reads", test_bch_reads},
        {"bch_refused", test_bch_refused},
        {"bch_guards", test_bch_guards},
        {"guards", test_guards_without_a_visible_result},
        {"texture_info", test_texture_info},
    };
    for (const T& t : tests) {
        bool want = argc < 2;
        for (int i = 1; i < argc; i++) want = want || !strcmp(argv[i], t.name);
        if (!want) continue;
        printf("test %s\n", t.name);
        t.fn();
    }
    printf("texture_files_tests: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
