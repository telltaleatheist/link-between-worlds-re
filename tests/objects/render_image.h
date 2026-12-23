// What the render task's prepare makes (src/game/graphics/render_mgr.h, viewport.h, holder_2330f8.h) written out in
// the 3DS layout (tests/objects/block_image.h), for startup_render.py's comparison.
#ifndef ALBW_TESTS_OBJECTS_RENDER_IMAGE_H
#define ALBW_TESTS_OBJECTS_RENDER_IMAGE_H

#include <cstdint>
#include <cstring>
#include <vector>

#include "block_image.h"
#include "boot_image.h"
#include "game/graphics/gx_allocator.h"
#include "game/graphics/holder_2330f8.h"
#include "game/graphics/holder_50450c.h"
#include "game/graphics/holder_2c3034.h"
#include "game/message/msg_mgr.h"
#include "game/graphics/shader_holder.h"
#include "game/graphics/shadow_shapes.h"
#include "game/graphics/model_instance.h"
#include "game/graphics/render_singleton.h"
#include "game/graphics/render_mgr.h"
#include "game/graphics/viewport.h"
#include "game/sead/resource_mgr.h"
#include "sound_image.h"
#include "str_tree_image.h"
#include "tasks_image.h"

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
        x.u8(0x78, half.view.hasBox);
        x.u8(0x79, half.view.planeCount);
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
            // the constructor's seven words and +0x4C, an entry no instance has taken (0x001B80C0)
            for (uint32_t j = 0; j < 7; ++j)
                y.u32(4 * j, 0);
            y.u32(0x4C, e.owner ? sead::Heap::address3dsOf(dynamic_cast<const void*>(e.owner)) : 0);
            sound_image::criticalSection(y.sub(0x50), e.lock);
            y.u8(0x6C, e.m6C);
            y.u8(0x6D, e.m6D);
        }
        x.u8(0x1604, half.view2.hasBox);
        x.u8(0x1605, half.view2.planeCount);
        x.u32(0x160C, half.count2);
        x.u32(0x1610, half.capacity2);
        x.u32(0x1614, x.address() + 0x1618);
        for (int k = 0; k < 0x140; ++k) {
            const Entry3A40D0& e = half.entries2[k];
            W y = x.sub(0x1618 + 0x38 * uint32_t(k));
            y.u32(0x30, e.owner ? sead::Heap::address3dsOf(dynamic_cast<const void*>(e.owner)) : 0);
            y.u8(0x34, e.used);
            if (e.used)   // claimed (0x0023328C): +0x35 is left as the heap's memory was until then
                y.u8(0x35, e.m35);
            y.u8(0x36, e.m36);
        }
        x.u32(0x5C18, half.m5C18);
    }
    w.u8(0xB848, h.mB848);
    w.u8(0xB8C4, h.view.hasBox);
    w.u8(0xB8C5, h.view.planeCount);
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

inline uint32_t addrOf(const void* p) { return p ? a3(p) : 0; }

// The projections and cameras (render_cameras.h): the bytes their constructors write.
inline void projection(W w, uint32_t vtable, const Projection& p) {
    w.u32(0, vtable);
    w.u8(4, p.dirty);
    w.u8(5, p.m05);
    w.u8(0x88, p.posture);
    w.f32(0x8C, p.zScale);
    w.f32(0x90, p.zOffset);
}

inline void perspective(W w, const PerspectiveProjection& p) {
    projection(w, 0x006F6FFC, p);
    const float f[9] = {p.nearZ, p.farZ, p.fovy, p.sinHalf, p.cosHalf, p.tanHalf, p.aspect, p.offset[0], p.offset[1]};
    for (uint32_t i = 0; i < 9; ++i)
        w.f32(0x94 + 4 * i, f[i]);
}

inline void sixSides(W w, uint32_t vtable, const Projection& p, const float (&f)[6]) {
    projection(w, vtable, p);
    for (uint32_t i = 0; i < 6; ++i)
        w.f32(0x94 + 4 * i, f[i]);
}

