// The 0x1850-byte singleton the render task's prepare makes at 0x0070B800 (0x0012DF9C, constructor 0x0012EEE8;
// docs/startup-world.md, "Start-up F3"): two of the font code's drawers, a set of matrices, pointer arrays, the
// screen capture object and its state machine, the console's stereo settings and three VRAM command lists. What its
// parts are for is read from their code where it can be; the binary has no type names, and these names are ours (the
// capture's states' names, cState_Sleep, cState_Capture and cState_Ready, are the binary's).
#ifndef ALBW_GAME_COMMON_OBJECT_0070B800_H
#define ALBW_GAME_COMMON_OBJECT_0070B800_H

#include <cstdint>

#include "game/common/state_mgr.h"
#include "game/graphics/font_drawer.h"
#include "game/graphics/render_cameras.h"
#include "game/graphics/render_mgr.h"
#include "game/graphics/shader_holder.h"
#include "game/sead/obj_array.h"
#include "game/sead/ptr_array.h"
#include "game/sead/singleton.h"

namespace sead {
struct ControllerBase;
class Heap;
}

namespace nw {
namespace lyt {
class Layout;
class Pane;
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
// the C library's 0x00100174 and never set back). 0x003FA8AC (makeTextureMatrices) makes it the same way.
extern uint32_t gIdentity44Guard;
extern float gIdentity44[16];
const float* identityMatrix44();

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
struct UiNode;
struct UiNode4B9A10;
struct UiInput;
struct UiCursor;

// A node is hidden, coming in, going back out the way it came, shown or going out; each has a slot that starts it, and one
// asked each frame (whether it has ended, for the three that end).
struct UiNodeLink : sead::ListNode {
    explicit UiNodeLink(UiNode* owner_) : owner(owner_) {}
    UiNode* owner;   // ours: the node it is in
};
// Where the interface's drawing writes its next GPU commands (0x00715480, through 0x0041F7CC and 0x0041F7DC).
extern uint32_t* gUiCommands;

// The base of every node (0x1C bytes; 0x0012C9C4, vtable 0x006C62EC).
struct UiNode {
    enum State : int8_t { kHidden = 0, kIn = 1, kBack = 2, kShown = 3, kOut = 4 };

    UiNode() = default;   // 0x0012C9C4
    UiNode(const UiNode&) = delete;
    UiNode& operator=(const UiNode&) = delete;
    virtual ~UiNode() = default;

    virtual void update() {}                     // slot +0x08 (0x0012C6A0)
    virtual void step();                         // slot +0x0C (0x0012C85C)
    // slot +0x10 (0x0012C7F4): its layout drawn by `drawer` with `info`
    virtual void draw(UiTextDrawer&, Object70B800Matrices&) {}
    virtual void startIn() {}                    // slot +0x14 (0x0012C6B4)
    virtual bool inEnded() { return true; }      // slot +0x18 (0x0012C6A8)
    virtual void startBack() {}                  // slot +0x1C (0x0012C7F0)
    virtual bool backEnded() { return true; }    // slot +0x20 (0x0012C7E8)
    virtual void startShown() {}                 // slot +0x24 (0x0012C6B0)
    virtual void shown() {}                      // slot +0x28 (0x0012C6A4)
    virtual void startOut() {}                   // slot +0x2C (0x0012C6C0)
    virtual bool outEnded() { return true; }     // slot +0x30 (0x0012C6B8)
    virtual void hide() {}                       // slot +0x34 (0x0012C9C0)

    // 0x0051E300: stepped and drawn: always (flag 1), or while it is coming in or going out, or about to be.
    bool visible() const;

