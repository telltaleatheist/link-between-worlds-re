// The effect system's renderer (effect_system.h, docs/effects.md "The renderer"), decompiled by hand.
#include <cstddef>

#include "game/common/mem_copy.h"
#include "game/common/not_ported.h"
#include "game/effect/effect_heap.h"
#include "game/effect/effect_system.h"
#include "game/graphics/display.h"
#include "game/graphics/gpu_memory.h"
#include "game/graphics/state_commands.h"
#include "game/sdk/gx.h"
#include "game/sead/heap.h"
#include "platform/gfx/record/draw_record.h"

namespace albw {
namespace effect {

namespace {

constexpr uint32_t kVertexBytes = 0x2B0;
constexpr uint32_t kIndexBytes = 0x24;
constexpr uint32_t kVramKind = 0x102;   // what the memory hooks are told the tables are

// 0x003E35DC: `size` bytes at `data` flushed from the cache (FIX (A): the GSP's call is the renderer's).
void flushDataCache(const void* data, uint32_t size) {
    if (gpu::GpuDriver* d = gpu::State::instance().driver)
        d->flushDataCache(data, sead::Heap::address3ds(data), size);
}

// 0x003F3668's part for one table: flushed, then copied to VRAM in `area` through a record, or left where it is (any
// other area). The VRAM's address, 0 with none (the copy is recorded all the same), or the table's own.
uint32_t placeTable(const uint8_t* table, uint32_t size, gpu::BlockNode* block, uint8_t area) {
    const uint32_t at = sead::Heap::address3ds(table);
    flushDataCache(table, size);
    if (area != 1 && area != 2)
        return at;
    gpu::MemoryHooks* hooks = gpu::State::instance().hooks;   // 0x006003B4
    if (!hooks || !hooks->hasAllocate())
        originalFaults(0x003F371C, "no allocate hook: the original calls address 0");
    const uint32_t vram = hooks->allocate(area == 1 ? nn::gx::kAreaVramA : nn::gx::kAreaVramB, kVramKind, 0, size);
    if (block)
        gpu::appendCopyTo(block, at, vram, size);   // 0x005FF398
    else
        gpu::appendCopy(at, vram, size);   // 0x005FF314
    return vram;
}

// The 18 words of one of the fixed lists: the indices' address from VRAM bank A's start, their count, and the
// registers around them as the original computes them.
void drawWords(uint32_t* w, uint32_t physical, uint32_t count) {
    const uint32_t bank = nn::gx::virtualToPhysical(display::bankStart(nn::gx::kAreaVramA)) >> 3;   // 0x001139F8
    const uint32_t words[18] = {1,          0x000F025F, physical - (bank << 3), 0x000F0227, count,      0x000F0228,
                                0,          0x000F0245, 1,                      0x000F022F, 1,          0x000F0245,
                                1,          0x000F0231, 0,                      0x0008025E, 0,          0x0008025E};
    for (int i = 0; i < 18; ++i)
        w[i] = words[i];
}

// The state of one attribute object: a state block's blend and mask commands, then for each of the twelve registers its
// array's or its constant's. The words written from `out`; the end comes back.
uint32_t* stateWords(const nn::gr::Vertex& v, uint32_t* out) {
    display::StateBlock block;   // 0x003CBB00
    block.m00 = 0;
    out = display::blendCommands(block, out, true);           // 0x00561EB4
    out = display::writeMaskCommands(*block.m7C, out, true);  // 0x00562280
    for (uint32_t i = 0; i < 12; ++i) {
        if (v.arrays[i].address != 0) {
            *out++ = 0;
            *out++ = (0x203 + 3 * i) | 0x802F0000u;
            *out++ = 0;
            *out++ = 0;
        } else {
            *out++ = 0;
            *out++ = (0x205 + 3 * i) | 0x000F0000u;
        }
        if (v.consts[i].set) {
            *out++ = i;
            *out++ = 0x803F0232;
            for (int k = 0; k < 4; ++k)
                *out++ = 0;
        }
    }
    return out;
}

}  // namespace

void CommandCopy::assign(EffectHeap* heap_, const uint32_t* words, uint32_t n) {
    if (heap != heap_)
        heap = heap_;
    if (count != n && heap) {
        if (list) {
            heap->free(list);
            list = nullptr;
        }
        if (n)
            list = static_cast<uint32_t*>(heap->alloc(n * 4, 0x80, n * 4));
        count = n;
    }
    if (count && list)
        mem_cpy(list, words, count * 4);   // 0x0010E3C4
}

// 0x003F9A00
void releaseVram(uint32_t address, uint32_t kind) {
    uint32_t area;
    if (display::bankStart(nn::gx::kAreaVramA) <= address && address < nn::gx::vramAreaEnd(nn::gx::kAreaVramA))
        area = nn::gx::kAreaVramA;
    else if (display::bankStart(nn::gx::kAreaVramB) <= address && address < nn::gx::vramAreaEnd(nn::gx::kAreaVramB))
        area = nn::gx::kAreaVramB;
    else
        return;
    if (!gpu::started())   // 0x00600614
        return;
    gpu::MemoryHooks* hooks = gpu::State::instance().hooks;   // 0x006003B4
    if (hooks && hooks->hasFree())
        hooks->free(area, kind, 0, address);
}

// 0x003F3668
bool EffectRenderer::placeTables(gpu::BlockNode* block, uint8_t area) {
    if (verticesGpu) {
        releaseVram(verticesGpu, kVramKind);
        verticesGpu = 0;
    }
    if (indicesGpu) {
        releaseVram(indicesGpu, kVramKind);
        indicesGpu = 0;
    }
    verticesGpu = placeTable(vertices, kVertexBytes, block, area);
    if (!verticesGpu)
        return false;
    indicesGpu = placeTable(indices, kIndexBytes, block, area);
    if (indicesGpu)
        return true;
    if (verticesGpu) {
        releaseVram(verticesGpu, kVramKind);
        verticesGpu = 0;
    }
    return false;
}

// 0x003F3854
bool EffectRenderer::setUp(EffectHeap* heap_, gpu::BlockNode* block, uint8_t area) {
    if (ready)
        return true;
    heap = heap_;
    if (!heap)
        originalFaults(0x003F387C, "no effect heap: its vtable is read through null");
    vertices = static_cast<uint8_t*>(heap->alloc(kVertexBytes, 0x80, kVertexBytes));
    if (!vertices)
        return false;

    // Eight quads a step of 10 deep: their corners (-0.5 or 0.5 across and up), their texture corners, and the six
    // indices of their two triangles.
    float* corner = reinterpret_cast<float*>(vertices);
    float* uv = reinterpret_cast<float*>(vertices + 0x180);
    for (int32_t i = 0; i < 8; ++i) {
        const float z = float(10 * i);
        const float corners[12] = {-0.5f, 0.5f, z, 0.5f, 0.5f, z, -0.5f, -0.5f, z, 0.5f, -0.5f, z};
        const float uvs[8] = {0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f};
        for (int k = 0; k < 12; ++k)
            corner[12 * i + k] = corners[k];
        for (int k = 0; k < 8; ++k)
            uv[8 * i + k] = uvs[k];
        uint8_t* q = vertices + 0x280 + 6 * i;
        q[0] = uint8_t(4 * i);
        q[1] = uint8_t(4 * i + 2);
        q[2] = uint8_t(4 * i + 1);
        q[3] = uint8_t(4 * i + 1);
        q[4] = uint8_t(4 * i + 2);
        q[5] = uint8_t(4 * i + 3);
    }

    indices = static_cast<uint8_t*>(heap->alloc(kIndexBytes, 0x80, kIndexBytes));
    if (!indices) {
        if (vertices) {
            heap->free(vertices);
            vertices = nullptr;
        }
        return false;
    }
    for (uint32_t k = 0; k < 6; ++k) {
        indices[3 * k] = uint8_t(12 * k);
        indices[3 * k + 1] = uint8_t(12 * k + 4);
        indices[3 * k + 2] = uint8_t(12 * k + 8);
        indices[0x12 + 3 * k] = uint8_t(3 * k);
        indices[0x12 + 3 * k + 1] = uint8_t(3 * k + 1);
        indices[0x12 + 3 * k + 2] = uint8_t(3 * k + 2);
    }
    if (!placeTables(block, area))
        return false;

    nn::gr::AttributeSymbol symbol;
    symbol.m0 = 0;
    symbol.m1 = 1;
    symbol.reg = 0;
    symbol.m3 = 0xFF;
    symbol.m4 = 0;
    first.enableArray(symbol, 0x100, 0xB);   // 0x00112D70
    symbol.reg = 1;
    first.enableArray(symbol, 0x100, 7);
    symbol.reg = 0;
    second.enableArray(symbol, 0x100, 1);

    uint32_t words[0x200];   // the original's 0x800 bytes of stack
    quads.physical = nn::gx::virtualToPhysical(verticesGpu + 0x280);
    quads.flag = 1;
    quads.count = 0x30;
    drawWords(words, quads.physical, quads.count);
    lists[1].assign(heap, words, 18);
    lists[2].assign(heap, words, 18);
    sequence.physical = nn::gx::virtualToPhysical(indicesGpu + 0x12);
    sequence.count = 0x12;
    sequence.flag = 1;
    drawWords(words, sequence.physical, sequence.count);
    lists2[1].assign(heap, words, 18);
    lists2[2].assign(heap, words, 18);

    using namespace albw_gfx::record;
    tell_list_begins();   // the blend's and masks' part of the two alone
    lists[0].assign(heap, words, uint32_t(stateWords(first, words) - words));
    tell_list_dropped(lists[0].list);
    tell_list_begins();
    lists2[0].assign(heap, words, uint32_t(stateWords(second, words) - words));
    tell_list_dropped(lists2[0].list);
    ready = 1;
    return true;
}

}  // namespace effect
}  // namespace albw
