// The SDK's shader set-up, decompiled by hand (docs/shader.md, "The SDK's shader set-up").
#include "game/sdk/gr_shader.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "game/common/not_ported.h"
#include "platform/ctr/le_bytes.h"
#include "platform/gfx/record/draw_record.h"

namespace nn {
namespace gr {

namespace {

using albw_ctr::le32;
using albw_ctr::le16;

// A shift by a register as the ARM does it: by the register's low byte, 32 or more giving 0.
uint32_t lsl(uint32_t v, uint32_t n) {
    n &= 0xFF;
    return n >= 32 ? 0 : v << n;
}

constexpr uint32_t kUnused = 0x1F1F1F1F;   // an output map with no component

// A DVLE's table (offset and count at +off, +off+4), or a stop when it runs past the binary (FIX (A)).
const uint8_t* table(const uint8_t* dvle, uint32_t off, uint32_t rowBytes, const uint8_t* end, uint32_t& count,
                     uint32_t faultAt) {
    const uint8_t* t = dvle + le32(dvle + off);
    count = le32(dvle + off + 4);
    if (t < dvle || uint64_t(t - dvle) + uint64_t(count) * rowBytes > uint64_t(end - dvle))
        albw::originalFaults(faultAt, "a shader table past the end of the binary");
    return t;
}

}  // namespace

// 0x003CA554. The work buffer holds, in order: the operand descriptors, each shader's constant-command length, the
// constant commands, each vertex/geometry pair's output-command length, the output commands, then the offset
// tables. A constant takes 0 words (a bool), 2 (ints) or 6 (floats); a pair 0x26 words with no geometry shader,
// else 0x30, or 0x32 for a geometry shader whose +0x14 is 1.
void Shader::layOut(uint32_t* work) {
    // FIX (A): each table is checked against the work buffer's size (its caller's, from 0x00561964) before it is
    // written or read; past it the original works in whatever follows the buffer (docs/fixes.md).
    auto fits = [&](uint64_t words) {
        if (words > uint64_t(workEnd - work))
            albw::originalFaults(0x003CA554, "shader tables past the end of the work buffer");
    };
    fits(uint64_t(descriptorCount) + count);
    descriptors = work;
    constantWords = work + descriptorCount;
    uint32_t* p = constantWords + count;
    constantCommands = p;
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t rows;
        const uint8_t* t = table(dvle[i], 0x18, 0x14, binaryEnd, rows, 0x003CA5AC);
        uint32_t words = 0;
        for (uint32_t r = 0; r < rows; ++r) {
            const uint16_t kind = le16(t + 0x14 * r);
            words += kind == 1 ? 2 : kind == 2 ? 6 : 0;
        }
        constantWords[i] = words;
        p += words;
    }
    geometryCount = 0;
    for (uint32_t i = 0; i < count; ++i)
        geometryCount += dvle[i][6];
    pairWords = p;
    const uint32_t pairs = (count - geometryCount) * (geometryCount + 1);
    // The pairs are counted in a byte: past 256 their lengths are written over from the first, and the ones not
    // written are the work buffer's own words.
    fits(uint64_t(p - work) + pairs);
    uint8_t n = 0;
    for (uint32_t v = 0; v < count; ++v) {
        if (dvle[v][6] != 0)
            continue;
        pairWords[n++] = 0x26;
        for (uint32_t g = 0; g < count; ++g)
            if (dvle[g][6] != 0)
                pairWords[n++] = dvle[g][0x14] == 1 ? 0x32 : 0x30;
    }
    outputCommands = pairWords + pairs;
    // The lengths are added up two at a time with an 8-bit count of pairs, so only the low 9 bits of the number of
    // pairs count (one more when it is odd).
    uint64_t q = uint64_t(outputCommands - work);
    if (pairs != 0) {
        uint32_t i = 0;
        if (pairs & 1)
            q += pairWords[i++];
        for (uint32_t k = (pairs >> 1) & 0xFF; k != 0; --k, i += 2)
            q += uint64_t(pairWords[i]) + pairWords[i + 1];
    }
    fits(q + 2 * uint64_t(count) + 1 + pairs);
    constantOffsets = work + q;
    pairIndex = constantOffsets + count;
    pairOffsets = pairIndex + count + 1;
}

// 0x003CB134. The constant commands' offsets add up the lengths, two at a time (for an even count the first is
// done alone). The pair index gives each geometry shader its number from 1 and each vertex shader the first of its pairs.
void Shader::writeOffsets() {
    constantOffsets[0] = 0;
    uint32_t i = count <= 1 ? 0 : (1 & ~uint32_t(count));
    if (i == 1)
        constantOffsets[1] = constantWords[0];
    for (++i; int32_t(i) < int32_t(count); i += 2) {
        constantOffsets[i] = constantOffsets[i - 1] + constantWords[i - 1];
        constantOffsets[i + 1] = constantOffsets[i] + constantWords[i];
    }
    pairIndex[0] = 0;
    uint8_t geometry = 1, vertex = 0;
    for (uint32_t k = 1; k < uint32_t(count) + 1; ++k) {
        if (dvle[k - 1][6] != 0) {
            pairIndex[k] = geometry++;
        } else {
            pairIndex[k] = vertex;
            vertex = uint8_t(vertex + 1 + geometryCount);
        }
    }
    const uint32_t pairs = (count - geometryCount) * (geometryCount + 1);
    pairOffsets[0] = 0;
    if (pairs <= 1)
        return;
    uint32_t j = 1 & ~pairs;
    if (j == 1)
        pairOffsets[1] = pairWords[0];
    for (++j; j < pairs; j += 2) {
        pairOffsets[j] = pairOffsets[j - 1] + pairWords[j - 1];
        pairOffsets[j + 1] = pairOffsets[j] + pairWords[j];
    }
}

// 0x003CB3DC. Per shader, from its constants: a bool sets its register's bit in the shader's mask (+0xA4 for vertex
// shaders, +0xA8 for geometry shaders); ints become their four bytes and the write to register 0x2B1 (0x281) plus
// the register; floats the register, the header of a write to 0x2C0 (0x290), the four 24-bit values in three words
// and 0xEAD0FEAD.
void Shader::writeConstants() {
    uint32_t at = 0;
    for (uint32_t v = 0; int32_t(v) < int32_t(count); ++v) {
        const uint8_t* d = dvle[v];
        uint32_t* out = constantCommands + at;
        const bool geometry = d[6] != 0;
        const uint32_t base = geometry ? 0x290 : 0x2C0;
        const uint32_t intReg = base - 0xF;
        uint32_t& mask = boolMask[geometry ? 1 : 0];
        uint32_t rows;
        const uint8_t* t = table(d, 0x18, 0x14, binaryEnd, rows, 0x003CB458);
        const uint32_t header = base | 0x80000000u | 0x3F0000u;
        for (uint32_t r = 0; r < rows; ++r) {
            const uint8_t* e = t + 0x14 * r;
            const uint16_t kind = le16(e);
            const uint32_t reg = le16(e + 2);
            if (kind == 0) {
                mask |= lsl(le32(e + 4) & 1, reg);
            } else if (kind == 1) {
                *out++ = le32(e + 4) | le32(e + 8) << 8 | le32(e + 0xC) << 16 | le32(e + 0x10) << 24;
                *out++ = (reg + intReg) | 0xF0000;
            } else if (kind == 2) {
                const uint32_t x = le32(e + 4), y = le32(e + 8), z = le32(e + 0xC), w = le32(e + 0x10);
                *out++ = reg;
                *out++ = header;
                *out++ = ((z << 8) >> 24) | w << 8;
                *out++ = ((y >> 8) & 0xFFFF) | (z << 16);
                *out++ = (x & 0x00FFFFFF) | y << 24;
                *out++ = 0xEAD0FEAD;
            }
        }
        at += constantWords[v];
    }
}

// 0x005616A0, 0x00562DFC. A name matches a symbol that starts with it and goes on with its end or a '.'. The symbol's
// first byte gives the register file: below 0x10 the inputs, to 0x6F the float uniforms (0x10 on), to 0x77 the ints
// (0x70 on), to 0x87 the bools (0x78 on); the registers kept are counted from the file's start.
bool searchSymbol(const uint8_t* dvle, const uint8_t* binaryEnd, BindSymbol& symbol, const char* name, uint32_t at) {
    // FIX (A): the table and the names are read only inside the binary (docs/fixes.md).
    auto need = [&](const uint8_t* p, uint32_t bytes, uint32_t offset, const char* what) {
        if (p < dvle || p > binaryEnd || bytes > uint64_t(binaryEnd - p))
            albw::originalFaults(at + offset, what);
    };
    need(dvle, 0x3C, 0x20, "a shader's symbol table header past the end of the binary");
    const uint8_t* names = dvle + le32(dvle + 0x38);
    uint32_t rows;
    const uint8_t* entries = table(dvle, 0x30, 8, binaryEnd, rows, at + 0x50);
    const size_t length = std::strlen(name);   // 0x00103CBC
    for (uint32_t i = 0; i < rows; ++i) {
        const uint8_t* e = entries + 8 * i;
        const uint8_t* s = names + le32(e);
        bool same = true;   // 0x0011629C
        for (size_t k = 0; k < length && same; ++k) {
            need(s + k, 1, 0x64, "a symbol's name past the end of the binary");
            same = s[k] == static_cast<uint8_t>(name[k]);
        }
        if (!same)
            continue;
        need(s + length, 1, 0x78, "a symbol's name past the end of the binary");
        const signed char after = static_cast<signed char>(s[length]);
        if (after != 0 && after != '.')
            continue;
        symbol.name = reinterpret_cast<const char*>(s);
        const uint32_t word = le32(e + 4);
        const uint8_t first = uint8_t(word);
        const uint8_t last = uint8_t(word >> 16);
        symbol.first = first;
        symbol.last = last;
        if (first >= 0x88)
            return false;
        uint8_t base, kind;
        if (first >= 0x78) {
            base = 0x78;
            kind = 4;
        } else if (first >= 0x70) {
            base = 0x70;
            kind = 3;
        } else if (first >= 0x10) {
            base = 0x10;
            kind = 2;
        } else {
            return symbol.kind == 1;
        }
        symbol.first = uint8_t(first - base);
        symbol.last = uint8_t(last - base);
        return symbol.kind == kind;
    }
    return false;
}

// 0x003CA75C, 0x003CC61C. The output map (seven GPU registers 0x50 to 0x56, a byte per component, 0x1F for none) from
// the last stage's outputs: with a geometry shader whose +7 is set, the outputs both stages share first (numbered in
// order), then the geometry shader's others, then the vertex shader's; else the last stage's own table. Then the
// commands: the stages' entry points, output masks and counts, the map and the clock and texture-use registers.
void writeOutputCommands(uint32_t* out, const uint8_t* const* dvle, const uint8_t* binaryEnd, uint32_t vertex,
                         int32_t geometry, bool hasGeometry, uint32_t at) {
    struct Entry {
        uint16_t type, reg, mask, pad;
    };
    Entry e[64];   // the original's 0x200 bytes of stack (sp to sp+0x1FF; its output count follows, 0x003CA790)
    const uint8_t* last = dvle[hasGeometry ? uint32_t(geometry) : vertex];
    const uint8_t* vd = dvle[vertex];
    int32_t n = 0;
    auto add = [&](uint16_t type, uint16_t mask) {
        if (n >= 64)
            albw::originalFaults(at + 0x144, "more than 64 shader outputs: the stack table overflows");
        e[n] = {type, uint16_t(n), mask, 0};
        ++n;
    };
    auto unusable = [](uint16_t t) { return t >= 9 || t == 7; };
    if (hasGeometry && last[7] != 0) {
        uint32_t lc, vc;
        const uint8_t* lo = table(last, 0x28, 8, binaryEnd, lc, at + 0xD8);
        const uint8_t* vo = table(vd, 0x28, 8, binaryEnd, vc, at + 0x110);
        uint32_t lastMatched = 0, vertexMatched = 0;
        for (uint32_t i = 0; i < lc; ++i) {
            if (unusable(le16(lo + 8 * i)) || vc == 0)
                continue;
            // The original tests the type of the vertex shader's output i, not j: kept. FIX (A): when i is past the
            // vertex shader's table, that read stops at the binary's end.
            if (uint64_t(vo - vd) + 8 * uint64_t(i) + 2 > uint64_t(binaryEnd - vd))
                albw::originalFaults(at + 0x110, "a vertex shader output read past the end of the binary");
            for (uint32_t j = 0; j < vc; ++j) {
                if (unusable(le16(vo + 8 * i)) || le16(lo + 8 * i) != le16(vo + 8 * j))
                    continue;
                vertexMatched |= lsl(1, j);
                add(le16(lo + 8 * i), le16(lo + 8 * i + 4));
                lastMatched |= lsl(1, i);
            }
        }
        for (uint32_t i = 0; i < lc; ++i)
            if (!(lastMatched & lsl(1, i)) && !unusable(le16(lo + 8 * i)))
                add(le16(lo + 8 * i), le16(lo + 8 * i + 4));
        for (uint32_t j = 0; j < vc; ++j)
            if (!(vertexMatched & lsl(1, j)) && !unusable(le16(vo + 8 * j)))
                add(le16(vo + 8 * j), le16(vo + 8 * j + 4));
    } else {
        uint32_t lc;
        const uint8_t* lo = table(last, 0x28, 8, binaryEnd, lc, at + 0x278);
        if (lc > 64)
            albw::originalFaults(at + 0x2A4, "more than 64 shader outputs: the stack table overflows");
        for (uint32_t i = 0; i < lc; ++i)
            e[i] = {le16(lo + 8 * i), le16(lo + 8 * i + 2), le16(lo + 8 * i + 4), le16(lo + 8 * i + 6)};
        n = int32_t(lc);
    }

    uint32_t maps[7];
    uint32_t outCount = 0, outMask = 0, usesTexture = 0, flags = 0;
    auto put = [](uint32_t& map, uint32_t comp, uint32_t v) {
        map = (map & ~(0xFFu << (8 * comp))) | v << (8 * comp);
    };
    for (uint32_t r = 0; r < 7; ++r) {
        maps[r] = kUnused;
        for (int32_t k = 0; k < n; ++k) {
            uint32_t c = 0;
            for (uint32_t comp = 0; e[k].reg == r && comp < 4; ++comp) {
                if (!(e[k].mask & (1u << comp)))
                    continue;
                uint32_t v = 0x1F;
                switch (e[k].type) {
                case 0: v = c++; if (c == 2) flags |= 1; break;
                case 1: flags |= 0x1000000; v = 4 + c++; break;
                case 2: flags |= 2; v = 8 + c++; break;
                case 3: if (c < 2) v = 0xC + c++; usesTexture = 1; flags |= 0x100; break;
                case 4: usesTexture = 1; v = 0x10; flags |= 0x10000; break;
                case 5: if (c < 2) v = 0xE + c++; usesTexture = 1; flags |= 0x200; break;
                case 6: if (c < 2) v = 0x16 + c++; usesTexture = 1; flags |= 0x400; break;
                case 8: if (c < 3) v = 0x12 + c++; flags |= 0x1000000; break;
                default: break;
                }
                put(maps[r], comp, v);
            }
        }
        if (maps[r] != kUnused) {
            ++outCount;
            outMask |= 1u << r;
        }
    }

    uint32_t* p = out;
    if (hasGeometry) {
        // The vertex shader's own map, of which only the registers used are counted.
        uint32_t vc;
        const uint8_t* vo = table(vd, 0x28, 8, binaryEnd, vc, at + 0x4E0);
        uint32_t vertexCount = 0, vertexMask = 0;
        for (uint32_t r = 0; r < 16; ++r) {
            uint32_t map = kUnused;
            for (uint32_t k = 0; k < vc; ++k) {
                const uint8_t* o = vo + 8 * k;
                uint32_t c = 0;
                for (uint32_t comp = 0; le16(o + 2) == r && comp < 4; ++comp) {
                    if (!(le16(o + 4) & (1u << comp)))
                        continue;
                    uint32_t v = 0x1F;
                    switch (le16(o)) {
                    case 0: v = c++; break;
                    case 1: v = 4 + c++; break;
                    case 2: v = 8 + c++; break;
                    case 3: if (c < 2) v = 0xC + c++; break;
                    case 4: v = 0x10; break;
                    case 5: if (c < 2) v = 0xE + c++; break;
                    case 6: if (c < 2) v = 0x16 + c++; break;
                    case 8: if (c < 3) v = 0x12 + c++; break;
                    case 9: v = 0xFF; break;
                    default: break;
                    }
                    put(map, comp, v);
                }
            }
            if (map != kUnused) {
                ++vertexCount;
                vertexMask |= 1u << r;
            }
        }
        const uint8_t* g = dvle[geometry];
        const uint8_t mode = g[0x14];
        const uint32_t vertexLast = vertexCount - 1;
        *p++ = mode == 1 ? 0x80000000u : 0;
        *p++ = 0x000A0229;
        *p++ = 0;
        *p++ = 0x00030253;
        *p++ = (mode == 0 ? 0u : 0x100u) | vertexLast | 0x8000000u;
        *p++ = 0x000B0289;
        *p++ = le32(g + 8) | 0x7FFF0000u;
        *p++ = 0x000F028A;
        *p++ = outMask;
        *p++ = 0x000F028D;
        *p++ = le32(vd + 8) | 0x7FFF0000u;
        *p++ = 0x000F02BA;
        *p++ = vertexMask;
        *p++ = 0x000F02BD;
        *p++ = vertexLast;
        *p++ = 0x000F0251;
        *p++ = 0x76543210;
        *p++ = 0x000F028B;
        *p++ = 0xFEDCBA98;
        *p++ = 0x000F028C;
        uint32_t w = mode;
        if (mode == 1) {
            if (g[0x16] != 0) {
                *p++ = g[0x16] - 1u;
                *p++ = 0x00010254;
            }
        } else if (mode == 2) {
            w = 0x01000002u | uint32_t(g[0x15]) << 16 | (0xFFFFF000u + (vertexCount << 12)) |
                ((uint32_t(g[0x17]) << 8) - 0x100u);
        }
        *p++ = w;
        *p++ = 0x000F0252;
        *p++ = vertexLast;
        *p++ = 0x000F024A;
    } else {
        *p++ = 0;
        *p++ = 0x00080229;
        *p++ = 0;
        *p++ = 0x00010253;
        *p++ = 0xA0000000;
        *p++ = 0x000B0289;
        *p++ = le32(vd + 8) | 0x7FFF0000u;
        *p++ = 0x000F02BA;
        *p++ = outMask;
        *p++ = 0x000F02BD;
        *p++ = outCount - 1;
        *p++ = 0x000F0251;
        *p++ = 0;
        *p++ = 0x000F0252;
        *p++ = outCount - 1;
        *p++ = 0x000F024A;
    }
    *p++ = outCount - 1;
    *p++ = 0x0001025E;
    *p++ = outCount;
    *p++ = 0x000F004F;
    uint32_t used = 0;
    for (uint32_t k = 0; k < 7; ++k)
        if (maps[k] != kUnused) {
            *p++ = maps[k];
            *p++ = (used++ + 0x50) | 0xF0000;
        }
    // The registers left are given the maps from the count used on, as they are.
    for (uint32_t k = used; k < 7; ++k) {
        *p++ = maps[k];
        *p++ = (k + 0x50) | 0xF0000;
    }
    *p++ = usesTexture;
    *p++ = 0x000F0064;
    *p++ = flags;
    *p++ = 0x000F006F;
    if (hasGeometry) {
        *p++ = 0;
        *p++ = 0x0008025E;
    }
}

void Shader::writeOutputs(uint32_t* out, uint32_t vertex, int32_t geometry) {
    writeOutputCommands(out, dvle, binaryEnd, vertex, geometry, geometryIndex >= 0, 0x003CA75C);
}

// 0x003CA380. The DVLB: the number of DVLEs (its low byte) at +4, their offsets from +8, then the DVLP (code offset
// and words at +8 and +0xC, operand descriptors' offset and count at +0x10 and +0x14, from the DVLP). Every vertex
// shader gets its output commands alone and with each geometry shader, in order. +0x04 is the geometry shader of
// the pair being written while they are, then the one chosen; +0xA0 becomes 3 when one is chosen.
void Shader::setUp(const uint8_t* binary, size_t binarySize, int32_t vertex, int32_t geometry, uint32_t* work,
                   size_t workWords) {
    binaryEnd = binary + binarySize;
    workEnd = work + workWords;
    if (binarySize < 8)
        albw::originalFaults(0x003CA394, "a shader binary shorter than its header");
    count = uint8_t(le32(binary + 4));
    boolMask[0] = 0;
    boolMask[1] = 0;
    // FIX (A): the object has room for 32 shaders (+0x10 to +0x8F, stored at 0x003CA3C8); past them the original
    // writes over its own fields from +0x90 and, past 61, beyond the object's 0x104 bytes (made at 0x003FC928).
    if (count > kMaxShaders)
        albw::originalFaults(0x003CA3C8, "a shader binary with more than 32 shaders");
    const uint8_t* p = binary + 8;
    if (uint64_t(8) + 4 * uint64_t(count) + 0x18 > binarySize)
        albw::originalFaults(0x003CA3B4, "a shader binary's offsets past its end");
    for (uint32_t i = 0; i < count; ++i, p += 4) {
        dvle[i] = binary + le32(p);
        if (le32(p) > binarySize || binarySize - le32(p) < 0x40)
            albw::originalFaults(0x003CA3B4, "a shader past the end of its binary");
    }
    codeOffset = uint32_t(p - binary) + le32(p + 8);
    const uint64_t codeAt = uint64_t(p - binary) + le32(p + 8);
    code = codeAt <= binarySize ? binary + codeAt : nullptr;
    codeRoom = code ? uint32_t(binarySize - codeAt) : 0;
    codeWords = le32(p + 0xC);
    descriptorCount = le32(p + 0x14);
    const uint8_t* desc = p + le32(p + 0x10);
    if (desc < binary || uint64_t(desc - binary) + 8 * uint64_t(descriptorCount) > binarySize)
        albw::originalFaults(0x003CA414, "operand descriptors past the end of the binary");
    layOut(work);
    for (uint32_t i = 0; i < descriptorCount; ++i)
        descriptors[i] = le32(desc + 8 * i);
    const uint8_t saved = mA0;
    writeConstants();
    writeOffsets();
    vertexIndex = vertex;
    geometryIndex = geometry;
    // FIX (A): an index past the work buffer reads the pair index's entry from what follows it (docs/fixes.md); one
    // inside it reads the tables after the index there, as the original does.
    const uint64_t indexRoom = uint64_t(workEnd - pairIndex);
    if (uint32_t(vertex + 1) >= indexRoom)
        albw::originalFaults(0x003CA458, "a vertex shader index past the work buffer");
    if (uint32_t(geometry + 1) >= indexRoom)
        albw::originalFaults(0x003CA45C, "a geometry shader index past the work buffer");
    m8 = pairIndex[uint32_t(vertex + 1)] + pairIndex[uint32_t(geometry + 1)];
    if (geometry >= 0)
        mA0 = 3;
    // FIX (A): each pair's commands (0x26 words alone; 0x30 with a geometry shader, two more when its +0x14 is 1 and
    // +0x16 is not 0) are checked against the work buffer's end before they are written (docs/fixes.md).
    auto room = [&](uint64_t at, int32_t g) {
        const uint64_t words = g < 0 ? 0x26 : (dvle[g][0x14] == 1 && dvle[g][0x16] != 0) ? 0x32 : 0x30;
        if (uint64_t(outputCommands - work) + at + words > workWords)
            albw::originalFaults(0x003CA4B8, "a shader pair's commands past the end of the work buffer");
        return outputCommands + at;
    };
    uint64_t at = 0;
    uint8_t pair = 0;
    for (uint32_t v = 0; v < count; ++v) {
        if (dvle[v][6] != 0)
            continue;
        geometryIndex = -1;
        writeOutputs(room(at, -1), v, -1);
        at += pairWords[pair++];
        for (uint32_t g = 0; g < count; ++g) {
            if (dvle[g][6] == 0)
                continue;
            geometryIndex = int32_t(g);
            writeOutputs(room(at, int32_t(g)), v, int32_t(g));
            at += pairWords[pair++];
        }
    }
    geometryIndex = geometry;
    if (geometry < 0)
        mA0 = saved;
}

// 0x00561964. The shaders and the descriptors' count are read as setUp reads them; the size is setUp's layout
// (0x003CA554) in bytes: a pair takes 0x98 bytes with no geometry shader, else 0xC0, or 0xC8 when the geometry
// shader's +0x14 is 1. Unlike setUp's byte counter, this counts every pair.
uint32_t Shader::workBytes(const uint8_t* binary, size_t binarySize) {
    binaryEnd = binary + binarySize;
    if (binarySize < 8)
        albw::originalFaults(0x00561968, "a shader binary shorter than its header");
    count = uint8_t(le32(binary + 4));
    // FIX (A): the object's room for 32 shaders, as in setUp (docs/fixes.md).
    if (count > kMaxShaders)
        albw::originalFaults(0x00561994, "a shader binary with more than 32 shaders");
    if (uint64_t(8) + 4 * uint64_t(count) + 0x18 > binarySize)
        albw::originalFaults(0x00561980, "a shader binary's offsets past its end");
    const uint8_t* p = binary + 8;
    for (uint32_t i = 0; i < count; ++i, p += 4) {
        if (le32(p) > binarySize || binarySize - le32(p) < 0x40)
            albw::originalFaults(0x00561980, "a shader past the end of its binary");
        dvle[i] = binary + le32(p);
    }
    descriptorCount = le32(p + 0x14);

    // 0x005619AC
    uint32_t constants = 0;
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t rows;
        const uint8_t* t = table(dvle[i], 0x18, 0x14, binaryEnd, rows, 0x005619F8);
        for (uint32_t r = 0; r < rows; ++r) {
            const uint16_t kind = le16(t + 0x14 * r);
            constants += kind == 1 ? 2 : kind == 2 ? 6 : 0;
        }
    }
    uint32_t geometry = 0;
    for (uint32_t i = 0; i < count; ++i)
        geometry += dvle[i][6];
    const uint32_t pairs = (count - geometry) * (geometry + 1);
    uint32_t bytes = 4 * descriptorCount + 4 * count + 4 * constants + 4 * pairs;
    for (uint32_t v = 0; v < count; ++v) {
        if (dvle[v][6] != 0)
            continue;
        bytes += 0x98;
        for (uint32_t g = 0; g < count; ++g)
            if (dvle[g][6] != 0)
                bytes += dvle[g][0x14] == 1 ? 0xC8 : 0xC0;
    }
    return bytes + 4 * count + 4 * count + 4 + 4 * pairs;
}

