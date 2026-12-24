// An effect file (.ptcl, "SPBD") as the effect system takes it in (0x003F7CC4 over 0x003F99B8 and 0x003F8674): its
// shaders, its primitives copied into the effect heap, its emitter sets, each emitter's textures (tiled into the heap
// when the file has them as rows) and the GPU commands that name them (docs/effects.md, "The effect file"). The
// original rewrites the file's pointer words in place with 32-bit addresses; here the file's bytes keep what they were
// read with but for the GPU's command words, and each pointer word the set-up writes is kept beside them (#847). The
// binary has no type names; these names are ours.
#ifndef ALBW_GAME_EFFECT_EFFECT_RESOURCE_H
#define ALBW_GAME_EFFECT_EFFECT_RESOURCE_H

#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <vector>

#include "game/sdk/gr_vertex.h"

namespace albw {
namespace gpu {
struct BlockNode;
}
namespace effect {

class EffectHeap;
class EffectResource;
class EffectSystem;
struct EmitterData;

// A pointer word the set-up writes (#847): the 3DS address the original stores, and where its bytes are for ours (in
// the file or a block of the heap), null where the PC has none (VRAM, a word the file already had, a place past the
// file).
struct EffectPointer {
    uint32_t address3ds = 0;
    uint8_t* host = nullptr;
};

// A shader of the file (0x10 bytes from the effect heap, cleared by 0x003F41E0, set by 0x003F6EC0): its binary in the
// file and that binary's size.
struct EffectShader {
    static constexpr uint32_t k3dsSize = 0x10;
    uint32_t m00 = 0;          // +0x00
    EffectPointer binary;      // +0x04
    uint32_t size = 0;         // +0x08: the record's +0x1C
    uint8_t set = 0;           // +0x0C
};

// One of a primitive's four buffers (0x14 bytes from +0x08): its kind, its bytes, its copy in the effect heap and that
// copy's place in VRAM (0 for none).
struct PrimitiveBuffer {
    uint32_t m00 = 0;          // +0x00
    uint32_t kind = 0;         // +0x04: 3 positions, 4 colors, 2 texture coordinates, 1 indices
    uint32_t bytes = 0;        // +0x08
    uint8_t* data = nullptr;   // +0x0C
    uint32_t vram = 0;         // +0x10
};

// A primitive of the file (0x810 bytes from the effect heap): its vertices' positions, colors (1.0 when the file has
// none; the first one repeated when the file's counts say so) and texture coordinates (1.0 when none), and its indices
// as 16 bits, each copied into the heap and, with VRAM, there too; where the GPU reads each.
struct EffectPrimitive {
    static constexpr uint32_t k3dsSize = 0x810;
    uint8_t ready = 0;              // +0x000
    uint32_t count = 0;             // +0x004: the record's +0x40
    PrimitiveBuffer buffers[4];     // +0x008: positions, colors, texture coordinates, indices
    uint32_t gpu[4] = {};           // +0x058: where the GPU reads the first three (the heap's copy or VRAM); +0x064
    nn::gr::Vertex vertex;          // +0x068: made (0x003CD2EC and 0x003CD2E0 through 0x00100118), set by nothing here
    uint32_t m7F8 = 0;              // +0x7F8
    uint32_t m7FC = 0;              // +0x7FC
    uint8_t b800 = 0;               // +0x800
    uint32_t indicesGpu = 0;        // +0x804: where the GPU reads the indices
    uint8_t area = 0;               // +0x808: 1 or 2, the VRAM bank its buffers go to; 0 none
    uint8_t repeatColor = 0;        // +0x809
    gpu::BlockNode* block = nullptr;   // +0x80C: the GPU block the copies to VRAM go in (the current one when null)
};

// What the set-up writes into one emitter's data (kept beside the file, #847; an emitter two sets list is written
// twice, the second time over the first): its name (+0x3C), its three textures (+0xB8, +0x134, +0x628: the file's
// tiled bytes, a block of the heap it tiled them into, or VRAM; a word it did not write keeps the file's), each
// tiled block, and the table at +0x138.
struct EffectEmitter {
    uint32_t offset = 0;              // the emitter's place in the file
    EffectPointer name;               // +0x3C
    EffectPointer textures[3];        // +0xB8, +0x134, +0x628
    uint8_t* tiled[3] = {};           // the heap's block a texture was tiled into, or null
    bool table = false;               // whether +0x138 was written
    EffectPointer m138;               // +0x138
    // Ours: its data as numbers, read from `resource`'s file the first time an effect starts it (effect_data.cpp).
    const EmitterData* read(const EffectResource& resource);
    std::shared_ptr<const EmitterData> data;
};

// An emitter set's record (0x3C bytes, an array of them from the effect heap, at the resource's +0x18).
struct EffectSetRecord {
    static constexpr uint32_t k3dsSize = 0x3C;
    uint32_t entry = 0;                 // +0x00: the set's 0x1C bytes in the file (an offset there)
    EffectPointer list;                 // +0x04: its emitters' list (8 bytes each), 0 when the entry's +0x14 is
    EffectEmitter** emitters = nullptr; // the list's +4 words: each emitter, or null for an offset of 0
    int32_t count = 0;                  // +0x08: the entry's +0x10
    uint32_t m0C = 0;                   // +0x0C: the entry's +0x00
    uint32_t entry2 = 0;                // +0x10 to +0x1C: +0x00 to +0x0C again
    EffectPointer list2;
    EffectEmitter** emitters2 = nullptr;
    int32_t count2 = 0;
    uint32_t m1C = 0;
    EffectPointer name;                 // +0x20: also the entry's +0x0C
    uint8_t b24 = 0;                    // +0x24
    EffectShader** shaders = nullptr;   // +0x28
    uint32_t shaderCount = 0;           // +0x2C
    EffectPrimitive** primitives = nullptr;   // +0x30
    uint32_t primitiveCount = 0;        // +0x34
    EffectPointer matc;                 // +0x38: the file's command tables (its header's +0x40), written with an emitter
    bool matcSet = false;               // ours: whether +0x38 was written (else it is as the heap's memory was)
};

// The resource (0x3C bytes from the effect heap, vtable 0x006EFE88), at its number in the system's table.
class EffectResource {
public:
    static constexpr uint32_t k3dsSize = 0x3C;