// The camera holder (0x0050450C): its array's free list as it stands (each free slot naming the next), the projection
// (its two matrices, copied from the stack, are left out on both sides) and its two words (0x0070B9E8).
inline void holder50450C(BlockImage& img, const Holder50450C& h) {
    W w = img.block(&h);
    sound_image::disposer(w, 0x006F8154, h.singletonDisposer);
    w.ptr(0x10, h.m10);
    const auto& a = h.entries;
    const uint32_t slots = w.address() + 0x68, stride = Entry50450C::k3dsSize;
    auto slotAt = [&](const void* p) { return p ? slots + uint32_t(a.slotOf(p)) * stride : 0u; };
    W x = w.sub(0x54);
    x.u32(0, uint32_t(a.ptrNum));
    x.u32(4, uint32_t(a.ptrNumMax));
    x.u32(8, w.address() + 0x630);
    x.u32(0xC, slotAt(a.freeHead));
    x.u32(0x10, slotAt(a.work));
    for (const auto* f = a.freeHead; f; f = f->next)
        w.u32(slotAt(f) - w.address(), slotAt(f->next));
    w.u32(0x658, slotAt(h.m658));
    perspective(w.sub(0x65C), h.perspective);
    w.u8(0x714, h.m714);
}

inline void holder50450CWords(BlockImage& img) {
    W w = img.at(0x0070B9E8);
    w.u32(0, Holder50450C::sInstance ? a3(Holder50450C::sInstance) : 0);
    w.u32(4, Holder50450C::sSingletonDisposer_ ? Holder50450C::sSingletonDisposer_->objectAddress3ds : 0);
}

// A FullShader after its constructor (0x003CD294) and one set-up (0x003CC530): the words each writes, its pointers
// into `binary` (at `binary3ds`).
inline void fullShader(W w, const nn::gr::FullShader& s, const uint8_t* binary, uint32_t binary3ds) {
    auto at = [&](const uint8_t* p) { return p ? binary3ds + uint32_t(p - binary) : 0u; };
    w.u32(0, uint32_t(s.vertexIndex));
    w.u32(4, uint32_t(s.geometryIndex));
    w.u8(8, s.count);
    for (uint32_t i = 0; i < s.count && i < nn::gr::FullShader::kMaxShaders; ++i)
        w.u32(0xC + 4 * i, at(s.dvle[i]));
    if (s.count)
        w.u32(0x8C, at(s.code));
    w.u32(0x90, s.codeWords);
    for (uint32_t i = 0; i < s.descriptorCount && i < nn::gr::FullShader::kMaxDescriptors; ++i)
        w.u32(0x94 + 4 * i, s.descriptors[i]);
    w.u32(0x294, s.descriptorCount);
    w.u8(0x298, s.mode);
    w.u32(0x29C, s.boolMask[0]);
    w.u32(0x2A0, s.boolMask[1]);
    for (uint32_t i = 0; i < s.outputWords && i < nn::gr::FullShader::kOutputWords; ++i)
        w.u32(0x2A4 + 4 * i, s.outputs[i]);
    w.u32(0x364, s.outputWords);
    for (uint32_t v = 0; v < s.count && v < nn::gr::FullShader::kMaxShaders; ++v)
        for (uint32_t i = 0; i < s.constantWords[v] && i < nn::gr::FullShader::kConstantWords; ++i)
            w.u32(0x368 + 0x928 * v + 4 * i, s.constants[v][i]);
    for (uint32_t v = 0; v < nn::gr::FullShader::kMaxShaders; ++v)
        w.u32(0x12868 + 4 * v, s.constantWords[v]);
}

// A draw item just made, in no list (draw_item.h), with its kind's vtable.
inline void drawItem(W w, uint32_t vtable, const DrawItem& d) {
    w.u32(0, vtable);
    for (uint32_t k = 0; k < 7; ++k) {
        const W x = w.sub(4 + 0x10 * k);
        x.u32(0, 0);
        x.u32(4, 0);
        x.u32(8, w.address());
        x.u32(0xC, 0);
    }
    w.u32(0x78, d.keyLow);
    w.u32(0x7C, d.keyHigh);
    w.u32(0x80, d.materialWord);
    w.u8(0x84, d.state20);
    w.u8(0x85, d.uniform);
    w.u8(0x86, d.mesh06);
    w.u8(0x87, d.layer);
    w.u8(0x88, d.m88);
    w.u8(0x89, d.mesh07);
}

