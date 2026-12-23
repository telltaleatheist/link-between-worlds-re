// The layout system's font rectangle drawer (font_rect_drawer.h), decompiled by hand.
#include "game/graphics/font_rect_drawer.h"

#include <cstring>

#include "game/common/mem_copy.h"
#include "game/common/not_ported.h"
#include "game/graphics/drawer_told.h"
#include "game/graphics/gpu_memory.h"
#include "game/sdk/gr_shader.h"
#include "game/sdk/gx.h"
#include "game/sead/heap.h"

namespace albw {
namespace font {

Allocator* gAllocators[2] = {nullptr, nullptr};

// 0x003FD6D8, with 0x00404350 for the first
void setAllocators(Allocator* first, Allocator* second) {
    gAllocators[0] = first;
    gAllocators[1] = second;
}

// 0x00404478. FIX (A): with no allocator the original calls through null.
void* allocate(uint32_t size, uint32_t alignment) {
    if (!gAllocators[1])
        originalFaults(0x00404488, "no font allocator: its vtable read through null");
    return gAllocators[1]->alloc(size, alignment & 0xFF, size);
}

// 0x00404138. FIX (A): with no allocator the original calls through null.
void* allocateFirst(uint32_t size, uint32_t alignment, std::size_t hostSize) {
    if (!gAllocators[0])
        originalFaults(0x00404148, "no font allocator: its vtable read through null");
    return gAllocators[0]->alloc(size, alignment & 0xFF, hostSize);
}

// 0x0040411C. FIX (A): with no first allocator the original calls through null.
void freeFirst(void* block) {
    if (!gAllocators[0])
        originalFaults(0x00404128, "no font allocator: its vtable read through null");
    gAllocators[0]->free(block);
}

void CommandBuffer::setUp(uint8_t* start, uint32_t start3ds, uint32_t size_, uint8_t m0C_, const uint8_t* blockEnd_) {
    const uint32_t pad = (4 - (start3ds & 3)) & 3;
    base = start ? start + pad : nullptr;
    m0C = m0C_;
    used = 0;
    size = (size_ - pad) & ~7u;
    blockEnd = blockEnd_;
}

// FIX (A): an append past the block (only from counts so large that the block's size wrapped) stops where the original
// writes on past it.
void CommandBuffer::append(const void* src, uint32_t n) {
    if (!base)
        originalFaults(0x003E6A1C, "commands appended through null");
    if (n > uint32_t(blockEnd - base) || used > uint32_t(blockEnd - base) - n)
        originalFaults(0x003E6A1C, "commands appended past their block");
    std::memcpy(base + used, src, n);
    used += n;
}

void CommandBuffer::align(uint32_t alignment) {
    const uint32_t to = (used + alignment - 1) & ~(alignment - 1);
    if (to > uint32_t(blockEnd - base))
        originalFaults(0x003E6A84, "commands' gap cleared past their block");
    mem_clr(base + used, to - used);
    used = to;
}

namespace {

// The shader file's words as 0x0041F33C and 0x004205A4 read them, from its start. FIX (A): a read past the file
// (a count or offset larger than the file) stops where the original reads on past it.
struct Shbin {
    const uint8_t* data;
    uint32_t size;

