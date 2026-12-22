// The game's own tasks above sead::TaskBase: a task with one method tree node (0x0048D088) and its "AudioTask", one with
// three (0x004900D0), one with a fourth (0x0049FE74) and its "TaskRender", with the factories that make the two named
// ones (docs/native-objects.md, "The tasks the root task makes"). The binary has no type names: the classes carry
// their constructors' addresses; the two names are the strings the constructors hold.
#ifndef ALBW_GAME_SEAD_TASK_SCENE_H
#define ALBW_GAME_SEAD_TASK_SCENE_H

#include <cstdint>

#include "game/sead/delegate.h"
#include "game/sead/method_tree.h"
#include "game/sead/safe_string.h"
#include "game/sead/task.h"

namespace albw {
class EngineSingleton;
class FaderSet;
namespace display {
class RenderViewport;
}
}  // namespace albw

namespace sead {

// A task with one method tree node (vtable 0x006F52FC, 0xBC bytes): its method is the virtual function at +0x58.
class Task48D088 : public TaskBase {
public:
    static constexpr uint32_t k3dsSize = 0xBC;

    // 0x0048D088: `name` is the task's and, when given, the node's.
    Task48D088(const TaskFactoryArg& arg, const char* name_, uint32_t address3ds);
    ~Task48D088() override = default;   // 0x0048D1B0: the node, then the task (0x0049FAD8)

    MethodTreeNode node;   // +0x6C: its method (+0x98) is slot58Delegate
    virtual void slot58();   // slot +0x58: 0x0048D018, empty
    Delegate<Task48D088> slot58Delegate{this, &Task48D088::slot58};

    // The slots the task manager calls, shared by the tasks made on this base (the vtables of ControllerMgr,
    // 0x006F5360, and AudioTask, 0x006F7A30, hold the same functions at +0x10 to +0x18, +0x3C to +0x50).
    void pauseCalc(bool pause) override;   // +0x10: 0x0048D01C, the node's pause flag: 1 when `pause`
    void pauseTree(bool pause) override;   // +0x18: 0x00109630, 3 when `pause`: the nodes under it too
    void pauseDraw(bool) override {}       // +0x14: 0x0048D084, bx lr
    // +0x3C: 0x0048CF74, under the method tree manager's lock: the node under the parent task's node 1 (its slot
    // +0x50) when +0x61 is set and there is a parent; else in the manager's tree 1 (+0x61 set) or 0 (its slot +0x10).
    void attachCalc() override;
    void attachDraw() override {}          // +0x40: 0x0048D000, bx lr
    void detachCalc() override;            // +0x44: 0x00490C30. Not ported: stops the program.
    void detachDraw() override {}          // +0x48: 0x0048D004, bx lr
    MethodTreeNode* getMethodTreeNode(int32_t which) override;   // +0x50: 0x0048D008, its node for 0 and 1, else none
};

// The audio part of the game's start (vtable 0x006F7A30, 0xC4 bytes, "AudioTask"). Its instance is kept at 0x00714E58.
class AudioTask : public Task48D088 {
public:
    static constexpr uint32_t k3dsSize = 0xC4;

    // 0x004A08BC; the name's text is at 0x004A0910.
    AudioTask(const TaskFactoryArg& arg, uint32_t address3ds);
    ~AudioTask() override;   // 0x004A0928

    // 0x004A07BC: the instance, if there is none.
    void makeInstance();
    static AudioTask* sInstance;   // 0x00714E58

    uint8_t isInstance = 0;       // +0xBC
    SafeString* name2 = nullptr;  // +0xC0: an empty string made in the current heap (its text is at 0x004A0924)
    void slot58() override;       // 0x004A07E0: the audio manager's calc (sound::AudioMgr::calcTask)
    // Its own slots (task.h); the rest are its base's.
    void prepare() override;               // 0x004A081C: the audio manager made and started (AudioMgr::prepareTask)
    void enter() override {}               // 0x004A0818: bx lr
    void exit() override;                  // 0x004A07FC. Not ported: stops the program.
};

// A task with three method tree nodes (vtable 0x006F5814, 0x15C bytes): their methods are the virtual functions at
// +0x58, +0x5C and +0x60.
class Task4900D0 : public TaskBase {
public:
    static constexpr uint32_t k3dsSize = 0x15C;

    Task4900D0(const TaskFactoryArg& arg, const char* name_, uint32_t address3ds);   // 0x004900D0
    ~Task4900D0() override = default;   // 0x00490298: the three nodes, then the task

    // +0x10 (0x0048FF84): the first node's pause flag, 1 when `pause`.
    void pauseCalc(bool pause) override;
    // +0x14 (0x0048FFEC): the second's and the third's.
    void pauseDraw(bool pause) override;
    // +0x3C (0x0048FC48): the first node in the method tree as kind 0, or (when +0x61 is set) under the parent task's
    // node for 1, or as kind 1 with no parent.
    void attachCalc() override;
    // +0x50 (0x0048FE08): the first node for 0 and 1, the second for 5 to 7, the third for 8 to 10; for 2 to 4 the third
    // when the method tree's screen for it (+0x390, +0x391) is not 0, else the second; else none.
    MethodTreeNode* getMethodTreeNode(int32_t which) override;