    // 0x003F99B8 over 0x003F8674: the file at `data` (`size` bytes: ours, for the reads' checks) taken in for `system`
    // as number `id`, its blocks from `heap`; `option` (0x003F8674's last argument: two area bytes and a GPU block)
    // in place of the system's +0x4E4, +0x4E8 and +0x4F0 when given.
    struct Option {
        uint8_t textureArea = 0;
        uint8_t primitiveArea = 0;
        gpu::BlockNode* block = nullptr;
    };
    EffectResource(EffectHeap* heap, uint8_t* data, uint32_t size, int32_t id, EffectSystem* system,
                   const Option* option);

    // 0x003F9538: every block the set-up made given back to `heap` (the resource's own when null), the textures in
    // VRAM released.
    void release(EffectHeap* heap);

    // 0x00564908 (0x005648EC over the system's table): the number of the emitter set of that name, -1 with none.
    int32_t setNumber(const char* name) const;
    // 0x005648EC: the same in the system's resource `i`, one that is not there having none.
    static int32_t setNumber(const EffectSystem& system, const char* name, int32_t i);
    // Whether one of the set's emitters never stops: its +0x31C or +0x2CC the most a number can be (inlined in 0x004A21F8).
    bool isEndless(int32_t set) const;

    EffectSystem* system = nullptr;           // +0x04
    int32_t id = 0;                           // +0x08
    uint8_t* data = nullptr;                  // +0x0C: the file
    uint32_t size = 0;                        // ours: its bytes
    uint32_t data3ds = 0;                     // ours: its 3DS address
    EffectPointer strings;                    // +0x10: the file's +0x10 on
    EffectPointer textureData;                // +0x14: the file's +0x14 on
    EffectSetRecord* sets = nullptr;          // +0x18: left as the heap's memory was when the file has no sets
    EffectHeap* heap = nullptr;               // +0x1C
    EffectShader** shaders = nullptr;         // +0x20
    uint32_t shaderCount = 0;                 // +0x24
    EffectPrimitive** primitives = nullptr;   // +0x28
    uint32_t primitiveCount = 0;              // +0x2C
    uint8_t textureArea = 0;                  // +0x30
    uint8_t primitiveArea = 0;                // +0x31
    gpu::BlockNode* block = nullptr;          // +0x34
    EffectPointer matc;                       // +0x38: written with the first emitter
    bool matcSet = false;                     // ours: whether +0x38 was written

    // Ours: what the set-up wrote into the file's emitters, by their place, and each set's list of them.
    std::map<uint32_t, EffectEmitter> emitters;
    std::deque<std::vector<EffectEmitter*>> lists;
};

// 0x003F7CC4: the resource at `id` of `system`'s table (released, destroyed and freed when there is one) made again
// from the file at `data` (`size` bytes, ours), in `heap`; null in the table when there is no room for it.
void entryResource(EffectSystem* system, EffectHeap* heap, uint8_t* data, uint32_t size, int32_t id,
                   const EffectResource::Option* option);

// 0x003F7C78: the resource at `id` of `system`'s table released, destroyed and given back to `heap` (its own when null).
void removeResource(EffectSystem* system, EffectHeap* heap, int32_t id);

// 0x003F9AA4: `size` bytes at `data` (its 3DS address `address`) flushed, then for `area` 1 or 2 copied to that VRAM
// bank through `block`'s records (the current block's when null): VRAM's address, or `address` when there was none
// and `always` is false. Any other area answers `address`.
uint32_t copyToVram(const uint8_t* data, uint32_t address, uint32_t size, uint8_t area, uint32_t kind,
                    gpu::BlockNode* block, bool always);

}  // namespace effect
}  // namespace albw

#endif
