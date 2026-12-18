// What the render task's prepare makes (src/game/graphics/render_mgr.h, viewport.h, holder_2330f8.h) written out in
// the 3DS layout (tests/objects/block_image.h), for startup_render.py's comparison.
#ifndef ALBW_TESTS_OBJECTS_RENDER_IMAGE_H
#define ALBW_TESTS_OBJECTS_RENDER_IMAGE_H

#include <cstdint>
#include <cstring>

#include "block_image.h"
#include "boot_image.h"
#include "game/graphics/gx_allocator.h"
#include "game/graphics/holder_2330f8.h"
#include "game/graphics/render_mgr.h"
#include "game/graphics/viewport.h"
#include "game/sead/resource_mgr.h"
#include "sound_image.h"

namespace objtest {
namespace render_image {

using W = BlockImage::Writer;
using sound_image::a3;
using sound_image::kNodes;
using namespace albw::display;

constexpr uint32_t kRenderMgr = 0x0070BC28;   // the instance and its disposer
constexpr uint32_t kHolder = 0x0070B928;

// A factory's node in the resource manager's list: its links, the factory, the list.
inline void factoryNode(BlockImage& img, W w, const sead::ResourceFactory& f, const sead::ResourceMgr& mgr) {
    sound_image::listNode(img, w, 0, f.listNode);
    w.u32(8, f.listNode.data ? f.listNode.data->objectAddress3ds : 0);
    w.u32(0xC, f.listNode.list == &mgr.factories ? a3(&mgr) + 0x10 : 0);
}

inline void factory(BlockImage& img, W w, uint32_t vtable, const sead::ResourceFactory& f, const sead::ResourceMgr& mgr) {
    sound_image::disposer(w, vtable, f);
    factoryNode(img, w.sub(0x10), f, mgr);
    boot_image::safeString32(w.sub(0x20), f.ext);
}

// The resource manager's list of factories: its head, and the node of each factory not in the render manager.
inline void factories(BlockImage& img, const sead::ResourceMgr& mgr, const RenderMgr* render) {
    sound_image::listImpl(img, img.at(a3(&mgr) + 0x10), 0, mgr.factories);
    for (const sead::ListNode* n = mgr.factories.startEnd.next; n != &mgr.factories.startEnd; n = n->next) {
        const auto* node = static_cast<const sead::TListMember<sead::ResourceFactory>*>(n);
        const sead::ResourceFactory* f = node->data;
        if (render && (f == &render->bchFactory || f == &render->ctpkFactory))
            continue;
        factoryNode(img, img.at(f->objectAddress3ds + 0x10), *f, mgr);
    }
}

inline void commandList(W w, const CommandList& c) {
    w.u32(0x00, c.id);
    w.ptr(0x04, c.commands);
    w.u32(0x08, c.size);
    w.u32(0x0C, c.used);
    w.u32(0x10, c.m10);
    w.u32(0x14, c.m14);
    w.ptr(0x18, c.records);
    w.u32(0x1C, c.recordCapacity);
    w.u32(0x20, c.recordCount);
    w.u32(0x24, c.m24);
    w.u32(0x28, c.recordIndex);
    w.u32(0x2C, c.mode);
    w.u32(0x30, c.m30);
    w.u32(0x34, c.m34);
    w.u32(0x38, c.m38);
    w.u8(0x3C, c.m3C);
    w.u8(0x3D, c.m3D);
    w.u8(0x3E, 0);
    w.u8(0x3F, 0);
    w.u32(0x40, c.m40);
}

inline void renderMgr(BlockImage& img, const RenderMgr& m, const sead::ResourceMgr& resources) {
    W w = img.block(&m);
    sound_image::disposer(w, 0x006F8164, m.singletonDisposer);
    w.u32(0x10, m.uniformCount);
    w.ptr(0x14, m.uniforms);
    img.name(&m.bchFactory, w.address() + 0x18);
    img.name(&m.ctpkFactory, w.address() + 0x64);
    factory(img, w.sub(0x18), 0x006F6EBC, m.bchFactory, resources);
    factory(img, w.sub(0x64), 0x006F6EE4, m.ctpkFactory, resources);
    w.ptr(0xB0, m.shader);
    w.ptr(0xB4, m.lut);
    commandList(w.sub(0xB8), m.commands);
    sound_image::criticalSection(w.sub(0xFC), m.lock);
    // the command buffer (left as the heap had it) and the records (cleared)
    if (m.commands.commands)
        img.block(m.commands.commands);
    if (m.commands.records) {
        W r = img.block(m.commands.records);
        for (uint32_t i = 0; i < m.commands.recordCapacity * 28; ++i)
            r.u8(i, static_cast<const uint8_t*>(m.commands.records)[i]);
    }
}

inline void instanceWords(BlockImage& img) {
    W w = img.at(kRenderMgr);
    w.u32(0, RenderMgr::sInstance ? a3(RenderMgr::sInstance) : 0);
    w.u32(4, RenderMgr::sSingletonDisposer_ ? RenderMgr::sSingletonDisposer_->objectAddress3ds : 0);
}

inline void viewport(BlockImage& img, const RenderViewport& v) {
    W w = img.block(&v);
    w.u32(0, 0x006C8904);
    w.f32(4, v.min[0]);
    w.f32(8, v.min[1]);
    w.f32(0xC, v.max[0]);
    w.f32(0x10, v.max[1]);
    w.u8(0x14, v.posture);
    if (v.commands) {
        W c = img.block(v.commands);
        w.ptr(0x18, v.commands);
        for (uint32_t i = 0; i < v.words; ++i)
            c.u32(4 * i, v.commands[i]);
    } else {
        w.u32(0x18, v.commandsVram);
    }
    w.u32(0x1C, v.words);
    for (int i = 0; i < 4; ++i)
        w.u32(0x20 + 4 * i, uint32_t(v.rect[i]));
    w.u8(0x30, v.scissor.enabled);
    w.u32(0x34, uint32_t(v.scissor.x));
    w.u32(0x38, uint32_t(v.scissor.y));
    w.u32(0x3C, uint32_t(v.scissor.w));
    w.u32(0x40, uint32_t(v.scissor.h));
    w.u32(0x44, uint32_t(v.scissor.limitX));
    w.u32(0x48, uint32_t(v.scissor.limitY));
}

inline void scratch(BlockImage& img, uint32_t words) {
    if (!words)
        return;
    W w = img.at(kCommandScratch3ds);
    for (uint32_t i = 0; i < words; ++i)
        w.u32(4 * i, commandScratch()[i]);
}

inline void cursors(BlockImage& img) {
    const albw::GxAllocator* g = albw::GxAllocator::sInstance;
    img.at(a3(g->currentA) + 8).u32(0, g->currentA->cursor);
    img.at(a3(g->currentB) + 8).u32(0, g->currentB->cursor);
}

inline void holder(BlockImage& img, const Holder2330F8& h, bool reset) {
    W w = img.block(&h);
    sound_image::disposer(w, 0x006EF67C, h.singletonDisposer);
    for (int i = 0; i < 2; ++i) {
        const Half2334E0& half = h.halves[i];
        W x = w.sub(0x10 + 0x5C1C * uint32_t(i));
        x.u8(0x78, half.m78);
        x.u8(0x79, half.m79);
        if (reset) {
            x.u8(0x7C, half.m7C);
            x.u8(0x7D, half.m7D);
            x.u8(0x1608, half.m1608);
            x.u8(0x1609, half.m1609);
        }
        x.u32(0x80, half.count);
        x.u32(0x84, half.capacity);
        x.u32(0x88, x.address() + 0x8C);
        for (int k = 0; k < 0x30; ++k) {
            const Entry1B80C0& e = half.entries[k];
            W y = x.sub(0x8C + 0x70 * uint32_t(k));
            for (int j = 0; j < 7; ++j)
                y.u32(4 * uint32_t(j), e.words[j]);
            y.u32(0x4C, e.m4C);
            sound_image::criticalSection(y.sub(0x50), e.lock);
            y.u8(0x6C, e.m6C);
            y.u8(0x6D, e.m6D);
        }
        x.u8(0x1604, half.m1604);
        x.u8(0x1605, half.m1605);
        x.u32(0x160C, half.count2);
        x.u32(0x1610, half.capacity2);
        x.u32(0x1614, x.address() + 0x1618);
        for (int k = 0; k < 0x140; ++k) {
            const Entry3A40D0& e = half.entries2[k];
            W y = x.sub(0x1618 + 0x38 * uint32_t(k));
            y.u32(0x30, e.m30);
            y.u8(0x34, e.m34);
            y.u8(0x36, e.m36);
        }
        x.u32(0x5C18, half.m5C18);
    }
    w.u8(0xB848, h.mB848);
    w.u8(0xB8C4, h.mB8C4);
    w.u8(0xB8C5, h.mB8C5);
    w.u32(0xB8C8, h.mB8C8);
    sound_image::criticalSection(w.sub(0xB8CC), h.lockA);
    sound_image::criticalSection(w.sub(0xB8E8), h.lockB);
    w.u8(0xB904, h.mB904);
}

inline void holderWords(BlockImage& img) {
    W w = img.at(kHolder);
    w.u32(0, Holder2330F8::sInstance ? a3(Holder2330F8::sInstance) : 0);
    w.u32(4, Holder2330F8::sSingletonDisposer_ ? Holder2330F8::sSingletonDisposer_->objectAddress3ds : 0);
}

// A uniform record: its slots' names are given as 3DS addresses by `nameAt`.
template <class F>
void uniformRecord(BlockImage& img, const UniformRecord& r, uint32_t uniform3ds, F nameAt) {
    W w = img.block(&r);
    w.u8(0, r.index);
    w.u8(1, 0);
    w.u8(2, 0);
    w.u8(3, 0);
    w.u32(4, uniform3ds);
    for (int i = 0; i < 8; ++i) {
        const UniformSlot& s = r.slots[i];
        W x = w.sub(8 + 8 * uint32_t(i));
        x.u8(0, s.table);
        x.u8(1, s.kind);
        x.u8(2, s.first);
        x.u8(3, s.last);
        x.u32(4, s.name ? nameAt(s.name) : 0);
    }
}

}  // namespace render_image
}  // namespace objtest

#endif
