// The primitive renderer's objects (src/game/graphics/primitive_renderer.h) written in the 3DS layout, for
// startup_prim.py's operations (tests/objects/prim_ops.cpp; block_image.h has the method).
#ifndef ALBW_TESTS_OBJECTS_PRIM_IMAGE_H
#define ALBW_TESTS_OBJECTS_PRIM_IMAGE_H

#include <cstdint>

#include "block_image.h"
#include "game/graphics/primitive_renderer.h"
#include "game/graphics/primitive_util.h"
#include "game/sead/heap.h"
#include "sound_image.h"

namespace objtest {
namespace prim_image {

using W = BlockImage::Writer;

inline uint32_t addr(const void* p) { return p ? sead::Heap::address3ds(p) : 0; }

// 0x003CD388's bytes: +0x0D to +0x0F and +0x1A on are left.
inline void unit(const W& w, const nn::gr::Unit& u) {
    w.u32(0, u.m00);
    w.u16(4, u.m04);
    w.u16(6, u.m06);
    w.u8(8, u.m08);
    w.u8(9, u.m09);
    w.u8(0xA, u.m0A);
    w.u8(0xB, u.m0B);
    w.u8(0xC, u.m0C);
    w.f32(0x10, u.m10);
    for (uint32_t i = 0; i < 6; ++i)
        w.u8(0x14 + i, u.m14[i]);
}

// 0x003CD3DC's: each unit's pointer back is the set's own address.
inline void unitSet(const W& w, const nn::gr::UnitSet& s) {
    unit(w, s.first.unit);
    w.u8(0x1C, s.first.kind);
    for (uint32_t i = 0; i < 5; ++i)
        w.u32(0x20 + 4 * i, s.first.m20[i]);
    w.u32(0x34, s.first.m34);
    w.u32(0x38, s.first.owner == &s ? w.address() : 0xBAD);
    const W second = w.sub(0x3C);
    unit(second, s.second.unit);
    second.u8(0x1C, s.second.kind);
    second.u32(0x20, s.second.owner == &s ? w.address() : 0xBAD);
    for (uint32_t k = 0; k < 2; ++k) {
        const W o = w.sub(0x60 + 0x24 * k);
        unit(o, s.others[k].unit);
        o.u8(0x1C, s.others[k].kind);
        o.u8(0x1D, s.others[k].m1D);
        o.u32(0x20, s.others[k].owner == &s ? w.address() : 0xBAD);
    }
}

// Each stage is copied in whole (0x003CD588), so all its 0x18 bytes are written.
inline void combiner(const W& w, const nn::gr::Combiner& c) {
    for (uint32_t i = 0; i < 6; ++i) {
        const nn::gr::CombinerStage& s = c.stages[i];
        const W t = w.sub(0x18 * i);
        t.u8(0, s.m00);
        for (uint32_t k = 0; k < 3; ++k) {
            t.u8(1 + k, s.m01[k]);
            t.u8(4 + k, s.m04[k]);
            t.u8(0xA + k, s.m0A[k]);
            t.u8(0xD + k, s.m0D[k]);
        }
        t.u8(7, s.m07);
        t.u8(8, s.m08);
        t.u8(9, s.m09);
        t.u8(0x10, s.m10);
        t.u8(0x11, s.m11);
        for (uint32_t k = 0; k < 4; ++k)
            t.u8(0x12 + k, s.m12[k]);
        t.u16(0x16, s.reg);
    }
    for (uint32_t k = 0; k < 4; ++k)
        w.u8(0x90 + k, c.m90[k]);
}

// The name is inside the file's bytes the renderer read.
inline void symbol(const W& w, const nn::gr::BindSymbol& s) {
    w.u8(0, s.table);
    w.u8(1, s.kind);
    w.u8(2, s.first);
    w.u8(3, s.last);
    w.u32(4, s.name ? sead::Heap::address3dsOf(s.name) : 0);
}

// The constructors write all but the indices' pointer, which the meshes' part does.
inline void indexStream(const W& w, const sead::IndexStream& s) {
    w.u32(0, addr(s.indices));
    w.u32(4, s.physical);
    w.u32(8, s.count);
    w.u8(0xC, s.m0C);
}

// The attribute object as 0x0049790C leaves it (effect_ops.cpp writes the effect renderer's the same way).
inline void vertexObject(const W& w, const nn::gr::Vertex& v) {
    w.u32(0, v.m000);
    w.bytes(4, v.commands, sizeof v.commands);
    for (uint32_t i = 0; i < 12; ++i) {
        w.u8(0x154 + i, v.enabled[i]);
        const nn::gr::LoadArray& a = v.arrays[i];
        const W t = w.sub(0x160 + 0x70 * i);
        t.u32(0, a.address);
        for (uint32_t k = 0; k < 12; ++k) {
            t.u8(4 + k, a.types[k]);
            t.u32(0x10 + 4 * k, a.bytes[k]);
            t.u32(0x40 + 4 * k, uint32_t(a.regs[k]));
        }
        const nn::gr::ConstAttribute& f = v.consts[i];
        const W u = w.sub(0x6A0 + 0x14 * i);
        u.u8(0, f.set);
        for (uint32_t k = 0; k < 4; ++k)
            u.f32(4 + 4 * k, f.values[k]);
    }
}

inline void mesh(const W& w, const sead::PrimitiveMesh& m) {
    vertexObject(w, m.vertex);
    indexStream(w.sub(0x790), m.index);
    w.u32(0x7A0, addr(m.positions));
    w.u32(0x7A4, addr(m.texCoords));
    w.u32(0x7A8, addr(m.colorRates));
}

// A block's first `size` bytes, all written, when the heap gave it.
inline void whole(BlockImage& image, const void* block, uint32_t size) {
    if (block)
        image.block(block).bytes(0, block, size);
}

// A mesh's arrays, `vertices` long, and its indices, every byte of them written (none in a list the heap had no room
// for, whose writes the tables skip).
inline void meshArrays(BlockImage& image, const sead::PrimitiveMesh& m, uint32_t vertices) {
    whole(image, m.positions, 12 * vertices);
    whole(image, m.texCoords, 8 * vertices);
    whole(image, m.colorRates, 4 * vertices);
    whole(image, m.index.indices, 2 * m.index.count);
}

// The implementation (0x48F4 bytes) and its two command lists.
inline void implementation(BlockImage& image, const sead::PrimitiveRendererCTR& r) {
    const W w = image.block(&r);
    w.u32(0, 0x006F6DBC);
    w.u32(4, addr(r.shapes.commands));
    w.u32(8, r.shapes.words);
    for (uint32_t i = 0; i < 9; ++i)
        symbol(w.sub(0xC + 8 * i), r.shapeSymbols[i]);
    w.u32(0x54, addr(r.lines.commands));
    w.u32(0x58, r.lines.words);
    for (uint32_t i = 0; i < 10; ++i)
        symbol(w.sub(0x5C + 8 * i), r.lineSymbols[i]);
    unitSet(w.sub(0xAC), r.units[0]);
    unitSet(w.sub(0x154), r.units[1]);
    combiner(w.sub(0x1FC), r.combiners[0]);
    combiner(w.sub(0x290), r.combiners[1]);
    w.u8(0x324, r.m324);
    for (uint32_t k = 0; k < 7; ++k)
        mesh(w.sub(0x32C + 0x7AC * k), r.meshes[k]);
    for (uint32_t k = 0; k < 4; ++k)
        indexStream(w.sub(0x38E0 + 0x10 * k), r.indexStreams[k]);
    for (uint32_t k = 0; k < 2; ++k)
        mesh(w.sub(0x3920 + 0x7AC * k), r.moreMeshes[k]);
    for (const sead::PrimitiveRendererCTR::Pass* p : {&r.shapes, &r.lines})
        if (p->commands)
            image.block(p->commands).bytes(0, p->commands, 4 * p->words);
    // The meshes' vertex counts (0x00497378 to 0x004978B8).
    static const uint32_t kVertices[7] = {4, 2, 8, 0x22, 0x82, 0x11, 0x21};
    for (uint32_t k = 0; k < 7; ++k)
        meshArrays(image, r.meshes[k], kVertices[k]);
    meshArrays(image, r.moreMeshes[0], 0x22);
    meshArrays(image, r.moreMeshes[1], 0x42);
    for (const sead::IndexStream& s : r.indexStreams)
        whole(image, s.indices, 2 * s.count);
}

// The meshes' tables made once and their guards (0x0070BD28, 0x0074F8B8, 0x0074F948), as written when `made`.
inline void meshTables(BlockImage& image, bool made) {
    namespace U = sead::PrimitiveRendererUtil;
    const W guards = image.at(0x0070BD28);
    const W quad = image.at(0x0074F8B8);
    const W cube = image.at(0x0074F948);
    if (!made)
        return;
    guards.u32(0, U::sQuadGuard);
    guards.u32(4, U::sCubeGuard);
    const W* tables[2] = {&quad, &cube};
    const U::Vertex* rows[2] = {U::sQuad, U::sCube};
    const uint32_t counts[2] = {4, 8};
    for (int t = 0; t < 2; ++t)
        for (uint32_t i = 0; i < counts[t]; ++i) {
            const U::Vertex& v = rows[t][i];
            const W e = tables[t]->sub(0x24 * i);
            for (uint32_t k = 0; k < 3; ++k)
                e.f32(4 * k, v.pos[k]);
            for (uint32_t k = 0; k < 2; ++k)
                e.f32(0xC + 4 * k, v.uv[k]);
            for (uint32_t k = 0; k < 4; ++k)
                e.f32(0x14 + 4 * k, v.color[k]);
        }
}

// The renderer (0x54 bytes): its own disposer, its singleton disposer, its implementation and its matrix.
inline void renderer(BlockImage& image, const sead::PrimitiveRenderer& r) {
    const W w = image.block(&r);
    sound_image::disposer(w, 0x006F6A10, r.disposer);
    sound_image::disposer(w.sub(0x10), 0x006F6A00, r.singletonDisposer);
    w.u32(0x20, addr(r.impl));
    for (uint32_t i = 0; i < 12; ++i)
        w.f32(0x24 + 4 * i, r.modelMtx[i]);
}

// A disposer as its destructor (0x004A1520) leaves it.
inline void destroyedDisposer(const W& d) {
    d.u32(0, 0x006F7DF0);   // sead::IDisposer's vtable, its destructor's
    d.u32(4, 1);            // the heap word a destroyed disposer reads (0x007151D8's)
    d.u32(8, 0);
    d.u32(0xC, 0);
}

// The two words at 0x00715190: the renderer and its singleton disposer.
inline void instanceWords(BlockImage& image) {
    const sead::PrimitiveRenderer* r = sead::PrimitiveRenderer::sInstance;
    const W w = image.at(0x00715190);
    w.u32(0, addr(r));
    const auto* d = sead::PrimitiveRenderer::sSingletonDisposer_;
    w.u32(4, d && r && d == &r->singletonDisposer ? addr(r) + 0x10 : (d ? 0xBAD : 0));
}

}  // namespace prim_image
}  // namespace objtest

#endif
