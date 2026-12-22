// The 0x1850-byte singleton the render task's prepare makes at 0x0070B800 (0x0012DF9C, constructor 0x0012EEE8;
// docs/startup-world.md, "Start-up F3"): two of the font code's drawers, a set of matrices, pointer arrays, the
// screen capture object and its state machine, the console's stereo settings and three VRAM command lists. What its
// parts are for is read from their code where it can be; the binary has no type names, and these names are ours (the
// capture's states' names, cState_Sleep, cState_Capture and cState_Ready, are the binary's).
#ifndef ALBW_GAME_COMMON_OBJECT_0070B800_H
#define ALBW_GAME_COMMON_OBJECT_0070B800_H

#include <cstdint>

#include "game/common/state_mgr.h"
#include "game/graphics/font_rect_drawer.h"
#include "game/graphics/render_cameras.h"
#include "game/graphics/render_mgr.h"
#include "game/graphics/shader_holder.h"
#include "game/sead/obj_array.h"
#include "game/sead/ptr_array.h"
#include "game/sead/singleton.h"

namespace sead {
class Heap;
}

namespace nw {
namespace lyt {
class Layout;
}
}

namespace albw {

struct Object70B800Matrices;
class LayoutHolder;
struct HomeButtonNode;
struct LoadIconNode;

namespace display {
struct GpuMemoryObject;
}

// The angle of view of the cameras 0x0012D58C sets up (0x0070B808, pi/4 from the static initializer 0x005A5A38).
extern float gUiFovy;

// The 4x4 identity 0x00405F20 copies (0x007AF2D4), made the first time behind its guard word (0x007270F8, set to 1 by
// the C library's 0x00100174 and never set back). 0x003FA8AC, not ported, makes it the same way.
extern uint32_t gIdentity44Guard;
extern float gIdentity44[16];
const float* identityMatrix44();

// The font code's drawer (0x61C bytes; 0x00420110, vtable 0x006F097C): a rectangle drawer of F1's kind at +4 (its
// constructor 0x003FE044 inlined) and the bytes, floats and words after it.
struct FontDrawerBase {
    FontDrawerBase() = default;   // 0x00420110

    font::RectDrawer rect;                    // +0x04 (its +0x24 is not written)
    uint8_t m31 = 0, m32 = 0, m33 = 0, m34 = 0, m35 = 0;   // +0x31
    float m38[16] = {};                       // +0x38: the projection it was last begun with
    float m78[4] = {};                        // +0x78: written by 0x0041E7C4 only
    bool m78Written = false;                  // ours
    bool rectTaken = false;                   // ours: +0x04 to +0x2D written by 0x0041E7C4
    uint8_t m5F8[4] = {};                     // +0x5F8
    float m5FC[4] = {};                       // +0x5FC: 0.0 (0x00420188)
    uint32_t m60C[4] = {};                    // +0x60C
};

// 0x00403FCC (vtable 0x006F0008).
struct FontDrawer : FontDrawerBase {
    FontDrawer() = default;

    // 0x00400A64: the rectangle drawer `src` taken (0x0041E7C4), then the words and bytes after the base set and the
    // table at 0x006A858C copied to +0x634.
    void initialize(const font::RectDrawer& src);
    // 0x0041E7C4: when this one's drawer is not built, `src`'s block, command buffers, vertex address and built flag
    // taken, +0x29 set; then the four floats at +0x78 cleared.
    void setRectDrawer(const font::RectDrawer& src);

    // The drawing (src/game/layout/drawer.cpp): each writes GPU commands at `commands` and gives where the next go.
    // Slot +0x20 (0x00403F7C): the drawer's commands and, without option 1, the draw info's projection; the draw info
    // takes this drawer.
    uint32_t* begin(uint32_t* commands, Object70B800Matrices& info, uint32_t options);
    // 0x00403F18: slot +0x10, then the draw info's drawer and layout cleared.
    uint32_t* end(uint32_t* commands, Object70B800Matrices& info, uint32_t options);
    // Slots +0x0C (0x00420028) and +0x10 (0x0041FFA0), without option 1 the shader's load and draw state, and its tail.
    uint32_t* beginCommands(uint32_t* commands, uint32_t options);
    uint32_t* endCommands(uint32_t* commands, uint32_t options);
    uint32_t* setProjection(uint32_t* commands, const float projection[16]);   // 0x0041F734
    // 0x0041F3C0: `count` rows of four floats to the vertex shader's constants from `first`.
    static uint32_t* vertexConstants(uint32_t* commands, const uint32_t* rows, uint8_t first, uint32_t count);

