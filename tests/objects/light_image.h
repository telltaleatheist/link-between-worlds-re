// The light singleton (0x0016B550) and its buffers in the 3DS layout (tests/objects/startup_render.py, 'rlight',
// 'rlbuf' and 'rltab'). The bytes each writer marks are the ones the original writes (docs/render-task.md, "The light
// singleton").
#ifndef ALBW_TESTS_OBJECTS_LIGHT_IMAGE_H
#define ALBW_TESTS_OBJECTS_LIGHT_IMAGE_H

#include <cstring>
#include <vector>

#include "block_image.h"
#include "game/common/object_0070bb18.h"
#include "game/graphics/light_buffers.h"
#include "game/sead/heap.h"
#include "platform/ctr/le_bytes.h"
#include "sound_image.h"

namespace objtest {
namespace light_image {

using W = BlockImage::Writer;
using albw::display::LightBufferParams;
using albw::display::LightBuffers;

inline uint32_t a3(const void* p) { return p ? sead::Heap::address3dsOf(p) : 0; }

// What the set-up (0x003F9B70) writes of its object: its parts' places in `block` (a part with nothing in it may start
// at the block's end).
inline void bufferFields(W w, const LightBuffers& b, const LightBufferParams& p, const uint8_t* block) {
    const uint32_t base = sead::Heap::address3ds(block);
    auto at = [&](const uint8_t* q) { return base + uint32_t(q - block); };
    w.u32(0x00, at(b.lights));
    w.u32(0x04, b.lightCount);
    w.u32(0x08, at(b.envs));
    w.u32(0x0C, b.envCount);
    w.u32(0x40, at(b.views));
    w.u32(0x44, b.viewCount);
    if (p.commands)
        w.u32(0x60, at(b.commands));
    if (p.table)
        w.u32(0x64, at(b.table));
}

// What the set-up writes of its block: the bytes our set-up writes on two copies of the block, one filled with 0 and
// one with 0xFF, at the block's own 3DS address (the bytes the two copies agree on), with the block's values.
inline void bufferBlock(BlockImage& img, const uint8_t* block, uint32_t size, const LightBufferParams& p) {
    const uint32_t at = sead::Heap::address3ds(block);
    std::vector<uint8_t> zero(size, 0), ones(size, 0xFF);
    LightBuffers scratch;
    scratch.setUpAt(zero.data(), at, p);
    scratch.setUpAt(ones.data(), at, p);
    W w = img.block(block);
    for (uint32_t i = 0; i < size; ++i)
        if (zero[i] == ones[i])
            w.u8(i, block[i]);
}

// What 0x003FA6B0 writes of the table at `table` (inside `block`): its current pair's two lists from their starts, as
// many bytes as its rows' sizes add up to, each row's size (and the place of each row with one), and the pair's +0x10
// and +0x1C.
inline void tableCommands(BlockImage& img, const uint8_t* block, const uint8_t* table) {
    using albw_ctr::le16;
    using albw_ctr::le32;
    const uint32_t base = sead::Heap::address3ds(block);
    auto host = [&](uint32_t a) { return block + (a - base); };
    W w = img.block(block);
    auto mark = [&](uint32_t a, uint32_t n) {
        for (uint32_t i = 0; i < n; ++i)
            w.u8(a - base + i, *host(a + i));
    };
    const uint32_t y = base + uint32_t(table - block);
    const uint32_t e = y + 8 + 0x20 * le32(table + 0x48);
    const uint32_t total = le32(host(e + 0x10));
    if (total) {
        mark(le32(host(e + 8)), total);
        mark(le32(host(e + 0xC)), total);
    }
    for (int32_t i = 0; i < int32_t(le32(table + 4)); ++i) {
        const uint32_t row = le32(host(e)) + 4 * uint32_t(i);
        if (le16(host(row + 2)))
            mark(row, 2);
        mark(row + 2, 2);
    }
    mark(e + 0x10, 4);
    mark(e + 0x1C, 1);
}

// The singleton as its constructor (0x0016C9B0) leaves it with the lights cut, and the blocks it made.
inline void singleton(BlockImage& img, const albw::LightSingleton& s) {
    W w = img.block(&s);
    const uint32_t at = w.address();
    sound_image::disposer(w, 0x006EF60C, s.singletonDisposer);
    const LightBuffers& b = s.buffers;
    LightBufferParams p;
    p.views = 2;
    p.lights = 0x33;
    p.envs = 4;
    p.table = 1;
    W bw = w.sub(0x10);
    const uint8_t* const block = b.table - (a3(b.table) - albw_ctr::le32(b.table + 0x10));
    bufferFields(bw, b, p, block);
    for (uint32_t i = 0; i < 12; ++i)
        bw.f32(0x10 + 4 * i, b.mtx[i]);
    bw.f32(0x48, b.m48);
    bw.f32(0x4C, b.m4C);
    bw.u32(0x50, b.m50);
    bw.f32(0x58, b.m58);
    bw.f32(0x5C, b.m5C);
    bw.u32(0x60, 0);   // the commands' place (none here)
    bw.u32(0x68, b.m68);
    // +0x7C: the items' array (zeros until the items are made)
    w.u32(0x7C, uint32_t(s.items7CNum));
    w.u32(0x80, uint32_t(s.items7CMax));
    const uint32_t items = a3(s.items7CBlock);
    w.u32(0x84, s.items7C ? items + 32 * albw::Object70BB18Item::k3dsSize : 0);
    w.u32(0x88, s.items7CFree ? items : 0);
    w.u32(0x8C, items);
    if (s.items7CBlock) {
        W iw = img.block(s.items7CBlock);
        for (uint32_t i = 0; i < 32; ++i)
            iw.u32(i * 0x54, i < 31 ? items + (i + 1) * 0x54 : 0);
    }
    // +0x90: the entries' array over its own slots
    w.u32(0x90, uint32_t(s.m90));
    w.u32(0x94, uint32_t(s.m94));
    w.u32(0x98, at + 0x264);
    w.u32(0x9C, at + 0xA4);
    w.u32(0xA0, at + 0xA4);
    for (uint32_t i = 0; i < 8; ++i)
        w.u32(0xA4 + 0x38 * i, i < 7 ? at + 0xA4 + 0x38 * (i + 1) : 0);
    auto colorSet = [&](W c, const albw::LightColorSet& x) {
        c.u32(0, x.m00);
        c.f32(0x08, x.m08);
        c.f32(0x0C, x.m0C);
        c.f32(0x10, x.m10);
        c.u8(0x14, x.m14);
        c.u8(0x15, x.m15);
        c.u8(0x16, x.m16);
        c.u8(0x17, x.m17);
        for (uint32_t k = 0; k < 8; ++k)
            c.f32(0x18 + 4 * k, x.colors[k / 4][k % 4]);
    };
    for (uint32_t i = 0; i < 51; ++i)
        colorSet(w.sub(0x284 + 0x38 * i), s.colors284[i]);
    for (uint32_t i = 0; i < 6; ++i)
        colorSet(w.sub(0xDAC + 0x38 * i), s.colorsDAC[i]);
    for (uint32_t i = 0; i < 2; ++i) {
        W pw = w.sub(0xEFC + 0x38 * i);
        const albw::LightBlockPair& x = s.pairs[i];
        pw.u32(0, 0x006CEEEC);
        pw.u16(4, uint16_t(x.m04));
        pw.u16(6, uint16_t(x.m06));
        for (uint32_t k = 0; k < 6; ++k)
            pw.u32(8 + 4 * k, x.m08[k]);
        pw.u32(0x20, a3(x.m20));
        pw.u32(0x24, a3(x.m24));
        pw.u32(0x28, x.m28);
        pw.u32(0x2C, x.m2C);
        pw.f32(0x30, x.m30);
        pw.u8(0x34, x.m34);
        pw.u8(0x35, x.m35);
    }
    w.u32(0xF74, a3(s.mF74));
    w.u32(0xF78, s.mF78);
    w.f32(0xF7C, s.mF7C);
    w.f32(0xF80, s.mF80);
    w.f32(0xF84, s.mF84);
    w.f32(0xF88, s.mF88);
    for (uint32_t i = 0; i < 2; ++i)
        w.u32(0xF8C + 4 * i, s.heaps[i] ? s.heaps[i]->objectAddress3ds : 0);
    w.u8(0xF94, s.mF94);
    w.u8(0xF95, s.mF95);
    w.u32(0xF98, s.mF98);
    w.u8(0xFA4, s.mFA4);
    w.u8(0xFA5, s.mFA5);
    w.u8(0xFA6, s.mFA6);
    w.u8(0xFA7, s.mFA7);
    w.u8(0xFA8, s.mFA8);
    w.u8(0xFAB, s.mFAB);
    // the buffers' block (from the table's first list, the block's start): the set-up's bytes and the table's
    // commands
    if (b.table) {
        bufferBlock(img, block, albw::display::lightBufferSize(p), p);
        tableCommands(img, block, b.table);
    }
}

}  // namespace light_image
}  // namespace objtest

#endif
