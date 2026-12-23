// The start-up's fader tasks: the 14 the fader set makes after the layout's (fader_set.h), each a sead::Task with a
// name, made by its factory in the heap its make argument names (docs/render-task.md, "Start-up H"). The binary names
// each task by its text; two texts serve two classes each ("TaskCircleWipe", "LoadingFader"), and four classes share
// "MosaicFader", so the class names past the text are ours.
#ifndef ALBW_GAME_COMMON_FADER_TASKS_H
#define ALBW_GAME_COMMON_FADER_TASKS_H

#include <cstdint>

#include "crt/arm_arith.h"
#include "game/common/object_0070b800.h"
#include "game/common/state_mgr.h"
#include "game/graphics/display.h"
#include "game/sead/task.h"

namespace albw {
struct FaderLoadIconNode;
struct ScreenDraw;
struct WipeNode;
namespace display {
class ModelAnimator;
class ModelInstance;
}  // namespace display
}  // namespace albw

namespace albw {

// What the 14 classes share past sead::Task: no draw node to pause, attach or detach (0x0025D858, 0x0025D84C,
// 0x0025D850, each `bx lr`).
class FaderTaskBase : public sead::Task {
public:
    using sead::Task::Task;
    void pauseDraw(bool) override {}   // +0x14: 0x0025D858
    void attachDraw() override {}      // +0x40: 0x0025D84C
    void detachDraw() override {}      // +0x48: 0x0025D850
    // +0x68, before a fade: how many steps its fade out, its wait and its fade in take (0x0048E118 here).
    virtual void reset() { setSteps(0x28, 2, 0x1E); }
    // +0x64: whether it covers the screen: half of it or more is covered (0x00539404, the float compared as a word).
    virtual bool covers() const { return albw_f32_bits_s(m1E4) >= 0x3F000000; }
    // +0x6C: its cover drawn over the screen `arg` names.
    virtual void drawCover(const ScreenDraw& arg) = 0;
    // +0x70, at a frame's end while it fades: nothing (0x0025D854), but for the faders that hold a picture of the screen.
    virtual void frameEnded() {}

protected:
    void setSteps(int32_t out, int32_t wait, int32_t in);   // 0x0048E128
};

// "TaskCircleWipe" (0x1EC bytes, vtable 0x006E5AC4; 0x0037AD48).
class TaskCircleWipe : public FaderTaskBase {
public:
    static constexpr uint32_t k3dsSize = 0x1EC;
    void drawCover(const ScreenDraw& arg) override;   // +0x6C: 0x0037A9E8: black but for a ball around Link, which shrinks
    TaskCircleWipe(const sead::TaskFactoryArg& arg, uint32_t address3ds);
};

// "FaderNone" (0x1EC bytes, vtable 0x006D6AA0; inlined in its factory 0x0068828C).
class FaderNone : public FaderTaskBase {
public:
    static constexpr uint32_t k3dsSize = 0x1EC;
    FaderNone(const sead::TaskFactoryArg& arg, uint32_t address3ds);
    void reset() override { setSteps(1, 1, 1); }   // 0x0025D85C
    void drawCover(const ScreenDraw&) override {}  // 0x0025D86C
};

// "BootLoadFader" (0x2D4 bytes, vtable 0x006E3194; 0x0034B60C): a default render state.
class BootLoadFader : public FaderTaskBase {
public:
    static constexpr uint32_t k3dsSize = 0x2D4;
    void drawCover(const ScreenDraw& arg) override;   // +0x6C: 0x0034B520: black, twice as opaque as the fade is far
    BootLoadFader(const sead::TaskFactoryArg& arg, uint32_t address3ds);
    void reset() override { setSteps(0x1E, 0x50, 0x1E); }   // 0x0034B510
    void onCount() override;                 // +0x58: 0x0034B58C
    void onStep(const int32_t&) override;    // +0x5C: 0x0034B4F0
    display::RenderStateObject renderState;   // +0x1EC
};

// "SimpleBlack" (0x208 bytes, vtable 0x006EAB10; 0x003C21F4 with the name its factory gives): a color and two counts.
class SimpleFader : public FaderTaskBase {
public:
    static constexpr uint32_t k3dsSize = 0x208;
    void drawCover(const ScreenDraw& arg) override;   // +0x6C: 0x003C2184: its color, twice as opaque as the fade is far
    SimpleFader(const sead::TaskFactoryArg& arg, const char* name_, uint32_t address3ds);
    void reset() override { setSteps(m1FC, m200, m204); }   // 0x003C2178
    // 0x003C2154; 0x003C2160 with the times it is made with: how long the next fades take.
    void setTimes(int32_t out, int32_t wait, int32_t in) { m1FC = out, m200 = wait, m204 = in; }
    float color[4] = {0.0f, 0.0f, 0.0f, 1.0f};   // +0x1EC: the alpha is the word at 0x006A8B40 (1.0)
    int32_t m1FC = 0x1E;                         // +0x1FC
    int32_t m200 = 2;                            // +0x200
    int32_t m204 = 0x1E;                         // +0x204
};

// "SimpleWhite" (vtable 0x006EAB8C; inlined in its factory 0x00688690): the red, green and blue 0.9.
class SimpleWhite : public SimpleFader {
public:
    SimpleWhite(const sead::TaskFactoryArg& arg, uint32_t address3ds);
};

// The screen capture a mosaic fader holds (0x98 bytes, vtable 0x006DE82C).
class MosaicCapture : public ScreenCapture {
public:
    static constexpr uint32_t k3dsSize = 0x98;
    MosaicCapture() = default;
    // Its own of the capture's functions, not ported: each stops the program.
    sead::Heap* make(uint8_t given, uint8_t mode_, bool images_) override;   // +0x00: 0x002FE1B4
    void enterSleep() override;     // +0x04: 0x002FE3D0
    void enterReady() override;     // +0x0C: 0x002FE2DC
    void executeReady() override;   // +0x10: 0x002FE0A4
    // +0x84 to +0x8B, +0x90, +0x91 and +0x95 to +0x97 are left as the heap had them.
    uint32_t m8C = 0;   // +0x8C
    uint8_t m90 = 0;    // +0x90: another number than +0x92's: the picture is whole
    int8_t m91 = 0;     // +0x91: how much of the picture is left in the fade in, in eighths; 0: none
    uint8_t m92 = 4;    // +0x92
    uint8_t m93 = 0;    // +0x93
    uint8_t m94 = 1;    // +0x94: 0 its cover is pale, not black
};

// "MosaicFader" (0x1F0 bytes): its capture from the current heap, null when there is no room. The four classes made
// with this text differ in their vtable, and two of them clear the capture's +0x94.
class MosaicFader : public FaderTaskBase {
public:
    static constexpr uint32_t k3dsSize = 0x1F0;
    // +0x6C (0x003AEF7C): the picture it holds over the top screen's, or a color where there is none, and on the bottom screen.
    void drawCover(const ScreenDraw& arg) override;
    enum Kind : uint8_t {
        k904C,   // vtable 0x006E904C (0x003AF0E4)
        kAD94,   // vtable 0x006EAD94 (0x003C49EC), +0x94 cleared
        kAA90,   // vtable 0x006EAA90 (0x003C209C)
        kB0CC,   // vtable 0x006EB0CC (0x00429DF4), +0x94 cleared
    };
    MosaicFader(const sead::TaskFactoryArg& arg, Kind kind_, uint32_t address3ds);
    void pauseCalc(bool) override {}   // +0x10: 0x003AF0E0, nothing
    bool covers() const override { return m1E9 == 2; }   // 0x0055F1A8: in the wait between its two fades
    void reset() override { setSteps(0x1E, 5, 0x1E); }   // 0x003AEF6C
    void onCount() override;                 // +0x58: 0x003AF0BC, not ported
    void onStep(const int32_t&) override;    // +0x5C, each class its own, none ported
    void frameEnded() override;              // +0x70: 0x002FE724, not ported
    Kind kind;
    MosaicCapture* capture = nullptr;   // +0x1EC
};

// The base of the capture faders (0x210 bytes, vtable 0x006E9E38; 0x003BC2F0): a screen capture from the current heap (null with no
// room), and the model that shows it while it moves (docs/render-task.md, "The capture faders"). As it is, it is the slit Link goes
// through between Hyrule and Lorule: the picture parts to the left or the right.
class CaptureFader : public FaderTaskBase {
public:
    static constexpr uint32_t k3dsSize = 0x210;
    // +0x6C (0x003BC218): black on the bottom screen; its picture on the top once it has one.
    void drawCover(const ScreenDraw& arg) override;
    CaptureFader(const sead::TaskFactoryArg& arg, const sead::SafeString& name_, uint32_t address3ds);
    void reset() override { setSteps(0x1E, 2, 0x1E); }   // 0x003BC09C
    void onCount() override;                 // +0x58: 0x003BC2A8: the capture's step; with its picture there, the eyes and showStep
    void onStep(const int32_t& step) override;   // +0x5C: 0x003BBBD4: at step 2 the pictures asked for and the model made
    void frameEnded() override { afterFrame(); }   // +0x70: 0x00323A64
    // +0x74, in the capture's heap `heap`: 0x003BB774, "SlitChange", whose animations say how long the fade takes.
    virtual void makeModel(sead::Heap* heap);
    virtual void afterFrame() {}             // +0x78: 0x003BB770
    virtual void showStep();                 // +0x7C, each step while its picture is there: 0x003BBADC: the model moves
    virtual void startStep(int32_t step);    // +0x80: 0x003BC0AC: its animations started, and stopped again
    // 0x007128A8: the side the slit parts to, 1 at first; Link's machine says which (StateHost::byte7128A8).
    static int8_t sSlitSide;
    ScreenCapture* capture = nullptr;     // +0x1EC
    uint8_t m1F0 = 1, m1F1 = 0, m1F2 = 1; // +0x1F0: 1, 1, 1, then 1, 0, 1
    display::ModelInstance* model = nullptr;      // +0x1F4
    display::ModelAnimator* animator = nullptr;   // +0x1F8
    uint32_t m1FC = 0;
    // +0x200: for each eye the commands that make its picture unit 0's texture, by their 3DS address, and how many (0x00678708 clears them).
    uint32_t pictures[2][2] = {};

protected:
    // 0x003BBC74: the model of "Environment/`file`" from the "World" archive, and the commands of each eye's picture.
    void loadModel(const char* file, sead::Heap* heap);
    // 0x003BB8EC: the model, its first material showing the picture of eye `screen` (0 or 1), seen by the interface's camera.
    void drawPicture(int screen);
    // What the two that swirl into a battle and out of it share: "BattleChange", its joints moved by `animator` and its material by `second`.
    void makeSwirl(sead::Heap* heap, display::ModelAnimator*& second);
    void startSwirl(display::ModelAnimator* second, const char* sound);
    void drawSwirl(const ScreenDraw& arg, display::ModelAnimator* second);
    void placeModel();   // inline in all three: 4000 times as large, and its joints placed
};

// "CapFader_UraOmote" (the base as it is; inlined in its factory 0x00688538).
class CapFaderUraOmote : public CaptureFader {
public:
    CapFaderUraOmote(const sead::TaskFactoryArg& arg, uint32_t address3ds);
};

// "LoadingFaderBattleOut" (0x2FC bytes, vtable 0x006E9EC4; 0x003BC894): a default render state.
class LoadingFaderBattleOut : public CaptureFader {
public:
    static constexpr uint32_t k3dsSize = 0x2FC;
    void drawCover(const ScreenDraw& arg) override;   // +0x6C: 0x003BC77C: as the loading fader's, with no states
    LoadingFaderBattleOut(const sead::TaskFactoryArg& arg, uint32_t address3ds);
    void reset() override { setSteps(0x50, 5, 0x50); }   // 0x003BC604
    void makeModel(sead::Heap* heap) override { makeSwirl(heap, materials); }   // 0x003BC468
    void showStep() override;                 // 0x003BC5B4: the world is neither drawn nor stepped behind the picture
    void startStep(int32_t step) override;    // 0x003BC614
    display::RenderStateObject renderState;   // +0x210
    display::ModelAnimator* materials = nullptr;   // +0x2F8
};

// "LoadingFader" (0x320 bytes, vtable 0x006E8994; 0x003AA5D0): a machine of six states and a default render state.
class LoadingFader : public CaptureFader {
public:
    static constexpr uint32_t k3dsSize = 0x320;
    // +0x6C (0x003AA330): as the capture fader's, black on every screen in its fade in; then its state's step, once it
    // covers the screen. While it waits it stops counting its own steps.
    void drawCover(const ScreenDraw& arg) override;
    enum State : int8_t { MatAnim, Wait, TopIn, InfoIn, Out, WipeOpen };
    LoadingFader(const sead::TaskFactoryArg& arg, uint32_t address3ds);
    // 0x003AA148
    void reset() override {
        setSteps(0xA, 2, 0x1E);
        state.changeState(MatAnim);   // 0x00668E44
    }
    void makeModel(sead::Heap* heap) override { makeSwirl(heap, materials); }   // 0x003A9E64
    void showStep() override;                // 0x003AA040: the world's first layer is left out behind the picture
    void startStep(int32_t step) override;   // 0x003AA170

