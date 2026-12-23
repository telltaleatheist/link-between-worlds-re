// A .bch resource's prepared file written out as the original leaves it (docs/bch.md, "Testing"): our loader keeps
// the file's bytes as read and a list of what each relocated word names; the original rewrites those words in place.
// This writes, from our objects, the words the original would have written: each relocated word into the file's block,
// the prepared file's object (0x34 bytes) and block A's list, all as 3DS numbers, so the blocks compare byte for byte.
// The shader set-up's objects, work buffers, command lists and record words are written as well (writeBchSetUp); the
// later stories extend it with what the textures and the models write.
#ifndef ALBW_TESTS_OBJECTS_BCH_IMAGE_H
#define ALBW_TESTS_OBJECTS_BCH_IMAGE_H

#include <cstdint>

#include "block_image.h"
#include "game/graphics/bch_animation.h"
#include "game/graphics/bch_model.h"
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
    w.u32(0xE0, bch.fallback ? sead::Heap::address3dsOf(dynamic_cast<const void*>(bch.fallback)) : 0);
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

// The words setUp (0x003CA380) writes into its work buffer, each from ours: the descriptors, the constants' lengths
// and commands, the pairs' lengths (counted in a byte), each pair's commands in setUp's order, and the offset tables.
inline void writeShaderWork(BlockImage& image, const nn::gr::Shader& sh) {
    auto words = [&](const uint32_t* from, uint64_t n) {
        if (n)
            BlockImage::Writer(&image, sead::Heap::address3dsOf(from)).bytes(0, from, uint32_t(4 * n));
    };
    const uint32_t count = sh.count;
    words(sh.descriptors, sh.descriptorCount);
    words(sh.constantWords, count);
    words(sh.constantCommands, uint64_t(sh.pairWords - sh.constantCommands));
    const uint32_t pairs = (count - sh.geometryCount) * (sh.geometryCount + 1);
    words(sh.pairWords, pairs < 0x100 ? pairs : 0x100);
    uint64_t at = 0;
    uint8_t pair = 0;
    for (uint32_t v = 0; v < count; ++v) {
        if (sh.dvle[v][6] != 0)
            continue;
        words(sh.outputCommands + at, 0x26);
        at += sh.pairWords[pair++];
        for (uint32_t g = 0; g < count; ++g) {
            if (sh.dvle[g][6] == 0)
                continue;
            words(sh.outputCommands + at, sh.dvle[g][0x14] == 1 && sh.dvle[g][0x16] != 0 ? 0x32 : 0x30);
            at += sh.pairWords[pair++];
        }
    }
    words(sh.constantOffsets, count ? count : 1);
    words(sh.pairIndex, count + 1);
    words(sh.pairOffsets, pairs ? pairs : 1);
}