namespace {

}  // namespace

float fromF24(uint32_t bits) {
    const uint32_t b = (bits >> 23 & 1) << 31 | (bits & 0x7FFFFF ? ((bits >> 16 & 0x7F) + 0x40) << 23 | (bits & 0xFFFF) << 7 : 0);
    float f;
    std::memcpy(&f, &b, 4);
    return f;
}

uint32_t programOf(const uint8_t* const* dvle, uint32_t count, const uint8_t* binaryEnd, const uint8_t* code, uint32_t codeWords,
                   const uint32_t* descriptors, uint32_t descriptorCount) {
    if (!albw_gfx::record::told)
        return 0;
    uint64_t hash = 0xCBF29CE484222325;   // FNV-1a, 64 bits
    const auto add = [&](uint32_t word) {
        for (int i = 0; i < 4; ++i, word >>= 8)
            hash = (hash ^ (word & 0xFF)) * 0x100000001B3;
    };
    const uint64_t room = code && code < binaryEnd ? uint64_t(binaryEnd - code) / 4 : 0;
    for (uint32_t i = 0; i < std::min<uint64_t>(codeWords, room); ++i)
        add(le32(code + 4 * i));
    for (uint32_t i = 0; i < descriptorCount; ++i)
        add(descriptors[i]);
    for (uint32_t i = 0; i < count; ++i) {
        add(dvle[i][6]);
        add(le32(dvle[i] + 8));
        uint32_t rows;
        const uint8_t* const outputs = table(dvle[i], 0x28, 8, binaryEnd, rows, 0);
        for (uint32_t r = 0; r < 2 * rows; ++r)
            add(le32(outputs + 4 * r));
    }
    char name[17];
    std::snprintf(name, sizeof name, "%016llx", static_cast<unsigned long long>(hash));
    return albw_gfx::record::told->program(name);
}