    MethodTreeNode node0;   // +0x6C
    MethodTreeNode node1;   // +0xBC
    MethodTreeNode node2;   // +0x10C
    virtual void slot58();   // 0x0048FF78, empty
    virtual void slot5C();   // 0x0048FF80, empty
    virtual void slot60();   // 0x0048FF7C, empty
    Delegate<Task4900D0> delegate0{this, &Task4900D0::slot58};   // node0's method (+0x98)
    Delegate<Task4900D0> delegate1{this, &Task4900D0::slot5C};   // node1's (+0xE8)
    Delegate<Task4900D0> delegate2{this, &Task4900D0::slot60};   // node2's (+0x138)
};

// The same with a fourth node (vtable 0x006F793C, 0x1AC bytes): its method is the virtual function at +0x68.
class Task49FE74 : public Task4900D0 {
public:
    static constexpr uint32_t k3dsSize = 0x1AC;

    Task49FE74(const TaskFactoryArg& arg, const char* name_, uint32_t address3ds);   // 0x0049FE74
    ~Task49FE74() override = default;   // 0x0049FF98: the fourth node, then what 0x00490298 does

    MethodTreeNode node3;   // +0x15C
    void slot5C() override { slot64(); }   // 0x0049FDEC
    virtual void slot64() {}  // 0x0049FDF8: bx lr
    virtual void slot68();    // 0x0049FDFC, empty
    // +0x14 (0x0049FE00): the base's, then the fourth node's.
    void pauseDraw(bool pause) override;
    // +0x50 (0x0048FDC8): 0xB to 0xD as the base's 6, 0xE to 0x10 the fourth node, the rest as the base's.
    MethodTreeNode* getMethodTreeNode(int32_t which) override;
    Delegate<Task49FE74> delegate3{this, &Task49FE74::slot68};   // node3's method (+0x188)
};

// A task with two method tree nodes (vtable 0x006F7488, 0x10C bytes): their methods are the virtual functions at +0x58
// and +0x5C, both empty here.
class Task105C7C : public TaskBase {
public:
    static constexpr uint32_t k3dsSize = 0x10C;

    // 0x00105C7C: `name` is the task's and, when given, the nodes'.
    Task105C7C(const TaskFactoryArg& arg, const char* name_, uint32_t address3ds);
    ~Task105C7C() override = default;   // 0x0049BA3C: the two nodes, then the task

    MethodTreeNode node0;   // +0x6C: its method (+0x98) is delegate0
    MethodTreeNode node1;   // +0xBC: its method (+0xE8) is delegate1
    void pauseCalc(bool pause) override;   // 0x0049B968: the first node's pause flag, 1 when `pause`
    void pauseDraw(bool pause) override;   // 0x0049B9D0: the second's
    // 0x0049B800, 0x0049B88C: the first node as kind 0 and the second as kind 2, or (when +0x61 is set) under the
    // parent task's nodes for 1 (last) and 3 (first), or as kinds 1 and 3 with no parent.
    void attachCalc() override;
    void attachDraw() override;
    void detachCalc() override;            // 0x0049B918
    void detachDraw() override;            // 0x0049B920
    MethodTreeNode* getMethodTreeNode(int32_t which) override;   // +0x50: 0x0049B928, the first for 0 and 1, the second for 2 to 4
    virtual void slot58() {}               // 0x0049B960: bx lr
    virtual void slot5C() {}               // 0x0049B964: bx lr
    Delegate<Task105C7C> delegate0{this, &Task105C7C::slot58};
    Delegate<Task105C7C> delegate1{this, &Task105C7C::slot5C};
};

// "TaskRoot" (vtable 0x006ED7DC, 0x110 bytes): the task manager's first task, made by the factory 0x00103C10 that
// main gives the framework's run. The parent of every task the game runs.
class TaskRoot : public Task105C7C {
public:
    static constexpr uint32_t k3dsSize = 0x110;

    TaskRoot(const TaskFactoryArg& arg, uint32_t address3ds);   // inside 0x00103C10
    // 0x004ECA48, on the Prepare Thread: the framework's system tasks (the input task first), the AudioTask, the sound
    // system's prepare, the engine singleton made and prepared, the two boot archives' records, TaskRender, the
    // primitive renderer prepared from its shader, then its heaps adjusted and +0x10C cleared (docs/startup-world.md).
    void prepare() override;
    // The prepare's making of TaskRender (its call of createTask, 0x004ECCAC). The tests stand in for it to run the
    // prepare past the render task, whose prepare is not ported to its end.
    static TaskBase* (*sMakeRenderTask)(TaskMgr* mgr, const TaskCreateArg& arg);
    // 0x004ECA20: the first scene asked for (0x0014ADB4, with the engine singleton), then the sound system's actors
    // set up (0x00296ACC).
    void enter() override;
    // The enter's first call, 0x0014ADB4 (EngineSingleton::startFirstScene), which needs the faders TaskRender's
    // prepare makes. The tests stand in for it to run the rest of the enter without them.
    static void (*sStartFirstScene)(albw::EngineSingleton* engine);
    void slot58() override;    // 0x004EC9F8
    uint8_t m10C = 0;          // +0x10C
};

// "TaskRender" (vtable 0x006C7CA8, 0x228 bytes), the game's rendering task. Its instance is kept at 0x00712F70.
class TaskRender : public Task49FE74 {
public:
    static constexpr uint32_t k3dsSize = 0x228;