    UiNodeLink link{this};                    // +0x04: in the list of the node it is under
    int8_t before = 0;                        // +0x0C: the state at the start of the last step
    int8_t state = 0, next = 0;               // +0x0D
    uint8_t m0F = 0x80;                       // +0x0F
    UiNode4B9A10* m10 = nullptr;              // +0x10: the object itself, once 0x004B9A10 has run
    UiInput* input = nullptr;                 // +0x14: null for a node that takes none
    // 0x0012C718: sent out, or back the way it came when it is not shown yet (or is not to stay shown).
    void leave() { next = state == kShown && next == kShown ? kOut : kBack; }
    // 0x0012C790: sent away: out when it is shown, back when it is coming in, not brought in when it was about to be.
    void dismiss() {
        if (state == kIn || (state == kShown && next == kShown))
            leave();
        else if (state == kHidden && next == kIn)
            next = kHidden;
    }

    // +0x18: flags: 1 always stepped, 2 always drawn, 4 not drawn, 8 its layout not stepped, 0x10 its layout is a part of
    // another's, 0x40 stepped while paused
    uint32_t m18 = 3;
};

// 0x00232540 (vtable 0x006D3B3C): +0x1C cleared and flag 4 set.
struct UiNode232540 : UiNode {
    UiNode232540();
    void update() override;    // 0x00232384: its layout's animations, and the layout listed when it has moved
    void draw(UiTextDrawer& drawer, Object70B800Matrices& info) override;   // 0x0023248C: not a part of another's layout
    void startIn() override;   // 0x00232478
    void startShown() override;   // 0x00232468
    void hide() override;      // 0x0023251C
    LayoutHolder* m1C = nullptr;   // +0x1C: the node's layout, for the nodes that have one
};

// What a node takes input with (0x20 bytes; 0x002C0294; docs/input.md, "The menus' input").
struct UiInput {
    static constexpr uint32_t k3dsSize = 0x20;
    UiInput() = default;   // 0x002C0294
    UiInput(const UiInput&) = delete;
    UiInput& operator=(const UiInput&) = delete;
    // 0x002C00D4: its node set, and the first bounding box under `layout`'s root (nothing with no layout) taken when it has
    // none, flag 0x40 then set.
    void setUp(UiNode* node_, LayoutHolder* layout);

    enum Flag : uint16_t {
        kDisabled = 1, kSelected = 2, kActive = 4, kTouched = 8, kLetGo = 0x10, kSlidOff = 0x20, kHasPane = 0x40,
        kHeld = 0x80, kRepeats = 0x100
    };
    void reset();                                       // 0x002C00A8: nothing held, touched or used
    bool press(const sead::ControllerBase& pad);        // 0x002C0174: used, when it is selected and a button of its mask is pressed
    bool pressShortcut(const sead::ControllerBase& pad);   // 0x002C020C: used, selected or not, by its other mask
    bool selectable() const;                            // 0x005438EC: its node is shown and stays so, and it isn't disabled
    // 0x002BFF00: whether it is touched: from a touch that starts on its pane (`first`) for as long as it stays there (`on`).
    bool touch(bool on, bool first, const float point[2]);

    UiNode* node = nullptr;                   // +0x00
    nw::lyt::Pane* pane = nullptr;            // +0x04
    uint32_t m08 = 0;                         // +0x08: the frames it has been touched
    uint32_t buttons = 0;                     // +0x0C: a mask
    uint32_t m10 = 0;                         // +0x10: the mask that uses it from anywhere
    int8_t level = -1;                        // +0x14
    uint16_t flags = 0;                       // +0x16
    sead::TListNode<UiInput> link{this};      // +0x18: in the list of the node its node is under
};

// A menu's cursor: a place in a grid of columns and rows (docs/input.md, "The menus' input"). The size is not known: these
// are the bytes 0x001684B8 and 0x00166720 use.
struct UiCursor {
    enum Rule : uint8_t { kWrap = 0, kStay = 1, kWrapOn = 2 };   // at an edge; kWrapOn moves along the other axis too
    static constexpr uint32_t kUp = 0x110000, kDown = 0x220000, kLeft = 0x440000, kRight = 0x880000;

    bool move(const sead::ControllerBase& pad);   // 0x001684B8: whether it moved