void tellShader(const uint8_t* const* dvle, uint32_t count, const uint8_t* binaryEnd, const uint8_t* code, uint32_t codeWords,
                const uint32_t* descriptors, uint32_t descriptorCount, int32_t vertex, int32_t geometry, const uint32_t boolMask[2]) {
    using namespace albw_gfx::record;
    if (!told)
        return;
    const uint32_t program = programOf(dvle, count, binaryEnd, code, codeWords, descriptors, descriptorCount);
    tell(albw_gfx::record::Shader{program, uint8_t(vertex), int8_t(geometry)});

    for (const Stage stage : {Stage::Geometry, Stage::Vertex}) {
        const int32_t which = stage == Stage::Geometry ? geometry : vertex;
        if (which < 0)
            continue;
        uint32_t rows;
        const uint8_t* const t = table(dvle[which], 0x18, 0x14, binaryEnd, rows, 0);
        for (uint32_t r = 0; r < rows; ++r) {
            const uint8_t* const e = t + 0x14 * r;
            const uint8_t reg = e[2];
            if (le16(e) == 1)
                tell(Loop{stage, reg, e[4], e[8], e[0xC]});
            else if (le16(e) == 2)
                tell(Rows{stage, reg, {{{fromF24(le32(e + 4)), fromF24(le32(e + 8)), fromF24(le32(e + 0xC)), fromF24(le32(e + 0x10))}}}});
        }
        tell(Switches{stage, uint16_t(boolMask[int(stage)])});
    }
}

