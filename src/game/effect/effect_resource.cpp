// The effect file's set-up (effect_resource.h, docs/effects.md "The effect file"), decompiled by hand.
#include "game/effect/effect_resource.h"

#include <cstring>
#include <new>

#include "crt/arm_memcpy.h"
#include "game/common/not_ported.h"
#include "game/effect/effect_heap.h"
#include "game/effect/effect_system.h"
#include "game/graphics/display.h"
#include "game/graphics/gpu_memory.h"
#include "game/sdk/gx.h"
#include "game/sdk/gx_tiling.h"
#include "game/sead/heap.h"
#include "platform/ctr/le_bytes.h"

namespace albw {
namespace effect {

namespace {

constexpr uint32_t kTextureKind = 0x101;     // 0x003F9534: what the memory hooks are told a texture is
constexpr uint32_t kPrimitiveKind = 0x102;   // 0x003F8BE0: and a primitive's buffer
constexpr uint32_t kOne = 0x3F800000;        // 0x003F8BD4: 1.0f, the fill of a buffer the file does not have

using albw_ctr::le32;
using albw_ctr::putLe32;

// The file as the set-up reads it: places in it are offsets from its start, wrapping as the original's addresses do.
// FIX (A): a read or write past its end, which the original makes in whatever follows the file, stops ours at the
// instruction that makes it (docs/fixes.md).
struct File {
    uint8_t* bytes;
    uint32_t size;
    uint32_t at3ds;