    uint32_t m61C[3] = {};                    // +0x61C
    uint8_t m628 = 0, m629 = 0, m62A = 0, m62B = 0;   // +0x628
    uint32_t m634[24] = {};                   // +0x634
    bool initialized = false;                 // ours: +0x61C to +0x693 written
};

// The singleton's two drawers (0x694 bytes, vtable 0x006EE410; its constructor inlined in 0x0012EEE8, which writes
// nothing past the base's).
struct UiTextDrawer : FontDrawer {
    static constexpr uint32_t k3dsSize = 0x694;
    // Slot +0x24 (0x00503634): `layout`'s visible panes; nothing with no commands, a draw info not begun or no panes.
    uint32_t* draw(uint32_t* commands, nw::lyt::Layout* layout, Object70B800Matrices& info);
};

// 0x00405F20 (0xC8 bytes, vtable 0x006F021C): a 4x4 identity and two 3x4 identities, copied from the globals the
// constructor makes behind their guards (0x001150B8, 0x001119F4), then floats and words.
struct Object70B800Matrices {
    Object70B800Matrices();

    float m04[16];                            // +0x04
    float m44[12];                            // +0x44
    float m74[12];                            // +0x74
    float mA4 = 1.0f, mA8 = 1.0f;             // +0xA4 (0x004060C8)
    const font::RectDrawer* mAC = nullptr;    // +0xAC: the layout singleton's drawer, once set up
    const nw::lyt::Layout* mB0 = nullptr;     // +0xB0: the layout being drawn
    uint8_t mB7 = 0, mB8 = 0, mB9 = 0, mBA = 0, mBB = 0;   // +0xB7
    uint32_t mBC = 0;                         // +0xBC
    const FontDrawer* mC0 = nullptr;          // +0xC0: not written by the constructor; the first drawer, once set up
    uint32_t mC4 = 0;                         // +0xC4
    bool mC0Written = false;                  // ours
};

// A pointer array over its own buffer of N pointers (0x0C bytes then the buffer; 0x00688BA4 makes the 0xA0 one,
// 0x0012EEE8 the 0x40 one inline): emptied, then over the buffer (0x0010B3EC).
template <int N>
struct PtrArrayBuffer {
    PtrArrayBuffer() { array.setBuffer(N, ptrs); }
    sead::PtrArrayImpl array = {0, 0, nullptr};   // +0x00
    void* ptrs[N];                                // +0x0C: left as the heap's memory was
};

class ScreenCapture;

// The base of the capture's holder (0x1C bytes; 0x0012C9C4, vtable 0x006C62EC).
struct UiNode {
    UiNode() = default;   // 0x0012C9C4

    uint32_t m04 = 0, m08 = 0;                // +0x04
    uint8_t m0C = 0, m0D = 0, m0E = 0;        // +0x0C
    uint8_t m0F = 0x80;                       // +0x0F
    const void* m10 = nullptr;                // +0x10: the object itself, once 0x004B9A10 has run
    uint32_t m14 = 0;                         // +0x14
    uint32_t m18 = 3;                         // +0x18: flags
};

// 0x00232540 (vtable 0x006D3B3C): +0x1C cleared and flag 4 set.
struct UiNode232540 : UiNode {
    UiNode232540();
    LayoutHolder* m1C = nullptr;   // +0x1C: the node's layout, for the nodes that have one
};

// 0x001B6E04 (vtable 0x006CEEA8): two pairs of halfwords with a float and a word each.
struct UiNode1B6E04 : UiNode232540 {
    UiNode1B6E04() = default;
    int16_t m20 = 0, m22 = -1;                // +0x20
    float m24 = 0.0f;                         // +0x24 (0x001B6E50)
    LayoutHolder* m28 = nullptr;              // +0x28: a layout whose animation +0x20 plays
    int16_t m2C = 0, m2E = -1;                // +0x2C
    float m30 = 0.0f;                         // +0x30
    LayoutHolder* m34 = nullptr;              // +0x34
};

// 0x004B9A10 (vtable 0x006EB32C, its disposer's 0x006EB380): a disposer in the current heap, two lists, and the byte
// it is given.
struct UiNode4B9A10 : UiNode1B6E04 {
    UiNode4B9A10(uint8_t m70_, uint32_t address3ds);

    sead::IDisposer disposer;                 // +0x38 (0x0010DA7C with no heap and option 3)
    sead::OffsetList m48;                     // +0x48: its offset 4
    sead::OffsetList m58;                     // +0x58: its offset 0x18
    uint32_t m68 = 2, m6C = 0;                // +0x68
    uint8_t m70;                              // +0x70
};

// The capture's holder (0x90 bytes; 0x0026E134, vtable 0x006D7798, its disposer's 0x006D77EC).
struct CaptureNode : UiNode4B9A10 {
    static constexpr uint32_t k3dsSize = 0x90;
    explicit CaptureNode(uint32_t address3ds);