namespace {

// 0x003CB2EC: the shader mode's commands (82 words): with a geometry shader 0x300, else the mode byte times 0x100,
// to 0x25E; register 0x251; two bursts of padding to 0x200 and the geometry flag (2) to 0x229 between them; the
// flag itself to 0x244.
uint32_t* writeModeCommands(uint32_t* out, bool geometry, uint8_t mode) {
    constexpr uint32_t kPad = 0xEAD0FEAD;
    *out++ = geometry ? 0x300 : uint32_t(mode) << 8;
    *out++ = 0x0002025E;
    *out++ = 0;
    *out++ = 0x00900251;
    for (int i = 0; i < 10; ++i)
        *out++ = kPad;
    *out++ = 0;
    *out++ = 0x01D00200;
    for (int i = 0; i < 30; ++i)
        *out++ = kPad;
    *out++ = geometry ? 2 : 0;
    *out++ = 0x00010229;
    *out++ = 0;
    *out++ = 0x01D00200;
    for (int i = 0; i < 30; ++i)
        *out++ = kPad;
    *out++ = geometry ? 1 : 0;
    *out++ = 0x00010244;
    using albw_gfx::record::Shape;
    albw_gfx::record::tell(geometry ? Shape::ForGeometry : Shape(mode & 3));
    return out;
}

// 0x00561600: `words` words from `from` loaded to the register `reg`, 0x80 a command: the first word, the header
// (the count less one from bit 20, the register), the rest, and a padding word when the count is even.
uint32_t* writeLoad(uint32_t* out, uint32_t reg, const uint8_t* from, uint32_t words) {
    for (;;) {
        if (words > 0x80) {
            std::memcpy(out, from, 4);
            out[1] = reg | 0x07FF0000;
            std::memcpy(out + 2, from + 4, 0x1FC);
            out[0x81] = 0xEAD0FEAD;
            out += 0x82;
            from += 0x200;
            words -= 0x80;
            continue;
        }
        // FIX (A): nothing to load copies 0xFFFFFFFC bytes (4 times the count less 4, 0x00561650) and the console
        // faults (docs/fixes.md).
        if (words == 0)
            albw::originalFaults(0x00561650, "a shader load of no words: 0xFFFFFFFC bytes copied");
        std::memcpy(out, from, 4);
        out[1] = ((words - 1) << 20) | reg | 0xF0000;
        std::memcpy(out + 2, from + 4, 4 * (words - 1));
        out += 1 + words;
        if (!(words & 1))
            *out++ = 0xEAD0FEAD;
        return out;
    }
}

}  // namespace

