// The 0x154-byte singleton the render task's prepare makes after the actors' models (0x001B8DCC, at 0x0070BCD0): the
// shapes of "Actor/ShadowCmn.bch" (a cone's "_f" and "_b" models, a pyramid, a cube, a cylinder and the boomerang's
// shadow) with their boxes, two instances of its plane model and four draw items of its own (docs/render-task.md,
// "The shadow shapes"). The names are ours, by what it holds.
#ifndef ALBW_GAME_GRAPHICS_SHADOW_SHAPES_H
#define ALBW_GAME_GRAPHICS_SHADOW_SHAPES_H

#include <cstdint>

#include "game/graphics/draw_item.h"
#include "game/sead/obj_array.h"
#include "game/sead/singleton.h"

namespace sead {
class Heap;
}

namespace albw {
namespace display {

class BchModel;
class ModelInstance;
class ShadowShapes;

// A shape's box (0x1C bytes; its constructor 0x001B8DC4 does nothing): its model's box (the model's +0xE0, the least
// x, y and z, then the most), its center and its half extents.
struct ShapeBounds {
    const BchModel* model = nullptr;   // +0x00: kept as the address of the model's +0xE0
    float center[3];                   // +0x04
    float half[3];                     // +0x10
};

// The singleton's draw items (0x98 bytes, vtable 0x006EF508; 0x005189DC): the base, then the singleton, a shape, and
// whether it is the first kind (layer 0x70) or the second (0x71) and +0x89 set.
class ShadowDraw : public DrawItem {
public:
    static constexpr uint32_t k3dsSize = 0x98;
    // 0x005189DC
    ShadowDraw(ShadowShapes* owner, BchModel* shape, uint8_t first, uint8_t second);
    bool draw(uint32_t kind, gpu::CommandCursor& cursor) override;   // 0x00518694. Not ported, stops.

    ShadowShapes* owner;   // +0x8C
    BchModel* shape;       // +0x90
    uint8_t first;         // +0x94
    uint8_t m95 = 0;       // +0x95
    uint8_t second;        // +0x96
};

class ShadowShapes {
public:
    static constexpr uint32_t k3dsSize = 0x154;

    static ShadowShapes* sInstance;                                    // 0x0070BCD0
    static sead::SingletonDisposer<ShadowShapes>* sSingletonDisposer_;   // 0x0070BCD4
    // 0x001B8DCC: made once in `heap` (the current heap when null) and set up (0x001B8EDC); with no room, null.
    static ShadowShapes* createInstance(sead::Heap* heap);
    // 0x001B93DC, the disposer's destructor past its check: the instance let go.
    static void deleteSingleton_();

    // 0x001B8DCC's constructor, inlined.
    ShadowShapes(sead::Heap* disposerHeap, uint32_t address3ds);
    // 0x001B8EDC
    void setUp();
    // 0x001B9410, from the render task's calc, once set up: each kind's plane shown and placed in front of the camera, and its two
    // draws put in the render singleton's first list, while its list has shadows (and +0x151 is clear), else taken out; then
    // both planes given their colors, the first two of the scene's third list. FIX (A): with no singleton the original
    // reads +0x150 through null.
    static void step(ShadowShapes* self);

    sead::SingletonDisposer<ShadowShapes> singletonDisposer;   // +0x000 (vtable 0x006EF64C)
    BchModel* shapes[8] = {};                                   // +0x010: the first five set
    BchModel* coneF = nullptr;                                  // +0x030: "cone_f"
    BchModel* coneB = nullptr;                                  // +0x034: "cone_b"
    ShapeBounds bounds[8];                                      // +0x038: the first five set
    sead::OffsetList lists[2];                                  // +0x118: offset 0x10: each kind's shadows
    ModelInstance* plane = nullptr;                             // +0x138
    ModelInstance* plane2 = nullptr;                            // +0x13C: sharing the first's model and states
    ShadowDraw* draws[4] = {};                                  // +0x140
    uint8_t ready = 0;                                          // +0x150: 1 once set up
    uint8_t m151 = 0;                                           // +0x151
};

}  // namespace display
}  // namespace albw

#endif