    uint8_t columns = 0;                      // +0x00
    uint8_t columnRule = kWrap;               // +0x01
    uint8_t rows = 0;                         // +0x02
    uint8_t rowRule = kWrap;                  // +0x03
    int16_t startColumn = 0, startRow = 0;    // +0x04
    int16_t column = 0, row = 0;              // +0x08
    uint8_t flags = 0;                        // +0x0C: 1 a held direction repeats
};

// How a node plays one of a layout's animations (0xC bytes).
struct LayoutPlay {
    enum Mode : int16_t { Forward = 0, AtStart = 1, Backward = 2, AtEnd = 3, FromFrame = 4 };

    void play(float speed);   // 0x002317C0: as `mode` says; nothing with no layout or an index below 0, or another mode
    void holdAtStart();       // 0x002313DC
    void holdAtEnd();         // 0x00231524
    void stop();              // 0x00231448
    void finish();            // 0x00231340: at its last frame at once (at its first, when it is played backward)
    bool ended() const;       // 0x00532BA0: not looping and at its last frame (its first, played backward); true with none
    bool playing() const;     // 0x00532C78
    void holdAt(float frame);       // 0x002316CC: at `frame`, no further than its first and last
    void setSpeed(float speed);     // 0x00231488: the frames it goes on by each step
    void setFrame(int32_t frame);   // 0x0023194C: moved to `frame`, playing on if it was
    int32_t frame() const;    // 0x00532C2C: the frame it is at, cut to a whole one; 0 with none
    float speed() const;      // 0x00532B54: the frames it goes on by each step; 0 with none

    int16_t mode = Forward;                   // +0x00
    int16_t index = -1;                       // +0x02
    float from = 0.0f;                        // +0x04: the frame FromFrame starts at
    LayoutHolder* layout = nullptr;           // +0x08
};

// 0x001B6E04 (vtable 0x006CEEA8): the animations it comes in and goes out with.
struct UiNode1B6E04 : UiNode232540 {
    UiNode1B6E04() = default;
    void startIn() override;      // 0x001B6C04
    bool inEnded() override;      // 0x001B6AFC
    void startBack() override;    // 0x00167244
    bool backEnded() override;    // 0x001B6D50
    void startOut() override;     // 0x001B6D40
    bool outEnded() override;     // 0x001B6CE4
    void hide() override;         // 0x001B6DE0
    // 0x001B6B38: gone at once, for a node told to leave: its way out or back begun if it is not on it, that animation at
    // its end, hidden. False, and nothing done, for one that was not told to.
    bool finish();
    // 0x001B6A48: in place at once, for a node told to come in: its way in begun if it is not on it, that animation at its end,
    // shown. False, and nothing done, for one that was not told to.
    bool arrive();
    // 0x001B6C2C, which 0x001B6C24 runs on into: told to come in when it is hidden and not coming; on its way out or back, gone
    // at once first (finish). A node in place or coming in is left as it is.
    void bringBack();

    LayoutPlay in;                            // +0x20
    LayoutPlay out;                           // +0x2C
};

// 0x004B9A10 (vtable 0x006EB32C, its disposer's 0x006EB380): a disposer in the current heap, two lists, and the byte
// it is given.
struct UiNode4B9A10 : UiNode1B6E04 {
    UiNode4B9A10(uint8_t m70_, uint32_t address3ds);
    // 0x004B9AA0, which the disposer's destructor (0x004B9A98) runs on into: out of the open menus and out of the
    // interface's list, then the disposer's own. A heap destroys the node through it.
    struct Disposer : sead::IDisposer {
        Disposer(UiNode4B9A10* node_, uint32_t address3ds)
            : IDisposer(nullptr, HeapNullOption::CurrentHeap, address3ds), node(node_) {}
        ~Disposer() override;
        UiNode4B9A10* node;
    };
    void update() override;   // 0x004B9288
    void step() override;     // 0x004B99AC
    void draw(UiTextDrawer& drawer, Object70B800Matrices& info) override;   // 0x004B98C8: its own, then the nodes' under it
    // 0x004B948C: `node` put under this one, sorted by +0x0F, highest first; its input object, when it has one, in the list of
    // them, sorted by level, a level below 0 made the count of those before it.
    void addChild(UiNode* node);
    // 0x004B9528: `node` out of both lists again, whether or not it was in them; its input object out only when it is linked.
    void removeChild(UiNode* node);
    void addInput(UiInput* i);      // 0x004B9660: put in the list of inputs, sorted by level
    void removeInput(UiInput* i);   // 0x004B96A0: taken out of it; nothing when it is in none
    // slot +0x48: run in place of the menus' own input when flag 0x80 is clear (not ported)
    virtual void slot48();   // 0x004B9704