    // 0x0014CEE4; the name's text is at 0x0014CF5C.
    TaskRender(const TaskFactoryArg& arg, uint32_t address3ds);
    ~TaskRender() override;   // 0x0014CF70

    // 0x0014B1B0: the instance, if there is none.
    void makeInstance();
    static TaskRender* sInstance;   // 0x00712F70

    void prepare() override;               // 0x0014BDE0
    // 0x0014B768: the fader set kept at +0x1BC, then the render singleton's start (0x00132384, not ported: it stops
    // the program).
    void enter() override;
    // 0x0014B188, in a scene's prepare: the render singleton started again (0x00132384), then an empty function
    // (0x001B8DC8) with the shadow shapes at 0x0070BCD0.
    static void startScene();
    // 0x0014CEA4, at a scene's exit: the effect system cleared (0x003F7D70), and the words from +0x214 on.
    static void endScene();
    // 0x0010EE50: the nodes for 7, 0x10 and 0xA in the method tree as those kinds.
    void attachDraw() override;
    void detachCalc() override;            // 0x0048FDA4
    void detachDraw() override;            // 0x0049FDD4

    uint8_t isInstance = 0;       // +0x1AC
    albw::display::RenderViewport* m1B0 = nullptr;   // +0x1B0: the top screen's viewport (layer 6), made by the prepare
    albw::display::RenderViewport* m1B4 = nullptr;   // +0x1B4: the bottom's (layer 9)
    const albw::display::RenderViewport* m1B8 = nullptr;   // +0x1B8: the viewport drawn over, while a draw runs
    albw::FaderSet* faderSet = nullptr;   // +0x1BC: set by the enter
    Heap* captureFader = nullptr; // +0x1C0: "CaptureFader", 0x140294 bytes in the task's first heap (0x0014C064)
    // A screen to be captured (0x14 bytes; ScreenCapture::request makes them).
    struct CaptureRequest {
        void* images[2] = {};         // +0x00
        uint16_t width = 0, height = 0;   // +0x08
        uint8_t given = 0;            // +0x0C
        uint8_t screen = 0;           // +0x0D
        uint8_t two = 0;              // +0x0E: the capture has two pictures a screen; +0x0F is what a register held
        uint8_t* taken = nullptr;     // +0x10: set once it is captured
    };
    // The screens waiting to be captured, a ring over the buffer at +0x1D4 (+0x1C4 points at it), whose bytes the
    // constructor leaves as memory had them.
    int32_t m1C8 = 3;             // +0x1C8: its room
    int32_t m1CC = 0;             // +0x1CC: the first one's place
    int32_t m1D0 = 0;             // +0x1D0: how many wait
    CaptureRequest captures[3];   // +0x1D4
    void pushCapture(const CaptureRequest& request);   // inline twice in 0x00231CE4: nothing when it is full
    uint8_t m210 = 0;             // +0x210: the faders cover the screen
    uint8_t m211 = 0;             // +0x211
    uint32_t m214 = 0;            // +0x214
    uint32_t m218[3] = {};        // +0x218: three words, each made by 0x0010BE38 (zero)
    uint32_t m224 = 0;            // +0x224
    // 0x0014B1D4: bit 0 of the three words at +0x218 set or cleared, and with `more` bit 2 of those and of +0x214.
    void leaveOut(bool out, bool more);
    // 0x0014B370, once the last frame's pictures are the screens': the parts that keep something of a drawn frame told.
    void endFrame();
    // 0x0014B610, the task's calc, once a frame: whether the faders cover the screen, the cameras' step
    // (RenderSingleton::calc), then what of the effects, the scene and the layouts is not covered; +0x214's bits each
    // leave a part out. docs/render-task.md, "The calc".
    void slot58() override;
    void slot60() override;       // 0x0014B788: the bottom screen
    void slot64() override;       // 0x0014C108: the top screen
    // The part inlined twice in each of the three draws: the pictures waiting that were asked for with `given` of `screen`
    // (0 the top, 1 its right eye's, 2 the bottom), copied from the current target and taken out of the ring.
    void takeCaptures(uint8_t given, uint8_t screen);
    void drawDemoCover();         // 0x0014B258: the demo's color over the viewport, when it has one
    void slot68() override;       // 0x0014C804: the top screen's right eye
};

// 0x006887E0 and 0x0068821C: the factories the root task hands the task manager, `void* (*)(void*)` as the manager
// calls them: the task made in the heap the arguments name (4-aligned), null when it is full.
void* createAudioTask(void* arg);
void* createTaskRender(void* arg);

}  // namespace sead

#endif