    // The states' handlers (the table at 0x006A4AF4): executeWipeOpen does nothing; those that move the loading screen's own layout
    // stop the program.
    void executeMatAnim();   // 0x003AA098: on to the next once the picture has stopped moving
    void executeWait();      // 0x003AA594
    void enterTopIn();       // 0x003AA104
    void executeTopIn();     // 0x003A9FB0
    void enterInfoIn();      // 0x003AA130
    void executeInfoIn();    // 0x003A9FF8
    void enterOut();         // 0x003AA080
    void executeOut();       // 0x003AA540
    void enterWipeOpen();    // 0x003AA2D4: its own steps counted again, and the world stepped
    void executeWipeOpen();  // 0x003AA100

    StateMgr<LoadingFader> state;             // +0x210
    display::RenderStateObject renderState;   // +0x234
    display::ModelAnimator* materials = nullptr;   // +0x31C: left as the heap had it until the model is made
};

// "TaskCircleWipe" (0x1F0 bytes, vtable 0x006E9F50; 0x003BCA74): the circle wipe's node, from the current heap.
class TaskCircleWipeLayout : public FaderTaskBase {
public:
    static constexpr uint32_t k3dsSize = 0x1F0;
    void drawCover(const ScreenDraw& arg) override;   // +0x6C: 0x003BC9B4: the bottom screen black; the circle told to close and to open
    TaskCircleWipeLayout(const sead::TaskFactoryArg& arg, uint32_t address3ds);
    void reset() override { setSteps(0x55, 2, 0xF); }   // 0x003BC9A4
    WipeNode* layout = nullptr;   // +0x1EC
};

// "LoadingFader" (0x2D8 bytes, vtable 0x006E80B0; 0x003A0528): a default render state and a loading icon's node, from
// the current heap.
class LoadingFaderLayout : public FaderTaskBase {
public:
    static constexpr uint32_t k3dsSize = 0x2D8;
    void drawCover(const ScreenDraw& arg) override;   // +0x6C: 0x003A0464: a pale color; the icon in while it covers the screen
    LoadingFaderLayout(const sead::TaskFactoryArg& arg, uint32_t address3ds);
    void reset() override { setSteps(0x28, 2, 0x1E); }   // 0x003A0454
    FaderLoadIconNode* layout = nullptr;      // +0x1EC
    display::RenderStateObject renderState;   // +0x1F0
};

// "LoadingFader" (0x2E4 bytes, vtable 0x006E0AA8; 0x00323C94): as the last, its steps its own.
class LoadingFaderSteps : public FaderTaskBase {
public:
    static constexpr uint32_t k3dsSize = 0x2E4;
    LoadingFaderSteps(const sead::TaskFactoryArg& arg, uint32_t address3ds);
    void reset() override { setSteps(out, wait, in); }   // 0x00323BF0
    // +0x6C (0x00323BFC): black over the viewport, twice as opaque as the fade is far, then the loading icon
    // (0x0012DB6C) but on the bottom screen.
    void drawCover(const ScreenDraw& arg) override;
    // +0x5C (0x0012C6C4): the icon comes in once the screen is covered, and goes as the fade in starts.
    void onStep(const int32_t& step) override;
    // 0x0043BC3C (place_request.cpp): the icon's picture for a place of the kind `kind`; the number is not read.
    void showPlace(int8_t kind, int32_t number);
    FaderLoadIconNode* layout = nullptr;      // +0x1EC
    display::RenderStateObject renderState;   // +0x1F0
    int32_t out = 0x28, wait = 0x78, in = 0x1E;   // +0x2D8
};

// The factories (`void* (*)(void*)` as the task manager calls them): the task in the heap its make argument names,
// null when it is full.
void* createTask006883B0(void* arg);
void* createTask00688420(void* arg);
void* createTask006885D8(void* arg);
void* createTask00688490(void* arg);
void* createTask006884C8(void* arg);
void* createTask00688648(void* arg);
void* createTask00688690(void* arg);
void* createTask00688500(void* arg);
void* createTask00688700(void* arg);
void* createTask00688610(void* arg);
void* createTask00688738(void* arg);
void* createTask00688538(void* arg);
void* createTask0068828C(void* arg);
void* createTask006885A0(void* arg);
void* createTask006883E8(void* arg);

}  // namespace albw

#endif