// What 0x003FC8DC writes for one shader record: the object in block A, the work buffer, the three lists in block B
// and the record's words in the file (the lists' addresses moved to block B in VRAM as the original moves them).
inline void writeBchShader(BlockImage& image, const albw::display::BchResource& bch,
                           const albw::display::BchShaderSetUp& r) {
    using namespace albw::display;
    const BchPlace* s = bch.sections;
    const BchShaderObject& o = *r.object;
    const nn::gr::Shader& sh = o.shader;
    const uint32_t binary3ds = sead::Heap::address3dsOf(r.binary);
    const BlockImage::Writer w(&image, s[kBchBlockA].address3ds + r.objectAt);
    w.u32(0x00, uint32_t(sh.vertexIndex));
    w.u32(0x04, uint32_t(sh.geometryIndex));
    w.u32(0x08, sh.m8);
    w.u8(0x0C, sh.count);
    for (uint32_t i = 0; i < sh.count; ++i)
        w.u32(0x10 + 4 * i, binary3ds + uint32_t(sh.dvle[i] - r.binary));
    w.u32(0x90, binary3ds + sh.codeOffset);
    w.u32(0x94, sh.codeWords);
    w.u32(0x98, sead::Heap::address3dsOf(sh.descriptors));
    w.u32(0x9C, sh.descriptorCount);
    w.u8(0xA0, sh.mA0);
    w.u32(0xA4, sh.boolMask[0]);
    w.u32(0xA8, sh.boolMask[1]);
    const uint32_t* const tables[] = {sh.outputCommands, sh.pairWords,       sh.constantCommands, sh.constantWords,
                                      nullptr,           sh.constantOffsets, sh.pairIndex,        sh.pairOffsets};
    for (uint32_t i = 0; i < 8; ++i)
        w.u32(0xAC + 4 * i, tables[i] ? sead::Heap::address3dsOf(tables[i]) : sh.geometryCount);
    for (uint32_t i = 0; i < 7; ++i) {
        const UniformSlot& slot = o.slots[i];
        w.u8(0xCC + 8 * i, slot.table);
        w.u8(0xCD + 8 * i, slot.kind);
        w.u8(0xCE + 8 * i, slot.first);
        w.u8(0xCF + 8 * i, slot.last);
        w.u32(0xD0 + 8 * i, slot.name ? sead::Heap::address3dsOf(slot.name) : 0);
    }
    writeShaderWork(image, sh);

    const BchPlace& b = s[kBchBlockBHeap].isSet() ? s[kBchBlockBHeap] : s[kBchBlockB];
    const BlockImage::Writer rec(&image, s[r.record.section].address3ds + r.record.offset);
    for (int list = 0; list < 3; ++list) {
        BlockImage::Writer(&image, b.address3ds + r.start[list]).bytes(0, b.host + r.start[list], 4 * r.words[list]);
        uint32_t start = b.address3ds + r.start[list];
        if (s[kBchBlockBHeap].address3ds && s[kBchBlockB].address3ds)   // 0x003FCC44
            start = ((start - s[kBchBlockBHeap].address3ds) & ~3u) + s[kBchBlockB].address3ds;
        rec.u32(8 + 8 * list, start);
        rec.u32(12 + 8 * list, r.words[list]);
    }
    rec.u32(0x24, s[kBchBlockA].address3ds + r.objectAt);
}

// What 0x003FCCF8 writes after the relocation, once it passed: each shader record's set-up and the header's bit 1.
inline void writeBchSetUp(BlockImage& image, const albw::display::BchResource& bch, const uint8_t* file) {
    const albw::display::H3dResource* h = bch.h3d;
    if (!h || !h->filled)
        return;
    for (const albw::display::BchShaderSetUp& r : h->shaders)
        writeBchShader(image, bch, r);
    if (file)
        BlockImage::Writer(&image, sead::Heap::address3dsOf(file)).u8(0x40, file[0x40]);
}

// What 0x003FC460 writes into the file (0x0023437C's walk of the models): each word it bound, as its target's 3DS
// address (0 for none), and each texture list 0x003FC354 wrote (its words, and the pointer and length after it when it
// set the length).
inline void writeBchModels(BlockImage& image, const albw::display::BchResource& bch) {
    using namespace albw::display;
    const H3dResource* h = bch.h3d;
    if (!h)
        return;
    const BchPlace* s = bch.sections;
    for (const BchBinding& b : h->bindings) {
        const uint32_t to = b.file ? b.file->sections[b.place].address3ds + b.to.offset : 0;
        BlockImage::Writer(&image, s[b.at.section].address3ds + b.at.offset).u32(0, to);
    }
    for (const BchTextureList& l : h->textureLists) {
        const BchPlace& p = s[l.place];
        BlockImage::Writer(&image, p.address3ds + l.offset).bytes(0, p.host + l.offset, 4 * l.words);
        if (!l.lengthSet)
            continue;
        const BchRelocation* pointer = nullptr;
        for (const BchRelocation& r : h->relocations)
            if (r.at.section == l.at.section && r.at.offset == l.at.offset)
                pointer = &r;
        const BlockImage::Writer w(&image, s[l.at.section].address3ds + l.at.offset);
        w.u32(0, pointer ? bchWord(s, *pointer) : 0);
        w.u32(4, l.words);
    }
}