// The shader holder (0x002C2574) and its copy of the shader file.
inline void shaderHolder(BlockImage& img, const ShaderHolder& h) {
    W w = img.block(&h);
    sound_image::disposer(w, 0x006EF724, h.singletonDisposer);
    w.u32(0x10, h.binary3ds);
    if (h.binary)
        img.block(h.binary).bytes(0, h.binary, h.binarySize);
    for (uint32_t i = 0; i < 3; ++i)
        fullShader(w.sub(0x14 + nn::gr::FullShader::k3dsSize * i), h.shaders[i], h.binary, h.binary3ds);
    w.u32(0x37ACC, h.m37ACC);
    w.u32(0x37AD0, h.m37AD0);
    w.u32(0x37AD4, h.m37AD4);
    w.u32(0x37AD8, h.m37AD8);
    const nn::gr::BindSymbol* const symbols[3] = {&h.user, &h.proj, &h.view};
    for (uint32_t i = 0; i < 3; ++i) {
        const W x = w.sub(0x37ADC + 8 * i);
        x.u8(0, symbols[i]->table);
        x.u8(1, symbols[i]->kind);
        x.u8(2, symbols[i]->first);
        x.u8(3, symbols[i]->last);
        const uint8_t* const name = reinterpret_cast<const uint8_t*>(symbols[i]->name);
        x.u32(4, name ? h.binary3ds + uint32_t(name - h.binary) : 0);
    }
    for (uint32_t i = 0; i < 3; ++i) {
        const W x = w.sub(0x37AF4 + 0x1C * i);
        x.u32(0, uint32_t(h.arrays[i].array.ptrNum));
        x.u32(4, uint32_t(h.arrays[i].array.ptrNumMax));
        x.u32(8, x.address() + 0xC);
    }
    w.u32(0x37B48, h.fixedList.vram);
    w.u32(0x37B4C, h.fixedList.words);
    for (uint32_t i = 0; i < 3; ++i) {
        w.u32(0x37B50 + 8 * i, h.shaderLists[i].vram);
        w.u32(0x37B54 + 8 * i, h.shaderLists[i].words);
    }
    drawItem(w.sub(0x37B68), 0x006EF6EC, h.draw1);
    drawItem(w.sub(0x37BF8), 0x006EF708, h.draw2);
    for (uint32_t i = 0; i < 18; ++i)
        w.u8(0x37C88 + i, h.m37C88[i]);
}

inline void shaderHolderWords(BlockImage& img) {
    W w = img.at(0x0070BA08);
    w.u32(0, ShaderHolder::sInstance ? a3(ShaderHolder::sInstance) : 0);
    w.u32(4, ShaderHolder::sSingletonDisposer_ ? ShaderHolder::sSingletonDisposer_->objectAddress3ds : 0);
}

// The shadow shapes (0x001B8DCC) and their four draw items.
inline void shadowShapes(BlockImage& img, const ShadowShapes& s) {
    W w = img.block(&s);
    auto model = [](const BchModel* m) { return m ? sead::Heap::address3dsOf(m) : 0u; };
    sound_image::disposer(w, 0x006EF64C, s.singletonDisposer);
    for (uint32_t i = 0; i < 8; ++i)
        w.u32(0x10 + 4 * i, model(s.shapes[i]));
    w.u32(0x30, model(s.coneF));
    w.u32(0x34, model(s.coneB));
    for (uint32_t i = 0; i < 5; ++i) {
        const ShapeBounds& b = s.bounds[i];
        const W x = w.sub(0x38 + 0x1C * i);
        x.u32(0, b.model ? model(b.model) + 0xE0 : 0);
        for (uint32_t k = 0; k < 3; ++k) {
            uint32_t c, h;
            std::memcpy(&c, &b.center[k], 4);
            std::memcpy(&h, &b.half[k], 4);
            x.u32(4 + 4 * k, c);
            x.u32(0x10 + 4 * k, h);
        }
    }
    for (uint32_t i = 0; i < 2; ++i)
        sound_image::offsetList(img, w, 0x118 + 0x10 * i, s.lists[i]);
    auto instance = [](const ModelInstance* i) { return i ? sead::Heap::address3dsOf(dynamic_cast<const void*>(i)) : 0u; };
    w.u32(0x138, instance(s.plane));
    w.u32(0x13C, instance(s.plane2));
    for (uint32_t i = 0; i < 4; ++i) {
        const ShadowDraw* const d = s.draws[i];
        w.u32(0x140 + 4 * i, d ? a3(d) : 0);
        if (!d)
            continue;
        W x = img.block(d);
        drawItem(x, 0x006EF508, *d);
        x.u32(0x8C, a3(d->owner));
        x.u32(0x90, model(d->shape));
        x.u8(0x94, d->first);
        x.u8(0x95, d->m95);
        x.u8(0x96, d->second);
    }
    w.u8(0x150, s.ready);
    w.u8(0x151, s.m151);
}

inline void shadowShapesWords(BlockImage& img) {
    W w = img.at(0x0070BCD0);
    w.u32(0, ShadowShapes::sInstance ? a3(ShadowShapes::sInstance) : 0);
    w.u32(4, ShadowShapes::sSingletonDisposer_ ? ShadowShapes::sSingletonDisposer_->objectAddress3ds : 0);
}

inline void directProjection(W w, const DirectProjection& p) {
    projection(w, 0x006F67AC, p);
    for (uint32_t i = 0; i < 16; ++i)
        w.f32(0x94 + 4 * i, p.matrix[i]);
}