    Disposer disposer;                        // +0x38 (0x0010DA7C with no heap and option 3)
    sead::OffsetList m48;                     // +0x48: its offset 4
    sead::OffsetList m58;                     // +0x58: its offset 0x18: their input objects
    uint32_t m68 = 2;                         // +0x68: 4 its inputs can be touched
    UiCursor* m6C = nullptr;                  // +0x6C
    uint8_t m70;                              // +0x70: the wrapper of the input singleton it listens to
};

// The capture's holder (0x90 bytes; 0x0026E134, vtable 0x006D7798, its disposer's 0x006D77EC).
struct CaptureNode : UiNode4B9A10 {
    static constexpr uint32_t k3dsSize = 0x90;
    explicit CaptureNode(uint32_t address3ds);
    void update() override {}       // 0x0026DE94
    void draw(UiTextDrawer&, Object70B800Matrices&) override {}   // 0x0026E088
    void step() override;           // 0x0026E08C: the base's 0x0012C85C, then its capture's state
    void startIn() override;        // 0x0026DF10
    bool inEnded() override;        // 0x0026DE98
    void startOut() override;       // 0x0026DFF4
    bool outEnded() override;       // 0x0026DF90
    void hide() override;           // 0x0026E108
    // 0x0026E034: with its picture just taken (the capture's state 2, +0x8C still 0), the render task's drawing let go
    // on again, its flag 4 cleared.
    void endFrame();
    // 0x0026DEB0: its picture laid over what one eye sees, once it is taken (the capture's state 2) and its flag 4 clear.
    void drawPicture(bool left);

    ScreenCapture* capture = nullptr;         // +0x74: null when there was no room
    uint32_t frame = 0, frames = 0;           // +0x7C: of going out
    float perFrame = 1.0f;                    // +0x84: one over the frames (0x0026E1AC)
    float left = 1.0f;                        // +0x88: how much of the picture is left, 1 down to 0
    uint8_t m8C = 0;                          // +0x8C: not written by the constructor
    uint8_t m8E = 1;                          // +0x8E: the capture's memory emptied when it comes in
};

// One of the capture's pictures (0xC bytes), two bytes a pixel; all 0 when there was no room for it.
struct CaptureImage {
    static constexpr uint32_t k3dsSize = 0xC;
    uint32_t width = 0, height = 0;           // +0x00
    void* data = nullptr;                     // +0x08
};

// The screen capture (0x84 bytes; 0x00231EE4, vtable 0x006D3B20): a command list over a 0x80-byte buffer and four
// records, and a state machine of three states, Sleep (entered when made), Capture and Ready. Their handlers are the
// table at 0x0069C488: Sleep's and Ready's are the class's virtual functions (slots +0x04 to +0x10), Capture's
// per-frame one 0x002319D0; none has an exit handler. Its pictures are asked of the render task, which has a queue of three.
class ScreenCapture {
public:
    static constexpr uint32_t k3dsSize = 0x84;

