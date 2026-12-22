// The game's framework object and its main as far as the start-up is ported (docs/native-objects.md, "The start-up").
#ifndef ALBW_GAME_APP_APP_FRAMEWORK_H
#define ALBW_GAME_APP_APP_FRAMEWORK_H

#include <cstdint>

#include "game/app/main_singletons.h"
#include "game/sead/delegate.h"
#include "game/sead/framework.h"

namespace albw {

// The game's framework (vtable 0x006E0850, 0x198 bytes); the name is ours.
class AppFramework : public sead::Framework105C64 {
public:
    static constexpr uint32_t k3dsSize = 0x198;

    struct Pair16C {        // 12 bytes zeroed by 0x00103D1C: a count of words written, a capacity, and the buffer
        uint32_t m00 = 0;
        uint32_t m04 = 0;
        uint32_t* buffer = nullptr;
    };

    explicit AppFramework(const CreateArg& arg);   // 0x00102070
    // The vtable's destructor slots (+0x08, +0x0C) are zero: the binary has no destructor. Ours stops the program,
    // named by the vtable's slot 0 (0x0054D2A8, sead's type check, which answers true for 0x00726A44 and its bases).
    ~AppFramework() override;
    // Slot +0x64, the game's frame (0x00322460; docs/native-objects.md, "The game's frame"): under the display state's
    // lock, the calc and the two slots that draw into this frame's block (+0x128 by +0x148); without it, slot +0x7C;
    // under it again, the block's records sent to the GPU and the other block made current. +0x124 counts 0 to 2, and
    // +0x14C the first three frames, after which the LCDs are shown.
    void frame() override;
    // Slot +0x6C (0x00323164): the base's calc, then the threads waiting on the singleton at 0x007125B0 woken.
    void calc() override;
    // Slot +0x68 (0x00323180), the frame's drawing (docs/startup-world.md, "The frame's drawing"): the top screen, its
    // right eye's picture, then the bottom screen unless +0x189 is set, each with its target made current and cleared, its
    // draw tree called and its picture copied out to this frame's buffer (+0x124 of three).
    virtual void drawScreens();
    // Slot +0x80 (0x00496358): the target of the draw layer made current, its color and depth cleared to the creation
    // argument's color (+0x74) and 1. Layers 0xC, 0xF and 9 (the top, the right eye's, the bottom) only when +0x168 has
    // bit 0, 1 or 2 set.
    void clearLayer(int32_t layer);
    // Slots +0x90 (0x0049AE4C, over +0x70 at 0x0049AAC8), +0x94 (0x0049AE58) and +0x74 (0x0049AA90): the picture copied
    // out for the top screen, the right eye and the bottom screen.
    void copyTop();
    void copyRight();
    void copyBottom();
    // Slot +0x78 (0x0032259C), once a frame has been sent: the last frame's records waited for and its block emptied, the
    // pictures copied out a frame ago (buffer (+0x124 + 2) of three) given to the screens, the bottom's unless +0x18A is
    // set, then what the console and the player asked for, and the render task's end of a frame.
    virtual void showFrame();
    // Slot +0x7C (0x00322880): the screens waited for, +0x70 refreshes from the last frame's (+0xA0). A frame that came too
    // late for any wait (+0x188) while +0x18B is set leaves the next bottom screen out (+0x189), every other time.
    virtual void waitForRefresh();
    // The tests' answer to the frame's three slots, in their place when it is set.
    static void (*sFrameSlot)(AppFramework* framework, uint32_t address);
    // 0x00103198: the top screen's display mode, 0x702 when asked with true, else 0x700 (it reads nothing of the
    // framework it is given).
    static void selectDisplayMode(bool second);
    // 0x00322944 and 0x0032274C: the HOME button pressed, refused with its sign while the game saves or the console
    // sleeps, and the console's keyboard asked for (GameInput's +0x671). The HOME menu and the keyboard are not ported.
    void answerHome();
    void answerKeyboard();

    // Slot +0x98 (0x00322CF4), as main calls it: the GPU's memory manager started with the allocator in the creation
    // argument (or, with none, one made in a heap of its own that stops the program when asked for memory), the blocks
    // and typed buffers the game keeps, the screen buffers, the two screen targets (+0x11C, +0x120), the display state
    // at 0x00715160 and the words that set each target's buffers. `heap` is where the objects are made; `top` and
    // `bottom` the two screens' sizes (400 by 240, 320 by 240) as pairs.
    void initGraphics(sead::Heap* heap, const float top[2], const float bottom[2]);

    uint32_t blocks128[2] = {0, 0};     // +0x128: the ids of the two big blocks
    uint32_t buffers130[3] = {0, 0, 0}; // +0x130
    uint32_t buffers13C[3] = {0, 0, 0}; // +0x13C
    uint32_t buffers15C[3] = {0, 0, 0}; // +0x15C
    uint32_t block184 = 0;              // +0x184

    int32_t m168 = 7;           // +0x168
    Pair16C m16C[2];            // +0x16C (made by the vector constructor 0x00100118)
    uint8_t m188 = 0;           // +0x188: the last frame needed no wait
    uint8_t m189 = 0;           // +0x189: this frame leaves the bottom screen out
    uint8_t m18A = 0;           // +0x18A: the last one did
    uint8_t m18B = 0;           // +0x18B: a late frame may leave the bottom screen out
    sead::IDelegate* m18C = nullptr;   // +0x18C: the render singleton's delegate (0x00133378)
    uint8_t m190 = 0;           // +0x190
};

// What main has made by the framework's run (0x00101288).
struct StartUp {
    sead::Heap* frameworkHeap = nullptr;       // "Framework"
    AppFramework* framework = nullptr;
    sead::Heap* graphicSystemHeap = nullptr;   // "GraphicSystem"
    RunArg runArg{2, createTaskRoot};          // the run's arguments: the first root heap, these two
    RunArg2 runArg2;
};

// 0x00100F68 main, from its start to the framework's run (slot +0x10, 0x004A12E0, at 0x00101288): the device memory
// sized, sead's start-up run, "RootHeapMemory" and "Framework" made, the graphics allocator made with "Framework"
// current, the framework made in "Framework", which is then shrunk to it; "GraphicSystem" made, the top screen's
// display mode set; with the first root heap current, the resource root, the two small singletons and the sound system
// (0x00103230) made. The framework's slot +0x98 (0x00322CF4, the GPU's memory manager) runs after "GraphicSystem".
StartUp runStartUp();

// 0x00101288: the framework's run (slot +0x10, 0x004A12E0) given the first root heap, the run's arguments and the
// framework: its method tree manager and task manager made, the wait for the first task, then the main loop, which
// never returns (sead::Framework105C64::run); the program ends where the ported code first stops.
[[noreturn]] void runFramework(StartUp& made);
// The same run up to its call of slot +0x2C (0x004A13A8), for the tests, which go on from there by steps.
void startFramework(StartUp& made);

}  // namespace albw

#endif