namespace {

// The words 0x00561600 writes for `n` words: 0x82 for each 0x80 but the last, then the rest, its header and a padding
// word when the rest is even.
uint64_t loadWords(uint32_t n) {
    const uint64_t chunks = n > 0x80 ? (uint64_t(n) - 1) / 0x80 : 0;
    const uint64_t rest = n - 0x80 * chunks;
    return 0x82 * chunks + 1 + rest + (rest % 2 == 0 ? 1 : 0);
}

}  // namespace

uint64_t Shader::shaderCommandWords(bool withMode) const {
    uint64_t n = withMode ? 82 : 0;
    if (geometryIndex >= 0)
        n += constantWords[geometryIndex] + 2;
    return n + constantWords[vertexIndex] + 2 + 4 + pairWords[m8];
}

uint64_t Shader::fullCommandWords() const {
    uint64_t n = 82 + 2 + loadWords(codeWords < 0x200 ? codeWords : 0x200) + 4 + loadWords(descriptorCount);
    if (geometryIndex >= 0)
        n += 2 + loadWords(codeWords) + 4 + loadWords(descriptorCount) + constantWords[geometryIndex] + 2;
    return n + constantWords[vertexIndex] + 2 + 4 + pairWords[m8];
}

// 0x005613D4. With a geometry shader its code (to 0x29C), descriptors (0x2A6), constants and bool uniforms (0x280)
// first; then the vertex shader's: code (0x2CC, 0x200 words at most), descriptors (0x2D6), constants and bools
// (0x2B0); then both stages' 0x229 and 0x253 bit (0x100 once a geometry shader is chosen) and the pair's outputs.
uint32_t* Shader::writeFullCommands(uint32_t* out) const {
    out = writeModeCommands(out, geometryIndex >= 0, mA0);
    const uint8_t* const desc = reinterpret_cast<const uint8_t*>(descriptors);
    if (geometryIndex >= 0) {
        *out++ = 0;
        *out++ = 0x000F029B;
        if (uint64_t(codeWords) * 4 > codeRoom)   // FIX (A): code past the binary's end (docs/fixes.md)
            albw::originalFaults(0x00561618, "shader code past the end of its binary");
        out = writeLoad(out, 0x29C, code, codeWords);
        *out++ = 1;
        *out++ = 0x000F028F;
        *out++ = 0;
        *out++ = 0x000F02A5;
        out = writeLoad(out, 0x2A6, desc, descriptorCount);
        const uint32_t g = uint32_t(geometryIndex);
        std::memcpy(out, constantCommands + constantOffsets[g], 4 * constantWords[g]);
        out += constantWords[g];
        *out++ = boolMask[1] | 0x7FFF0000;
        *out++ = 0x000F0280;
    }
    *out++ = 0;
    *out++ = 0x000F02CB;
    const uint32_t vertexCode = codeWords < 0x200 ? codeWords : 0x200;
    if (uint64_t(vertexCode) * 4 > codeRoom)   // FIX (A): code past the binary's end (docs/fixes.md)
        albw::originalFaults(0x00561618, "shader code past the end of its binary");
    out = writeLoad(out, 0x2CC, code, vertexCode);
    *out++ = 1;
    *out++ = 0x000F02BF;
    *out++ = 0;
    *out++ = 0x000F02D5;
    out = writeLoad(out, 0x2D6, desc, descriptorCount);
    const uint32_t v = uint32_t(vertexIndex);
    std::memcpy(out, constantCommands + constantOffsets[v], 4 * constantWords[v]);
    out += constantWords[v];
    *out++ = boolMask[0] | 0x7FFF0000;
    *out++ = 0x000F02B0;
    *out++ = mA0 == 3 ? 0x100 : 0;
    *out++ = 0x00020229;
    *out++ = mA0 == 3 ? 0x100 : 0;
    *out++ = 0x00020253;
    std::memcpy(out, outputCommands + pairOffsets[m8], 4 * pairWords[m8]);
    tellShader(dvle, count, binaryEnd, code, codeWords, descriptors, descriptorCount, vertexIndex, geometryIndex, boolMask);
    return out + pairWords[m8];
}

