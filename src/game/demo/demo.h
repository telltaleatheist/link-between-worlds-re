// The demo (cutscene) system's queue of commands: each command is its own class, built on the demo's own heap
// ("DemoCommandHeap") and queued until it runs. docs/native-objects.md, "The prototype".
//
// No name for these classes survives in the binary. Demo is named after its heaps ("DemoCommandHeap" and
// "DemoWaitCommandHeap", 0x004B0A0C), each command class after the type number the game gives it (+0x08), and the
// members nothing names yet after their 3DS offset.
#ifndef ALBW_GAME_DEMO_DEMO_H
#define ALBW_GAME_DEMO_DEMO_H

#include <cstdint>

#include "game/sead/heap.h"
#include "game/sead/ptr_array.h"

namespace albw {

class Demo;

class DemoCommand {
public:
    DemoCommand(float time_, int32_t type_) : time(time_), type(type_) {}
    virtual void run(Demo& demo) = 0;   // slot 0 (+0x00)

    float time;      // +0x04
    int32_t type;    // +0x08
};

// Type 0x34 (vtable 0x006E8AFC), queued by 0x004B4914.
class DemoCommandType34 : public DemoCommand {
public:
    static const uint32_t k3dsSize = 0xC;
    explicit DemoCommandType34(float time_) : DemoCommand(time_, 0x34) {}
    void run(Demo& demo) override;      // 0x0055EC28
};

// Type 0x35 (vtable 0x006E11B8), queued by 0x004B144C.
class DemoCommandType35 : public DemoCommand {
public:
    static const uint32_t k3dsSize = 0xC;
    explicit DemoCommandType35(float time_) : DemoCommand(time_, 0x35) {}
    void run(Demo& demo) override;      // 0x0054F504
};

// What 0x004B4914 reads a new command's time from (its second argument).
class DemoTimeSource {
public:
    float m19C34;    // +0x19C34
};

class Demo {
public:
    static Demo* sInstance;                       // 0x0070A210

    static void discardQueuedCommands();          // 0x004B086C
    void queueCommandType34(const DemoTimeSource& source);   // 0x004B4914

    sead::Heap* commandHeap;                      // +0x20, "DemoCommandHeap": 0x10800 bytes on the 3DS
    sead::PtrArray<DemoCommand> commands;         // +0x18B4
    float m23C8[3];                               // +0x23C8: added to what the title's camera looks at
    uint32_t m23F8;                               // +0x23F8
    uint8_t m2402;                                // +0x2402
    uint8_t m2403;                                // +0x2403
    uint8_t m2414;                                // +0x2414: a color laid over the top screen
    float color2418[4];                           // +0x2418
};

}  // namespace albw

#endif
