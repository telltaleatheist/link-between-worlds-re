// What a layout's build (0x004045A8; src/game/layout/layout.cpp) writes, in the 3DS layout (tests/objects/startup_render.py,
// 'rlay'): the layout, its panes, their materials and texture coordinates, its groups and the layouts of its parts.
// The bytes each writer marks are the ones the original writes (docs/startup-world.md, "Start-up G-a").
#ifndef ALBW_TESTS_OBJECTS_LAYOUT_BUILD_IMAGE_H
#define ALBW_TESTS_OBJECTS_LAYOUT_BUILD_IMAGE_H

#include <cstdint>

#include "block_image.h"
#include "game/layout/layout.h"
#include "game/sead/heap.h"

namespace objtest {
namespace layout_build_image {

using W = BlockImage::Writer;
using namespace nw::lyt;

// A ring link's two words, the link itself named at `w`.
inline void link(BlockImage& img, W w, const ListLink& l) {
    img.name(&l, w.address());
    w.ptr(0, l.prev);
    w.ptr(4, l.next);
}

inline void material(BlockImage& img, const Material& m) {
    W w = img.block(&m);
    w.u32(0, 0x006F0230);
    w.u32(0x6C, m.colors[0]);
    w.u32(0x70, m.colors[1]);
    w.u32(0x74, m.cap.word);
    w.u32(0x78, m.used.word);
    w.ptr(0x7C, m.mem);
    w.u8(0x80, m.shaderKind);
    w.bytes(0x81, m.name, m.nameLength + 1);
    w.u8(0x9E, m.m9E);
    if (!m.mem)
        return;
    W b = img.block(m.mem);
    const MaterialCounts& c = m.cap;
    for (uint32_t i = 0; i < m.memSize; ++i) {
        const uint32_t inMap = i % texmap::kSize;
        if (i < c.texSRTAt() && inMap >= 0x1C) {
            // the GPU format word is written only for a format the table maps (0x00404CF0)
            const uint8_t format = m.mem[i - inMap + 9];
            if (format >= 20 || (format >= 12 && format <= 17))
                continue;
        }
        b.u8(i, m.mem[i]);
    }
    for (uint32_t i = 0; i < m.used.texCoordGen(); ++i) {
        const int8_t p = m.texCoordGenProj[i];
        b.u32(c.texCoordGenAt() + 8 * i + 4, p < 0 ? 0 : b.address() + c.projTexGenAt() + 0x14 * uint32_t(p));
    }
}

inline void layout(BlockImage& img, const Layout& l, uint32_t accessor3ds);

// A TexCoordAry at `w` (8 bytes) and its sets.
inline void texCoords(BlockImage& img, W w, const TexCoordAry& t) {
    w.u8(0, t.cap);
    w.u8(1, t.num);
    w.ptr(4, t.coords);
    if (t.coords) {
        W c = img.block(t.coords);
        for (uint32_t i = 0; i < t.num; ++i)
            for (uint32_t k = 0; k < 8; ++k)
                c.u32(0x20 * i + 4 * k, t.coords[i][k]);
    }
}

inline void pane(BlockImage& img, const Pane& p, uint32_t accessor3ds) {
    W w = img.block(&p);
    w.u32(0, p.vtable3ds());
    link(img, w.sub(4), p.link);
    w.ptr(0xC, p.parent);
    w.u32(0x10, p.childCount);
    link(img, w.sub(0x14), p.children);
    for (uint32_t i = 0; i < 3; ++i) {
        w.f32(0x1C + 4 * i, p.translate[i]);
        w.f32(0x28 + 4 * i, p.rotate[i]);
    }
    w.f32(0x34, p.scale[0]);
    w.f32(0x38, p.scale[1]);
    w.f32(0x3C, p.size[0]);
    w.f32(0x40, p.size[1]);
    w.u8(0x44, p.flags);
    w.u8(0x45, p.alpha);
    w.u8(0x46, p.globalAlpha);
    w.u8(0x47, p.basePosition);
    for (uint32_t i = 0; i < 12; ++i)
        w.f32(0x48 + 4 * i, p.mtx[i]);
    w.ptr(0x78, p.userMtx);
    w.u32(0x7C, p.userData.address3ds());
    w.bytes(0x80, p.name, p.nameLength + 1);
    w.bytes(0x99, p.userInfo, p.userInfoLength + 1);
    if (const auto* pic = dynamic_cast<const Picture*>(&p)) {
        w.ptr(0xA4, pic->material);
        for (uint32_t i = 0; i < 4; ++i)
            w.u32(0xA8 + 4 * i, pic->vtxColors[i]);
        texCoords(img, w.sub(0xB8), pic->texCoords);
        if (pic->material)
            material(img, *pic->material);
    }
    if (const auto* win = dynamic_cast<const Window*>(&p)) {
        for (uint32_t i = 0; i < 4; ++i) {
            w.u16(0xA4 + 2 * i, win->inflation[i]);
            w.u16(0xAC + 2 * i, win->frameSize[i]);
            w.u32(0xB4 + 4 * i, win->contentColors[i]);
        }
        texCoords(img, w.sub(0xC4), win->texCoords);
        w.u8(0xCC, win->kind);
        w.u8(0xCD, win->frameNum);
        w.u8(0xCE, win->windowFlags);
        w.ptr(0xD0, win->frames);
        w.ptr(0xD4, win->contentMaterial);
        if (win->contentMaterial)
            material(img, *win->contentMaterial);
        if (win->frames) {
            // the whole array as made, each entry cleared then those under the count set
            W f = img.block(win->frames);
            for (uint32_t i = 0; i < win->frameNum; ++i) {
                f.u8(8 * i, win->frames[i].textureFlip);
                f.ptr(8 * i + 4, win->frames[i].material);
                if (win->frames[i].material)
                    material(img, *win->frames[i].material);
            }
        }
    }
    if (const auto* part = dynamic_cast<const Parts*>(&p)) {
        link(img, w.sub(0xA4), part->partsLink);
        w.ptr(0xAC, part->layout);
        if (const auto* g = dynamic_cast<const GameParts*>(&p)) {
            w.u32(0xB0, g->mB0);
            for (uint32_t i = 0; i < 3; ++i)
                w.u32(0xB4 + 4 * i, g->mB4[i]);
            w.u8(0xC0, g->mC0);
            w.u8(0xC1, g->mC1);
        }
        if (part->layout)
            layout(img, *part->layout, accessor3ds);
    }
    for (const ListLink* l = p.children.prev; l != &p.children; l = l->prev)
        pane(img, *static_cast<const ItemLink<Pane>*>(l)->owner, accessor3ds);
}

inline void group(BlockImage& img, const Group& g) {
    W w = img.block(&g);
    w.u32(0, 0x006EFF9C);
    link(img, w.sub(4), g.link);
    w.u32(0xC, g.paneCount);
    link(img, w.sub(0x10), g.panes);
    w.bytes(0x18, g.name, g.nameLength + 1);
    w.u8(0x31, g.userAllocated);
    for (const ListLink* l = g.panes.prev; l != &g.panes; l = l->prev) {
        const PaneLink* pl = static_cast<const ItemLink<PaneLink>*>(l)->owner;
        W b = img.block(pl);
        link(img, b, pl->link);
        b.ptr(8, pl->pane);
    }
}

// The layout, every pane under its root (a part's layout's root is its part, written with the parent), its groups
// and its parts' layouts.
inline void layout(BlockImage& img, const Layout& l, uint32_t accessor3ds) {
    W w = img.block(&l);
    w.u32(0, l.vtable3ds());
    w.u32(4, l.animCount);
    link(img, w.sub(8), l.anims);
    w.ptr(0x10, l.rootPane);
    w.ptr(0x14, l.groups);
    w.u32(0x18, l.layoutSize[0]);
    w.u32(0x1C, l.layoutSize[1]);
    w.u32(0x20, l.name.address3ds());
    w.u32(0x24, l.accessor ? accessor3ds : 0);
    w.u32(0x28, l.partsCount);
    link(img, w.sub(0x2C), l.partsPanes);
    if (l.rootPane && !img.has(sead::Heap::address3ds(l.rootPane)))
        pane(img, *l.rootPane, accessor3ds);
    if (l.groups) {
        W c = img.block(l.groups);
        c.u32(0, l.groups->count);
        link(img, c.sub(4), l.groups->groups);
        for (const ListLink* g = l.groups->groups.prev; g != &l.groups->groups; g = g->prev)
            group(img, *static_cast<const ItemLink<Group>*>(g)->owner);
    }
}

}  // namespace layout_build_image
}  // namespace objtest

#endif
