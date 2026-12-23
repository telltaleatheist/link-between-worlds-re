// What a layout's build (0x004045A8; src/game/layout/layout.cpp) writes, in the 3DS layout (tests/objects/startup_render.py,
// 'rlay'): the layout, its panes, their materials and texture coordinates, its groups and the layouts of its parts, and
// its text boxes with their buffers.
// The bytes each writer marks are the ones the original writes (docs/startup-world.md, "Start-up G-a").
#ifndef ALBW_TESTS_OBJECTS_LAYOUT_BUILD_IMAGE_H
#define ALBW_TESTS_OBJECTS_LAYOUT_BUILD_IMAGE_H

#include <algorithm>
#include <cstdint>
#include <map>
#include <vector>

#include "block_image.h"
#include "game/graphics/font_holder.h"
#include "game/layout/layout.h"
#include "game/layout/text_box.h"
#include "game/sead/exp_heap.h"
#include "game/sead/heap.h"
#include "sound_image.h"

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
        uint8_t v = m.mem[i];
        // a map's settings, the word at +8: no one writes its bits above 17, which are what the heap had there
        // (0x00404FBC); the original's memory holds zeros in the tests
        if (i < c.texSRTAt() && (inMap == 0xA || inMap == 0xB))
            v &= inMap == 0xA ? 3 : 0;
        b.u8(i, v);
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

// A display string buffer (0x00420500 and what a print and a command build wrote since).
// A character's texture object is its font's (at the font's +0x10).
inline void dispBuffer(BlockImage& img, const nw::font::DispStringBuffer& d, const nw::font::Font* font) {
    const auto* rf = dynamic_cast<const nw::font::ResFontBase*>(font);
    W w = img.block(&d);
    w.u32(0, d.charCountMax);
    w.u16(4, d.charCount);
    w.u8(6, d.drawn);
    w.u8(7, d.m07);
    w.u32(8, w.address() + 0x44 + 0x20 * d.charCountMax);
    w.u32(0xC, d.commandCount);
    w.ptr(0x10, d.commands);
    w.ptr(0x14, d.m14);
    w.u32(0x18, d.commandWords);
    for (uint32_t i = 0; i < 2; ++i) {
        w.u32(0x1C + 4 * i, d.colors[i]);
        w.u32(0x24 + 4 * i, d.shadowColors[i]);
    }
    if (d.shadowSet) {
        for (uint32_t i = 0; i < 2; ++i) {
            w.f32(0x2C + 4 * i, d.shadowOffset[i]);
            w.f32(0x34 + 4 * i, d.shadowScale[i]);
        }
        w.u16(0x3E, uint16_t(d.shadowItalic));
    }
    if (d.printed) {
        w.u16(0x3C, uint16_t(d.italic));
        w.u8(0x40, d.flags);
    }
    if (d.built)
        w.u8(0x41, d.drawFlags);
    for (uint32_t i = 0; i < d.charCount && i < d.charCountMax; ++i) {
        const nw::font::DispChar& c = d.chars[i];
        W x = w.sub(0x44 + 0x20 * i);
        x.u16(0, uint16_t(c.width));
        x.u16(2, uint16_t(c.height));
        x.u16(4, uint16_t(c.x));
        x.u16(6, uint16_t(c.y));
        x.u32(8, c.colors[0]);
        x.u32(0xC, c.colors[1]);
        for (uint32_t k = 0; k < 4; ++k)
            x.u16(0x10 + 2 * k, uint16_t(c.tex[k]));
        uint32_t texture = !c.texture ? 0 : rf && c.texture == &rf->texture ? sead::Heap::address3dsOf(font) + 0x10 : 1;
        if (texture == 1)   // the other of the font holder's two
            for (const albw::GameFont* f : albw::FontHolder::sInstance->fonts)
                if (c.texture == &f->texture)
                    texture = sead::Heap::address3dsOf(static_cast<const nw::font::Font*>(f)) + 0x10;
        x.u32(0x18, texture);
        x.u16(0x1C, uint16_t(c.italic));
        x.u16(0x1E, c.sheet);
    }
    for (uint32_t i = 0; i < d.bitsWritten; ++i)
        w.u8(0x44 + 0x20 * d.charCountMax + i, d.bits[i]);
}

