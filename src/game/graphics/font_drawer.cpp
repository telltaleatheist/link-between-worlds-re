#include "game/graphics/font_drawer.h"

#include <cstring>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "game/common/not_ported.h"
#include "game/graphics/drawer_told.h"
#include "game/graphics/gpu_memory.h"
#include "game/graphics/viewport.h"
#include "game/sead/heap.h"

namespace albw {

namespace {

using nw::font::DispChar;
using nw::font::DispStringBuffer;
using namespace drawer_told;

// A command packet in the code's data, with its address (compared as the original compares the table's pointers).
struct Packet {
    uint32_t address;
    uint32_t size;
    const uint32_t* words;
    uint8_t stage;               // ours: which of the combiner's stages it sets, and how
    const CombinerStage* told;
};

// The packets the drawer copies when a texture's format or filter changes (0x006A8444 to 0x006A8504), and the draw
// packet 0x0041F43C ends each batch with (0x006A8164).
constexpr uint32_t k6A8444[6] = {0x0EE30EE3, 0x804F00C0, 0, 0, 0, 0};
constexpr uint32_t k6A845C[6] = {0x0EEF0EEF, 0x804F00C8, 0, 0, 0, 0};
constexpr uint32_t k6A8474[6] = {0x0EE30EE3, 0x804F00C8, 0, 0, 0, 0};
constexpr uint32_t k6A848C[6] = {0x0EE30EEE, 0x804F00C0, 2, 0, 0xFFFFFFFF, 0};
constexpr uint32_t k6A84A4[6] = {0x0EE30EEE, 0x804F00C8, 2, 0, 0xFFFFFFFF, 0};
constexpr uint32_t k6A84BC[6] = {0x0EE30EE3, 0x804F00C0, 2, 3, 0, 0x00010001};
constexpr uint32_t k6A84D4[6] = {0x0EE30EE3, 0x804F00C8, 0, 0x00030000, 0, 0x00010000};
constexpr uint32_t k6A84EC[6] = {0x0EE30EE3, 0x804F00C8, 2, 0x00030003, 0, 0x00010001};
constexpr uint32_t kDrawPacket[16] = {1, 0x00010253, 0, 0x00010245, 1, 0x000F022E, 1, 0x00010245,
                                      1, 0x000F0231, 0, 0x0008025E, 0, 0x0008025E, 0, 0x00010253};

// The same as our renderer is told them. A letter's sheet has its shape in its alpha, or with format 8 or 11 in its alpha alone.
constexpr uint8_t kConst = kSrcConstant, kTex = kSrcTexture0, kPrev = kSrcPrevious;
constexpr CombinerStage kSheet = {{kTex, kConst, kConst}, {kTex, kConst, kConst}, kOpReplace, kOpReplace, kClear};
constexpr CombinerStage kPass = {{kPrev, kConst, kConst}, {kPrev, kConst, kConst}, kOpReplace, kOpReplace, kClear};
constexpr CombinerStage kAlphaSheet = {{kConst, kConst, kConst}, {kTex, kConst, kConst}, kOpReplace, kOpReplace, kWhite, {kColorAlpha}};
constexpr CombinerStage kLinearColor = {{kTex, kConst, kConst}, {kTex, kConst, kConst}, kOpAddSigned, kOpReplace, kClear, {kColorAlpha}, 1, 1};
constexpr CombinerStage kLinearAlpha = {{kTex, kConst, kConst}, {kTex, kConst, kConst}, kOpReplace, kOpAddSigned, kClear, {}, 0, 1};
constexpr CombinerStage kLinearBoth = {{kTex, kConst, kConst}, {kTex, kConst, kConst}, kOpAddSigned, kOpAddSigned, kClear, {kColorAlpha}, 1, 1};

// 0x00714B38: two packets per kind (format 8 or 11 in bit 0, the linear filter in bit 1); 0x00714B78: one. Both are
// initialized data, written by no code.
constexpr Packet kPairs[4][2] = {
    {{0x006A8444, 0x18, k6A8444, 0, &kSheet}, {0x006A845C, 0x18, k6A845C, 1, &kPass}},
    {{0x006A848C, 0x18, k6A848C, 0, &kAlphaSheet}, {0, 0x18, nullptr, 0, nullptr}},
    {{0x006A84BC, 0x18, k6A84BC, 0, &kLinearColor}, {0x006A84D4, 0x18, k6A84D4, 1, &kLinearAlpha}},
    {{0, 0x18, nullptr, 0, nullptr}, {0x006A84EC, 0x18, k6A84EC, 1, &kLinearBoth}},
};
constexpr Packet kSingles[4] = {
    {0x006A8474, 0x18, k6A8474, 1, &kSheet}, {0x006A84A4, 0x18, k6A84A4, 1, &kAlphaSheet}, {0, 0x18, nullptr, 0, nullptr}, {0, 0x18, nullptr, 0, nullptr}};
constexpr Packet kNone[2] = {{0, 0, nullptr, 0, nullptr}, {0, 0, nullptr, 0, nullptr}};   // the stack entry the first comparison is against

// 0x003E35DC: `size` bytes at `data` flushed from the cache (FIX (A): the GSP's call is the renderer's).
void flushDataCache(const void* data, uint32_t size) {
    if (gpu::GpuDriver* d = gpu::State::instance().driver)
        d->flushDataCache(data, sead::Heap::address3ds(data), size);
}

bool sameColors(const uint32_t a[2], const uint32_t b[2]) { return a[0] == b[0] && a[1] == b[1]; }

}  // namespace

// 0x0041F270
void FontDrawerBase::buildTextCommands(const nw::font::CharWriter* writer, const nw::font::ShadowParams* shadow,
                                       uint8_t flags) {
    if (!writer)
        return;
    DispStringBuffer* b = writer->buffer;
    if (!b)
        return;
    b->commandCount = 0;
    b->drawn = 1;
    b->drawFlags = flags;
    b->built = true;
    if (!shadow) {
        b->flags = uint8_t(b->flags & ~1);
    } else {
        b->flags = uint8_t(b->flags | 1);
        b->shadowSet = true;
        b->shadowColors[0] = shadow->colors[0];
        b->shadowColors[1] = shadow->colors[1];
        b->shadowOffset[0] = shadow->offset[0];
        b->shadowOffset[1] = shadow->offset[1];
        b->shadowScale[0] = shadow->scale[0];
        b->shadowScale[1] = shadow->scale[1];
        b->shadowItalic = albw_f32_to_s16(shadow->italic);
    }
    if (uint32_t* start = b->commands) {
        if (told)
            told->begin_list();
        uint32_t* end = buildCommands(start, b);   // slot +0x1C
        if (told)
            told->end_list(start);
        b->commandCount = uint32_t(end - start);
    }
}

// 0x0041F3C0. The first float goes in the header's third word, the rest after it, and the last word is 0.
uint32_t* FontDrawerBase::loadUniforms(uint32_t* out, const float (*rows)[4], uint32_t index, uint32_t count) {
    constexpr uint32_t kReg = 0x000F02C0;   // 0x0041F438
    const uint32_t words = 4 + 4 * count;
    if (commandEnd && out + words > commandEnd)
        originalFaults(0x0041F3C0, "a text's commands past the end of their list: written over what follows");
    out[0] = (index & 0xFF) | 0x80000000;
    out[1] = kReg;
    out[2] = albw_f32_bits(rows[0][0]);
    out[3] = kReg | uint32_t(int32_t(kReg) >> 19) | (count * 0x400000u - 0x100000u);
    std::memcpy(out + 4, &rows[0][1], count * 16 - 4);   // 0x00110D44
    out[4 + 4 * count - 1] = 0;
    if (told) {
        Rows r{Stage::Vertex, uint8_t(index), std::vector<Row>(count)};
        for (uint32_t i = 0; i < 4 * count; ++i)   // a row of 32-bit floats is given its fourth number first
            r.rows[i / 4].v[3 - i % 4] = rows[i / 4][i % 4];
        tell(r);
    }
    return out + words;
}

// 0x0041F43C. The draw's first word gets 0x20 when the batch's vertices (12 bytes a vertex past 32) would end in the
// last 32 bytes of a 4 KB page from the rectangle drawer's vertex address (+0x28), which these drawers never set: on
// the 3DS that word is the heap's memory as it was, ours is 0 (docs/text.md).
uint32_t* FontDrawerBase::flush(uint32_t* out) {
    const uint32_t count = vertexCount();
    out = loadUniforms(out, vertices, 9, count);
    vertexCount() = 0;
    if (colorRowFlushed < colorRow) {
        out = loadUniforms(out, &uniforms[colorRowFlushed], colorRowFlushed + 0x20u, uint32_t(colorRow - colorRowFlushed));
        colorRow = 7;
        colorRowFlushed = 7;
    }
    if (texRowFlushed < texRow) {
        out = loadUniforms(out, &uniforms[0x20 + texRowFlushed], texRowFlushed + 0x40u, uint32_t(texRow - texRowFlushed));
        texRow = 0;
        texRowFlushed = 0;
    }
    if (commandEnd && out + 20 > commandEnd)
        originalFaults(0x0041F4F8, "a text's commands past the end of their list: written over what follows");
    const uint32_t k = count * 6 < 0x11 ? 0 : count * 12 - 0x20;
    out[0] = (((k + rect.vertexAddress) & 0xFFF) < 0xFE0 ? 0u : 0x20u) | 0x80000000;
    out[1] = 0x000F0227;   // 0x0041F544
    out[3] = 0x000F0228;
    out[2] = count * 6;
    std::memcpy(out + 4, kDrawPacket, 0x40);   // 0x006A8164
    tellDraw(count);
    return out + 20;
}

// 0x0041E840
void FontDrawerBase::setColors(const uint8_t* colors) {
    constexpr float k = 0.003921568859368563f;   // 1/255, 0x0041E914
    m5FC[3] = float(uint32_t(colorRow));
    float* r = uniforms[colorRow];
    float* q = uniforms[colorRow + 1];
    r[0] = float(uint32_t(colors[0])) * k;
    r[1] = float(uint32_t(colors[1])) * k;
    r[2] = float(uint32_t(colors[2])) * k;
    r[3] = float(uint32_t(colors[3])) * k;
    q[3] = float(uint32_t(colors[7])) * k;
    q[0] = float(uint32_t(colors[4])) * k;
    q[1] = float(uint32_t(colors[5])) * k;
    q[2] = float(uint32_t(colors[6])) * k;
    uniformsWritten[colorRow] = uniformsWritten[colorRow + 1] = true;
    colorRow = uint8_t(colorRow + 2);
}

// 0x0041F5E4's body (inlined in 0x0041E948): the base, each nonzero delta added in its unit (1/256, 1/16, 1/64 and,
// for a fourth component above 1.0 by its bits, 1/4).
void FontDrawerBase::appendVertex() {
    if (told)   // six corners of the shader's, moved by the matrix in the three rows from the base's first
        pieces.push_back({from, 6u * vertexCount(), 6, uint8_t(0x20 + albw_f32_to_u32(m5FC[0])), 3});
    float* v = vertices[vertexCount()];
    v[0] = m5FC[0];
    v[1] = m5FC[1];
    v[2] = m5FC[2];
    v[3] = m5FC[3];
    if (deltas[0])
        v[0] = albw_vfp_mla(v[0], float(uint32_t(deltas[0])), 0.00390625f);
    if (deltas[1])
        v[1] = albw_vfp_mla(m5FC[1], float(uint32_t(deltas[1])), 0.0625f);
    if (deltas[2])
        v[2] = albw_vfp_mla(m5FC[2], float(uint32_t(deltas[2])), 0.015625f);
    if (albw_f32_bits_s(m5FC[3]) > 0x3F800000 && deltas[3])
        v[3] = albw_vfp_mla(m5FC[3], float(uint32_t(deltas[3])), 0.25f);
    verticesWritten[vertexCount()] = true;
    vertexCount() = uint8_t(vertexCount() + 1);
}

void FontDrawerBase::tellDraw(uint32_t quads) {
    if (told)
        told->draw({Draw::InOrder, 0, 6 * quads, pieces});
    pieces.clear();
}

// 0x0041E948. The characters are taken a texture sheet at a time: the first not yet placed names the sheet, its
// texture's commands are written (the format's and filter's packets when they change, the sheet's address, its size
// and parameter when they change), then every character on that sheet is placed in order. A character's colors are
// the buffer's (the vertex's fourth component 5.0), the last ones set, or set into two new rows. The batch goes out
// when it is full or its rows are, and before the next sheet.
uint32_t* FontDrawerBase::buildCommands(uint32_t* out, DispStringBuffer* buffer) {
    const uint32_t n = buffer->charCount;
    if (n == 0)
        return out;
    commandEnd = buffer->commands ? buffer->commands + (buffer->commandBytes >> 2) : nullptr;
    m5FC[0] = 0.0f;   // 0x0041ED08
    deltas[0] = deltas[1] = deltas[2] = deltas[3] = 0;
    commandsBuilt = true;
    uint32_t current[2] = {buffer->colors[0], buffer->colors[1]};   // 0x00100118 with 0x003E6760, then 0x0010E3C4
    uint8_t* const bits = buffer->bits;
    texRow = 0;
    texRowFlushed = 0;
    colorRow = 7;
    colorRowFlushed = 7;
    std::memset(bits, 0, (n + 7) >> 3);
    if (buffer->bitsWritten < ((n + 7) >> 3))
        buffer->bitsWritten = (n + 7) >> 3;
    const bool single = (buffer->drawFlags & 2) != 0;     // one packet per kind
    const bool singles = (buffer->drawFlags & 1) != 0;    // from 0x00714B78 rather than 0x00714B38
    uint32_t lastFormat = 0xFFFFFFFF, lastParam = 0xFFFFFFFF, lastSize = 0, lastFilter = 0;
    const Packet* last = kNone;
    uint32_t searchFrom = 0, placed = 0, colorRowUsed = 0, sheet = 0;
    auto copyPacket = [&](const Packet& p) {
        if (!p.words)
            originalFaults(0x00110D7C, "a text's texture packet copied from address 0");   // in the copy
        if (commandEnd && out + (p.size >> 2) > commandEnd)
            originalFaults(0x0041EBD0, "a text's commands past the end of their list: written over what follows");
        std::memcpy(out, p.words, p.size);   // 0x00110D44
        out += (p.size & ~3u) >> 2;
        tellStage(p.stage, *p.told);
    };
    auto need = [&](uint32_t words, uint32_t at) {
        if (commandEnd && out + words > commandEnd)
            originalFaults(at, "a text's commands past the end of their list: written over what follows");
    };
    do {
        uint32_t i = searchFrom;
        while (bits[i >> 3] >> (i & 7) & 1)
            ++i;
        searchFrom = i + 1;
        const DispChar& first = buffer->chars[i];
        const nw::font::TextureObject* t = first.texture;
        const uint32_t address = (first.sheet & 0x7FFFu) * t->size8 + t->physical;
        if (sheet != address) {
            sheet = address;
            if (placed != 0 && vertexCount() != 0) {
                out = flush(out);
                current[0] = buffer->colors[0];
                current[1] = buffer->colors[1];
            }
            const uint32_t format = t->format;
            const uint32_t filter = first.sheet >> 15;
            if (lastFormat != format || lastFilter != filter) {
                lastFilter = filter;
                const uint32_t kind = uint32_t(format == 0xB || format == 8) | (filter & 1) << 1;
                if (single) {
                    const Packet* e = singles ? &kSingles[kind] : kPairs[kind];
                    if (last[0].address != e[0].address)
                        copyPacket(e[0]);
                    last = e;
                } else {
                    const Packet* e = kPairs[kind];
                    if (last[0].address != e[0].address)
                        copyPacket(e[0]);
                    if (last[1].address != e[1].address)
                        copyPacket(e[1]);
                    last = e;
                }
            }
            if (lastFormat != 0xFFFFFFFF) {
                need(4, 0x0041EC80);
                out[0] = 0;
                out[1] = 0x00200080;
                out[2] = 0;
                out[3] = 0;
                out += 4;
            }
            if (lastFormat != format) {
                need(2, 0x0041ECB4);
                lastFormat = format;
                out[0] = format;
                out[1] = 0x000F008E;
                out += 2;
                tell(TextureFormat{0, TexFormat(format)});
            }
            need(4, 0x0041ECD0);
            out[0] = 0x00011001;
            out[1] = 0x00040080;
            out[2] = address;
            out[3] = 0x000F0085;
            out += 4;
            tell(TextureImage{0, {address << 3}});
            const uint32_t size = uint32_t(t->height) | uint32_t(t->width) << 16;
            if (size != lastSize) {
                need(2, 0x0041ED40);
                lastSize = size;
                out[0] = size;
                out[1] = 0x000F0082;
                out += 2;
                tell(TextureSize{0, uint16_t(t->width), uint16_t(t->height)});
            }
            if (lastParam != t->param) {
                need(2, 0x0041ED70);
                lastParam = t->param;
                out[0] = t->param;
                out[1] = 0x000F0083;
                out += 2;
                tell(samplingOf(0, t->param));
            }
        }
        for (; i < n; ++i) {
            uint8_t& byte = bits[i >> 3];
            const uint8_t bit = uint8_t(1u << (i & 7));
            if (byte & bit)
                continue;
            const DispChar& c = buffer->chars[i];
            if ((c.sheet & 0x7FFFu) * c.texture->size8 + c.texture->physical != sheet)
                continue;
            if (sameColors(buffer->colors, c.colors)) {
                m5FC[3] = 5.0f;
            } else if (sameColors(current, c.colors)) {
                m5FC[3] = float(colorRowUsed);
            } else {
                colorRowUsed = colorRow;
                current[0] = c.colors[0];
                current[1] = c.colors[1];
                uint8_t bytes[8];
                std::memcpy(bytes, c.colors, 8);
                setColors(bytes);
            }
            const uint32_t t0 = texRow;
            const uint32_t t1 = (t0 + 1) & 0xFF;
            constexpr float c16384 = 6.103515625e-05f;
            m5FC[2] = float(t0 + 0x20);
            float* r = uniforms[0x20 + t0];
            r[0] = float(int32_t(c.tex[0])) * c16384;
            r[1] = 1.0f - float(int32_t(c.tex[1])) * c16384;
            r[2] = float(int32_t(c.tex[2])) * c16384;
            r[3] = 1.0f - float(int32_t(c.tex[3])) * c16384;
            texRow = uint8_t(t1);
            m5FC[1] = float(t1 + 0x20);
            float* q = uniforms[0x20 + t1];
            q[0] = float(int32_t(c.width)) * 0.0625f;
            q[1] = float(-int32_t(c.height)) * 0.0625f;
            q[2] = float(int32_t(c.x)) * 0.25f;
            q[3] = float(int32_t(c.y)) * 0.25f;
            uniformsWritten[0x20 + t0] = uniformsWritten[0x20 + t1] = true;
            texRow = uint8_t(t1 + 1);
            byte = uint8_t((byte & ~bit) | bit);
            ++placed;
            if (told)
                from = {Source::Text, told->object(buffer), i};
            appendVertex();
            if (vertexCount() > 0x16 || texRow > 0x1E || colorRow > 0x1E) {
                out = flush(out);
                current[0] = buffer->colors[0];
                current[1] = buffer->colors[1];
            }
        }
    } while (placed < n);
    if (vertexCount() != 0)
        out = flush(out);
    colorRow = colorRowFlushed = texRow = texRowFlushed = 0;
    if (buffer->m07 & 2) {
        out = display::padCommands(out, buffer->commands);
        need(2, 0x0041F238);
        out = display::endCommands(out, true);   // 0x003CC030
        flushDataCache(buffer->commands, uint32_t(out - buffer->commands) * 4);
    }
    commandEnd = nullptr;
    return out;
}

}  // namespace albw
