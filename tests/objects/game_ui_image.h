// What the singleton at 0x0070B800 (0x0012DF9C, 0x0012EEE8) and the screen capture it holds write, in the 3DS layout
// (tests/objects/startup_render.py, 'rgui'; docs/startup-world.md, "Start-up F3"). The bytes each writer marks are
// the ones the original writes.
#ifndef ALBW_TESTS_OBJECTS_GAME_UI_IMAGE_H
#define ALBW_TESTS_OBJECTS_GAME_UI_IMAGE_H

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "block_image.h"
#include "game/common/layout_holder.h"
#include "game/common/object_0070b800.h"
#include "game/common/object_0070b898.h"
#include "game/graphics/light_buffers.h"
#include "layout_build_image.h"
#include "render_image.h"
#include "sound_image.h"

namespace objtest {
namespace game_ui_image {

using W = BlockImage::Writer;
using sound_image::a3;

constexpr uint32_t kInstance = 0x0070B800;   // the instance and its disposer

// A handler of the capture's table as the original stores it: a virtual one as its slot's offset and 1.
struct Handler {
    albw::StateMgr<albw::ScreenCapture>::Func f;
    uint32_t word0, word1;
};
const Handler kHandlers[] = {
    {&albw::ScreenCapture::enterSleep, 4, 1},          {&albw::ScreenCapture::executeSleep, 8, 1},
    {&albw::ScreenCapture::enterReady, 0xC, 1},        {&albw::ScreenCapture::executeReady, 0x10, 1},
    {&albw::ScreenCapture::executeCapture, 0x002319D0, 0}};

inline void handler(W w, uint32_t off, albw::StateMgr<albw::ScreenCapture>::Func f) {
    uint32_t a = 0, b = 0;
    if (f) {
        bool found = false;
        for (const Handler& h : kHandlers)
            if (h.f == f) {
                a = h.word0;
                b = h.word1;
                found = true;
            }
        if (!found) {
            std::fprintf(stderr, "game_ui_image: a handler with no address at 0x%08X\n", w.address() + off);
            std::exit(2);
        }
    }
    w.u32(off, a);
    w.u32(off + 4, b);
}

// The capture's state machine (as sound_image::stateMgr, with the table's virtual handlers).
inline void stateMgr(BlockImage& img, W w, const albw::StateMgr<albw::ScreenCapture>& s) {
    w.u32(0, s.count);
    w.u8(4, uint8_t(s.current));
    w.u8(5, uint8_t(s.previous));
    w.u8(6, s.stateCount);
    w.u32(8, uint32_t(s.nameNum));
    w.u32(0x10, 0);
    w.ptr(0x14, s.owner);
    const uint32_t n = s.stateCount;
    if (s.names) {
        W nb = img.at(a3(s.names));
        w.u32(0xC, nb.address() + 8);
        nb.u32(0, albw::StateMgrBase::kName3dsSize);
        nb.u32(4, uint32_t(s.nameNum));
        for (int32_t i = 0; i < s.nameNum; ++i) {
            W r = nb.sub(8 + albw::StateMgrBase::kName3dsSize * uint32_t(i));
            const char* text = s.names[i].buffer;
            r.u32(0, 0x006F5BBC);
            r.u32(4, r.address() + 0xC);
            r.u32(8, 24);
            r.u8(0xC + 23, uint8_t(text[23]));
            r.bytes(0xC, text, uint32_t(std::strlen(text)) + 1);
        }
    } else {
        w.u32(0xC, 0);
    }
    if (s.enter) {
        W t = img.at(a3(s.enter));
        w.u32(0x18, t.address());
        w.u32(0x1C, t.address() + 8 * n);
        for (uint32_t i = 0; i < n; ++i) {
            handler(t, 8 * i, s.enter[i]);
            handler(t, 8 * (n + i), s.execute[i]);
        }
    } else {
        w.u32(0x18, 0);
        w.u32(0x1C, 0);
    }
    if (s.exit) {
        W t = img.at(a3(s.exit));
        w.u32(0x20, t.address());
        for (uint32_t i = 0; i < n; ++i) {
            t.u32(8 * i, 0);
            t.u32(8 * i + 4, 0);
        }
    } else {
        w.u32(0x20, 0);
    }
}

inline void screenCapture(BlockImage& img, const albw::ScreenCapture& c) {
    W w = img.block(&c);
    w.u32(0, 0x006D3B20);
    w.u32(4, c.heap ? c.heap->objectAddress3ds : 0);
    render_image::commandList(w.sub(8), c.commands);
    stateMgr(img, w.sub(0x4C), c.state);
    w.u8(0x82, c.m82);
    // the command buffer (left as the heap had it) and the records (cleared)
    if (c.commands.commands)
        img.block(c.commands.commands);
    if (c.commands.records) {
        W r = img.block(c.commands.records);
        for (uint32_t i = 0; i < c.commands.recordCapacity * 28; ++i)
            r.u8(i, static_cast<const uint8_t*>(c.commands.records)[i]);
    }
}

inline void layoutPlay(W w, const albw::LayoutPlay& p) {
    w.u16(0, uint16_t(p.mode));
    w.u16(2, uint16_t(p.index));
    w.f32(4, p.from);
    w.ptr(8, p.layout);
}

// What 0x001B6E04 and what is under it write, the class's own vtable given.
inline void node1B6E04(BlockImage& img, W w, const albw::UiNode1B6E04& n, uint32_t vtable) {
    w.u32(0, vtable);
    sound_image::listNode(img, w, 4, n.link);   // in the list of the node it is under
    w.u8(0xC, uint8_t(n.before));
    w.u8(0xD, uint8_t(n.state));
    w.u8(0xE, uint8_t(n.next));
    w.u8(0xF, n.m0F);
    w.u32(0x10, n.m10 ? a3(n.m10) : 0);
    w.u32(0x14, n.input ? a3(n.input) : 0);
    w.u32(0x18, n.m18);
    w.ptr(0x1C, n.m1C);
    layoutPlay(w.sub(0x20), n.in);
    layoutPlay(w.sub(0x2C), n.out);
}

// What 0x004B9A10 and the nodes under it write, the class's own vtables given.
inline void node4B9A10(BlockImage& img, W w, const albw::UiNode4B9A10& n, uint32_t vtable, uint32_t disposerVtable) {
    node1B6E04(img, w, n, vtable);
    sound_image::disposer(w.sub(0x38), disposerVtable, n.disposer);
    sound_image::offsetList(img, w, 0x48, n.m48);
    sound_image::offsetList(img, w, 0x58, n.m58);
    w.u32(0x68, n.m68);
    w.u32(0x6C, n.m6C ? a3(n.m6C) : 0);
    w.u8(0x70, n.m70);
}

inline void captureNode(BlockImage& img, const albw::CaptureNode& n) {
    W w = img.block(&n);
    node4B9A10(img, w, n, 0x006D7798, 0x006D77EC);
    w.u32(0x74, n.capture ? a3(n.capture) : 0);
    w.u32(0x7C, n.frame);
    w.u32(0x80, n.frames);
    w.f32(0x84, n.perFrame);
    w.f32(0x88, n.left);
    w.u8(0x8E, n.m8E);
    if (n.capture)
        screenCapture(img, *n.capture);
}

// A drawer (0x00420110 and 0x00403FCC, its last vtable `vtable`).
// What a command build (0x0041E948) writes in a drawer: its rows' counters, the vertices and uniform rows it wrote,
// the deltas and the next vertex's base; written only when it had characters to build (commandsBuilt, reset by the
// test before the build).
inline void drawerBuild(W w, const albw::FontDrawerBase& d) {
    w.u8(0x30, d.vertexCount());
    w.u8(0x31, d.colorRow);
    w.u8(0x32, d.colorRowFlushed);
    w.u8(0x33, d.texRow);
    w.u8(0x34, d.texRowFlushed);
    for (uint32_t i = 0; i < albw::FontDrawerBase::kVertices; ++i)
        if (d.verticesWritten[i])
            for (uint32_t j = 0; j < 4; ++j)
                w.f32(0x88 + 0x10 * i + 4 * j, d.vertices[i][j]);
    for (uint32_t i = 0; i < albw::FontDrawerBase::kUniforms; ++i)
        if (d.uniformsWritten[i])
            for (uint32_t j = 0; j < 4; ++j)
                w.f32(0x1F8 + 0x10 * i + 4 * j, d.uniforms[i][j]);
    for (uint32_t j = 0; j < 4; ++j) {
        w.u8(0x5F8 + j, d.deltas[j]);
        w.f32(0x5FC + 4 * j, d.m5FC[j]);
    }
}

inline void drawer(W w, const albw::FontDrawerBase& d, uint32_t vtable) {
    w.u32(0, vtable);
    const uint32_t block3ds = d.rect.block ? a3(d.rect.block) : 0;
    w.u32(4, block3ds);
    const albw::font::CommandBuffer* const bufs[2] = {&d.rect.commands, &d.rect.tail};
    for (uint32_t k = 0; k < 2; ++k) {
        W b = w.sub(8 + 0x10 * k);
        b.u32(0, bufs[k]->base ? block3ds + uint32_t(bufs[k]->base - d.rect.block) : 0);
        b.u32(4, bufs[k]->used);
        b.u32(8, bufs[k]->size);
        b.u8(0xC, bufs[k]->m0C);
    }
    w.u8(0x2C, d.rect.built);
    w.u8(0x2D, d.rect.m29);
    w.u8(0x30, d.vertexCount());
    w.u8(0x31, d.colorRow);
    w.u8(0x32, d.colorRowFlushed);
    w.u8(0x33, d.texRow);
    w.u8(0x34, d.texRowFlushed);
    w.u8(0x35, d.m35);
    for (uint32_t i = 0; i < albw::FontDrawerBase::kVertices; ++i)
        if (d.verticesWritten[i])
            for (uint32_t j = 0; j < 4; ++j)
                w.f32(0x88 + 0x10 * i + 4 * j, d.vertices[i][j]);
    for (uint32_t i = 0; i < albw::FontDrawerBase::kUniforms; ++i)
        if (d.uniformsWritten[i])
            for (uint32_t j = 0; j < 4; ++j)
                w.f32(0x1F8 + 0x10 * i + 4 * j, d.uniforms[i][j]);
    if (d.commandsBuilt)
        for (uint32_t j = 0; j < 4; ++j)
            w.u8(0x5F8 + j, d.deltas[j]);
    for (uint32_t i = 0; i < 4; ++i) {
        w.f32(0x5FC + 4 * i, d.m5FC[i]);
    }
    const void* const calls[4] = {d.calls.first, d.calls.piece, d.calls.lengthSlot, d.calls.list};
    for (uint32_t i = 0; i < 4; ++i)
        w.u32(0x60C + 4 * i, calls[i] ? a3(calls[i]) : 0);
}

// What the set-up wrote in a drawer (0x00400A64, 0x0041E7C4): the rect drawer's buffers when it took them, and the rest.
inline void drawerSetUp(W w, const albw::FontDrawer& d) {
    if (d.rectTaken) {
        const uint32_t block3ds = d.rect.block ? a3(d.rect.block) : 0;
        w.u32(4, block3ds);
        const albw::font::CommandBuffer* const bufs[2] = {&d.rect.commands, &d.rect.tail};
        for (uint32_t k = 0; k < 2; ++k) {
            W b = w.sub(8 + 0x10 * k);
            b.u32(0, bufs[k]->base ? block3ds + uint32_t(bufs[k]->base - d.rect.block) : 0);
            b.u32(4, bufs[k]->used);
            b.u32(8, bufs[k]->size);
            b.u8(0xC, bufs[k]->m0C);
        }
        w.u32(0x28, d.rect.vertexAddress);
        w.u8(0x2C, d.rect.built);
        w.u8(0x2D, d.rect.m29);
    }
    if (d.m78Written)
        for (uint32_t i = 0; i < 4; ++i)
            w.f32(0x78 + 4 * i, d.m78[i]);
    if (d.initialized) {
        for (uint32_t i = 0; i < 3; ++i)
            w.u32(0x61C + 4 * i, d.m61C[i]);
        w.u8(0x628, d.m628);
        w.u8(0x629, d.m629);
        w.u8(0x62A, d.m62A);
        w.u8(0x62B, d.m62B);
        for (uint32_t i = 0; i < 24; ++i)
            w.u32(0x634 + 4 * i, d.m634[i]);
    }
}

// `drawerAC` and `drawerC0` are the 3DS addresses of the drawers +0xAC and +0xC0 point at.
inline void matrices(W w, const albw::Object70B800Matrices& m, uint32_t drawerAC, uint32_t drawerC0) {
    w.u32(0, 0x006F021C);
    for (uint32_t i = 0; i < 16; ++i)
        w.f32(4 + 4 * i, m.m04[i]);
    for (uint32_t i = 0; i < 12; ++i) {
        w.f32(0x44 + 4 * i, m.m44[i]);
        w.f32(0x74 + 4 * i, m.m74[i]);
    }
    w.f32(0xA4, m.mA4);
    w.f32(0xA8, m.mA8);
    w.u32(0xAC, drawerAC);
    w.ptr(0xB0, m.mB0);
    w.u8(0xB7, m.mB7);
    w.u8(0xB8, m.mB8);
    w.u8(0xB9, m.mB9);
    w.u8(0xBA, m.mBA);
    w.u8(0xBB, m.mBB);
    w.u32(0xBC, m.mBC);
    if (m.mC0Written)
        w.u32(0xC0, drawerC0);
    w.u32(0xC4, m.mC4);
}

// An animation transform (0x003FF044) and what its set-up and bindings wrote.
// The transform is named in space 1: its list link (space 0) is at its start on our side, at +4 on the 3DS.
inline void animTransform(BlockImage& img, const nw::lyt::AnimTransformBasic& a) {
    W w = img.at(a3(&a));
    img.name(&a, w.address(), 1);
    w.u32(0, 0x006EFEC0);
    layout_build_image::link(img, w.sub(4), a.link);
    w.u32(0xC, a.res.address3ds());
    w.f32(0x10, a.frame);
    w.u8(0x14, a.enabled ? 1 : 0);
    w.u32(0x18, a.textures ? a3(a.textures) : 0);
    w.u32(0x1C, a.links ? a3(a.links) : 0);
    w.u16(0x20, a.bindCount);
    w.u16(0x22, a.bindCap);
    if (a.textures) {
        W t = img.block(a.textures);
        for (uint32_t i = 0; i < a.textureCount; ++i)
            t.u32(4 * i, a.textures[i] ? a3(a.textures[i]) : 0);
    }
    if (a.links) {
        W l = img.block(a.links);
        for (uint32_t i = 0; i < a.bindCap; ++i) {
            const nw::lyt::AnimLink& k = a.links[i];
            if (k.pane)
                l.ptr(8 * i, k.pane);
            else
                l.ptr(8 * i, k.material);
            l.u32(8 * i + 4, k.content.address3ds());
        }
    }
}

// A layout holder (0x00168434), its layout (built as layout_build_image writes it, `accessor3ds` its accessor's
// address) and its animations.
inline void layoutHolder(BlockImage& img, const albw::LayoutHolder& h, uint32_t accessor3ds) {
    W w = img.block(&h);
    w.ptr(0, h.layout);
    w.ptr(4, h.parent);
    w.u32(8, h.animCount);
    w.u32(0xC, h.anims ? a3(h.anims) : 0);
    w.u32(0x10, h.m10);
    layout_build_image::link(img, w.sub(0x14), h.m14);
    w.u32(0x1C, h.m1C);
    w.u32(0x20, h.m20);
    W s = w.sub(0x24);
    s.u32(0, 0x006F5C98);
    s.u32(4, s.address() + 0xC);
    s.u32(8, 0x40);
    s.u8(0xC + 0x3F, uint8_t(h.name.buffer[0x3F]));
    s.bytes(0xC, h.name.buffer, uint32_t(std::strlen(h.name.buffer)) + 1);
    w.u8(0x70, h.flags);
    if (h.layout)
        layout_build_image::layout(img, *h.layout, accessor3ds);
    if (h.anims) {
        W b = img.block(h.anims);
        for (uint32_t i = 0; i < h.animCount; ++i) {
            const albw::LayoutAnim& a = h.anims[i];
            W e = b.sub(0x38 * i);
            e.u32(0, a.res.file.address3ds());
            e.u32(4, a.res.pai1.address3ds());
            e.u32(8, a.res.pat1.address3ds());
            e.u32(0xC, a.res.pah1.address3ds());
            e.ptr(0x10, a.anim, 1);
            e.f32(0x14, a.frame);
            e.f32(0x18, a.lastFrame);
            e.f32(0x1C, a.speed);
            e.f32(0x20, a.frames);
            e.u32(0x24, a.turns);
            e.u8(0x28, a.loop);
            if (a.bound)
                e.u32(0x2C, a.m2C);
            e.f32(0x30, a.sentFrame);
            e.u8(0x34, a.started);
            e.u8(0x35, a.playing);
            if (a.anim)
                animTransform(img, *a.anim);
        }
    }
}

// The layout singleton's ring, the holders' accessor.
inline uint32_t ring3ds() { return a3(albw::Object70B898::sInstance) + 0x54; }

inline void homeButtonNode(BlockImage& img, const albw::HomeButtonNode& n) {
    W w = img.block(&n);
    node4B9A10(img, w, n, 0x006F137C, 0x006F13D0);
    if (n.m1C)
        layoutHolder(img, *n.m1C, ring3ds());
}

inline void loadIconNode(BlockImage& img, const albw::LoadIconNode& n) {
    W w = img.block(&n);
    node4B9A10(img, w, n, 0x006F19E8, 0x006F1A3C);
    layoutPlay(w.sub(0x74), n.turning);
    if (n.m1C)
        layoutHolder(img, *n.m1C, ring3ds());
}

inline void faderLoadIconNode(BlockImage& img, const albw::FaderLoadIconNode& n) {
    W w = img.block(&n);
    node4B9A10(img, w, n, 0x006F162C, 0x006F1680);
    layoutPlay(w.sub(0x74), n.turning);
    w.ptr(0x80, n.front);
    w.ptr(0x84, n.back);
    w.ptr(0x88, n.frontBack);
    if (n.m1C)
        layoutHolder(img, *n.m1C, ring3ds());
}

inline void wipeNode(BlockImage& img, const albw::WipeNode& n) {
    W w = img.block(&n);
    node4B9A10(img, w, n, 0x006F24C8, 0x006F251C);
    w.f32(0x74, n.centerX);
    w.f32(0x78, n.centerY);
    w.f32(0x7C, n.depth);
    w.u8(0x80, n.onLink);
    w.u8(0x81, n.follow);
    w.u8(0x82, n.byPlace);
    w.ptr(0x94, n.wipe);
    if (n.m1C)
        layoutHolder(img, *n.m1C, ring3ds());
}

template <int N>
void ptrArray(W w, const albw::PtrArrayBuffer<N>& p) {
    w.u32(0, uint32_t(p.array.ptrNum));
    w.u32(4, uint32_t(p.array.ptrNumMax));
    w.u32(8, p.array.ptrs ? w.address() + 0xC : 0);
}

// What the set-up (0x0012D18C, 0x0012D58C) wrote in the singleton `w` and the blocks it made; `loadIcon`: the loading
// icon's node was made by it (it is made once).
inline void setUpPart(BlockImage& img, W w, const albw::Object70B800& s, bool loadIcon) {
    drawerSetUp(w.sub(0x20), s.drawers20);
    drawerSetUp(w.sub(0x77C), s.drawers77C);
    const albw::Object70B898* const lay = albw::Object70B898::sInstance;
    const uint32_t ac = !s.matrices.mAC ? 0
                        : lay && s.matrices.mAC == &lay->rectDrawer ? a3(lay) + 0xF0 : 0xFFFFFFFFu;
    const uint32_t c0 = !s.matrices.mC0 ? 0 : s.matrices.mC0 == &s.drawers20 ? w.address() + 0x20 : 0xFFFFFFFFu;
    W m = w.sub(0x6B4);
    for (uint32_t i = 0; i < 12; ++i)
        m.f32(0x44 + 4 * i, s.matrices.m44[i]);
    m.u32(0xAC, ac);
    m.u32(0xC0, c0);
    m.u8(0xC4, uint8_t(s.matrices.mC4));   // a byte written
    w.u32(0xE10, uint32_t(s.mE10.array.ptrNum));
    for (int32_t i = 0; i < s.mE10.array.ptrNum; ++i)   // the nodes the set-up put in the list
        w.ptr(0xE1C + 4 * uint32_t(i), s.mE10.array.ptrs[i]);
    for (uint32_t i = 0; i < 3; ++i) {
        w.u32(0x182C + 8 * i, s.m182C[i].commands ? a3(s.m182C[i].commands) : 0);
        w.u32(0x1830 + 8 * i, s.m182C[i].words);
        if (s.m182C[i].commands) {
            W c = img.block(s.m182C[i].commands);
            for (uint32_t k = 0; k < s.m182C[i].words; ++k)
                c.u32(4 * k, s.m182C[i].commands[k]);
        }
    }
    for (uint32_t i = 0; i < 12; ++i) {
        w.f32(0x143C + 4 * i, s.view143C[i]);
        w.f32(0x146C + 4 * i, s.view146C[i]);
    }
    for (uint32_t i = 0; i < 16; ++i) {
        w.f32(0x149C + 4 * i, s.proj149C[i]);
        w.f32(0x14DC + 4 * i, s.proj14DC[i]);
        w.f32(0x151C + 4 * i, s.proj151C[i]);
    }
    for (uint32_t i = 0; i < 3; ++i)
        for (uint32_t j = 0; j < 2; ++j)
            for (uint32_t k = 0; k < 16; ++k)
                w.f32(0x169C + 0x80 * i + 0x40 * j + 4 * k, s.m169C[i][j][k]);
    w.f32(0x181C, s.distance181C);
    w.f32(0x1820, s.distance1820);
    for (uint32_t i = 0; i < 2; ++i) {
        w.u32(0x1824 + 4 * i, s.gpuMemory[i] ? a3(s.gpuMemory[i]) : 0);
        if (s.gpuMemory[i])
            render_image::gpuMemoryObject(img, *s.gpuMemory[i]);
    }
    w.ptr(0x1844, s.m1844);
    if (s.m1844)
        homeButtonNode(img, *s.m1844);
    if (loadIcon) {
        w.ptr(0x1848, s.m1848);
        if (s.m1848)
            loadIconNode(img, *s.m1848);
    }
}


// The singleton and what it made.
inline void singleton(BlockImage& img, const albw::Object70B800& s) {
    W w = img.block(&s);
    sound_image::disposer(w, 0x006C6370, s.disposer);
    sound_image::disposer(w.sub(0x10), 0x006EF598, s.singletonDisposer);
    drawer(w.sub(0x20), s.drawers20, 0x006EE410);
    // the layout singleton's rect drawer is at its +0xF0; any other pointer prints as -1, a mismatch
    const albw::Object70B898* const lay = albw::Object70B898::sInstance;
    const uint32_t ac = !s.matrices.mAC ? 0
                        : lay && s.matrices.mAC == &lay->rectDrawer ? a3(lay) + 0xF0 : 0xFFFFFFFFu;
    const uint32_t c0 = !s.matrices.mC0 ? 0 : s.matrices.mC0 == &s.drawers20 ? w.address() + 0x20 : 0xFFFFFFFFu;
    matrices(w.sub(0x6B4), s.matrices, ac, c0);
    drawer(w.sub(0x77C), s.drawers77C, 0x006EE410);
    ptrArray(w.sub(0xE10), s.mE10);
    for (int32_t i = 0; i < s.mE10.array.ptrNum; ++i)   // the nodes the set-up put in the list
        w.ptr(0xE1C + 4 * uint32_t(i), s.mE10.array.ptrs[i]);
    for (uint32_t i = 0; i < 2; ++i)
        ptrArray(w.sub(0xF1C + 0x28C * i), s.mF1C[i]);
    w.u32(0x1434, s.capture ? a3(s.capture) : 0);
    w.u8(0x1438, s.m1438);
    for (uint32_t i = 0; i < 24; ++i)
        w.f32(0x155C + 4 * i, reinterpret_cast<const float*>(&s.stereo)[i]);
    for (uint32_t i = 0; i < 3; ++i) {   // cleared; the set-up fills them
        w.u32(0x182C + 8 * i, 0);
        w.u32(0x1830 + 8 * i, 0);
    }
    w.u32(0x1844, 0);
    w.u32(0x1848, 0);
    w.u32(0x184C, s.m184C);
    if (s.capture)
        captureNode(img, *s.capture);
    if (s.setUpDone)
        setUpPart(img, w, s, true);
}

// The globals the set-up's calls made the first time: the static "Localize" behind its guard (0x001677CC).
inline void setUpGlobals(BlockImage& img, bool localize) {
    if (localize) {
        W w = img.at(0x0070B8B0);
        w.u32(0, albw::gLocalizeGuard);
        w.u32(4, 0x006F5988);
        w.u32(8, 0x00167ADC);
    }
}

// The instance words, and the identity matrices made the first time (`made44`, `made34`).
inline void globals(BlockImage& img, bool instance, bool made44, bool made34) {
    if (instance) {
        W w = img.at(kInstance);
        w.u32(0, albw::Object70B800::sInstance ? a3(albw::Object70B800::sInstance) : 0);
        w.u32(4, albw::Object70B800::sSingletonDisposer_ ? albw::Object70B800::sSingletonDisposer_->objectAddress3ds : 0);
    }
    if (made44) {
        img.at(0x007270F8).u32(0, albw::gIdentity44Guard);
        for (uint32_t i = 0; i < 16; ++i)
            img.at(0x007AF2D4).f32(4 * i, albw::gIdentity44[i]);
    }
    if (made34) {
        img.at(0x007270F4).u32(0, albw::display::gIdentityGuard);
        for (uint32_t i = 0; i < 12; ++i)
            img.at(0x007AF2A4).f32(4 * i, albw::display::gIdentity[i]);
    }
}

}  // namespace game_ui_image
}  // namespace objtest

#endif
