// The 0x154-byte singleton the render task's prepare makes after the actors' models (0x001B8DCC, at 0x0070BCD0): the
// shapes of "Actor/ShadowCmn.bch" (a cone's "_f" and "_b" models, a pyramid, a cube, a cylinder and the boomerang's
// shadow) with their boxes, two instances of its plane model and four draw items of its own (docs/render-task.md,
// "The shadow shapes"). The names are ours, by what it holds.
#ifndef ALBW_GAME_GRAPHICS_SHADOW_SHAPES_H
#define ALBW_GAME_GRAPHICS_SHADOW_SHAPES_H

#include <cstdint>

#include "game/graphics/draw_item.h"
#include "game/sead/disposer.h"
#include "game/sead/obj_array.h"
#include "game/sead/singleton.h"

namespace sead {
class Heap;
}

namespace albw {

struct H3dCullView;

namespace display {

class BchModel;
class ModelInstance;
class ShadowShapes;
struct UniformRecord;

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
    // 0x00518694: the shape's first material, then each shadow of its kind that is seen, with its own shape.
    bool draw(uint32_t kind, gpu::CommandCursor& cursor) override;
    bool drawnIn(int32_t pass) const;   // 0x0058D680, slot +0x10: in the first six passes, while it is on and has shadows

    ShadowShapes* owner;   // +0x8C
    BchModel* shape;       // +0x90
    uint8_t first;         // +0x94
    uint8_t m95 = 0;       // +0x95
    uint8_t second;        // +0x96
};

// A shadow (0xA8 bytes, vtable 0x006DBB28): one of the shapes above placed in the scene, cast on what it goes through. It is in the
// list of its kind from the start.
class Shadow : public sead::IDisposer {
public:
    static constexpr uint32_t k3dsSize = 0xA8;
    static constexpr uint32_t kWait = 300;
    Shadow(uint32_t address3ds, uint8_t shape);   // 0x002C3980
    ~Shadow() override;                           // 0x002C3B08: out of its list
    // 0x002C35A4: whether it is to be drawn. A shadow seen is taken for seen for the next 300 times it is asked.
    bool isSeen();
    // 0x002C3870, slot +0x10: where it stands given to the shader, then its model's first mesh.
    virtual void draw(gpu::CommandCursor& cursor, const UniformRecord& uniforms, const BchModel& model);
    void setKind(int32_t kind_);   // 0x002C352C: out of its list and into the other kind's, unless it is of it already

    // 0x002C34A4: into its kind's list, last, and shown, or out of it; nothing when it is so already.
    void setShown(int32_t shown_);

    sead::TListNode<Shadow> node{this};    // +0x10
    uint8_t shape;                         // +0x18: which of the shapes
    float boxMin[3];                       // +0x1C: where it is in the scene
    float boxMax[3];                       // +0x28
    float matrix[12];                      // +0x34: made of the next three
    float rotation[9];                     // +0x64
    float position[3] = {0, 0, 0};         // +0x88
    float scale[3] = {1, 1, 1};            // +0x94
    uint8_t moved = 1;                     // +0xA0: its matrix is to be made again
    uint8_t shown = 1;                     // +0xA1
    int8_t kind = 0;                       // +0xA2: which of the two lists
    uint8_t seen = 1;                      // +0xA3
    uint16_t wait;                         // +0xA4: how many more times it is taken for seen; at first a random number below 300
    uint8_t boxOld = 1;                    // +0xA6: its box is to be made again
    uint8_t boxed;                         // +0xA7: it has a box, being one of the first five shapes; without one it is always seen

private:
    void place();
};

// A shadow of the last three shapes (0xAC bytes, vtable 0x006E6310; 0x00388008).
class ShadowAC final : public Shadow {
public:
    static constexpr uint32_t k3dsSize = 0xAC;
    ShadowAC(uint32_t address3ds, uint8_t shape) : Shadow(address3ds, shape) {}
    void draw(gpu::CommandCursor& cursor, const UniformRecord& uniforms, const BchModel& model) override;   // 0x00387E58, not ported

    uint32_t mA8 = 0;   // +0xA8
};

// 0x0051E740 on a view of the render singleton's: whether a box is at least partly in it.
bool boxInView(const H3dCullView& view, const float low[3], const float high[3]);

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
    // 0x001B966C, as a stage is dropped: the shapes past the first five, which are a stage's own, forgotten.
    void dropStage() { shapes[5] = shapes[6] = shapes[7] = nullptr; }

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
