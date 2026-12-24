// The 0x28-byte singleton the render task's prepare makes after the shadow shapes (0x002C3034, at 0x0070BBD8): an
// empty list of pictures to draw before the world, VRAM from the graphics allocator (kind 0x30000) of 2 bytes for each pixel of
// 240 by 400 (the size its statics hold), which is their depth buffer, and a GPU command list of its own (docs/render-task.md,
// "The screen buffer holder"). The classes' names are ours.
#ifndef ALBW_GAME_GRAPHICS_HOLDER_2C3034_H
#define ALBW_GAME_GRAPHICS_HOLDER_2C3034_H

#include <cstdint>

#include "game/graphics/gpu_memory.h"
#include "game/graphics/render_cameras.h"
#include "game/sead/disposer.h"
#include "game/sead/framework.h"
#include "game/sead/list.h"
#include "game/sead/ptr_array.h"
#include "game/sead/singleton.h"

namespace sead {
class Heap;
}

namespace albw {
namespace display {

class ModelInstance;
class ScreenTarget;
class Viewport;

// What the holder's list keeps (its node's owner): a picture seen by a camera that follows an instance (0x190 bytes with an
// eye's view, vtable 0x006DE858).
struct FollowingView : sead::IDisposer {
    // 0x0030022C, among the current heap's disposers. The first is one the tests make, in no heap.
    FollowingView() : FollowingView(HeapNullOption::NoHeap, 0) {}
    explicit FollowingView(uint32_t address3ds) : FollowingView(HeapNullOption::CurrentHeap, address3ds) {}
    ~FollowingView() override;   // 0x003C1EA0, 0x00300548: out of the list
    // Slot +0x10 (0x002FF4C0), at a frame's end with true: what it draws into cleared, by its flags. Not ported, stops.
    virtual void clear(bool atOnce);
    // Slot +0x14 (0x002FF5D0): its picture's commands written at `cursor`. Not ported, stops.
    virtual void draw(gpu::CommandCursor& cursor);
    // 0x002FF8A4: a picture of `w` by `h`, each rounded up to a multiple of 8, with room for `most` pointers. Four bytes a pixel
    // with `alpha`, two without. The picture's memory comes from `heap`; with none, from VRAM's bank A, bank B, or the resource
    // root's heap, the first with room. It is drawn with the depth buffer at `depth` (a 3DS address), or the holder's when 0. Then
    // the words that draw into the picture, those that draw with it as a texture, its viewport and its projection are made in the
    // current heap. FIX (A): the original writes through null without a view or without room for the words.
    static void setUp(FollowingView* view, int32_t w, int32_t h, int32_t most, bool alpha, sead::Heap* heap, uint32_t depth);
    // 0x002FFDE8: nothing while flag 0x40000000 is set. With an instance, its camera looks at the offset +0x16C from it,
    // from one unit away in the direction the turn +0x168 gives; with flag 8, once, its projection made again. FIX (A): with
    // no viewport the original reads it through null.
    void step();
    // The instances its picture is taken of. 0x002FF73C: none any more, and none followed. 0x002FF74C: `of` one of them, when there is
    // room and it is not one already; followed when `first`, or when nothing is. 0x002FF7D0: `of` no longer one, and when it was
    // followed, the first left is. FIX (A): no view is used through null.
    static void clearInstances(FollowingView* self);
    static void addInstance(FollowingView* self, const ModelInstance* of, bool first);
    static void dropInstance(FollowingView* self, const ModelInstance* of);

    enum : uint32_t {
        kNewProjection = 8,         // the projection is to be made again
        kDepthInVram = 0x08000000,
        kPictureInVram = 0x10000000,
        kStill = 0x40000000,        // it follows nothing
    };