    uint8_t* at(uint32_t offset, uint64_t count, uint32_t pc) const {
        if (offset > size || size - offset < count)
            originalFaults(pc, "an effect file read or written past its end");
        return bytes + offset;
    }
    uint32_t u32(uint32_t offset, uint32_t pc) const { return le32(at(offset, 4, pc)); }
    uint16_t u16(uint32_t offset, uint32_t pc) const {
        const uint8_t* p = at(offset, 2, pc);
        return uint16_t(p[0] | p[1] << 8);
    }
    void put(uint32_t offset, uint32_t value, uint32_t pc) const { putLe32(at(offset, 4, pc), value); }
    // The 3DS address of a place, with its bytes when it is inside the file.
    EffectPointer pointer(uint32_t offset) const {
        return EffectPointer{at3ds + offset, offset < size ? bytes + offset : nullptr};
    }
    // Whether the original's pointer to `offset` is null (only an address that wraps to 0 is).
    bool isNull(uint32_t offset) const { return at3ds + offset == 0; }
    // Whether the bytes at `offset` begin "MATC", read a byte at a time as the original reads them.
    bool isMatc(uint32_t offset, uint32_t pc) const {
        static const char kMagic[4] = {'M', 'A', 'T', 'C'};
        for (uint32_t k = 0; k < 4; ++k)
            if (char(*at(offset + k, 1, pc)) != kMagic[k])
                return false;
        return true;
    }
};

// FIX (A): a count whose block size wraps past 32 bits gets the original a block smaller than what it writes there,
// and it writes on past it (docs/fixes.md).
void checkBlock(uint64_t count, uint64_t unit, uint32_t pc) {
    if (count * unit > 0xFFFFFFFFull)
        originalFaults(pc, "an effect file's count whose block wraps past 32 bits: written past it");
}

EffectPointer blockPointer(uint8_t* block) {
    return EffectPointer{block ? sead::Heap::address3ds(block) : 0, block};
}

// 0x003E35DC: `size` bytes at `data` flushed from the cache (FIX (A): the GSP's call is the renderer's).
void flushDataCache(const void* data, uint32_t address, uint32_t size) {
    if (gpu::GpuDriver* d = gpu::State::instance().driver)
        d->flushDataCache(data, address, size);
}

// The game's side of the tiling's work buffers: the GPU manager's memory hooks, main memory, kind 0x100.
class HookTilingMemory final : public nn::gx::TilingMemory {
public:
    explicit HookTilingMemory(gpu::MemoryHooks* hooks) : hooks_(hooks) {}
    bool hasAllocate() const override { return hooks_ && hooks_->hasAllocate(); }
    bool hasFree() const override { return hooks_ && hooks_->hasFree(); }
    uint32_t allocate(uint32_t size) override { return hooks_->allocate(nn::gx::kAreaFcram, 0x100, 0, size); }
    void free(uint32_t address) override { hooks_->free(nn::gx::kAreaFcram, 0x100, 0, address); }

private:
    gpu::MemoryHooks* hooks_;
};

// 0x003EEF68 (upstream matched it as func_003EEF68, which the game build does not link): the effect file's texture
// format (1 RGB, 2 RGBA) as the SDK's (0x65, 0x64), -1 for any other.
uint32_t sdkFormat(uint32_t format) {
    if (format == 1)
        return 0x65;
    if (format == 2)
        return 0x64;
    return 0xFFFFFFFFu;
}

// 0x003EEF24: the pixels at `src` tiled into `dst` (0x003C9E8C); false for an unknown format, no source or no
// destination, or the conversion's error.
bool tile(uint32_t format, uint16_t width, uint16_t height, uint32_t src3ds, const uint8_t* src, uint8_t* dst) {
    if (format == 0xFFFFFFFFu || src3ds == 0 || !dst)
        return false;
    HookTilingMemory memory(gpu::State::instance().hooks);
    uint32_t index = 0;
    return !(nn::gx::tileTexture(format, width, height, src, dst, &index, &memory) & 0x80000000u);
}

// Where one of an emitter's textures is read and written, by offset in the emitter.
struct TexturePlaces {
    uint32_t vramSize, vramOffset, result, rowsSize, rowsOffset, format, width;
    uint32_t pcVramSize, pcRowsSize, pcRowsOffset, pcFormat, pcWidth;
};
constexpr TexturePlaces kTextures[3] = {
    {0xB0, 0xB4, 0xB8, 0xA8, 0xA4, 0xA0, 0x40, 0x003F90C0, 0x003F910C, 0x003F911C, 0x003F9130, 0x003F9134},
    {0x12C, 0x130, 0x134, 0x124, 0x120, 0x11C, 0xBC, 0x003F91B0, 0x003F9200, 0x003F9210, 0x003F922C, 0x003F9224},
    {0x620, 0x624, 0x628, 0x618, 0x614, 0x610, 0x5B0, 0x003F92BC, 0x003F9304, 0x003F9314, 0x003F932C, 0x003F9324},
};

}  // namespace

// 0x003F9AA4
uint32_t copyToVram(const uint8_t* data, uint32_t address, uint32_t size, uint8_t area, uint32_t kind,
                    gpu::BlockNode* block, bool always) {
    if (size != 0)
        flushDataCache(data, address, size);
    if (area != 1 && area != 2)
        return address;
    gpu::MemoryHooks* hooks = gpu::State::instance().hooks;   // 0x006003B4
    if (!hooks || !hooks->hasAllocate())
        originalFaults(0x003F9AF8, "no allocate hook: the original calls address 0");
    const uint32_t vram = hooks->allocate(area == 1 ? nn::gx::kAreaVramA : nn::gx::kAreaVramB, kind, 0, size);
    if (vram == 0 && !always)
        return address;
    if (block)
        gpu::appendCopyTo(block, address, vram, size);   // 0x005FF398
    else
        gpu::appendCopy(address, vram, size);   // 0x005FF314
    return vram;
}

// 0x003F99B8, then 0x003F8674
EffectResource::EffectResource(EffectHeap* heap_, uint8_t* data_, uint32_t size_, int32_t id_, EffectSystem* system_,
                               const Option* option)
    : system(system_), id(id_), data(data_), size(size_), heap(heap_) {
    if (!data)
        originalFaults(0x003F86B8, "no effect file: its header is read through null");
    data3ds = sead::Heap::address3dsOf(data);
    const File file{data, size, data3ds};
    strings = file.pointer(file.u32(0x10, 0x003F86B8));
    textureData = file.pointer(file.u32(0x14, 0x003F86C4));
    const uint32_t setCount = file.u32(8, 0x003F86D0);
    if (setCount == 0)
        return;

    if (option) {
        textureArea = option->textureArea;
        primitiveArea = option->primitiveArea;
        block = option->block;
    } else {
        if (!system)
            originalFaults(0x003F86FC, "no effect system: its areas are read through null");
        textureArea = uint8_t(system->m4E4);
        primitiveArea = uint8_t(system->m4E8);
        block = system->m4F0;
    }

    // The shaders: one object each, and the renderer's places written into each binary's commands.
    const uint32_t shaderSection = file.u32(0x1C, 0x003F8714);
    shaderCount = file.u32(shaderSection, 0x003F871C);
    const uint32_t shaderEntries = shaderSection + file.u32(shaderSection + 0x10, 0x003F8720);
    const uint32_t shaderEnd = shaderEntries + shaderCount * 0x2C;
    if (!heap)
        originalFaults(0x003F873C, "no effect heap: its vtable is read through null");
    checkBlock(shaderCount, 4, 0x003F8794);
    shaders = static_cast<EffectShader**>(heap->alloc(shaderCount * 4, 0x80, shaderCount * sizeof(EffectShader*)));
    for (uint32_t i = 0; i < shaderCount; ++i) {
        void* objectBlock = heap->alloc(EffectShader::k3dsSize, 0x80, sizeof(EffectShader));
        EffectShader* const object = objectBlock ? new (objectBlock) EffectShader : nullptr;   // 0x003F41E0
        if (!shaders)
            originalFaults(0x003F8794, "no room for the shaders' table: written through null");
        shaders[i] = object;
        const uint32_t entry = shaderEntries + i * 0x2C;
        const uint32_t binary = shaderEnd + file.u32(entry + 0x20, 0x003F8798);
        // 0x003F41C8 and 0x003F6EC0: a binary and a size, or nothing.
        if (file.isNull(binary) || file.u32(entry + 0x1C, 0x003F41CC) == 0)
            continue;
        const uint32_t bank = nn::gx::virtualToPhysical(display::bankStart(nn::gx::kAreaVramA)) >> 3;   // 0x00600660
        const uint8_t kind = *file.at(entry, 1, 0x003F6EEC);
        const uint32_t word = binary + file.u32(entry + 0x24, 0x003F6F00) * 4;
        if (kind == 5 || kind == 6) {
            if (!gRenderer)
                originalFaults(0x003F6F64, "no effect renderer: its indices are read through null");
            file.put(word, nn::gx::virtualToPhysical(gRenderer->indicesGpu) - (bank << 3), 0x003F6F74);
        } else {
            if (!gRenderer)
                originalFaults(0x003F6F10, "no effect renderer: its vertices are read through null");
            file.put(word, nn::gx::virtualToPhysical(gRenderer->verticesGpu) - (bank << 3), 0x003F6F20);
            const uint32_t second = file.u32(entry + 0x28, 0x003F6F24);
            if (second != 0)
                file.put(binary + second * 4, nn::gx::virtualToPhysical(gRenderer->verticesGpu + 0x180) - (bank << 3),
                         0x003F6F48);
        }
        if (!object)
            originalFaults(0x003F6F4C, "no room for a shader's object: written through null");
        object->binary = file.pointer(binary);
        object->size = file.u32(entry + 0x1C, 0x003F6F50);
        object->set = 1;
    }

    // The primitives: each buffer copied into the heap (and VRAM, with an area), or made of 1.0 when the file has none.
    const uint32_t primitiveSection = file.u32(0x2C, 0x003F87BC);
    const uint32_t primitiveEntries = primitiveSection + file.u32(primitiveSection + 8, 0x003F87C4);
    primitiveCount = file.u32(primitiveSection, 0x003F87C8);
    const uint32_t primitiveEnd = primitiveEntries + primitiveCount * 0x50;
    if (primitiveCount != 0) {
        checkBlock(primitiveCount, 4, 0x003F8974);
        primitives = static_cast<EffectPrimitive**>(
            heap->alloc(primitiveCount * 4, 0x80, primitiveCount * sizeof(EffectPrimitive*)));
        for (uint32_t i = 0; i < primitiveCount; ++i) {
            void* objectBlock = heap->alloc(EffectPrimitive::k3dsSize, 0x80, sizeof(EffectPrimitive));
            EffectPrimitive* const p = objectBlock ? new (objectBlock) EffectPrimitive : nullptr;
            if (!primitives)
                originalFaults(0x003F8974, "no room for the primitives' table: written through null");
            primitives[i] = p;
            const uint32_t entry = primitiveEntries + i * 0x50;
            file.at(entry, 0x50, 0x003F8978);
            auto word = [&](uint32_t k) { return file.u32(entry + 4 * k, 0x003F8978); };
            const uint32_t positions = primitiveEnd + word(2);
            const uint32_t texcoords = primitiveEnd + word(10);
            const uint32_t indices = primitiveEnd + word(18);
            const bool hasColors = word(6) != 0;
            const uint32_t colors = hasColors ? primitiveEnd + word(6) : 0;
            const bool colorsNull = !hasColors || file.isNull(colors);
            uint32_t colorBytes = 0;
            if (hasColors) {
                // The runtime's division (0x00110710): a divisor of 0 gives 0.
                const uint32_t perEntry = word(5) ? word(4) / word(5) : 0;
                const uint32_t perVertex = word(1) ? word(0) / word(1) : 0;
                if (perEntry == 1 && perVertex != 1) {
                    colorBytes = word(5) * perVertex * 4;
                    if (!p)
                        originalFaults(0x003F89EC, "no room for a primitive's object: written through null");
                    p->repeatColor = 1;
                } else {
                    colorBytes = word(7);
                }
            }
            if (!p)
                originalFaults(0x003F8A10, "no room for a primitive's object: written through null");
            p->area = (primitiveArea == 1 || primitiveArea == 2) ? primitiveArea : 0;
            p->block = block;
            const uint32_t count = word(16);
            const uint32_t positionBytes = word(3);
            const uint32_t texcoordBytes = word(11);
            const uint32_t indexBytes = word(19);
            if (file.isNull(positions) || file.isNull(texcoords) || file.isNull(indices))
                continue;

            // Makes buffer `b` of `bytes` bytes and gives back where the GPU reads it.
            auto make = [&](PrimitiveBuffer& b, uint32_t kind, uint32_t bytes) {
                b.bytes = bytes;
                b.data = static_cast<uint8_t*>(heap->alloc(bytes, 0x80, bytes));
                b.kind = kind;
                return b.data;
            };
            auto place = [&](PrimitiveBuffer& b, uint32_t& gpuAt) {
                const uint32_t at = b.data ? sead::Heap::address3ds(b.data) : 0;
                if (p->area == 0) {
                    gpuAt = at;
                } else {
                    b.vram = 0;
                    uint32_t v = copyToVram(b.data, at, b.bytes, p->area, kPrimitiveKind, p->block, false);
                    b.vram = v;
                    if (v == at) {
                        b.vram = 0;
                        v = at;
                    }
                    gpuAt = v;
                }
                if (b.data)
                    flushDataCache(b.data, at, b.bytes);
            };
            auto fill = [&](PrimitiveBuffer& b, uint64_t words, uint32_t pc, uint32_t storePc) {
                checkBlock(words, 4, pc);
                if (words && !b.data)
                    originalFaults(storePc, "no room for a primitive's buffer: written through null");
                for (uint64_t k = 0; k < words; ++k)
                    putLe32(b.data + 4 * k, kOne);
            };
            auto copy = [&](PrimitiveBuffer& b, uint32_t from, uint32_t bytes, uint32_t pc) {
                const uint8_t* source = file.at(from, bytes, pc);
                if (bytes && !b.data)
                    originalFaults(crt::memcpy1163A0FirstAccess(0, file.at3ds + from, bytes),
                                   "no room for a primitive's buffer: written through null");
                if (bytes)
                    std::memcpy(b.data, source, bytes);   // 0x001163A0: the ranges are apart
            };

            p->ready = 1;
            p->count = count;
            make(p->buffers[0], 3, positionBytes);
            copy(p->buffers[0], positions, positionBytes, 0x003F8ACC);
            place(p->buffers[0], p->gpu[0]);

            if (!colorsNull) {
                make(p->buffers[1], 4, colorBytes);
                if (p->repeatColor) {
                    // FIX (A): a size not a multiple of 16 is written by the original past its block, 16 bytes at a
                    // time (docs/fixes.md).
                    if (colorBytes & 15)
                        originalFaults(0x003F8BC4, "a primitive's repeated color written past its buffer");
                    const uint8_t* first = file.at(colors, 16, 0x003F8B98);
                    if (colorBytes && !p->buffers[1].data)
                        originalFaults(0x003F8BA4, "no room for a primitive's buffer: written through null");
                    for (uint32_t k = 0; k < colorBytes; k += 16)
                        std::memcpy(p->buffers[1].data + k, first, 16);
                } else {
                    copy(p->buffers[1], colors, colorBytes, 0x003F8BF0);
                }
            } else {
                make(p->buffers[1], 4, count << 4);
                fill(p->buffers[1], uint64_t(count) * 4, 0x003F8CA4, 0x003F8CA4);
            }
            place(p->buffers[1], p->gpu[1]);

            if (texcoordBytes == 0) {
                make(p->buffers[2], 2, count << 3);
                fill(p->buffers[2], uint64_t(count) * 2, 0x003F8E30, (count & 1) ? 0x003F8E30 : 0x003F8E44);
            } else {
                make(p->buffers[2], 2, texcoordBytes);
                copy(p->buffers[2], texcoords, texcoordBytes, 0x003F8D7C);
            }
            place(p->buffers[2], p->gpu[2]);

            if (indexBytes != 0) {
                PrimitiveBuffer& b = p->buffers[3];
                make(b, 1, count << 1);
                checkBlock(count, 2, 0x003F8F2C);
                const uint8_t* source = file.at(indices, uint64_t(count) * 4, 0x003F8F28);
                if (count && !b.data)
                    originalFaults((count & 1) ? 0x003F8F2C : 0x003F8F44, "no room for a primitive's indices: written through null");
                for (uint32_t k = 0; k < count; ++k) {
                    b.data[2 * k] = source[4 * k];
                    b.data[2 * k + 1] = source[4 * k + 1];
                }
                const uint32_t at = b.data ? sead::Heap::address3ds(b.data) : 0;
                uint32_t gpuAt = at;
                if (p->area != 0) {
                    b.vram = 0;
                    const uint32_t v = copyToVram(b.data, at, b.bytes, p->area, kPrimitiveKind, p->block, false);
                    b.vram = v;
                    if (v == at)
                        b.vram = 0;
                    else
                        gpuAt = v;
                }
                p->indicesGpu = gpuAt;
            }
        }
    }

    // The emitter sets: each set's record, its emitters' names, textures and tables, and their command words.
    const uint32_t setSection = 0x48;
    // A count of 0x80000000 or more is below 0 to the loop (0x003F8FE8): its block, of the count's wrapped size, is
    // made and nothing is written in it.
    const bool anySets = int32_t(setCount) > 0;
    if (anySets)
        checkBlock(setCount, EffectSetRecord::k3dsSize, 0x003F9010);
    sets = static_cast<EffectSetRecord*>(heap->alloc(setCount * EffectSetRecord::k3dsSize, 0x80,
                                                     anySets ? setCount * sizeof(EffectSetRecord) : 0));
    if (!sets && anySets)
        originalFaults(0x003F9010, "no room for the sets' records: written through null");
    for (int32_t s = 0; s < int32_t(setCount); ++s) {
        EffectSetRecord* const rec = new (&sets[s]) EffectSetRecord;
        const uint32_t entry = setSection + uint32_t(s) * 0x1C;
        rec->entry = entry;
        rec->name = file.pointer(strings.address3ds - data3ds + file.u32(entry + 8, 0x003F9018));
        file.at(entry + 0xC, 4, 0x003F9024);
        const int32_t count = int32_t(file.u32(entry + 0x10, 0x003F9030));
        rec->count = count;
        rec->m0C = file.u32(entry, 0x003F9038);
        rec->shaders = shaders;
        rec->shaderCount = shaderCount;
        rec->primitives = primitives;
        rec->primitiveCount = primitiveCount;
        const uint32_t listAt = file.u32(entry + 0x14, 0x003F9064);
        if (listAt != 0) {
            rec->list = file.pointer(listAt);
            lists.emplace_back();
            std::vector<EffectEmitter*>& listed = lists.back();
            for (int32_t e = 0; e < count; ++e) {
                listed.push_back(nullptr);
                const uint32_t at = file.u32(listAt + uint32_t(e) * 8, 0x003F9090);
                file.at(listAt + uint32_t(e) * 8 + 4, 4, 0x003F909C);
                if (at == 0)
                    continue;
                const uint32_t em = at;
                file.at(em, 0x15C, 0x003F90AC);
                EffectEmitter& out = emitters[em];
                if (out.offset != em) {   // first seen: its words are the file's
                    out.offset = em;
                    for (int k = 0; k < 3; ++k)
                        if (k < 2 || uint64_t(em) + kTextures[k].result + 4 <= size)
                            out.textures[k].address3ds = le32(data + em + kTextures[k].result);
                    out.m138.address3ds = file.u32(em + 0x138, 0x003F93C4);
                }
                listed[e] = &out;
                out.name = file.pointer(strings.address3ds - data3ds + file.u32(em + 0x38, 0x003F90AC));
                const bool third = file.u32(em, 0x003F92A4) == 1 && (file.u32(em + 0x548, 0x003F92B0) & 1);
                for (int k = 0; k < 3; ++k) {
                    if (k == 2) {
                        if (!third)
                            break;
                        file.at(em, 0x718, 0x003F92BC);
                    }
                    const TexturePlaces& t = kTextures[k];
                    const int32_t vramSize = int32_t(file.u32(em + t.vramSize, t.pcVramSize));
                    if (vramSize > 0) {
                        const uint32_t from = textureData.address3ds - data3ds + file.u32(em + t.vramOffset, t.pcVramSize);
                        EffectPointer where = file.pointer(from);
                        if (textureArea == 1 || textureArea == 2) {
                            file.at(from, uint32_t(vramSize), 0x003F9100);   // the bytes the copy reads
                            where.address3ds = copyToVram(where.host, where.address3ds, uint32_t(vramSize),
                                                          textureArea, kTextureKind, block, false);
                            if (where.address3ds != file.pointer(from).address3ds)
                                where.host = nullptr;
                        }
                        out.textures[k] = where;
                        out.tiled[k] = nullptr;
                        continue;
                    }
                    if (int32_t(file.u32(em + t.rowsSize, t.pcRowsSize)) <= 0)
                        continue;
                    const uint32_t from = textureData.address3ds - data3ds + file.u32(em + t.rowsOffset, t.pcRowsOffset);
                    const uint32_t format = file.u32(em + t.format, t.pcFormat);
                    const uint16_t width = file.u16(em + t.width, t.pcWidth);
                    const uint16_t height = file.u16(em + t.width + 2, t.pcWidth);
                    checkBlock(uint64_t(width) * height, format == 2 ? 4 : 3, 0x003CA238);
                    const uint32_t bytes = uint32_t(width) * height * (format == 2 ? 4 : 3);
                    uint8_t* const buffer = static_cast<uint8_t*>(heap->alloc(bytes, 0x80, bytes));
                    out.textures[k] = EffectPointer{};
                    out.tiled[k] = nullptr;
                    const uint32_t sdk = sdkFormat(format);
                    const bool reads = sdk != 0xFFFFFFFFu && !file.isNull(from) && buffer && width && height &&
                                       !(width & 7) && !(height & 7);
                    const uint8_t* source = reads ? file.at(from, bytes, 0x003CA0E4) : nullptr;
                    if (tile(sdk, width, height, file.pointer(from).address3ds, source, buffer)) {
                        out.textures[k] = blockPointer(buffer);
                        out.tiled[k] = buffer;
                    } else {
                        heap->free(buffer);
                    }
                }
                if (file.u32(em + 0x140, 0x003F93A4) != 0) {
                    out.table = true;
                    out.m138 = file.pointer(file.u32(0x24, 0x003F93B8) + file.u32(em + 0x13C, 0x003F93B4));
                }

                // The command words that name the textures: in the emitter's command table (its +0x158), at the
                // places a "MATC" header gives (else the table's first words).
                const uint32_t matcAt = file.u32(0x40, 0x003F93D8);
                matc = file.pointer(matcAt);
                matcSet = true;
                rec->matc = matc;
                rec->matcSet = true;
                const uint32_t m = matcAt + file.u32(em + 0x158, 0x003F93DC);
                int32_t first = 0, second = 0;
                if (file.isMatc(m, 0x003F93F0)) {
                    second = int8_t(*file.at(m + 8, 1, 0x003F9418));
                    first = int8_t(*file.at(m + 4, 1, 0x003F941C));
                }
                file.put(m + 8 + uint32_t(first) * 4, nn::gx::virtualToPhysical(out.textures[0].address3ds) >> 3,
                         0x003F9448);
                if (out.textures[1].address3ds != 0)
                    file.put(m + 8 + uint32_t(second) * 4,
                             nn::gx::virtualToPhysical(out.textures[1].address3ds) >> 3, 0x003F946C);
                if (third) {
                    const uint32_t m3 = matcAt + file.u32(em + 0x714, 0x003F9490);
                    if (file.isMatc(m3, 0x003F9494))
                        first = int8_t(*file.at(m3 + 4, 1, 0x003F94B8));
                    file.put(m3 + 4 + uint32_t(first) * 4,
                             nn::gx::virtualToPhysical(out.textures[2].address3ds) >> 3, 0x003F94D0);
                }
            }
            rec->emitters = listed.data();
        }
        rec->entry2 = rec->entry;
        rec->list2 = rec->list;
        rec->emitters2 = rec->emitters;
        rec->count2 = rec->count;
        rec->m1C = rec->m0C;
    }
}

// 0x003F9538
void EffectResource::release(EffectHeap* given) {
    EffectHeap* const h = given ? given : heap;
    const File file{data, size, data3ds};
    const int32_t setCount = int32_t(file.u32(8, 0x003F9554));
    for (int32_t s = 0; s < setCount; ++s) {
        if (!sets)
            originalFaults(0x003F9570, "no sets' records: read through null");
        const EffectSetRecord& rec = sets[s];
        for (int32_t e = 0; e < int32_t(file.u32(rec.entry + 0x10, 0x003F9574)); ++e) {
            EffectEmitter* const em = rec.emitters ? rec.emitters[e] : nullptr;
            if (!em)
                originalFaults(0x003F958C, "a set's emitter that is not there: read through null");
            const bool third = file.u32(em->offset, 0x003F96DC) == 1 && (file.u32(em->offset + 0x548, 0x003F96E4) & 1);
            for (int k = 0; k < 3; ++k) {
                if (k == 2 && !third)
                    break;
                EffectPointer& t = em->textures[k];
                if (t.address3ds == 0)
                    continue;
                if (file.u32(em->offset + kTextures[k].vramSize, 0x003F9598) == 0) {
                    // FIX (A): a word the set-up did not tile into the heap is given to the heap's free by the
                    // original as it is (docs/fixes.md).
                    if (!em->tiled[k] || em->tiled[k] != t.host)
                        originalFaults(0x003F95B4, "a texture the heap never gave, given back to it");
                    if (!h)
                        originalFaults(0x003F95B4, "no effect heap: its vtable is read through null");
                    h->free(em->tiled[k]);
                } else {
                    releaseVram(t.address3ds, kTextureKind);   // checks the banks as the original does first
                }
                t = EffectPointer{};
                em->tiled[k] = nullptr;
                // The word cleared is a number the file can hold: a later set-up of the same file reads it as 0.
                file.put(em->offset + kTextures[k].result, 0, 0x003F9628);
            }
        }
    }
    if (shaderCount && !h)
        originalFaults(0x003F97E0, "no effect heap: its vtable is read through null");
    for (uint32_t i = 0; i < shaderCount; ++i) {
        EffectShader* const sh = shaders[i];
        if (!sh)
            originalFaults(0x003F6F88, "no shader object: read through null");
        // 0x003F6F80: a binary with no mark (+0x0C) is given back; the set-up marks every one it sets, all of them in the
        // file. FIX (A): one in the file, no block of the heap's, stops where the heap unlinks it (docs/fixes.md).
        if (sh->binary.address3ds && sh->size && !sh->set) {
            if (!sh->binary.host || (sh->binary.host >= data && sh->binary.host < data + size))
                originalFaults(0x0010F204, "a shader's binary inside the file, given back to the heap");
            h->free(sh->binary.host);
        }
        h->free(sh);
    }
    if (!h)
        originalFaults(0x003F9808, "no effect heap: its vtable is read through null");
    h->free(shaders);
    // FIX (A): a file with no sets leaves +0x18 as the heap's memory was, which the original gives back here; ours
    // has null there (docs/fixes.md).
    if (sets) {
        h->free(sets);
        sets = nullptr;
    }
    if (primitives) {
        for (uint32_t i = 0; i < primitiveCount; ++i) {
            EffectPrimitive* const p = primitives[i];
            if (!p)
                originalFaults(0x003F9870, "no primitive object: read through null");
            for (PrimitiveBuffer& b : p->buffers) {
                if (b.data) {
                    h->free(b.data);
                    b.data = nullptr;
                }
                if (b.vram) {
                    releaseVram(b.vram, kPrimitiveKind);
                    b.vram = 0;
                }
            }
            p->count = 0;
            p->ready = 0;
            for (uint32_t& g : p->gpu)
                g = 0;
            p->indicesGpu = 0;
            h->free(p);
        }
        h->free(primitives);
    }
    system = nullptr;
}

// 0x003F7C78
void removeResource(EffectSystem* system, EffectHeap* heap, int32_t id) {
    if (!system)
        originalFaults(0x003F7C80, "no effect system: its table is read through null");
    if (!system->table)
        originalFaults(0x003F7C8C, "no effect system table: read through null");
    if (id < 0 || uint32_t(id) >= system->resources.size())
        originalFaults(0x003F7C8C, "an effect resource's number past the system's table");
    EffectResource* const old = system->resources[uint32_t(id)];
    if (!old)
        originalFaults(heap ? 0x003F954C : 0x003F7C90, "no effect resource of that number: read through null");
    EffectHeap* const h = heap ? heap : old->heap;
    old->release(h);   // with no heap it stops in there
    old->~EffectResource();
    h->free(old);
    system->resources[uint32_t(id)] = nullptr;
    putLe32(system->table + 4 * uint32_t(id), 0);
}

// 0x00564908. FIX (A): with no records the original reads through what the heap's memory was.
int32_t EffectResource::setNumber(const char* name) const {
    const File file{data, size, data3ds};
    const int32_t count = static_cast<int32_t>(file.u32(8, 0x0056491C));
    for (int32_t i = 0; i < count; ++i) {
        if (!sets)
            originalFaults(0x00564938, "no sets' records: read through null");
        if (!sets[i].name.host)
            originalFaults(0x0056493C, "an effect file read past its end");
        if (std::strcmp(name, static_cast<const char*>(static_cast<const void*>(sets[i].name.host))) == 0)   // 0x0010FBAC
            return i;
    }
    return -1;
}

// 0x005648EC
int32_t EffectResource::setNumber(const EffectSystem& system, const char* name, int32_t i) {
    const EffectResource* const resource = system.resources[std::size_t(i)];
    return resource ? resource->setNumber(name) : -1;
}

bool EffectResource::isEndless(int32_t set) const {
    const File file{data, size, data3ds};
    const EffectSetRecord& record = sets[set];
    for (int32_t i = 0; i < record.count; ++i) {
        const EffectEmitter* const emitter = record.emitters ? record.emitters[i] : nullptr;
        if (!emitter)
            originalFaults(0x004A247C, "an emitter set with no emitter there: read through null");
        if (file.u32(emitter->offset + 0x31C, 0x004A247C) == 0x7FFFFFFF || file.u32(emitter->offset + 0x2CC, 0x004A2484) == 0x7FFFFFFF)
            return true;
    }
    return false;
}

// 0x003F7CC4
void entryResource(EffectSystem* system, EffectHeap* heap, uint8_t* data, uint32_t size, int32_t id,
                   const EffectResource::Option* option) {
    if (!system)
        originalFaults(0x003F7CDC, "no effect system: its table is read through null");
    if (!system->table)
        originalFaults(0x003F7CE8, "no effect system table: read through null");
    // FIX (A): a number past the table is read and written by the original in whatever follows it (docs/fixes.md).
    if (id < 0 || uint32_t(id) >= system->resources.size())
        originalFaults(0x003F7CE8, "an effect resource's number past the system's table");
    if (EffectResource* const old = system->resources[uint32_t(id)]) {
        EffectHeap* const h = old->heap;
        old->release(h);
        if (!h)
            originalFaults(0x003F7D00, "no effect heap: its vtable is read through null");
        old->~EffectResource();
        h->free(old);
        system->resources[uint32_t(id)] = nullptr;
        putLe32(system->table + 4 * uint32_t(id), 0);
    }
    if (!heap)
        originalFaults(0x003F7D24, "no effect heap: its vtable is read through null");
    void* block = heap->alloc(EffectResource::k3dsSize, 0x80, sizeof(EffectResource));
    EffectResource* const res = block ? new (block) EffectResource(heap, data, size, id, system, option) : nullptr;
    system->resources[uint32_t(id)] = res;
    putLe32(system->table + 4 * uint32_t(id), res ? sead::Heap::address3ds(res) : 0);
}

}  // namespace effect
}  // namespace albw