    uint32_t u32(uint32_t off, uint32_t pc) const {
        if (off > size || size - off < 4)
            originalFaults(pc, "the shader file read past its end");
        return uint32_t(data[off]) | uint32_t(data[off + 1]) << 8 | uint32_t(data[off + 2]) << 16 |
               uint32_t(data[off + 3]) << 24;
    }
    uint16_t u16(uint32_t off, uint32_t pc) const {
        if (off > size || size - off < 2)
            originalFaults(pc, "the shader file read past its end");
        return uint16_t(data[off] | data[off + 1] << 8);
    }
    // The program part (DVLP), after the header and its table of shader offsets.
    uint32_t program(uint32_t pc) const { return 8 + 4 * u32(4, pc); }
    // The first shader (DVLE).
    uint32_t shader(uint32_t pc) const { return u32(8, pc); }
};

// The words a count of instructions or descriptors takes: 0x84 for each full group of 0x80 (its 4-word header, its
// words, the pad to 8 bytes), and for what is left its words and header rounded to an even number.
uint32_t uploadWords(uint32_t n) {
    uint32_t words = (n >> 7) * 0x84;
    if (n & 0x7F)
        words += ((n & 0x7F) + 4) & ~1u;
    return words;
}

// What 0x0041F33C and 0x004205A4 add up: the commands' bytes for the file's code, descriptors and constants, plus
// `fixed`.
uint32_t commandBytes(const Shbin& f, uint32_t fixed, uint32_t pc) {
    const uint32_t p = f.program(pc);
    const uint32_t s = f.shader(pc);
    const uint32_t words = uploadWords(f.u32(p + 0xC, pc)) + uploadWords(f.u32(p + 0x14, pc));
    return (words + f.u32(s + 0x1C, pc) * 6) * 4 + fixed;
}

// 0x006A837C: the corners of a rectangle's two triangles.
constexpr int32_t kCorners[6] = {1, 0, 3, 3, 0, 2};

// 0x006A81A4 (0x140 bytes): the shader's start, before its code.
void shaderStart(uint32_t* w) {
    for (int i = 0; i < 80; ++i)
        w[i] = 0;
    w[1] = 0x00900251;
    w[13] = 0x01D00200;
    w[45] = 0x00010229;
    w[47] = 0x01D00200;
    w[79] = 0x00010244;
}

// 0x006A8394 (0x94 bytes): after the vertex buffer's place, the rest of the attribute buffers' set-up, cleared.
void vertexState(uint32_t* w) {
    for (int i = 0; i < 37; ++i)
        w[i] = 0;
    w[34] = 0x000F02BB;
    w[36] = 0x000F02BC;
}

// 0x006A8064 (0xD8 bytes): the draw state.
constexpr uint32_t kDrawState[54] = {
    0x00000001, 0x000F0111, 0x00000001, 0x000F0110, 0x00E40100, 0x000F0100, 0x76760000, 0x000F0101,
    0x00000000, 0x000F0104, 0x00000000, 0x000F00E0, 0x00000000, 0x000F008F, 0x00000001, 0x000F01C6,
    0x0000000F, 0x000F0112, 0x00000000, 0x000F0084, 0x00000000, 0x000F0094, 0x00000000, 0x000F009C,
    0x00000001, 0x000F008B, 0x00000000, 0x000F022A, 0x00000000, 0x00020229, 0x00000000, 0x00030253,
    0x00000000, 0x0002025E, 0x00000001, 0x000F025F, 0x0EEE0EEE, 0x804F00D8, 0x00000000, 0x00000000,
    0xFFFFFFFF, 0x00000000, 0x0DEF0DEF, 0x804F00F0, 0x00000000, 0x00040004, 0x00000000, 0x00000000,
    0x0FF00FF0, 0x804F00F8, 0x00000000, 0x00010001, 0x00000000, 0x00000000,
};

// The same as our renderer is told them: no lights and no fog, every pixel mixed by its alpha, and the combiner's last three stages, which
// turn the text's or picture's grey into a color between the black color (stage 4's) and the white one (stage 3's), times the corners' own.
void tellDrawState() {
    using namespace drawer_told;
    tellAlphaBlend();
    tell(AlphaTest{false, Compare::Never});
    tell(AlphaReference{0});
    tell(FogOn{false});
    tell(FogDirection{false});
    tell(CombinerBuffer{0, 0});
    tell(LightingOn{false});
    tell(ReadColor{true});
    for (uint8_t unit = 0; unit < 3; ++unit)
        tell(TextureLevels{unit, 0, 0, 0});
    tell(ShadowLookup{0, false});
    tell(FirstVertex{0});
    tell(Shape::Triangles);
    tellStage(3, {{kSrcConstant, kSrcConstant, kSrcConstant}, {kSrcConstant, kSrcConstant, kSrcConstant}});
    tellStage(4, {{kSrcPrevious, kSrcConstant, kSrcPreviousBuffer}, {kSrcPrevious, kSrcConstant, kSrcPreviousBuffer}, kOpInterpolate, kOpInterpolate, kClear});
    tellStage(5, {{kSrcPrimaryColor, kSrcPrevious, kSrcPrevious}, {kSrcPrimaryColor, kSrcPrevious, kSrcPrevious}, kOpModulate, kOpModulate, kClear});
}

// 0x006A813C (0x28 bytes): the tail.
constexpr uint32_t kTail[10] = {
    0x00000000, 0x803F0232, 0x3F000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000001, 0x000F0111, 0x00000001, 0x000F0110,
};

// 0x006A802C: the first output register component each output kind takes (the bytes past kind 8 are the next words',
// read as the original reads them).
constexpr uint8_t kFirstComponent[20] = {0x00, 0x04, 0x08, 0x0C, 0x10, 0x0E, 0x16, 0x12, 0x00, 0x00,
                                         0x00, 0x00, 0x50, 0x00, 0x6F, 0x80, 0x01, 0x00, 0x00, 0x00};

// 0x003E35DC: `size` bytes flushed from the cache (FIX (A): the GSP's call is the renderer's).
void flushDataCache(const void* data, uint32_t address, uint32_t size) {
    if (gpu::GpuDriver* d = gpu::State::instance().driver)
        d->flushDataCache(data, address, size);
    albw_gfx::record::tell_changed(data, nn::gx::virtualToPhysical(address), size);
}

}  // namespace

// 0x003FDFF4
void RectDrawer::setUp(const uint8_t* shbin, uint32_t size) {
    if (setUpDone)
        return;
    void* const b = allocate(blockSize(shbin, size), 4);   // 0x0041F33C, 0x00404478
    build(static_cast<uint8_t*>(b), b ? sead::Heap::address3ds(b) : 0, shbin, size);
    setUpDone = 1;
}

// 0x0041F33C
uint32_t RectDrawer::blockSize(const uint8_t* shbin, uint32_t size) {
    return commandBytes(Shbin{shbin, size}, 0xC18, 0x0041F350);
}

// 0x00420574. The original's check of +0x28 never finds it set: 0x003FDFF4, its only caller, sets both at once.
void RectDrawer::build(uint8_t* block_, uint32_t block3ds, const uint8_t* shbin, uint32_t size) {
    if (built)
        return;
    buildCommands(block_, block3ds, shbin, size);
    built = 1;
    m29 = 0;
}

// 0x004205A4
void RectDrawer::buildCommands(uint8_t* block_, uint32_t block3ds, const uint8_t* shbin, uint32_t size) {
    const Shbin f{shbin, size};
    block = block_;
    if (!block_)   // FIX (A): no room for the block
        originalFaults(0x004206B0, "no room for the font drawer's block: its vertices written through null");
    const uint32_t cmdBytes = commandBytes(f, 0x350, 0x004205C8);
    const uint8_t* const end = block_ + blockSize(shbin, size);
    commands.setUp(block_, block3ds, cmdBytes, 1, end);
    uint8_t* const tailStart = block_ + cmdBytes;
    tail.setUp(tailStart, block3ds + cmdBytes, kTailBytes, 1, end);

    // The vertices: for each rectangle, its two triangles' corners, each its rectangle's number, the corner's number,
    // 1 for an odd corner (else 0) and -1 for corners 2 and 3 (else 0).
    uint8_t* const vertices = tailStart + kTailBytes;
    const uint32_t vertices3ds = block3ds + cmdBytes + kTailBytes;
    if (uint32_t(end - vertices) < kVertexBytes)
        originalFaults(0x004206B0, "the font drawer's vertices written past its block");
    for (uint32_t r = 0; r < kRects; ++r)
        for (uint32_t k = 0; k < 6; ++k) {
            const int32_t c = kCorners[k];
            const float v[4] = {float(int32_t(r)), float(c), (c & 1) ? 1.0f : 0.0f,
                                uint32_t(c + 1) >= 3 ? -1.0f : 0.0f};
            std::memcpy(vertices + r * 0x60 + k * 0x10, v, 0x10);
        }
    flushDataCache(vertices, vertices3ds, kVertexBytes);   // 0x003E35DC

    using namespace drawer_told;
    if (told)
        told->begin_list();
    uint32_t start[80];
    shaderStart(start);
    commands.append(start, sizeof(start));

    // The code, in groups of up to 0x80 words: the group's first word's place (0x2CB), the first word and the rest
    // (0x2CC), padded to 8 bytes.
    const uint32_t p = f.program(0x00420704);
    const uint32_t code = p + f.u32(p + 8, 0x00420704);
    for (uint32_t i = 0; i < f.u32(p + 0xC, 0x00420714); ) {
        uint32_t n = f.u32(p + 0xC, 0x00420714) - i;
        if (n >= 0x80)
            n = 0x80;
        const uint32_t head[4] = {i, 0x000F02CB, f.u32(code + 4 * i, 0x00420744),
                                  ((n << 20) - 0x100000) | 0x000F0000 | 0x2CC};
        commands.append(head, 0x10);
        for (uint32_t k = 1; k < n; ++k) {
            const uint32_t word = f.u32(code + 4 * (i + k), 0x00420780);
            commands.append(&word, 4);
        }
        commands.align(8);
        i += n;
    }
    const uint32_t codeEnd[2] = {1, 0x000F02BF};
    commands.append(codeEnd, 8);

    // The operand descriptors, each its first word, in groups of up to 0x80 (0x2D5, 0x2D6), padded to 8 bytes.
    const uint32_t ops = p + f.u32(p + 0x10, 0x004207B0);
    for (uint32_t i = 0; i < f.u32(p + 0x14, 0x004207BC); ) {
        uint32_t n = f.u32(p + 0x14, 0x004207BC) - i;
        if (n >= 0x80)
            n = 0x80;
        const uint32_t head[4] = {i, 0x000F02D5, f.u32(ops + 8 * i, 0x00420800), 0x000F02D6 | ((n << 20) - 0x100000)};
        commands.append(head, 0x10);
        for (uint32_t k = 1; k < n; ++k) {
            const uint32_t word = f.u32(ops + 8 * (i + k), 0x00420830);
            commands.append(&word, 4);
        }
        commands.align(8);
        i += n;
    }

    // The shader's constants, each its register and its four 24-bit values packed in three words (0x2C0), whatever its
    // kind.
    const uint32_t s = f.shader(0x0042085C);
    const uint32_t consts = s + f.u32(s + 0x18, 0x0042085C);
    for (uint32_t i = 0; i < f.u32(s + 0x1C, 0x00420868); ++i) {
        const uint32_t e = consts + 0x14 * i;
        const uint32_t x = f.u32(e + 4, 0x004208C8), y = f.u32(e + 8, 0x004208AC), z = f.u32(e + 0xC, 0x00420898),
                       w = f.u32(e + 0x10, 0x00420898);
        const uint32_t words[6] = {uint32_t(f.u16(e + 2, 0x00420888) & 0xFF), 0x803F02C0,
                                   ((z << 8) >> 24) | (w << 8), (z << 16) | ((y << 8) >> 16),
                                   (x & 0x00FFFFFF) | (y << 24), 0};
        commands.append(words, 0x18);
        using nn::gr::fromF24;
        tell(Rows{Stage::Vertex, uint8_t(words[0]), {{{fromF24(x), fromF24(y), fromF24(z), fromF24(w)}}}});
    }

    // The vertex buffer's place (0x200, as a physical address in 8-byte units with its low four bits apart).
    const uint32_t physical = nn::gx::virtualToPhysical(vertices3ds);   // 0x001139F8
    const uint32_t aligned = physical & ~0xFu;
    const uint32_t place[7] = {aligned >> 3, 0x826F0200, 0x0000000F, 0, (physical - aligned) & 0x0FFFFFFF, 0,
                               0x10100000};
    commands.append(place, 0x1C);
    tell(Inputs{{{Input::Array, Input::Float, 4, physical, 16}}});
    uint32_t vstate[37];
    vertexState(vstate);
    commands.append(vstate, 0x94);
    const uint32_t entry[6] = {0, 0x00080229, 0xA0000000, 0x000B02B9, f.u32(s + 8, 0x00420988) | 0x7FFF0000,
                               0x000F02BA};
    commands.append(entry, 0x18);

    // The outputs: up to seven, each register's components numbered from its kind's first. The bytes are the original's
    // frame from sp+0x40: the map at +0x00, the kinds' masks at +0x20, the registers used at +0x28, so a kind past 7
    // marks a register used and a register of 8 writes the first kinds' masks. The bytes the original leaves as they
    // were (+0x1C, +0x2F to +0x33) are never read back.
    uint8_t frame[0x34];
    std::memset(frame, 0, sizeof(frame));
    for (int i = 0; i < 7; ++i)
        std::memset(frame + 4 * i, 0x1F, 4);
    uint8_t* const map = frame;
    uint8_t* const masks = frame + 0x20;
    uint8_t* const used = frame + 0x28;
    const uint32_t outs = s + f.u32(s + 0x28, 0x004209D4);
    auto outCount = [&] {
        const uint32_t n = f.u32(s + 0x2C, 0x004209E0);
        return n > 7 ? 7u : n;
    };
    if (f.u32(s + 0x2C, 0x004209E0) != 0) {
        uint32_t i = 0;
        do {
            const uint32_t e = outs + 8 * i;
            const uint16_t kind = f.u16(e, 0x00420A00);
            if (kind != 9) {
                const uint16_t reg = f.u16(e + 2, 0x00420A0C);
                const uint16_t mask = f.u16(e + 4, 0x00420A18);
                // FIX (A): a register past 0xB or a kind past 0x13 writes past the original's frame.
                if (reg > 0xB || kind > 0x13)
                    originalFaults(0x00420A10, "an output register or kind past the drawer's frame");
                used[reg] = 1;
                masks[kind] = uint8_t(mask);
                uint8_t c = kFirstComponent[kind];
                uint8_t* const m = map + 4 * reg;
                if (mask & 1)
                    m[0] = c++;
                if (mask & 2)
                    m[1] = c++;
                if (mask & 4)
                    m[2] = c++;
                if (mask & 8)
                    m[3] = c;
            }
            ++i;
        } while (outCount() > i);
    }
    uint32_t n = 0;
    for (int r = 0; r < 7; ++r)
        n += used[r] != 0;
    const uint32_t out1 = n - 1;
    const uint32_t outputs[14] = {f.u16(s + 0x12, 0x00420B34), 0x000F02BD, out1,  0x000F0251, 0, 0x000F0252, 0,
                                  0x000F0242, out1, 0x000F024A, out1, 0x0001025E, n, 0x000F004F};
    commands.append(outputs, 0x38);
    uint32_t first[2];
    std::memcpy(&first[0], map, 4);
    first[1] = 0x806F0050;
    commands.append(first, 8);
    commands.append(map + 4, 0x18);

    // Which kinds are written: three or more of the position's components (bit 0), color (bit 1), texture
    // coordinates 0, 1 and 2 (bits 8, 9, 10), their w (bit 16), and a quaternion or view (bit 24).
    const uint8_t pos = masks[0];
    const uint32_t posCount = (pos & 1 ? 1 : 0) + (pos & 2 ? 1 : 0) + (pos & 4 ? 1 : 0) + (pos & 8 ? 1 : 0);
    const uint32_t bits = (posCount >= 3 ? 1u : 0u) | (masks[2] ? 1u : 0u) << 1 | (masks[3] ? 1u : 0u) << 8 |
                          (masks[5] ? 1u : 0u) << 9 | (masks[6] ? 1u : 0u) << 10 | (masks[4] ? 1u : 0u) << 16 |
                          ((masks[7] || masks[1]) ? 1u : 0u) << 24;
    const uint32_t kinds[4] = {(bits & 0x00010700) ? 1u : 0u, 0x000F0064, bits, 0x000F006F};
    commands.append(kinds, 0x10);
    commands.append(kDrawState, sizeof(kDrawState));
    vertexAddress = aligned;
    tail.append(kTail, sizeof(kTail));
    if (told) {   // the file's shaders and descriptors as programOf wants them; all were read above but the shaders past the first
        std::vector<const uint8_t*> shaders;
        for (uint32_t i = 0; i < f.u32(4, 0x004205C8); ++i)
            shaders.push_back(shbin + f.u32(8 + 4 * i, 0x0042085C));
        std::vector<uint32_t> descriptors;
        for (uint32_t i = 0; i < f.u32(p + 0x14, 0x004207BC); ++i)
            descriptors.push_back(f.u32(ops + 8 * i, 0x00420830));
        tell(Shader{nn::gr::programOf(shaders.data(), uint32_t(shaders.size()), shbin + size, shbin + code, f.u32(p + 0xC, 0x00420714),
                                      descriptors.data(), uint32_t(descriptors.size())),
                    0, -1});
        tellDrawState();
        told->end_list(commands.base);
        told->begin_list();
        tell(InputValue{0, {{0, 0, 0, 1}}});
        told->end_list(tail.base);
    }
}

}  // namespace font
}  // namespace albw
