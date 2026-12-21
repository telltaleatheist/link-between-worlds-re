// The SDK's larger shader object (gr_shader_full.h), decompiled by hand.
#include "game/sdk/gr_shader_full.h"

#include <cstring>

#include "game/common/not_ported.h"
#include "game/graphics/state_commands.h"
#include "game/sdk/gr_shader.h"
#include "platform/ctr/le_bytes.h"

namespace nn {
namespace gr {

namespace {

using albw::originalFaults;

using albw_ctr::le32;
using albw_ctr::le16;

// A shift by a register as the ARM does it: by the register's low byte, 32 or more giving 0.
uint32_t lsl(uint32_t v, uint32_t n) {
    n &= 0xFF;
    return n >= 32 ? 0 : v << n;
}

constexpr uint32_t kFiller = 0xEAD0FEAD;   // the word that pads a command list to an even length

// `bytes` bytes from `p` inside the binary ending at `end`, or a stop at `faultAt` (FIX (A)).
void need(const uint8_t* p, const uint8_t* end, uint64_t bytes, uint32_t faultAt, const char* what) {
    if (p > end || bytes > uint64_t(end - p))
        originalFaults(faultAt, what);
}

// A DVLE's table (its offset from the DVLE and its count at +off and +off+4), checked against the binary's end.
const uint8_t* table(const uint8_t* dvle, uint32_t off, uint32_t rowBytes, const uint8_t* end, uint32_t& rows,
                     uint32_t faultAt) {
    need(dvle, end, off + 8, faultAt, "a shader's table header past the end of the binary");
    rows = le32(dvle + off + 4);
    const uint64_t at = le32(dvle + off);
    if (at > uint64_t(end - dvle) || uint64_t(rows) * rowBytes > uint64_t(end - dvle) - at)
        originalFaults(faultAt, "a shader's table past the end of the binary");
    return dvle + at;
}

// 0x00562D5C: `n` words as writes to `reg` (the first word, the header, the rest, then a filler word when the count
// is even, so each write ends on an 8-byte boundary), in runs of at most 0x80 words. `word(i)` gives word i: the
// code's read from the binary's little-endian bytes, the descriptors' from the object's values.
template <class Word>
void writeBlock(std::vector<uint32_t>& out, uint32_t reg, Word word, uint32_t n) {
    // FIX (A): with no words the original copies 0xFFFFFFFC bytes (0x00110D44 given n * 4 - 4) and faults.
    if (n == 0)
        originalFaults(0x00562DAC, "a shader command block of no words: the copy's size wraps");
    for (uint32_t at = 0;;) {
        out.push_back(word(at));
        if (n > 0x80) {
            out.push_back(reg | 0x07FF0000u);
            for (uint32_t i = 1; i < 0x80; ++i)
                out.push_back(word(at + i));
            out.push_back(kFiller);
            at += 0x80;
            n -= 0x80;
            continue;
        }
        out.push_back(((0xFFF00000u + (n << 20)) | reg) | 0xF0000u);
        for (uint32_t i = 1; i < n; ++i)
            out.push_back(word(at + i));
        if (!(n & 1))
            out.push_back(kFiller);
        return;
    }
}

// 0x003CC61C, the output commands, is the same machine code as 0x003CA75C (nn::gr::Shader::writeOutputs, gr_shader.cpp)
// for the other object's layout: the two differ only in where the DVLE pointers sit (+0x0C here, +0x10 there) and in
// their jump tables' addresses (compared instruction by instruction). So it is run on a Shader carrying the fields it
// reads: the shaders, the chosen geometry shader (it tests it for a pair) and the binary's end (for its checks).
// Gives the number of words written: 0x26 for a vertex shader alone, 0x30 with a geometry shader, 0x32 when that
// shader's +0x14 is 1 and its +0x16 is not 0 (gr_shader.cpp's own count for a pair, Shader::setUp).
uint32_t writeOutputs(const FullShader& s, uint32_t* out, int32_t vertex, int32_t geometry) {
    Shader view;
    view.count = s.count;
    for (uint32_t i = 0; i < s.count; ++i)
        view.dvle[i] = s.dvle[i];
    view.vertexIndex = vertex;
    view.geometryIndex = geometry;
    view.binaryEnd = s.binaryEnd;
    view.writeOutputs(out, uint32_t(vertex), geometry);
    if (geometry < 0)
        return 0x26;
    const uint8_t* g = s.dvle[geometry];
    return g[0x14] == 1 && g[0x16] != 0 ? 0x32 : 0x30;
}

}  // namespace

// 0x003CC530
void FullShader::setUp(const uint8_t* binary, uint32_t size, int32_t vertex, int32_t geometry) {
    if (!binary)
        originalFaults(0x003CC53C, "no shader binary: its header is read through null");
    binaryEnd = binary + size;
    need(binary, binaryEnd, 8, 0x003CC53C, "a shader binary shorter than its header");
    count = binary[4];   // the low byte of the word at +4
    boolMask[0] = 0;
    boolMask[1] = 0;
    // FIX (A): the object has room for 32 shaders (+0x0C to +0x8B); past them the original writes over its own fields
    // from +0x8C.
    if (count > kMaxShaders)
        originalFaults(0x003CC574, "a shader binary with more than 32 shaders");
    const uint8_t* p = binary + 8;
    need(p, binaryEnd, 4 * uint64_t(count) + 0x18, 0x003CC560, "a shader binary's offsets past its end");
    for (uint32_t i = 0; i < count; ++i, p += 4) {
        const uint32_t at = le32(p);
        need(binary, binaryEnd, uint64_t(at) + 0x40, 0x003CC574, "a shader past the end of its binary");
        dvle[i] = binary + at;
    }
    // The DVLP: its code and the operand descriptors, each at an offset from the DVLP.
    const uint64_t codeAt = uint64_t(p - binary) + le32(p + 8);
    code = codeAt <= size ? binary + codeAt : nullptr;
    codeWords = le32(p + 0xC);
    const uint32_t n = le32(p + 0x14);
    descriptorCount = n;
    // FIX (A): room for 128 descriptors (+0x94 to +0x293); past them the original writes over its own fields.
    if (n > kMaxDescriptors)
        originalFaults(0x003CC5BC, "a shader binary with more than 128 operand descriptors");
    const uint64_t descAt = uint64_t(p - binary) + le32(p + 0x10);
    if (descAt > size || 8 * uint64_t(n) > size - descAt)
        originalFaults(0x003CC5AC, "operand descriptors past the end of the binary");
    for (uint32_t i = 0; i < n; ++i)
        descriptors[i] = le32(binary + descAt + 8 * i);
    const uint8_t saved = mode;
    writeConstants();
    geometryIndex = geometry;
    vertexIndex = vertex;
    if (geometry >= 0)
        mode = 3;
    // FIX (A): the original reads the pointer of whichever shader it is given; one the binary did not give is what the
    // object's memory held.
    if (vertex < 0 || vertex >= int32_t(count) || geometry >= int32_t(count))
        originalFaults(0x003CC5F8, "a shader chosen that the binary does not have");
    uint32_t words[0x32];
    outputWords = writeOutputs(*this, words, vertex, geometry);
    // A pair of 0x32 words runs over the count (written after it) and the first shader's first constant word.
    for (uint32_t i = 0; i < outputWords && i < kOutputWords; ++i)
        outputs[i] = words[i];
    if (outputWords > kOutputWords + 1)
        constants[0][0] = words[kOutputWords + 1];
    if (geometryIndex < 0)
        mode = saved;
}

// 0x003CD0F0
void FullShader::writeConstants() {
    for (uint32_t v = 0; v < count; ++v) {
        const uint8_t* d = dvle[v];
        uint32_t* out = constants[v];
        const bool geometry = d[6] != 0;
        const uint32_t base = geometry ? 0x290 : 0x2C0;
        const uint32_t intReg = base - 0xF;
        uint32_t& mask = boolMask[geometry ? 1 : 0];
        const uint32_t header = base | 0x80000000u | 0x3F0000u;
        uint32_t rows;
        const uint8_t* t = table(d, 0x18, 0x14, binaryEnd, rows, 0x003CD148);
        uint32_t words = 0;
        for (uint32_t r = 0; r < rows; ++r) {
            const uint16_t kind = le16(t + 0x14 * r);
            words += kind == 1 ? 2 : kind == 2 ? 6 : 0;
        }
        // FIX (A): each shader's block holds 0x24A words; past them the original writes into the next shader's (and
        // past the last, over the counts at +0x12868 and beyond the object).
        if (words > kConstantWords)
            originalFaults(0x003CD1D0, "a shader's constant commands past its block");
        for (uint32_t r = 0; r < rows; ++r) {
            const uint8_t* e = t + 0x14 * r;
            const uint16_t kind = le16(e);
            const uint32_t reg = le16(e + 2);
            if (kind == 0) {
                mask |= lsl(le32(e + 4) & 1, reg);
            } else if (kind == 1) {
                *out++ = le32(e + 4) | le32(e + 8) << 8 | le32(e + 0xC) << 16 | le32(e + 0x10) << 24;
                *out++ = (reg + intReg) | 0xF0000u;
            } else if (kind == 2) {
                const uint32_t x = le32(e + 4), y = le32(e + 8), z = le32(e + 0xC), w = le32(e + 0x10);
                *out++ = reg;
                *out++ = header;
                *out++ = ((z << 8) >> 24) | w << 8;
                *out++ = ((y >> 8) & 0xFFFFu) | z << 16;
                *out++ = (x & 0x00FFFFFFu) | y << 24;
                *out++ = kFiller;
            }
        }
        constantWords[v] = uint32_t(out - constants[v]);
    }
}

// 0x00562DFC. A name matches a symbol that starts with it and goes on with its end or a '.'. The symbol's first byte
// gives the register file: below 0x10 the inputs, to 0x6F the float uniforms (0x10 on), to 0x77 the ints (0x70 on),
// to 0x87 the bools (0x78 on); the registers kept are counted from the file's start.
bool FullShader::searchBindSymbol(BindSymbol& symbol, const char* name) const {
    const int32_t which = symbol.table == 1 ? geometryIndex : vertexIndex;
    // FIX (A): a shader the object does not hold is a pointer its memory held, or the count's word (geometry -1).
    if (which < 0 || which >= int32_t(count))
        originalFaults(0x00562E18, "a symbol looked up in a shader the object does not hold");
    const uint8_t* d = dvle[which];
    need(d, binaryEnd, 0x3C, 0x00562E18, "a shader's symbol table header past the end of the binary");
    const uint8_t* names = d + le32(d + 0x38);
    uint32_t rows;
    const uint8_t* entries = table(d, 0x30, 8, binaryEnd, rows, 0x00562E4C);
    const size_t length = std::strlen(name);   // 0x00103CBC
    for (uint32_t i = 0; i < rows; ++i) {
        const uint8_t* e = entries + 8 * i;
        const uint8_t* s = names + le32(e);
        // The comparison (0x0011629C) and the byte after the name, read only inside the binary (FIX (A)).
        bool same = true;
        for (size_t k = 0; k < length && same; ++k) {
            need(s + k, binaryEnd, 1, 0x00562E60, "a symbol's name past the end of the binary");
            same = s[k] == static_cast<uint8_t>(name[k]);
        }
        if (!same)
            continue;
        need(s + length, binaryEnd, 1, 0x00562E74, "a symbol's name past the end of the binary");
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

// 0x00562B24. The geometry stage's code is written whole; the vertex stage's at most 0x200 words.
void FullShader::makeFullCommand(std::vector<uint32_t>& out) const {
    uint32_t fixed[82];   // 0x003CD000 writes 82 words (state_commands.h)
    uint32_t* end = albw::display::fixedCommands(fixed, geometryIndex >= 0 ? 1 : 0, mode);   // 0x003CD000
    out.insert(out.end(), fixed, end);
    // FIX (A): the code is read only inside the binary; past it the original copies whatever follows.
    auto codeRun = [&](uint32_t words) {
        if (!code)
            originalFaults(0x00562D74, "a shader's code past the end of the binary");
        need(code, binaryEnd, 4 * uint64_t(words), 0x00562D74, "a shader's code past the end of the binary");
        return [this](uint32_t i) { return le32(code + 4 * i); };
    };
    auto descriptorWord = [this](uint32_t i) { return descriptors[i]; };
    auto constantsOf = [&](int32_t shader) {
        // FIX (A): the chosen shaders were checked by setUp; one set by hand since is not run.
        if (shader < 0 || shader >= int32_t(kMaxShaders))
            originalFaults(0x00562BCC, "a shader's constants read for a shader the object does not hold");
        out.insert(out.end(), constants[shader], constants[shader] + constantWords[shader]);
    };
    if (geometryIndex >= 0) {
        out.push_back(0);
        out.push_back(0x000F029B);
        writeBlock(out, 0x29C, codeRun(codeWords), codeWords);
        out.push_back(1);
        out.push_back(0x000F028F);
        out.push_back(0);
        out.push_back(0x000F02A5);
        writeBlock(out, 0x2A6, descriptorWord, descriptorCount);
        constantsOf(geometryIndex);
        out.push_back(boolMask[1] | 0x7FFF0000u);
        out.push_back(0x000F0280);
    }
    out.push_back(0);
    out.push_back(0x000F02CB);
    const uint32_t vertexWords = codeWords < 0x200 ? codeWords : 0x200;
    writeBlock(out, 0x2CC, codeRun(vertexWords), vertexWords);
    out.push_back(1);
    out.push_back(0x000F02BF);
    out.push_back(0);
    out.push_back(0x000F02D5);
    writeBlock(out, 0x2D6, descriptorWord, descriptorCount);
    constantsOf(vertexIndex);
    out.push_back(boolMask[0] | 0x7FFF0000u);
    out.push_back(0x000F02B0);
    out.push_back(mode == 3 ? 0x100 : 0);
    out.push_back(0x00020229);
    out.push_back(mode == 3 ? 0x100 : 0);
    out.push_back(0x00020253);
    out.insert(out.end(), outputs, outputs + (outputWords < kOutputWords ? outputWords : kOutputWords));
    // A pair of 0x32 words: the original copies its last two from the count and the first constant word.
    if (outputWords > kOutputWords) {
        out.push_back(outputWords);
        if (outputWords > kOutputWords + 1)
            out.push_back(constants[0][0]);
    }
}

// 0x00562F64
void FullShader::makeShaderCommand(std::vector<uint32_t>& out, bool fixed) const {
    if (fixed) {
        uint32_t words[82];   // 0x003CD000 writes 82 words (state_commands.h)
        uint32_t* end = albw::display::fixedCommands(words, geometryIndex >= 0 ? 1 : 0, mode);
        out.insert(out.end(), words, end);
    }
    auto constantsOf = [&](int32_t shader, uint32_t at) {
        // FIX (A): the chosen shaders were checked by setUp; one set by hand since is not run.
        if (shader < 0 || shader >= int32_t(kMaxShaders))
            originalFaults(at, "a shader's constants read for a shader the object does not hold");
        out.insert(out.end(), constants[shader], constants[shader] + constantWords[shader]);   // 0x00110D44
    };
    if (geometryIndex >= 0) {
        constantsOf(geometryIndex, 0x00562FC8);
        out.push_back(boolMask[1] | 0x7FFF0000u);
        out.push_back(0x000F0280);
    }
    constantsOf(vertexIndex, 0x0056302C);
    out.push_back(boolMask[0] | 0x7FFF0000u);
    out.push_back(0x000F02B0);
    out.push_back(mode == 3 ? 0x100 : 0);
    out.push_back(0x00020229);
    out.push_back(mode == 3 ? 0x100 : 0);
    out.push_back(0x00020253);
    out.insert(out.end(), outputs, outputs + (outputWords < kOutputWords ? outputWords : kOutputWords));
    // A pair of 0x32 words: the original copies its last two from the count and the first constant word.
    if (outputWords > kOutputWords) {
        out.push_back(outputWords);
        if (outputWords > kOutputWords + 1)
            out.push_back(constants[0][0]);
    }
}

}  // namespace gr
}  // namespace nn
