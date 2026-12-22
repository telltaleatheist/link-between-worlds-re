// The 0x28-byte singleton the render task's prepare makes after the shadow shapes (0x002C3034, at 0x0070BBD8): an
// empty list, VRAM from the graphics allocator (kind 0x30000) of 2 bytes for each pixel of 240 by 400 (the size its
// statics hold), and a GPU command list of its own (docs/render-task.md, "The screen buffer holder"). What draws into
// it is not checked; the class's name is ours, by the address that makes it.
#ifndef ALBW_GAME_GRAPHICS_HOLDER_2C3034_H
#define ALBW_GAME_GRAPHICS_HOLDER_2C3034_H

#include <cstdint>

#include "game/graphics/gpu_memory.h"
#include "game/graphics/render_cameras.h"
#include "game/sead/list.h"
#include "game/sead/singleton.h"

namespace sead {
class Heap;
}

namespace albw {
namespace display {

class ModelInstance;

// What the holder's list keeps (its node's owner): a view that follows an instance (vtable 0x006DE858; 0x002FF5BC puts it in
// the list). Its size is not known; these are the parts the list's two walks use.
struct FollowingView {
    FollowingView() = default;
    FollowingView(const FollowingView&) = delete;
    FollowingView& operator=(const FollowingView&) = delete;
    virtual ~FollowingView() = default;   // 0x003C1EA0: out of the list
    // Slot +0x10 (0x002FF4C0), at a frame's end with true: what it draws into cleared, by its flags. Not ported, stops.
    virtual void clear(bool atOnce);
    // Slot +0x14 (0x002FF5D0): its picture's commands written at `cursor`. Not ported, stops.
    virtual void draw(gpu::CommandCursor& cursor);
    // 0x002FFDE8: nothing while flag 0x40000000 is set. With an instance, its camera looks at the offset +0x16C from it,
    // from one unit away in the direction the turn +0x168 gives; with flag 8, once, its projection made again. FIX (A): with
    // no rectangle the original reads it through null.
    void step();

    struct Rectangle {
        float low[2];    // +0x04
        float high[2];   // +0x0C
    };
    sead::TListNode<FollowingView> node{this};   // +0x10
    uint32_t picture = 0;                    // +0x3C: where its picture is, a 3DS address
    uint32_t pictureBytes = 0;               // +0x84
    const Rectangle* rectangle = nullptr;    // +0x98: an object with one at +0x04
    float inverse[12] = {};                  // +0x9C: the camera's view inverted
    LookAtCamera camera;                     // +0xCC
    float projection[16] = {};               // +0x124
    float m164 = 1.0f;                       // +0x164: the projection is 2 over this high
    uint32_t turn = 0;                       // +0x168: about the instance's y axis
    float offset[3] = {};                    // +0x16C: from the instance, in its own axes
    const ModelInstance* instance = nullptr; // +0x184
    uint32_t flags = 0;                      // +0x188
};

// The whole top screen for one eye (0x190 bytes, vtable 0x006EAA48), drawn beforehand and laid under the world. 0x0012F914, not
// ported, makes two of 240 by 400 for the render singleton (+0x2C20), and 0x0012F62C lets them go.
struct EyeView : FollowingView {
    // 0x003C1C74: unless its picture is not to be laid under (+0x18D), the top screen's depth and stencil cleared and the picture
    // copied over its color.
    void layUnder() const;
    uint8_t leftEye = 1;    // +0x18C
    uint8_t under = 0;      // +0x18D
    uint8_t shown = 0;      // +0x18E: its own draw (0x003C1D1C) does nothing without it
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

    // 0x002C3304
    Holder2C3034(sead::Heap* disposerHeap, uint32_t address3ds);

    sead::SingletonDisposer<Holder2C3034> singletonDisposer;   // +0x00 (vtable 0x006EF734)
    sead::ListImpl list;                                        // +0x10: FollowingViews
    uint32_t vram = 0;                                          // +0x1C: the graphics allocator's answer (a 3DS address)
    uint32_t* commands = nullptr;                               // +0x20: the command list's copy
    uint32_t commandWords = 0;                                  // +0x24
};

}  // namespace display
}  // namespace albw

#endif
