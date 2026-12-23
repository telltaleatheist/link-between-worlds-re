// A model's object (0x104 bytes on the 3DS): create_ makes one for each of a .bch file's models (0x0016E460) and reads
// the model into it (0x0016DAD0): two sets of its materials' states, its skeleton's poses, each material's uniform
// record, depth and alpha flags and command list, and its bounding box (docs/bch.md, "The models' objects"). The
// binary has no type names; these names are ours.
#ifndef ALBW_GAME_GRAPHICS_BCH_MODEL_H
#define ALBW_GAME_GRAPHICS_BCH_MODEL_H

#include <cstdint>

#include "game/graphics/bch_file.h"
#include "game/sdk/h3d_model.h"
#include "game/sead/list.h"

namespace sead {
class Heap;
}

namespace albw {
namespace display {

class BchResource;
struct UniformRecord;

// The culling arrays an instance's slot in the render holder builds of its model (0x00522FA4, 16 bytes at the slot's
// +0x00): for each record of the model's table, room for its runs and for its nodes' boxes (h3d_model.h).
struct BchCulling {
    H3dRuns* runs = nullptr;           // +0x00 (0x00566E28)
    uint32_t runsAt = 0;               // ours: their 3DS address
    uint32_t runCount = 0;             // +0x04
    H3dNodeBoxes* boxes = nullptr;     // +0x08 (0x00566D08)
    uint32_t boxesAt = 0;              // ours: their 3DS address
    uint32_t boxCount = 0;             // +0x0C
    void* runsBlock = nullptr;         // ours: the two blocks
    void* boxesBlock = nullptr;
};

class BchModel {
public:
    static constexpr uint32_t k3dsSize = 0x104;

    using Unit = BchStateSet;

    BchModel();   // 0x0016E460

    // 0x0016DAD0: model `model` (the contents' record) of `h3d`, `resource`'s file, read into this object, its
    // blocks from `heap` (the current heap when null).
    void load(sead::Heap* heap, BchResource* resource, H3dResource* h3d, BchRef model);

    // What an instance of the model builds of its own (model_instance.cpp), each in `heap` (the current heap when
    // null): 0x00522E1C, a skeleton (its block the sizes' third); 0x00522E7C, a set of material states (the states
    // from `heap`, their work arrays from `workHeap`, `heap` when null; then bit 8 of each state's flags cleared where
    // bit 0 is clear); 0x00522F44, the bits (the sizes' fourth).
    void buildSkeleton(BchSkeleton& sk, sead::Heap* heap) const;
    void buildStates(BchStateSet& set, sead::Heap* heap, sead::Heap* workHeap) const;
    void buildBits(BchBits& bits, sead::Heap* heap) const;
    // 0x00522FA4: the culling arrays, the boxes' block (the sizes' fifth) from `heap`, the runs' (the sixth) from
    // `runsHeap`, `heap` when null; then every mesh culled through a view of nothing (cullMeshes).
    void buildCulling(BchCulling& c, sead::Heap* heap, sead::Heap* runsHeap) const;
    // The meshes' loop of 0x00522FA4 and 0x001B7F54: mesh i (of the record's +0x44) culled through `view` into the
    // arrays' entry i (0x005688C0). `faultAt` is the caller's call, for an entry past the arrays.
    void cullMeshes(BchCulling& c, const H3dCullView& view, uint32_t faultAt) const;

    // 0x0016E354: after its file came back from VRAM: both sets of states given their textures again (bit 8 of their flags
    // set, the sets' numbers -1), each material's command list's word put back, and each instance told
    // (ModelInstance::takeTextures, `heap` for its culling).
    void takeTextures(sead::Heap* heap);

    BchResource* resource = nullptr;   // +0x00
    H3dResource* h3d = nullptr;        // +0x04: also stored into the model's record (+0x90)
    BchRef model;                      // +0x08: the model's record
    bool loaded = false;               // ours: whether +0x00 to +0x08 were written
    Unit units[2];                     // +0x0C
    Unit* unit = nullptr;              // +0x24: the first
    BchSkeleton skeleton;              // +0x28
    void* skeletonBlock = nullptr;     // ours: the skeleton's arrays' block (+0x54 bytes)
    // +0x4C: the sizes 0x0056613C works out (0x60 bytes): +0x00 to +0x14 six blocks' bytes, then a count and the bytes
    // of each array in them (docs/bch.md).
    uint32_t sizes[24] = {};
    uint32_t uniformCount = 0;         // +0xAC
    UniformRecord** uniforms = nullptr;   // +0xB0: each material's uniform record in the render manager, or null
    uint32_t noDepthWriteCount = 0;    // +0xB4
    uint8_t* noDepthWrite = nullptr;   // +0xB8: 1 for each material whose commands don't turn depth writes on
    uint32_t alphaTestCount = 0;       // +0xBC
    uint8_t* alphaTest = nullptr;      // +0xC0: 1 for each material whose commands turn the alpha test on
    sead::ListImpl instances;          // +0xC4: the model's instances (their +0x3C), +0xCC its count
    float center[3] = {};              // +0xD0: the bounding box's center (0x007A9260's vector, 0, until read)
    float radius = 0.0f;               // +0xDC: its largest half extent
    float boxMin[3];                   // +0xE0
    float boxMax[3];                   // +0xEC
    uint32_t commandListCount = 0;     // +0xF8
    BchWordFrom* commandLists = nullptr;   // +0xFC: each material's parameters' +0xD0 (its command list)
    // +0x100: first written by 0x004CE804; the constructor leaves it as the heap had it
    uint8_t m100 = 0;
};

}  // namespace display
}  // namespace albw

#endif