// The value the original reads in a word of a file (a BchWordFrom): the address a bound word names, else a relocated
// word's stored form, else the file's own bytes; with no file, the word itself.
inline uint32_t bchWordFrom(const albw::display::BchWordFrom& w) {
    using namespace albw::display;
    if (!w.file)
        return w.own;
    const BchBinding* bound = nullptr;
    for (const BchBinding& b : w.file->bindings)
        if (b.at.section == w.at.section && b.at.offset == w.at.offset)
            bound = &b;
    if (bound)
        return bound->file ? bound->file->sections[bound->place].address3ds + bound->to.offset : 0;
    const BchRelocation* moved = nullptr;
    for (const BchRelocation& r : w.file->relocations)
        if (r.at.section == w.at.section && r.at.offset == w.at.offset)
            moved = &r;
    if (moved)
        return bchWord(w.file->sections, *moved);
    const uint8_t* p = bchBytes(*w.file, w.at, 4, 0);
    return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}

// The 3DS address of `p` inside the block `block` (null: 0).
inline uint32_t bchInside(const void* block, const void* p) {
    return p ? sead::Heap::address3ds(block) + uint32_t(static_cast<const uint8_t*>(p) - static_cast<const uint8_t*>(block))
             : 0;
}

// A set of material states (0x00566A28) at `w`: its words, and its blocks with each state as built.
inline void writeBchStateSet(BlockImage& image, const BlockImage::Writer& w, const albw::display::BchStateSet& unit) {
    using namespace albw::display;
    w.u32(0, unit.states ? sead::Heap::address3ds(unit.block) : 0);
    w.u32(4, unit.count);
    if (unit.m08Written)
        w.u32(8, uint32_t(unit.m08));
    if (unit.workBlock)
        image.block(unit.workBlock);
    if (!unit.block)
        return;
    const BlockImage::Writer sw = image.block(unit.block);
    for (uint32_t i = 0; i < unit.count; ++i) {
        const BchMaterialState& st = unit.states[i];
        const BlockImage::Writer x = sw.sub(BchMaterialState::k3dsSize * i);
        x.u16(0, st.flags);
        x.u8(2, st.formatC);
        x.u8(3, st.m03);
        x.u32(4, st.words);
        if (st.hasParameters)
            x.u32(8, st.m08);
        x.u32(0xC, st.m0C);
        x.u32(0x10, st.m10);
        for (uint32_t j = 0; j < 2; ++j)
            x.u32(0x14 + 4 * j, st.workAt[j]);
        x.u32(0x1C, st.m1C);
        x.u16(0x20, st.m20);
        x.u16(0x22, st.m22);
        for (uint32_t j = 0; j < 11; ++j)
            x.u32(0x24 + 4 * j, st.m24[j]);
        x.u32(0x50, st.m50);
        x.u8(0xE4, st.mE4);
        if (st.hasParameters)
            for (uint32_t j = 0; j < 18; ++j)
                x.f32(0xE8 + 4 * j, st.coordinators[j / 6][j % 6]);
        for (uint32_t j = 0; j < 3; ++j)
            x.u32(0x130 + 4 * j, st.borders[j]);
        for (uint32_t j = 0; j < 6; ++j)
            x.u32(0x13C + 4 * j, bchWordFrom(st.textureWords[j]));
    }
}

