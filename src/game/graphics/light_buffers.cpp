// The lights' GPU buffers (light_buffers.h), decompiled by hand.
#include "game/graphics/light_buffers.h"

#include <cstddef>
#include <cstring>

#include "game/common/mem_copy.h"
#include "game/common/not_ported.h"
#include "game/graphics/state_commands.h"
#include "game/graphics/viewport.h"
#include "game/sdk/gr_render_parts.h"
#include "game/sead/heap.h"
#include "platform/ctr/le_bytes.h"

namespace albw {
namespace display {

namespace {

using albw_ctr::putLe16;
using albw_ctr::putLe32;

// The bytes before the table: its two list pairs and its rows (0x003FA4EC's sum, repeated in 0x003F9B70 and
// 0x003FA02C).
uint32_t tableSpan(uint32_t lights, uint32_t extra) {
    const uint32_t words = (extra + 15) & ~15u;
    return (((0xD0 * lights + ((words + 15) & ~15u)) << 1) + lights * 4) * 2 + (lights << 8);
}

void identity(uint8_t* at) {   // 0x003E2134's matrix, copied by 0x001119F4
    const float* const m = identityMatrix();
    for (int i = 0; i < 12; ++i) {
        uint32_t bits;
        std::memcpy(&bits, &m[i], 4);
        putLe32(at + 4 * i, bits);
    }
}

// A place in the block and its 3DS address; any other 3DS address in the block, before or after it, found from there.
struct Block {
    uint8_t* base;
    uint32_t base3ds;
    uint8_t* host(uint32_t at) const { return base + std::ptrdiff_t(int32_t(at - base3ds)); }
};

// 0x003FB500: `size` bytes at `alignment` from the cursor, the cursor moved past them; 0 for none.
uint32_t take(uint32_t& cursor, uint32_t size, uint32_t alignment) {
    if (!size)
        return 0;
    const uint32_t at = (cursor + alignment - 1) & ~(alignment - 1);
    cursor = at + size;
    return at;
}

// 0x003CBCDC: a light's lighting state (from its +0x04): eight 0x2C-byte parts (0x003CBC74), each numbered, and the
// flags after them.
void lightingState(uint8_t* x) {
    x[0] = x[1] = x[2] = 0;
    for (uint32_t i = 0; i < 8; ++i) {   // 0x003CBC74
        uint8_t* const p = x + 4 + 0x2C * i;
        static const uint8_t kBytes[16] = {0, 0, 0, 0, 0xFF, 0xFF, 0xFF, 0, 0, 0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
        for (uint32_t k = 0; k < 16; ++k)
            p[k] = kBytes[k];
        putLe32(p + 0x10, 0);
        putLe32(p + 0x14, 0);
        p[0x18] = 0;
        for (uint32_t k = 0x1C; k <= 0x28; k += 4)
            putLe32(p + k, 0);
    }
    for (uint32_t k = 0x184; k <= 0x18D; ++k)
        x[k] = 0;
    x[0x18E] = 1;
    x[0x18F] = 0;
    x[0x190] = 0;
    x[0x191] = 1;
    for (uint32_t k = 0x194; k <= 0x1AC; k += 4)
        x[k] = x[k + 1] = x[k + 2] = 0;
    for (uint32_t i = 0; i < 8; ++i) {
        x[0x164 + i] = 0;
        x[0x16C + i] = 0;
        x[0x174 + i] = 0;
        x[0x17C + i] = 0;
        x[4 + 0x2C * i] = uint8_t(i);
    }
}

// 0x003FA4EC: the table at `y` laid out from the block's start: its two list pairs, its rows (8 entries of 0x20 each)
// and two arrays of a pair of halfwords per row.
void buildTable(const Block& b, uint8_t* y, uint32_t lights, uint32_t extra, uint8_t flag) {
    const uint32_t words = (extra + 15) & ~15u;
    putLe32(y + 0x50, words);
    uint32_t cursor = b.base3ds;
    const uint32_t listBytes = 0xD0 * lights + words;
    for (uint32_t k = 0; k < 2; ++k) {
        uint8_t* const e = y + 8 + 0x20 * k;
        putLe32(e + 8, take(cursor, listBytes, 4));
        putLe32(e + 0xC, take(cursor, listBytes, 4));
    }
    const uint32_t rows = take(cursor, lights << 8, 4);
    putLe32(y + 0, rows);
    putLe32(y + 4, (lights << 8) >> 8);
    for (uint32_t i = 0; i < lights; ++i)
        if (rows + (i << 8))
            for (uint32_t j = 0; j < 8; ++j) {   // 0x003FA678
                uint8_t* const entry = b.host(rows + (i << 8) + 0x20 * j);
                entry[0x1C] = 0;
                entry[0x1D] = 0;
            }
    for (uint32_t k = 0; k < 2; ++k) {
        uint8_t* const e = y + 8 + 0x20 * k;
        const uint32_t at = take(cursor, lights * 4, 4);
        putLe32(e + 0, at);
        putLe32(e + 4, (lights * 4) >> 2);
        for (uint32_t i = 0; i < lights; ++i)
            if (at + 4 * i) {
                putLe16(b.host(at + 4 * i), 0);
                putLe16(b.host(at + 4 * i) + 2, 0);
            }
    }
    y[0x4C] = flag;
}

// Where the original faults laying out no block (the block at address 0): its first write at a small address. The
// first view is skipped (an element at address 0 is not made), and with nothing at all to write the original keeps the
// small addresses as its parts' pointers, which ours cannot hold: ours stops there too (FIX (A)).
uint32_t noBlockFault(const LightBufferParams& p) {
    if (p.table)
        return tableSpan(p.lights, p.extra) ? 0x003F9BD0 : 0x003FA518;
    if (p.views)
        return 0x003F9C74;
    if (p.lights)
        return 0x003F9D0C;
    if (p.envs)
        return 0x003F9DA8;
    if (p.commands)
        return 0x003F9DF0;
    return 0x003F9B70;
}

}  // namespace

uint32_t gIdentityGuard = 0;
float gIdentity[12];

// 0x003E2134
const float* identityMatrix() {
    if (!(gIdentityGuard & 1) && gIdentityGuard == 0) {   // 0x00100174: the guard taken
        gIdentityGuard = 1;
        static const float kIdentity[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
        for (int i = 0; i < 12; ++i)
            gIdentity[i] = kIdentity[i];
    }
    return gIdentity;
}

// 0x003FA02C
uint32_t lightBufferSize(const LightBufferParams& p) {
    const uint32_t table = p.table ? tableSpan(p.lights, p.extra) + 0x64 : 0;
    const uint32_t size = (uint32_t(p.views) + 1) * 0x6C + uint32_t(p.lights) * 0x278 + uint32_t(p.envs) * 0x218 + table;
    return p.commands ? size + 0x1D0 : size;
}

// 0x003F9B70
void LightBuffers::setUp(uint8_t* block, const LightBufferParams& p) {
    if (!block)
        originalFaults(noBlockFault(p), "no room for the lights' block: its parts written at small addresses");
    setUpAt(block, sead::Heap::address3ds(block), p);
}

void LightBuffers::setUpAt(uint8_t* block, uint32_t block3ds, const LightBufferParams& p) {
    const Block b{block, block3ds};
    uint32_t off = 0;
    if (p.table) {
        off = tableSpan(p.lights, p.extra);
        uint8_t* const y = block + off;
        putLe32(y + 0, 0);
        putLe32(y + 4, 0);
        for (uint32_t k = 0; k < 2; ++k) {   // 0x00100118 with 0x003FA688: seven words and a byte
            for (uint32_t w = 0; w < 0x1C; w += 4)
                putLe32(y + 8 + 0x20 * k + w, 0);
            y[8 + 0x20 * k + 0x1C] = 0;
        }
        putLe32(y + 0x48, 0);
        for (uint32_t w = 0x50; w <= 0x60; w += 4)
            putLe32(y + w, 0);
        table = y;
        buildTable(b, y, p.lights, p.extra, p.tableFlag);
        off += 0x64;
    }
    const uint32_t viewBytes = (uint32_t(p.views) + 1) * 0x6C;
    viewCount = viewBytes / 0x6C;
    views = block + off;
    for (uint32_t i = 0; i < viewCount; ++i) {
        uint8_t* const v = views + 0x6C * i;
        v[0] = 0;
        v[1] = 0;
        identity(v + 4);
        identity(v + 0x34);
        putLe32(v + 0x64, 0);
        putLe32(v + 0x68, 0);
    }
    off += viewBytes;
    const uint32_t lightBytes = uint32_t(p.lights) * 0x278;
    lightCount = lightBytes / 0x278;
    lights = block + off;
    for (uint32_t i = 0; i < lightCount; ++i) {
        uint8_t* const l = lights + 0x278 * i;
        l[0] = 0;
        lightingState(l + 4);
        for (uint32_t k = 0; k < 8; ++k)   // 0x00100118 with 0x003FC2D0: four words of -1 each (0x003E6760)
            for (uint32_t w = 0; w < 0x10; w += 4)
                putLe32(l + 0x1B4 + 0x10 * k + w, 0xFFFFFFFFu);
        putLe32(l + 0x234, 0xFF000000u);
        for (uint32_t w = 0x238; w < 0x278; w += 4)
            putLe32(l + w, 0);
    }
    off += lightBytes;
    const uint32_t envBytes = uint32_t(p.envs) * 0x218;
    envCount = envBytes / 0x218;
    envs = block + off;
    for (uint32_t i = 0; i < envCount; ++i) {
        uint8_t* const e = envs + 0x218 * i;
        for (uint32_t k = 0; k < 5; ++k)
            e[k] = 0;
        mem_clear(e + 8, 0x210);   // 0x00110490
    }
    off += envBytes;
    if (!p.commands)
        return;
    uint8_t* const z = block + off;
    putLe32(z + 0x0C, 0);
    putLe32(z + 0x10, 0);
    // Seven parts of 8 bytes from +0x14: a byte (0 for the first three, 1 after), 2, 0xFF, 0xFF, then a word 0.
    for (uint32_t k = 0; k < 7; ++k) {
        uint8_t* const q = z + 0x14 + 8 * k;
        q[0] = k < 3 ? 0 : 1;
        q[1] = 2;
        q[2] = 0xFF;
        q[3] = 0xFF;
        putLe32(q + 4, 0);
    }
    commands = z;
    const uint32_t start3ds = (b.base3ds + off + 0x5B) & ~0xFu;
    uint32_t* const start = reinterpret_cast<uint32_t*>(b.host(start3ds));
    uint32_t* out = lightingHeadCommands(start, true);   // 0x003CD350
    out = lightingEnableCommands(out, true);             // 0x003CBC1C
    nn::gr::Combiner combiner;                           // 0x003CD588
    combiner.stages[5].m04[0] = 0;
    combiner.stages[5].m0D[0] = 0;
    out = combinerCommands(combiner, out);               // 0x00563918
    StateBlock s;                                        // 0x003CBB00
    s.m5C = 0;
    if (p.blend)
        s.m00 = 1;
    out = cullCommands(s, out, false);             // 0x00561F74
    out = blendCommands(s, out, false);            // 0x00561EB4
    out = alphaTestCommands(s, out, false);        // 0x00561FF0
    out = depthRangeCommands(s, out, false, true); // 0x00562530
    out = logicOpCommands(s, out, false);          // 0x00562430
    out = stencilCommands(s, out, false);          // 0x00561E28
    out = depthCommands(s, out, false);            // 0x00562488
    out = writeMaskCommands(*s.m7C, out, true);    // 0x00562280
    out = padCommands(out, start);
    out = endCommands(out, true);                  // 0x003CC030
    putLe32(z + 0x10, uint32_t(out - start));
    putLe32(z + 0x0C, start3ds);
}

// 0x003FA6B0
void writeLightTableCommands(uint8_t* y) {
    const Block b{y, sead::Heap::address3dsOf(y)};
    uint8_t* const e = y + 8 + 0x20 * albw_ctr::le32(y + 0x48);
    const int32_t rows = int32_t(albw_ctr::le32(y + 4));
    uint32_t* a = reinterpret_cast<uint32_t*>(b.host(albw_ctr::le32(e + 8)));
    uint32_t* c = reinterpret_cast<uint32_t*>(b.host(albw_ctr::le32(e + 0xC)));
    uint32_t place = 0;
    for (int32_t i = 0; i < rows; ++i) {
        uint32_t* const first = a;
        for (uint32_t j = 0; j < 8; ++j) {
            const uint8_t* const s = b.host(albw_ctr::le32(y) + (uint32_t(i) << 8) + 0x20 * j);
            if (!s[0x1C])
                continue;
            *a++ = albw_ctr::le32(s);
            *c++ = albw_ctr::le32(s + 4);
            const uint32_t header = (0x144 + 0x10 * j) | (s[0x1D] ? 4u : 1u) << 20 | 0x800F0000u;
            *a++ = header;
            *c++ = header;
            *a++ = albw_ctr::le16(s + 8);
            *c++ = albw_ctr::le16(s + 0xA);
            if (s[0x1D]) {
                *a++ = albw_ctr::le32(s + 0xC);
                *c++ = albw_ctr::le32(s + 0x10);
                *a++ = albw_ctr::le32(s + 0x14);
                *c++ = albw_ctr::le32(s + 0x18);
            }
            *a++ = 0;
            *c++ = 0;
        }
        uint8_t* const row = b.host(albw_ctr::le32(e) + 4 * uint32_t(i));
        if (a == first) {
            putLe16(row + 2, 0);
            continue;
        }
        // Both lists padded by the count the first's length gives (they are the same length), then ended.
        const uint32_t bytes = (uint32_t(a - first) * 4 & ~3u) + 8;
        if (bytes & 0xF)
            for (uint32_t k = 4 - ((bytes >> 2) & 3); k; --k) {
                *a++ = 0;
                *c++ = 0;
            }
        a = endCommands(a, true);   // 0x003CC030
        c = endCommands(c, true);
        const uint32_t size = uint32_t(a - first) * 4 & ~3u;
        putLe16(row, uint16_t(place));
        place += size;
        putLe16(row + 2, uint16_t(size));
    }
    putLe32(e + 0x10, place);
    e[0x1C] = 1;
}

}  // namespace display
}  // namespace albw