inline void camera(W w, uint32_t vtable, const Camera& c) {
    w.u32(0, vtable);
    for (uint32_t i = 0; i < 12; ++i)
        w.f32(4 + 4 * i, c.view[i]);
}

inline void cameraSet(BlockImage& img, uint32_t vtable, const CameraSet& s) {
    W w = img.block(&s);
    sound_image::disposer(w, vtable, s.disposer);
    camera(w.sub(0x10), 0x006F5108, s.lookAt);
    const float* v[3] = {s.lookAt.eye, s.lookAt.target, s.lookAt.up};
    for (uint32_t k = 0; k < 3; ++k)
        for (uint32_t i = 0; i < 3; ++i)
            w.f32(0x44 + 12 * k + 4 * i, v[k][i]);
    perspective(w.sub(0x68), s.perspective);
    camera(w.sub(0x190), 0x006F50DC, s.direct);
    for (uint32_t i = 0; i < 12; ++i)
        w.f32(0x1C4 + 4 * i, s.direct.matrix[i]);
    directProjection(w.sub(0x1F4), s.directProjection);
    w.u32(0x2C8, s.m2C8);
    for (uint32_t i = 0; i < 5; ++i)
        w.u8(0x2CC + i, s.m2CC[i]);
    w.bytes(0x2D4, s.cleared, sizeof s.cleared);
    for (uint32_t i = 0; i < 11; ++i)
        w.u32(0x4E4 + 4 * i, s.m4E4[i]);
    w.u32(0x510, uint32_t(s.m510));
    for (uint32_t i = 0; i < 4; ++i)
        w.u32(0x514 + 4 * i, s.m514[i]);
    w.u8(0x524, s.m524);
}

inline void stereoCameraSet(BlockImage& img, const StereoCameraSet& s) {
    cameraSet(img, 0x006E632C, s);
    W w = img.block(&s);
    for (uint32_t k = 0; k < 2; ++k) {
        directProjection(w.sub(0x528 + 0xD4 * k), s.projections[k]);
        W c = w.sub(0x6D0 + 0x64 * k);
        camera(c, 0x006F50DC, s.cameras[k]);
        for (uint32_t i = 0; i < 12; ++i)
            c.f32(0x34 + 4 * i, s.cameras[k].matrix[i]);
    }
    for (uint32_t i = 0; i < 24; ++i)
        w.f32(0x798 + 4 * i, reinterpret_cast<const float*>(&s.stereo)[i]);
    w.f32(0x7F8, s.m7F8);
    w.f32(0x7FC, s.m7FC);
    w.u8(0x800, s.m800);
    w.f32(0x804, s.m804);
    w.f32(0x808, s.m808);
}

inline void gpuMemoryObject(BlockImage& img, const GpuMemoryObject& g) {
    W w = img.block(&g);
    sound_image::disposer(w, 0x006DE848, g.disposer);
    const uint32_t words[] = {g.cursor.at, g.cursor.start, g.cursor.piece, g.cursor.lengthSlot, g.cursor.firstBytes, g.previous,
                              g.blocks[0], g.blocks[1], g.ends[0], g.ends[1], g.starts[0], g.starts[1], g.firstBytes};
    for (uint32_t i = 0; i < 13; ++i)
        w.u32(0x10 + 4 * i, words[i]);
    w.u8(0x44, g.next);
    w.u8(0x45, g.built);
    w.u8(0x46, g.recording);
    w.u8(0x47, g.recorded);
}

inline void heapCommands(BlockImage& img, W w, const HeapCommands& c) {
    w.u32(0, addrOf(c.block));
    w.u32(4, c.words);
    if (c.block) {
        W b = img.block(c.block);
        for (uint32_t i = 0; i < c.words; ++i)
            b.u32(4 * i, c.block[i]);
    }
}

const sound_image::PmfName<void (RenderSingleton::*)()> kRenderSingletonMethods[] = {{&RenderSingleton::onDelegate, 0x0012FDB4}};

