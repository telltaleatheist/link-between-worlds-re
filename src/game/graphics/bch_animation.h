// An animation's object (0x18 bytes on the 3DS): create_ makes one for each of a .bch file's animations (0x00133984)
// and binds the animation to the file's first model (0x00133600): its tracks to the model's bones, materials or
// shapes, a material animation's textures to the file's, and the materials it moves marked in their states
// (docs/bch.md, "The animations' objects"). The binary has no type names; these names are ours.
#ifndef ALBW_GAME_GRAPHICS_BCH_ANIMATION_H
#define ALBW_GAME_GRAPHICS_BCH_ANIMATION_H

#include <cstdint>

#include "game/graphics/bch_file.h"
#include "game/sdk/h3d_animation.h"

namespace sead {
class Heap;
}

namespace albw {
namespace display {

class BchModel;

class BchAnimation {
public:
    static constexpr uint32_t k3dsSize = 0x18;

    BchAnimation() = default;   // 0x00133984: its six words 0

    // 0x00133600: the animation whose record is at `record` in `h3d` bound to `model` (none: its arrays alone), the
    // arrays from `heap` (the current heap when null).
    void bind(sead::Heap* heap, BchModel* model, const H3dResource* h3d, BchRef record);

    const H3dResource* h3d = nullptr;   // ours: the file the record is in
    BchRef record;                      // +0x00
    bool hasRecord = false;             // ours: whether +0x00 was written
    BchModel* model = nullptr;          // +0x04
    H3dTargets targets;                 // +0x08
    H3dTextures textures;               // +0x10
};

}  // namespace display
}  // namespace albw

#endif