    sead::TListMember<FollowingView> node{this};   // +0x10
    // Words for the GPU, in blocks of the current heap: the picture as a texture, and the picture drawn into.
    struct Words {
        uint32_t count = 0, most = 0;   // +0x00
        uint32_t* words = nullptr;      // +0x08
    };
    Words texture;                           // +0x20
    Words screen;                            // +0x2C
    ScreenTarget* target = nullptr;          // +0x38
    sead::ScreenSetup setup;                 // +0x3C: the picture's 3DS address first
    uint8_t* picture = nullptr;              // ours: its memory, null in VRAM
    uint32_t pictureBytes = 0;               // +0x84
    float m88[4] = {};                       // +0x88: the color the picture is cleared to (0x002FF4C0)
    const Viewport* viewport = nullptr;      // +0x98: a RenderViewport
    float inverse[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};   // +0x9C: the camera's view inverted
    LookAtCamera camera;                     // +0xCC
    float projection[16] = {};               // +0x124: left as the heap's memory was by the constructor
    float m164 = 1.1f;                       // +0x164: the projection is 2 over this high
    uint32_t turn = 0x80000000;              // +0x168: about the instance's y axis; half a turn (0x0070BBF8)
    float offset[3] = {0.0f, 0.89f, 0.0f};   // +0x16C: from the instance, in its own axes (0x0074F6D0)
    sead::PtrArrayImpl m178{0, 0, nullptr};  // +0x178: the instances its picture is taken of
    const ModelInstance* instance = nullptr; // +0x184: the one it follows
    uint32_t flags = 0;                      // +0x188

private:
    FollowingView(HeapNullOption option, uint32_t address3ds);
    void makeProjection();
};

// The whole top screen for one eye (0x190 bytes, vtable 0x006EAA48), drawn once and then laid under the world
// (RenderSingleton::makeEyeViews).
struct EyeView : FollowingView {
    static constexpr uint32_t k3dsSize = 0x190;
    EyeView() = default;   // the tests'
    explicit EyeView(uint32_t address3ds) : FollowingView(address3ds) { flags |= 0x60000000; }   // inlined in 0x0012F914
    // Slot +0x10 (0x003C1C08), nothing once it is drawn. For its draw (false): the depth and stencil cleared, and the picture too when
    // it is in VRAM. At a frame's end (true): a picture in a heap filled with 0xFF.
    void clear(bool atOnce) override;
    // Slot +0x14 (0x003C1D1C): the first layer seen with the eye's camera, with the meshes of the array at +0x207C. Once: it is
    // out of the holder's list after.
    void draw(gpu::CommandCursor& cursor) override;
    // 0x003C1C74: unless its picture is not to be laid under (+0x18D), the top screen's depth and stencil cleared and the picture
    // copied over its color.
    void layUnder() const;
    uint8_t leftEye = 1;    // +0x18C
    uint8_t under = 0;      // +0x18D
    uint8_t toDraw = 0;     // +0x18E: not drawn yet
};

class Holder2C3034 {
public:
    static constexpr uint32_t k3dsSize = 0x28;

    static Holder2C3034* sInstance;                                    // 0x0070BBD8
    static sead::SingletonDisposer<Holder2C3034>* sSingletonDisposer_;   // 0x0070BBDC
    // The statics beside them, as the static initializer 0x005CDB6C sets them.
    static int32_t sWords[2];      // 0x0070BBE0: -1, -1
    static uint32_t sWords2[2];    // 0x0070BBE8: 0, 0
    static uint32_t sWidth;        // 0x0070BBF0: 240
    static uint32_t sHeight;       // 0x0070BBF4: 400

    // 0x002C3034: made once in `heap` (the current heap when null); with no room, null.
    static Holder2C3034* createInstance(sead::Heap* heap);
    // 0x002C30B4, the disposer's destructor past its check: the instance let go.
    static void deleteSingleton_();

    // 0x002C30E8, first in the top screen's draw: each view cleared (with false), then the scene's fog, the
    // holder's own list called, the view's picture and the framework's words for `screen` (2 the bottom's), closed into the
    // frame's list. FIX (A): with no holder the original reads the count of its views through null.
    static void drawViews(Holder2C3034* self, int screen);

    // 0x002C2FFC: each view of the list cleared (FollowingView::clear, with true).
    void endFrame();

    // 0x002C329C, from the render task's calc: each view of the list stepped. FIX (A): with no holder the original reads the
    // list through null.
    static void step(Holder2C3034* self);

    // 0x002C2F88: `view` last in the list, out of any it was in; then the repeats dropped. 0x002FF5BC enters it with the holder.
    static void add(Holder2C3034* self, FollowingView* view);
    // 0x0049F500: every node whose view an earlier one has, taken out.
    static void dropRepeats(sead::ListImpl& list);
    // 0x002C32C8: `view` out of its list; nothing when it is in none.
    static void remove(Holder2C3034* self, FollowingView* view);
    // 0x002C3098: `setup` drawn with the holder's memory for its depth, `w` by `h`.
    static void useDepth(const Holder2C3034* self, sead::ScreenSetup& setup, int32_t w, int32_t h);

    // 0x002C3304
    Holder2C3034(sead::Heap* disposerHeap, uint32_t address3ds);

    sead::SingletonDisposer<Holder2C3034> singletonDisposer;   // +0x00 (vtable 0x006EF734)
    sead::ListImpl list;                                        // +0x10: FollowingViews
    uint32_t vram = 0;                                          // +0x1C: the depth buffer, a 3DS address
    uint32_t* commands = nullptr;                               // +0x20: the command list's copy
    uint32_t commandWords = 0;                                  // +0x24
};

}  // namespace display
}  // namespace albw

#endif