// The third singleton and everything its constructor makes: the camera sets, the GPU memory objects, the Culling
// thread (not its stack) and the two command lists in the heap.
inline void renderSingleton(BlockImage& img, const RenderSingleton& s) {
    W w = img.block(&s);
    const uint32_t at = w.address();
    w.u32(0, 0x006C63F4);
    sound_image::disposer(w.sub(4), 0x006EF5A8, s.singletonDisposer);
    w.u32(0x14, s.m14);
    w.u16(0x18, s.m18);
    w.u16(0x1A, s.m1A);
    sound_image::delegate(img, w.sub(0x30), 0x006F7AAC, s.delegate, kRenderSingletonMethods);
    for (uint32_t i = 0; i < 3; ++i)
        w.u32(0x40 + 4 * i, addrOf(s.gpuMemory[i]));
    w.ptr(0x4C, s.list4C);
    sound_image::listImpl(img, w, 0x50, s.list50);
    // the first pool: its array over its pointers, its free list through its slots
    const SlotPool& a = s.poolA;
    auto slotAt = [&](const PoolSlot* p) { return p ? at + 0x5C + 0x14 + 8 * uint32_t(p - a.slots) : 0; };
    w.u32(0x5C, uint32_t(a.array.ptrNum));
    w.u32(0x60, uint32_t(a.array.ptrNumMax));
    w.u32(0x64, a.array.ptrs ? at + 0x5C + 0x1014 : 0);
    w.u32(0x68, slotAt(a.freeHead));
    w.u32(0x6C, slotAt(a.work));
    // a slot listed in the array was taken (0x001300D4): its instance and its byte; the others hold the next free one
    bool taken[0x200] = {};
    for (int32_t i = 0; i < a.array.ptrNum; ++i) {
        const PoolSlot* p = static_cast<const PoolSlot*>(a.array.ptrs[i]);
        w.u32(0x5C + 0x1014 + 4 * uint32_t(i), slotAt(p));
        if (p)
            taken[p - a.slots] = true;
    }
    for (uint32_t i = 0; i < 0x200; ++i) {
        if (!taken[i]) {
            w.u32(0x70 + 8 * i, slotAt(a.slots[i].next));
            continue;
        }
        const ModelInstance* m = a.slots[i].taken.instance;
        w.u32(0x70 + 8 * i, m ? sead::Heap::address3dsOf(dynamic_cast<const void*>(m)) : 0);
        w.u8(0x74 + 8 * i, a.slots[i].taken.leaving);
    }
    const PointerPool* pools[2] = {&s.poolB, &s.poolC};
    const uint32_t poolAt[2] = {0x1870, 0x207C};
    for (int k = 0; k < 2; ++k) {
        w.u32(poolAt[k], uint32_t(pools[k]->array.ptrNum));
        w.u32(poolAt[k] + 4, uint32_t(pools[k]->array.ptrNumMax));
        w.u32(poolAt[k] + 8, pools[k]->array.ptrs ? at + poolAt[k] + 0xC : 0);
    }
    w.u32(0x2888, s.layerMeshes ? a3(&s) + (s.layerMeshes == &s.poolC ? 0x207C : 0x1870) : 0);
    for (uint32_t i = 0; i < 5; ++i)
        sound_image::listImpl(img, w, 0x288C + 0xC * i, s.lists[i]);
    w.u32(0x28C8, s.layerList ? a3(&s) + 0x288C + 0xC * uint32_t(s.layerList - s.lists) : 0);
    w.u32(0x28CC, s.m28CC);
    for (uint32_t i = 0; i < 3; ++i) {
        w.u32(0x28D0 + 4 * i, addrOf(s.stereoSets[i]));
        w.u32(0x28DC + 4 * i, addrOf(s.cameraSets[i]));
    }
    const auto inSet = [&](const void* part) {   // a part of a set drawn with, by where the 3DS has it
        for (const StereoCameraSet* const c : s.stereoSets)
            for (uint32_t e = 0; c && e < 2; ++e)
                if (part == &c->cameras[e])
                    return addrOf(c) + 0x6D0 + 0x64 * e;
        for (const CameraSet* const c : s.cameraSets) {
            const void* const parts[4] = {c ? &c->lookAt : nullptr, c ? &c->perspective : nullptr, c ? &c->direct : nullptr,
                                          c ? &c->directProjection : nullptr};
            const uint32_t at[4] = {0x10, 0x68, 0x190, 0x1F4};
            for (uint32_t i = 0; c && i < 4; ++i)
                if (part == parts[i])
                    return addrOf(c) + at[i];
        }
        return part == &s.frustum ? a3(&s) + 0x2A00 : 0u;
    };
    w.u32(0x28E8, addrOf(s.drawnSet));
    w.u32(0x28EC, addrOf(s.culling));
    w.u8(0x2968, s.views[0].hasBox);
    w.u8(0x2969, s.views[0].planeCount);
    w.u8(0x29E4, s.views[1].hasBox);
    w.u8(0x29E5, s.views[1].planeCount);
    for (uint32_t i = 0; i < 3; ++i) {
        w.f32(0x29E8 + 4 * i, s.m29E8[i]);
        w.f32(0x2B68 + 4 * i, s.m2B68[i]);
        w.f32(0x2B74 + 4 * i, s.m2B74[i]);
    }
    w.f32(0x29F4, s.m29F4);
    w.u32(0x29F8, inSet(s.drawnCamera));
    w.u32(0x29FC, inSet(s.drawnProjection));
    const FrustumProjection& f = s.frustum;
    sixSides(w.sub(0x2A00), 0x006F69D8, f, {f.nearZ, f.farZ, f.top, f.bottom, f.left, f.right});
    const OrthoProjection& o = s.ortho;
    sixSides(w.sub(0x2AAC), 0x006F5CBC, o, {o.nearZ, o.farZ, o.top, o.bottom, o.left, o.right});
    for (uint32_t i = 0; i < 4; ++i) {
        w.u8(0x2B58 + i, s.m2B58[i]);
        w.u8(0x2B60 + i, s.m2B60[i]);
    }
    w.u32(0x2B5C, s.m2B5C);
    w.u32(0x2B64, s.m2B64);
    w.u32(0x2B80, s.m2B80);
    for (uint32_t i = 0; i < 9; ++i)
        w.f32(0x2B84 + 4 * i, s.m2B84[i]);
    w.u32(0x2BA8, s.m2BA8);
    sound_image::criticalSection(w.sub(0x2BAC), *s.lockA);
    sound_image::criticalSection(w.sub(0x2BC8), *s.lockB);
    w.u32(0x2BE4, s.surface ? sead::Heap::address3dsOf(dynamic_cast<const void*>(s.surface)) : 0);
    heapCommands(img, w.sub(0x2BE8), s.depthList);
    heapCommands(img, w.sub(0x2BF0), s.maskList);
    w.u32(0x2BF8, s.depthListAt6 ? addrOf(s.depthList.block) + 4 * uint32_t(s.depthListAt6 - s.depthList.block) : 0);
    w.u32(0x2BFC, s.fixedListVram);
    w.u32(0x2C00, s.fixedListWords);
    w.u32(0x2C04, s.stateListVram);
    w.u32(0x2C08, s.stateListWords);
    w.f32(0x2C10, s.m2C10);
    w.f32(0x2C14, s.m2C14);
    for (uint32_t i = 0; i < 8; ++i)
        w.u8(0x2C18 + i, s.m2C18[i]);
    const uint32_t tailWords[3] = {addrOf(s.eyeViews[0]), addrOf(s.eyeViews[1]), s.eyeHeap ? s.eyeHeap->objectAddress3ds : 0};
    for (uint32_t i = 0; i < 3; ++i)
        w.u32(0x2C20 + 4 * i, tailWords[i]);
    for (uint32_t i = 0; i < 2; ++i) {
        const ModelInstance* const m = i ? s.stencilPlane : s.stencilSphere;
        w.u32(0x2C2C + 4 * i, m ? sead::Heap::address3dsOf(dynamic_cast<const void*>(m)) : 0);
    }
    for (const StereoCameraSet* c : s.stereoSets)
        if (c)
            stereoCameraSet(img, *c);
    for (const CameraSet* c : s.cameraSets)
        if (c)
            cameraSet(img, 0x006D7880, *c);
    for (const GpuMemoryObject* g : s.gpuMemory)
        if (g)
            gpuMemoryObject(img, *g);
    if (s.culling) {
        writeThreadBase(img, *s.culling, 0x006D6C08, 0x006D6C08 + 0x4C);
        img.block(s.culling).u8(0x8C, s.culling->m8C);
    }
}