// 0x00561808: as 0x005613D4 without the code and descriptors.
uint32_t* Shader::writeShaderCommands(uint32_t* out, bool withMode) const {
    if (withMode)
        out = writeModeCommands(out, geometryIndex >= 0, mA0);
    if (geometryIndex >= 0) {
        const uint32_t g = uint32_t(geometryIndex);
        std::memcpy(out, constantCommands + constantOffsets[g], 4 * constantWords[g]);
        out += constantWords[g];
        *out++ = boolMask[1] | 0x7FFF0000;
        *out++ = 0x000F0280;
    }
    const uint32_t v = uint32_t(vertexIndex);
    std::memcpy(out, constantCommands + constantOffsets[v], 4 * constantWords[v]);
    out += constantWords[v];
    *out++ = boolMask[0] | 0x7FFF0000;
    *out++ = 0x000F02B0;
    *out++ = mA0 == 3 ? 0x100 : 0;
    *out++ = 0x00020229;
    *out++ = mA0 == 3 ? 0x100 : 0;
    *out++ = 0x00020253;
    std::memcpy(out, outputCommands + pairOffsets[m8], 4 * pairWords[m8]);
    tellShader(dvle, count, binaryEnd, code, codeWords, descriptors, descriptorCount, vertexIndex, geometryIndex, boolMask);
    return out + pairWords[m8];
}

}  // namespace gr
}  // namespace nn