// A skeleton (0x00566350) at `w`, its arrays in the block `sb` (null: none): its words, each bone's number and pose,
// and each inverse written.
inline void writeBchSkeleton(BlockImage& image, const BlockImage::Writer& w, const albw::display::BchSkeleton& sk,
                             const void* sb) {
    if (sk.flagsWritten)
        w.u8(0, sk.flags);
    w.u8(1, sk.kind);
    w.u32(4, sb ? bchInside(sb, sk.ids) : 0);
    w.u32(8, sk.idCount);
    w.u32(0xC, sb ? bchInside(sb, sk.poses) : 0);
    w.u32(0x10, sk.poseCount);
    w.u32(0x14, sb ? bchInside(sb, sk.inverses) : 0);
    w.u32(0x18, sk.inverseCount);
    w.u32(0x1C, sb ? bchInside(sb, sk.m1C) : 0);
    w.u32(0x20, sk.m1CCount);
    if (!sb)
        return;
    image.block(sb);
    for (uint32_t i = 0; i < sk.idCount; ++i)
        BlockImage::Writer(&image, bchInside(sb, sk.ids + i)).u16(0, sk.ids[i]);
    for (uint32_t i = 0; i < sk.poseCount; ++i) {
        const BlockImage::Writer x(&image, bchInside(sb, sk.poses + i));
        x.u32(0, sk.poses[i].flags);
        for (uint32_t j = 0; j < 3; ++j)
            x.f32(4 + 4 * j, sk.poses[i].scale[j]);
        for (uint32_t j = 0; j < 12; ++j)
            x.f32(0x10 + 4 * j, sk.poses[i].matrix[j]);
    }
    for (uint32_t i = 0; i < sk.idCount; ++i) {
        if (!sk.inverted[i])
            continue;
        const BlockImage::Writer x(&image, bchInside(sb, sk.inverses + i));
        for (uint32_t j = 0; j < 12; ++j)
            x.f32(4 * j, sk.inverses[i][j]);
    }
}

// An animation's object (0x00133984, 0x00133600, 0x0013388C) and its targets' and textures' arrays.
inline void writeBchAnimationObject(BlockImage& image, const albw::display::BchAnimation& a) {
    using namespace albw::display;
    const BlockImage::Writer w = image.block(&a);
    w.u32(0, a.hasRecord ? a.h3d->sections[a.record.section].address3ds + a.record.offset : 0);
    w.u32(4, a.model ? sead::Heap::address3ds(a.model) : 0);
    w.u32(8, a.targets.data ? sead::Heap::address3ds(a.targets.data) : 0);
    w.u32(0xC, a.targets.size);
    w.u32(0x10, a.textures.data ? sead::Heap::address3ds(a.textures.data) : 0);
    w.u32(0x14, a.textures.size);
    if (a.targets.data) {
        const BlockImage::Writer x = image.block(a.targets.data);
        for (uint32_t i = 0; i < a.targets.size; ++i)
            x.u16(2 * i, a.targets.data[i]);
    }
    if (a.textures.data) {
        const BlockImage::Writer x = image.block(a.textures.data);
        for (uint32_t i = 0; i < a.textures.size; ++i)
            x.u32(4 * i, bchWordFrom(a.textures.data[i]));
    }
}