    ScreenCapture();   // 0x00231EE4
    ScreenCapture(const ScreenCapture&) = delete;
    ScreenCapture& operator=(const ScreenCapture&) = delete;
    // Slot +0x00 (0x00231A04): a heap of its own made in the render task's (+0x1C0), that one emptied first when +0x82 is
    // set, and with `images` the pictures made in it: one a screen, or two when `mode` is not 0, of half the size when it is
    // 2. Then both screens asked for. Answers the heap, null when there was no room.
    virtual sead::Heap* make(uint8_t given, uint8_t mode_, bool images_);
    virtual void enterSleep();     // 0x00231BFC: nothing
    virtual void executeSleep();   // 0x002319CC: nothing
    virtual void enterReady();     // 0x00231BF8: nothing
    virtual void executeReady();   // 0x002319C8: nothing
    void executeCapture();         // 0x002319D0: Ready the frame after the pictures are taken
    // 0x00532CC0: once it is Ready, the picture for the left or the right eye laid over the viewport being drawn, as strong as
    // `alpha` says; nothing before.
    void drawOver(bool left, float alpha);
    // 0x00231CE4: each screen's picture put in the render task's queue while there is room, and Capture entered.
    void request(uint8_t given, uint8_t mode_);

    sead::Heap* heap = nullptr;               // +0x04
    display::CommandList commands;            // +0x08
    StateMgr<ScreenCapture> state;            // +0x4C
    CaptureImage* images[2][2] = {};          // +0x70: each screen's; not written by the constructor, as the next two
    uint8_t mode = 0;                         // +0x80
    uint8_t taken = 0;                        // +0x81: set by what takes the pictures
    uint8_t m82 = 1;                          // +0x82: the render task's heap to be emptied by the next make
};

class Object70B800 {
public:
    static constexpr uint32_t k3dsSize = 0x1850;

    // 0x0051E4EC: whether the HOME button's sign is on, or about to be (its state or its next one not hidden).
    bool homeSignOn() const;
    void showHomeSign();   // 0x0012E448: that sign brought in, when it is hidden and not coming
    void endFrame();       // 0x0026E024, runs on into 0x0026E034 with the capture's node

    static Object70B800* sInstance;                                    // 0x0070B800
    static sead::SingletonDisposer<Object70B800>* sSingletonDisposer_;   // 0x0070B804
    // 0x0012DF9C: made once in `heap` (the current heap when null).
    static Object70B800* createInstance(sead::Heap* heap);
    // What the singleton disposer's destructor (vtable 0x006EF598, 0x0012E744) does past its check. Not ported, stops
    // the program.
    static void deleteSingleton_();
    // The start-up's loading icon (+0x1848), for the fader it is shown with: whether it is shown and stays so (0x0051E57C;
    // false with none), whether it is gone (0x0051E548; true with none), sent away (0x0012E85C), and let go of with its
    // layout's archive (0x0012E7BC).
    static bool loadIconShown(const Object70B800* ui);
    static bool loadIconHidden(const Object70B800* ui);
    static void dismissLoadIcon(const Object70B800* ui);
    static bool captureHidden(const Object70B800* ui);   // 0x0051E520: whether the screen capture is not shown, nor about to be
    static void dropLoadIcon(Object70B800* ui);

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
    // 0x0012E878, once a frame: the capture's node and the nodes stepped, then the nodes' layouts, but for those of
    // order 8 and 0x10 (+0x68), and while the engine is paused only those with flag 0x40; then the layouts that moved
    // given their matrices.
    void stepNodes();
    // 0x0012ED94, before the drawing: the same for the nodes of order 8 and 0x10.
    void stepLateNodes();
    // 0x0012ED38: `node` taken out of the list at +0xE10; nothing when it isn't in it.
    void removeNode(const UiNode* node);
    // 0x0012ED04: `node` put last in the list at +0xE10 when there is room, then the list sorted by each node's +0x0F,
    // highest first (0x0048C258 with 0x0060B5C4).
    void addNode(UiNode* node);
    // 0x0012E60C: the capture gone at once when it is shown and to stay so (UiNode1B6E04::finish); with `step`, what is
    // still to be seen of it stepped four times.
    void dropCapture(bool step);
    // 0x0012E708: the screen's picture taken and laid over it, when none is and none is asked for. Without `clear` the
    // capture's memory is not emptied first (+0x8E).
    void takeCapture(bool clear);
    // 0x0012E794: the picture told to fade away, when it is shown and to stay so.
    void leaveCapture();

