// A .bch resource's prepared file written out as the original leaves it (docs/bch.md, "Testing"): our loader keeps
// the file's bytes as read and a list of what each relocated word names; the original rewrites those words in place.
// This writes, from our objects, the words the original would have written: each relocated word into the file's block,
// the prepared file's object (0x34 bytes) and block A's list, all as 3DS numbers, so the blocks compare byte for byte.
// The later stories extend it with what the shader set-up, the textures and the models write.
#ifndef ALBW_TESTS_OBJECTS_BCH_IMAGE_H
#define ALBW_TESTS_OBJECTS_BCH_IMAGE_H

#include <cstdint>

#include "block_image.h"
#include "game/graphics/display.h"
#include "game/graphics/render_mgr.h"
#include "game/sdk/gx.h"
#include "game/sead/heap.h"

namespace objtest {

// The 3DS number a reference to a place in the file becomes (before any GPU form): the place's address plus the
// offset. Type 3's commands are the commands as read when they moved.
inline uint32_t bchAddress(const albw::display::BchPlace* s, const albw::display::BchRef& to, uint8_t type) {
    using namespace albw::display;
    const BchPlace& base = (type == 3 && s[kBchCommandsRead].isSet()) ? s[kBchCommandsRead] : s[to.section];
    return base.address3ds + to.offset;
}

// The word the original stores for a relocation (0x003FCE5C's second table).
inline uint32_t bchWord(const albw::display::BchPlace* s, const albw::display::BchRelocation& r) {
    const uint32_t vramPhysical = nn::gx::virtualToPhysical(albw::display::bankStart(0x20000));
    const uint32_t a = bchAddress(s, r.to, r.type);
    switch (r.type) {
    case 5:
    case 10:
        return nn::gx::virtualToPhysical(a) >> 3;
    case 6:
    case 8:
    case 11:
    case 13:
        return nn::gx::virtualToPhysical(a) - vramPhysical;
    case 7:
    case 12:
        return (nn::gx::virtualToPhysical(a) - vramPhysical) | 0x80000000u;
    case 14:
        return vramPhysical >> 3;
    default:
        return a;
    }
}

// The blocks a .bch resource's loader works in, listed so their bytes compare even when nothing is written to them:
// the resource, the file, the prepared file's object and the loader's heap blocks (block B's in VRAM is no block).
inline void listBchBlocks(BlockImage& image, const albw::display::BchResource& bch, const uint8_t* file) {
    using namespace albw::display;
    image.block(dynamic_cast<const void*>(&bch));
    if (file)
        image.block(file);
    if (bch.h3d)
        image.block(bch.h3d);
    for (int i : {kBchBlockA, kBchBlockB, kBchBlockBHeap})
        if (bch.sectionsSet && bch.sections[i].host)
            image.block(bch.sections[i].host);
}

// What 0x00233F4C writes up to its call of 0x003FCCF8: the resource's words for the parts, and the prepared file's
// +0x20 to +0x30 cleared.
inline void writeBchPlaced(BlockImage& image, const albw::display::BchResource& bch) {
    using namespace albw::display;
    const BlockImage::Writer w = image.block(dynamic_cast<const void*>(&bch));
    w.u32(0xC4, bch.h3d ? sead::Heap::address3ds(bch.h3d) : 0);
    w.u32(0xE0, bch.mE0);
    if (bch.sectionsSet) {
        for (uint32_t i = 0; i < 8; ++i)
            w.u32(0xE4 + 4 * i, bch.sections[i].address3ds);
        if (bch.sections[kBchCommandsRead].isSet())
            w.u32(0x104, bch.sections[kBchCommandsRead].address3ds);
        w.u32(0x108, bch.sections[kBchBlockBHeap].address3ds);
        w.u32(0x110, bch.dataRead.address3ds);
        w.u32(0x114, bch.dataExtRead.address3ds);
        w.u32(0x118, bch.commandsRead.address3ds);
        w.u8(0x11C, bch.moved);
    }
    w.u8(0x11D, bch.m11D);
    if (bch.h3d) {
        const BlockImage::Writer h = image.block(bch.h3d);
        for (uint32_t off = 0x20; off <= 0x30; off += 4)
            h.u32(off, 0);
    }
}

// What 0x003FCCF8 writes up to its call of 0x003FC8DC: each relocated word into the file (when `file` is given), the
// prepared file's object once the relocation passed, and block A's list.
inline void writeBchPrepared(BlockImage& image, const albw::display::BchResource& bch, const uint8_t* file) {
    using namespace albw::display;
    const H3dResource* h = bch.h3d;
    if (!h)
        return;
    const BchPlace* s = bch.sections;
    if (file) {
        for (const BchRelocation& r : h->relocations) {
            const BchPlace& where = (r.at.section == kBchCommands && s[kBchCommandsRead].isSet())
                                        ? s[kBchCommandsRead]
                                        : s[r.at.section];
            BlockImage::Writer(&image, where.address3ds + r.at.offset).u32(0, bchWord(s, r));
        }
    }
    if (h->filled) {
        const BlockImage::Writer w = image.block(h);
        for (uint32_t i = 0; i < kBchSectionCount; ++i)
            w.u32(4 * i, h->sections[i].address3ds);
        w.u32(0x28, h->appendStart.address3ds);
        w.u32(0x2C, sead::Heap::address3dsOf(h->header));
        w.u32(0x30, h->contents.address3ds);
    }
    if (!h->appended.empty() && s[kBchBlockA].host) {
        const BlockImage::Writer a = image.block(s[kBchBlockA].host);
        for (size_t i = 0; i < h->appended.size(); ++i)
            a.u32(uint32_t(4 * i), bchAddress(s, h->appended[i], 0));
    }
}

}  // namespace objtest

#endif