// What create_'s end writes (0x002344F8 on): the model and animation arrays in the resource and their buffers, and
// each model's object (0x0016E460, 0x0016DAD0) with its blocks: the material states and their work arrays, the
// skeleton, the uniform records, the depth and alpha flags and the command lists; and the h3d stored into each
// model's record (+0x90).
inline void writeBchModelObjects(BlockImage& image, const albw::display::BchResource& bch) {
    using namespace albw::display;
    const BlockImage::Writer res = image.block(dynamic_cast<const void*>(&bch));
    const sead::PtrArrayImpl* arrays[2] = {&bch.models, &bch.animations};
    for (uint32_t i = 0; i < 2; ++i) {
        const sead::PtrArrayImpl& a = *arrays[i];
        if (!a.ptrs)
            continue;
        res.u32(0xC8 + 12 * i, uint32_t(a.ptrNum));
        res.u32(0xCC + 12 * i, uint32_t(a.ptrNumMax));
        res.u32(0xD0 + 12 * i, sead::Heap::address3ds(a.ptrs));
        const BlockImage::Writer buf = image.block(a.ptrs);
        for (int32_t k = 0; k < a.ptrNum; ++k)
            buf.u32(4 * uint32_t(k), a.ptrs[k] ? sead::Heap::address3ds(a.ptrs[k]) : 0);
    }
    for (int32_t k = 0; k < bch.models.ptrNum; ++k) {
        const BchModel& m = *static_cast<const BchModel*>(bch.models.ptrs[k]);
        const BlockImage::Writer w = image.block(&m);
        const uint32_t at = w.address();
        w.u32(0, m.resource ? sead::Heap::address3dsOf(dynamic_cast<const void*>(m.resource)) : 0);
        w.u32(4, m.h3d ? sead::Heap::address3ds(m.h3d) : 0);
        const uint32_t record = m.h3d->sections[m.model.section].address3ds + m.model.offset;
        w.u32(8, record);
        BlockImage::Writer(&image, record).u32(0x90, sead::Heap::address3ds(m.h3d));
        for (uint32_t u = 0; u < 2; ++u)
            writeBchStateSet(image, w.sub(0xC + 12 * u), m.units[u]);
        w.u32(0x24, at + 0xC);
        writeBchSkeleton(image, w.sub(0x28), m.skeleton, m.skeletonBlock);
        for (uint32_t i = 0; i < 24; ++i)
            w.u32(0x4C + 4 * i, m.sizes[i]);
        w.u32(0xAC, m.uniformCount);
        w.u32(0xB0, m.uniforms ? sead::Heap::address3ds(m.uniforms) : 0);
        w.u32(0xB4, m.noDepthWriteCount);
        w.u32(0xB8, m.noDepthWrite ? sead::Heap::address3ds(m.noDepthWrite) : 0);
        w.u32(0xBC, m.alphaTestCount);
        w.u32(0xC0, m.alphaTest ? sead::Heap::address3ds(m.alphaTest) : 0);
        w.u32(0xC4, at + 0xC4);
        w.u32(0xC8, at + 0xC4);
        w.u32(0xCC, 0);
        for (uint32_t j = 0; j < 3; ++j) {
            w.f32(0xD0 + 4 * j, m.center[j]);
            w.f32(0xE0 + 4 * j, m.boxMin[j]);
            w.f32(0xEC + 4 * j, m.boxMax[j]);
        }
        w.f32(0xDC, m.radius);
        w.u32(0xF8, m.commandListCount);
        w.u32(0xFC, m.commandLists ? sead::Heap::address3ds(m.commandLists) : 0);
        if (m.uniforms) {
            const BlockImage::Writer x = image.block(m.uniforms);
            for (uint32_t i = 0; i < m.uniformCount; ++i)
                x.u32(4 * i, m.uniforms[i] ? sead::Heap::address3ds(m.uniforms[i]) : 0);
        }
        if (m.noDepthWrite)
            image.block(m.noDepthWrite).bytes(0, m.noDepthWrite, m.noDepthWriteCount);
        if (m.alphaTest)
            image.block(m.alphaTest).bytes(0, m.alphaTest, m.alphaTestCount);
        if (m.commandLists) {
            const BlockImage::Writer x = image.block(m.commandLists);
            if (m.noDepthWriteCount)
                for (uint32_t i = 0; i < m.commandListCount; ++i)
                    x.u32(4 * i, bchWordFrom(m.commandLists[i]));
        }
    }
    // each animation's object (0x00133984, 0x00133600) and its two arrays
    for (int32_t k = 0; k < bch.animations.ptrNum; ++k)
        writeBchAnimationObject(image, *static_cast<const BchAnimation*>(bch.animations.ptrs[k]));
}

}  // namespace objtest

#endif