    // The interface that belongs to the scene, drawn before the faders (docs/startup-world.md, "The scene's interface"). FIX (A),
    // these three: with no game UI the original reads it through null.
    // 0x0012E048: the top screen's nodes recorded in the two lists at +0x1824: those of order 1 (+0x68) in the first, seen as the
    // scene's own cameras see them, those of order 2 in the second, by the interface's.
    static void recordScene(Object70B800* ui);
    // 0x0012EC04: both played back for an eye (0 the left, else the right), the captured picture between them.
    static void playScene(Object70B800* ui, int eye);
    // 0x0012EA48: the bottom screen's nodes, of order 4.
    static void drawSceneBottom(Object70B800* ui);

    // 0x0012DCF4, the interface's part of a drawing of the top screen: the nodes shown there (bit 3 of +0x68) in the list's
    // order. The right eye's picture gets the same, by the left eye's matrix.
    void drawTop();
    // 0x0012D9A8: the same for the bottom screen (bit 4), which has one matrix.
    void drawBottom();
    // 0x0012DB6C: one node, with the matrix the drawer last had.
    void drawNode(UiNode* node);
    void drawBottomNode(UiNode* node);   // 0x0012E484: the same on the bottom screen
    // 0x0012E6EC: the start-up's loading icon, when there is one.
    static void drawLoadIcon(Object70B800* ui);
    static void drawHomeSign(Object70B800* ui);   // 0x0012E00C: the HOME button's sign, while it is on
    // 0x0012D8DC: both eyes made for the camera +0x1438 names, their projections times their views at +0x171C.
    void makeEyes();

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
    uint8_t m1438 = 0;                        // +0x1438: the camera used
    float view143C[12] = {};                  // +0x143C: the first camera's view
    float view146C[12] = {};                  // +0x146C: the second's
    float proj149C[16] = {};                  // +0x149C: the first's projection (entries not zero written)
    float proj14DC[16] = {};                  // +0x14DC: the second's
    float proj151C[16] = {};                  // +0x151C: the screen's projection (entries not zero written)
    display::StereoParams stereo;             // +0x155C
    display::StereoMatrices eyes = {};        // +0x15BC: the views, then at +0x161C the projections
    float m169C[3][2][16] = {};               // +0x169C: identities; [2][0] the screen's projection times the view
    float distance181C = 0.0f;                // +0x181C: the first camera's distance
    float distance1820 = 0.0f;                // +0x1820: the second's
    display::GpuMemoryObject* gpuMemory[2] = {};   // +0x1824: null when there was no room
    CommandBlock m182C[3];                    // +0x182C (0x00678708 each): the state a drawing of the nodes starts from
    HomeButtonNode* m1844 = nullptr;          // +0x1844
    LoadIconNode* m1848 = nullptr;            // +0x1848
    uint32_t m184C = 0;                       // +0x184C: where the last drawing's commands began

private:
    void drawNodes(const CommandBlock& list, UiNode* const* nodes, int32_t count, uint32_t reader);
    void writeNodes(const CommandBlock& list, UiNode* const* nodes, int32_t count, uint32_t reader, uint32_t options);
    void recordNodes(int which, const PtrArrayBuffer<0x40>& shown, uint32_t reader);
    void playNodes(int which, const float matrix[16]);

public:
    bool setUpDone = false;                   // ours: setUp has run (+0x143C to +0x1528 and +0x169C to +0x1844 written)
};

}  // namespace albw

#endif