// The globals the singleton's making writes, those an operation wrote: its two words (`made`), the Culling thread's wait
// (`waited`: its calc ran the first time) and the console's stereo camera settings (`read`: read the first time).
inline void renderSingletonGlobals(BlockImage& img, bool made, bool waited, bool read) {
    if (made) {
        W w = img.at(0x0070B960);
        w.u32(0, addrOf(RenderSingleton::sInstance));
        w.u32(4, RenderSingleton::sSingletonDisposer_ ? RenderSingleton::sSingletonDisposer_->objectAddress3ds : 0);
    }
    if (waited) {
        W g = img.at(0x0070B934);
        g.u32(0, gCullingWaitGuard);
        g.u32(4, uint32_t(gCullingWait));
        g.u32(8, uint32_t(uint64_t(gCullingWait) >> 32));
    }
    if (read) {
        img.at(0x00714A68).u8(0, 1);
        img.at(0x0079D13C).bytes(0, stereoCameraBlock(), 0x20);
    }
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

inline void holder2C3034(BlockImage& img, const Holder2C3034& h) {
    W w = img.block(&h);
    sound_image::disposer(w, 0x006EF734, h.singletonDisposer);
    sound_image::listImpl(img, w, 0x10, h.list);
    w.u32(0x1C, h.vram);
    w.u32(0x20, h.commands ? a3(h.commands) : 0);
    w.u32(0x24, h.commandWords);
    if (h.commands)
        img.block(h.commands).bytes(0, h.commands, 4 * h.commandWords);
}

// The two words at 0x0070BBD8 and the statics after them (to 0x0070BBF7).
inline void holder2C3034Words(BlockImage& img) {
    W w = img.at(0x0070BBD8);
    w.u32(0, Holder2C3034::sInstance ? a3(Holder2C3034::sInstance) : 0);
    w.u32(4, Holder2C3034::sSingletonDisposer_ ? Holder2C3034::sSingletonDisposer_->objectAddress3ds : 0);
    w.u32(8, uint32_t(Holder2C3034::sWords[0]));
    w.u32(0xC, uint32_t(Holder2C3034::sWords[1]));
    w.u32(0x10, Holder2C3034::sWords2[0]);
    w.u32(0x14, Holder2C3034::sWords2[1]);
    w.u32(0x18, Holder2C3034::sWidth);
    w.u32(0x1C, Holder2C3034::sHeight);
}

// A LibMessageStudio object's header part and its section table.
inline void lmsBinary(BlockImage& img, W w, const albw::lms::Binary& b) {
    w.u32(0, b.data ? sead::Heap::address3dsOf(b.data) : 0);
    w.u32(4, b.fileSize);
    w.u8(8, b.encoding);
    w.u16(0xA, b.sectionCount);
    w.u32(0xC, b.sections ? a3(b.sections) : 0);
    if (!b.sections)
        return;
    W t = img.block(b.sections);
    for (uint32_t i = 0; i < b.sectionCount; ++i) {
        const albw::lms::Section& s = b.sections[i];
        t.u32(0x10 * i, sead::Heap::address3dsOf(s.data));
        t.bytes(0x10 * i + 4, s.type, 4);
        t.u32(0x10 * i + 8, s.size);
        t.u16(0x10 * i + 0xC, s.m0C);
    }
}

template <class Map, class Value>
inline void strTreeMap(BlockImage& img, W w, uint32_t off, const Map& m, Value value) {
    const uint32_t base = m.nodes ? a3(m.nodes) : 0;
    auto at = [&](const typename Map::Node* n) { return n ? base + Map::Node::k3dsSize * uint32_t(n - m.nodes) : 0u; };
    w.u32(off, at(m.root));
    w.u32(off + 4, at(m.freeHead));
    w.u32(off + 8, base);
    w.u32(off + 0xC, uint32_t(m.count));
    w.u32(off + 0x10, uint32_t(m.most));
    if (!m.nodes)
        return;
    W x = img.block(m.nodes);
    for (int32_t i = 0; i < m.most; ++i) {
        const typename Map::Node& n = m.nodes[i];
        const W y = x.sub(Map::Node::k3dsSize * uint32_t(i));
        y.u32(0, n.live ? StrTreeNodeVtable<Map>::kWord : at(n.nextFree));
        if (!n.used)
            continue;
        y.u32(4, at(n.left));
        y.u32(8, at(n.right));
        y.u8(0xC, n.red);
        y.u32(0x10, 0x006F5988);
        y.u32(0x14, at(&n) + 0x20);
        y.u32(0x18, value(n.value));
        y.u32(0x1C, w.address() + off);
        y.bytes(0x20, n.keyBuffer, uint32_t(n.keyLength) + 1);
        y.u8(0x20 + Map::kKeyBuffer - 1, 0);
    }
}

inline void msgProject(BlockImage& img, const albw::MsgProject& pr) {
    const albw::MsgProject* p = &pr;
    {
        W x = img.block(p);
        x.u32(0, 0x006F5920);
        x.u32(4, p->project ? a3(p->project) : 0);
        x.u32(8, uint32_t(p->colorCount));
        x.u32(0xC, p->colors ? a3(p->colors - 2) + 8 : 0);
        x.u32(0x10, uint32_t(p->styleCount));
        x.u32(0x14, p->styles ? a3(p->styles) : 0);
        x.u32(0x18, uint32_t(p->attributeCount));
        x.u32(0x1C, p->attributes ? a3(p->attributes) : 0);
        x.u32(0x20, uint32_t(p->sourceCount));
        if (const albw::lms::Project* q = p->project) {
            W y = img.block(q);
            lmsBinary(img, y, *q);
            const int32_t words[12] = {q->clb1, q->clr1, q->alb1, q->ati2, q->ali2, q->tgg2,
                                       q->tag2, q->tgp2, q->tgl2, q->syl3, q->slb1, q->cti1};
            for (uint32_t i = 0; i < 12; ++i)
                y.u32(0x10 + 4 * i, uint32_t(words[i]));
        }
        if (p->colors) {
            W y = img.block(p->colors - 2);
            for (int32_t i = 0; i < 2 + p->colorCount; ++i)
                y.u32(4 * uint32_t(i), p->colors[i - 2]);
        }
        if (p->styles) {
            W y = img.block(p->styles);
            for (int32_t i = 0; i < p->styleCount; ++i)
                for (uint32_t k = 0; k < 4; ++k)
                    y.u32(16 * uint32_t(i) + 4 * k, uint32_t(p->styles[i].words[k]));
        }
        if (p->attributes) {
            W y = img.block(p->attributes);
            for (int32_t i = 0; i < p->attributeCount; ++i) {
                y.u8(8 * uint32_t(i), p->attributes[i].type);
                y.u32(8 * uint32_t(i) + 4, uint32_t(p->attributes[i].offset));
            }
        }
    }
}

inline void msgText(BlockImage& img, const albw::MsgText& tx) {
    const albw::MsgText* t = &tx;
    W x = img.block(t);
    x.u32(0, t->data ? sead::Heap::address3dsOf(t->data) : 0);
    x.u32(4, 0x006F4F10);
    x.u32(8, t->message ? a3(t->message) : 0);
    x.u32(0xC, uint32_t(t->textCount));
    if (const albw::lms::Message* q = t->message) {
        W y = img.block(q);
        lmsBinary(img, y, *q);
        const int32_t words[4] = {q->lbl1, q->txt2, q->atr1, q->tsy1};
        for (uint32_t i = 0; i < 4; ++i)
            y.u32(0x10 + 4 * i, uint32_t(words[i]));
    }
}

inline void msgMgr(BlockImage& img, const albw::MsgMgr& m) {
    W w = img.block(&m);
    sound_image::disposer(w, 0x006F8020, m.singletonDisposer);
    auto res = [](const sead::NamedResource* r) { return r ? sead::Heap::address3dsOf(r) : 0u; };
    w.u32(0x10, res(m.messageByaml));
    w.u32(0x14, res(m.flowChart));
    w.u32(0x18, m.project ? a3(m.project) : 0);
    w.u32(0x1C, uint32_t(m.fileCount));
    w.u32(0x20, m.files ? a3(m.files) : 0);
    w.u32(0x60, m.m60);
    w.u32(0x64, m.m64 ? 1 : 0);   // where it is on the 3DS is not known here
    if (m.project)
        msgProject(img, *m.project);
    if (m.files) {
        W x = img.block(m.files);
        for (int32_t i = 0; i < m.fileCount; ++i) {
            const albw::HeapSafeString* s = m.files[i].name;
            x.u32(8 * uint32_t(i), s ? a3(s) : 0);
            x.u8(8 * uint32_t(i) + 4, m.files[i].state);
            if (!s)
                continue;
            W y = img.block(s);
            y.u32(0, 0x006F6AD8);
            y.u32(4, s->buffer ? a3(s->buffer) : 0);
            y.u32(8, uint32_t(s->size));
            if (s->buffer)
                img.block(s->buffer).bytes(0, s->buffer, uint32_t(s->size));
        }
    }
    strTreeMap(img, w, 0x24, m.flowEntries, [](int32_t v) { return uint32_t(v); });
    strTreeMap(img, w, 0x38, m.texts, [](const albw::MsgText* t) { return t ? a3(t) : 0u; });
    strTreeMap(img, w, 0x4C, m.courseTexts, [](const albw::MsgText* t) { return t ? a3(t) : 0u; });
    std::vector<const albw::MessageTexts::Node*> todo{m.texts.root, m.courseTexts.root};
    while (!todo.empty()) {   // the message files in the tree
        const albw::MessageTexts::Node* n = todo.back();
        todo.pop_back();
        if (!n)
            continue;
        todo.push_back(n->left);
        todo.push_back(n->right);
        if (n->value)
            msgText(img, *n->value);
    }
}

inline void msgMgrWords(BlockImage& img) {
    W w = img.at(0x0070D7D0);
    w.u32(0, albw::MsgMgr::sInstance ? a3(albw::MsgMgr::sInstance) : 0);
    w.u32(4, albw::MsgMgr::sSingletonDisposer_ ? albw::MsgMgr::sSingletonDisposer_->objectAddress3ds : 0);
}

}  // namespace render_image
}  // namespace objtest

#endif