// The 3DS addresses of the blocks a 'q' word's allocator gave back, by where they were: a text box keeps its command
// list's address after it, and the block can no longer be asked for it.
inline std::map<const void*, uint32_t>& givenBack() {
    static std::map<const void*, uint32_t> blocks;
    return blocks;
}

// A text box's fields (0x00405AE0, 0x0012F4D4) and the blocks it made.
inline void textBox(BlockImage& img, W w, const TextBox& t) {
    w.ptr(0xA4, t.text);
    w.u32(0xA8, t.textId.address3ds());
    w.u32(0xAC, t.colors[0]);
    w.u32(0xB0, t.colors[1]);
    w.u32(0xB4, t.font ? sead::Heap::address3dsOf(t.font) : 0);
    w.f32(0xB8, t.fontSize[0]);
    w.f32(0xBC, t.fontSize[1]);
    w.f32(0xC0, t.lineSpace);
    w.f32(0xC4, t.charSpace);
    w.ptr(0xC8, t.tagProcessor);
    w.u16(0xCC, t.bufferLength);
    w.u16(0xCE, t.textLength);
    w.u8(0xD0, t.textPosition);
    w.f32(0xD4, t.italicRatio);
    for (uint32_t i = 0; i < 2; ++i) {
        w.f32(0xD8 + 4 * i, t.shadowOffset[i]);
        w.f32(0xE0 + 4 * i, t.shadowScale[i]);
        w.u32(0xE8 + 4 * i, t.shadowColors[i]);
    }
    w.f32(0xF0, t.shadowItalic);
    w.u32(0xF4, t.bits);
    w.ptr(0xF8, t.material);
    w.ptr(0xFC, t.dispBuffer);
    const bool kept = t.dispBuffer || !t.commands;   // else the list was given back, its address kept
    if (t.commandsSet && kept)
        w.ptr(0x100, t.commands);
    else if (t.commandsSet)
        w.u32(0x100, givenBack().at(t.commands));
    if (t.text) {
        W b = img.block(t.text);
        for (uint32_t i = 0; i < t.bufferLength; ++i)
            b.u16(2 * i, t.text[i]);
    }
    if (t.dispBuffer)
        dispBuffer(img, *t.dispBuffer, t.font);
    if (t.commands && kept) {
        W c = img.block(t.commands);
        const auto* g = dynamic_cast<const GameTextBox*>(&t);
        // The commands built are in the list, or, for a game box, in the list given back, which the list made after
        // holds when it is made in the same place.
        if (g && g->builtCommandsAt3ds == c.address()) {
            for (uint32_t i = 0; i < g->builtCommands.size(); ++i)
                c.u32(4 * i, g->builtCommands[i]);
        } else if (t.dispBuffer && t.dispBuffer->commands == t.commands && t.dispBuffer->built && t.dispBuffer->drawn) {
            for (uint32_t i = 0; i < t.dispBuffer->commandCount; ++i)
                c.u32(4 * i, t.commands[i]);
        }
    }
    if (t.material)
        material(img, *t.material);
    const auto* g = dynamic_cast<const GameTextBox*>(&t);
    if (!g)
        return;
    for (uint32_t i = 0; i < 2; ++i) {
        w.f32(0x104 + 4 * i, g->penStart[i]);
        w.f32(0x10C + 4 * i, g->keptFontSize[i]);
    }
    const GameTagProcessor& p = g->tags;
    W x = w.sub(0x114);
    img.name(&p, x.address());
    x.u32(0, 0x006DC714);
    sound_image::disposer(x.sub(4), 0x006DC738, p.disposer);
    x.ptr(0x14, p.owner);
    x.u32(0x18, p.savedColor);
    x.u8(0x1C, p.colorSaved);
    x.u8(0x1D, p.scaleSaved);
    x.u8(0x1E, p.colorTags);
    x.u8(0x1F, p.sizeTags);
    x.u8(0x20, p.altColor);
    x.f32(0x24, p.savedScale[0]);
    x.f32(0x28, p.savedScale[1]);
    x.ptr(0x2C, p.box);
    x.f32(0x30, p.penDrop);
    x.u8(0x34, p.m34);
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
    if (const auto* box = dynamic_cast<const TextBox*>(&p))
        textBox(img, w, *box);
    if (const auto* part = dynamic_cast<const Parts*>(&p)) {
        link(img, w.sub(0xA4), part->partsLink);
        w.ptr(0xAC, part->layout);
        if (const auto* g = dynamic_cast<const GameParts*>(&p)) {
            w.ptr(0xB0, g->batch);
            w.u32(0xB4, g->shown.num);
            w.u32(0xB8, g->shown.max);
            w.ptr(0xBC, g->shown.bytes);
            w.u8(0xC0, g->drawnByFirst);
            w.u8(0xC1, g->drawsForOthers);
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

// The game's text boxes under `p` and in its parts' layouts.
inline void gameBoxes(const Pane& p, std::vector<const GameTextBox*>& out) {
    if (const auto* g = dynamic_cast<const GameTextBox*>(&p))
        out.push_back(g);
    if (const auto* part = dynamic_cast<const Parts*>(&p))
        if (part->layout && part->layout->rootPane && part->layout->rootPane != &p)   // a part's root is the part
            gameBoxes(*part->layout->rootPane, out);
    for (const ListLink* l = p.children.prev; l != &p.children; l = l->prev)
        gameBoxes(*static_cast<const ItemLink<Pane>*>(l)->owner, out);
}

// The text boxes under `p` and in its parts' layouts.
inline void textBoxes(const Pane& p, std::vector<TextBox*>& out) {
    if (auto* t = dynamic_cast<TextBox*>(const_cast<Pane*>(&p)))
        out.push_back(t);
    if (const auto* part = dynamic_cast<const Parts*>(&p))
        if (part->layout && part->layout->rootPane && part->layout->rootPane != &p)   // a part's root is the part
            textBoxes(*part->layout->rootPane, out);
    for (const ListLink* l = p.children.prev; l != &p.children; l = l->prev)
        textBoxes(*static_cast<const ItemLink<Pane>*>(l)->owner, out);
}

// A made-up owner of a game box's tag processor (0x40 bytes, cleared, then its fields: render_ops.cpp's rlay o).
inline void tagOwner(BlockImage& img, const TagOwner& o) {
    W w = img.block(&o);
    for (uint32_t i = 0; i < 0x40; i += 4)
        w.u32(i, 0);
    w.ptr(8, o.text);
    w.u16(0x22, o.place);
    w.u8(0x2B, o.m2B);
    w.u8(0x2C, uint8_t(o.m2C));
    w.u16(0x32, o.lines);
    w.u16(0x34, o.maxLines);
    w.u16(0x3A, o.id);
    w.u8(0x3C, o.idAfter);
    w.u8(0x3D, o.idCount);
}

// What the game boxes' builds left in the command lists they gave back, in the blocks made in their place since, in
// the heap of the list each box holds now (the newest list's bytes over an older's).
inline void leftInGivenBack(BlockImage& img, const Layout& l) {
    std::vector<const GameTextBox*> boxes;
    if (l.rootPane)
        gameBoxes(*l.rootPane, boxes);
    std::sort(boxes.begin(), boxes.end(), [](auto* a, auto* b) { return a->builtOrder > b->builtOrder; });
    for (const GameTextBox* g : boxes) {
        const auto* heap = g->commands ? dynamic_cast<const sead::ExpHeap*>(sead::Heap::owner(g->commands)) : nullptr;
        if (!g->builtCommandsAt3ds || !heap)
            continue;
        const uint32_t from = g->builtCommandsAt3ds, to = from + 4 * uint32_t(g->builtCommands.size());
        for (const sead::ListNode* n = heap->useList.front(); n != heap->useList.end(); n = n->next) {
            const auto* b = static_cast<const sead::ExpHeapMemBlock*>(n);
            const uint32_t at = b->dataAddress();
            if (at >= to || at + b->size <= from)
                continue;
            for (uint32_t a = std::max(at, from); a < std::min(at + b->size, to); ++a)
                img.under(at, b->size, a, uint8_t(g->builtCommands[(a - from) / 4] >> (8 * ((a - from) % 4))));
        }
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
