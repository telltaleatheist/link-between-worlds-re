// A model's object (0x104 bytes on the 3DS): create_ makes one for each of a .bch file's models (0x0016E460) and reads
// the model into it (0x0016DAD0): two sets of its materials' states, its skeleton's poses, each material's uniform
// record, depth and alpha flags and command list, and its bounding box (docs/bch.md, "The models' objects"). The
// binary has no type names; these names are ours.
#ifndef ALBW_GAME_GRAPHICS_BCH_MODEL_H
#define ALBW_GAME_GRAPHICS_BCH_MODEL_H

#include <cstdint>

#include "game/graphics/bch_file.h"
#include "game/sdk/h3d_model.h"

namespace sead {
class Heap;
}

namespace albw {
namespace display {

class BchResource;
struct UniformRecord;

class BchModel {
public:
    static constexpr uint32_t k3dsSize = 0x104;

    using Unit = BchStateSet;

    BchModel();   // 0x0016E460

    // 0x0016DAD0: model `model` (the contents' record) of `h3d`, `resource`'s file, read into this object, its
    // blocks from `heap` (the current heap when null).
    void load(sead::Heap* heap, BchResource* resource, H3dResource* h3d, BchRef model);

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
    // +0xC4: an empty list (its two links at itself, +0xCC its count 0)
    float center[3] = {};              // +0xD0: the bounding box's center (0x007A9260's vector, 0, until read)
    float radius = 0.0f;               // +0xDC: its largest half extent
    float boxMin[3];                   // +0xE0
    float boxMax[3];                   // +0xEC
    uint32_t commandListCount = 0;     // +0xF8
    BchWordFrom* commandLists = nullptr;   // +0xFC: each material's parameters' +0xD0 (its command list)
};

}  // namespace display
}  // namespace albw

#endif