    ScreenCapture* capture = nullptr;         // +0x74: null when there was no room
    uint32_t m7C = 0, m80 = 0;                // +0x7C
    float m84 = 1.0f, m88 = 1.0f;             // +0x84 (0x0026E1AC)
    uint8_t m8E = 1;                          // +0x8E
};

// The screen capture (0x84 bytes; 0x00231EE4, vtable 0x006D3B20): a command list over a 0x80-byte buffer and four
// records, and a state machine of three states, Sleep (entered when made), Capture and Ready. Their handlers are the
// table at 0x0069C488: Sleep's and Ready's are the class's virtual functions (slots +0x04 to +0x10), Capture's
// per-frame one 0x002319D0; none has an exit handler.
class ScreenCapture {
public:
    static constexpr uint32_t k3dsSize = 0x84;

    ScreenCapture();   // 0x00231EE4
    ScreenCapture(const ScreenCapture&) = delete;
    ScreenCapture& operator=(const ScreenCapture&) = delete;
    virtual ~ScreenCapture();   // 0x00231A04, not ported

    virtual void enterSleep();     // 0x00231BFC: nothing
    virtual void executeSleep();   // 0x002319CC: nothing
    virtual void enterReady();     // 0x00231BF8: nothing
    virtual void executeReady();   // 0x002319C8: nothing
    void executeCapture();         // 0x002319D0, not ported

    uint32_t m04 = 0;                         // +0x04
    display::CommandList commands;            // +0x08
    StateMgr<ScreenCapture> state;            // +0x4C
    uint8_t m82 = 1;                          // +0x82
};

class Object70B800 {
public:
    static constexpr uint32_t k3dsSize = 0x1850;

    static Object70B800* sInstance;                                    // 0x0070B800
    static sead::SingletonDisposer<Object70B800>* sSingletonDisposer_;   // 0x0070B804
    // 0x0012DF9C: made once in `heap` (the current heap when null).
    static Object70B800* createInstance(sead::Heap* heap);
    // What the singleton disposer's destructor (vtable 0x006EF598, 0x0012E744) does past its check. Not ported, stops
    // the program.
    static void deleteSingleton_();

    // 0x0012EEE8, run once the singleton disposer is made in `heap` (0x0010DA7C with option 3); `address3ds` is the
    // block's.
    Object70B800(sead::Heap* heap, uint32_t address3ds);
    Object70B800(const Object70B800&) = delete;
    Object70B800& operator=(const Object70B800&) = delete;

    // 0x0012D18C (run by the render task's prepare after 0x0012DF9C): the node list emptied, two GPU memory objects
    // made, both drawers given the layout singleton's rectangle drawer, the three command lists made from the render
    // task's viewports and a state block, the matrices and cameras set up, then the HOME button's node and (once) the
    // loading icon's made, Lyt_Boot loaded for it, and put in the node list.
    void setUp();
    // 0x0012D58C: the two cameras' views and projections.
    void setUpCameras();
    // 0x0012ED04: `node` put last in the list at +0xE10 when there is room, then the list sorted by each node's +0x0F,
    // highest first (0x0048C258 with 0x0060B5C4).
    void addNode(UiNode* node);

    // A command list copied to the current heap (a word with 0x00678708's 0 and the words after it).
    struct CommandBlock {
        uint32_t* commands = nullptr;   // +0x00: null when there was no room
        uint32_t words = 0;             // +0x04
    };

    // Declared first: the original makes it before the rest.
    sead::SingletonDisposer<Object70B800> singletonDisposer;   // +0x10
    sead::IDisposer disposer;                 // +0x00: the class's own (vtable 0x006C6370), in the current heap
    UiTextDrawer drawers20;                   // +0x20
    Object70B800Matrices matrices;            // +0x6B4
    UiTextDrawer drawers77C;                  // +0x77C
    PtrArrayBuffer<0x40> mE10;                // +0xE10
    PtrArrayBuffer<0xA0> mF1C[2];             // +0xF1C (0x28C bytes each)
    CaptureNode* capture = nullptr;           // +0x1434: null when there was no room
    uint8_t m1438 = 0;                        // +0x1438
    float view143C[12] = {};                  // +0x143C: the first camera's view
    float view146C[12] = {};                  // +0x146C: the second's
    float proj149C[16] = {};                  // +0x149C: the first's projection (entries not zero written)
    float proj14DC[16] = {};                  // +0x14DC: the second's
    float proj151C[16] = {};                  // +0x151C: the screen's projection (entries not zero written)
    display::StereoParams stereo;             // +0x155C
    float m169C[3][2][16] = {};               // +0x169C: identities; [2][0] the screen's projection times the view
    float distance181C = 0.0f;                // +0x181C: the first camera's distance
    float distance1820 = 0.0f;                // +0x1820: the second's
    display::GpuMemoryObject* gpuMemory[2] = {};   // +0x1824: null when there was no room
    CommandBlock m182C[3];                    // +0x182C (0x00678708 each)
    HomeButtonNode* m1844 = nullptr;          // +0x1844
    LoadIconNode* m1848 = nullptr;            // +0x1848
    uint32_t m184C = 0;                       // +0x184C
    bool setUpDone = false;                   // ours: setUp has run (+0x143C to +0x1528 and +0x169C to +0x1844 written)
};

}  // namespace albw

#endif
