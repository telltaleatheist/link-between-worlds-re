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
    void slot68() { sFrameSlot(this, 0x00323180); }   // slot +0x68, of the frame: not ported
    void slot78() { sFrameSlot(this, 0x0032259C); }   // slot +0x78, of the frame: not ported
    void slot7C() { sFrameSlot(this, 0x00322880); }   // slot +0x7C, of the frame: not ported
    // What the three slots with no port do: stop the program at the slot's address. The tests answer them.
    static void (*sFrameSlot)(AppFramework* framework, uint32_t address);
    // 0x00103198: the top screen's display mode, 0x702 when asked with true, else 0x700 (it reads nothing of the
    // framework it is given).
    static void selectDisplayMode(bool second);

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
    uint8_t m188 = 0;           // +0x188
    uint8_t m189 = 0;           // +0x189
    uint8_t m18A = 0;           // +0x18A
    uint8_t m18B = 0;           // +0x18B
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
