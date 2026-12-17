// The game's framework object and its main as far as the start-up is ported (docs/native-objects.md, "The start-up").
#ifndef ALBW_GAME_APP_APP_FRAMEWORK_H
#define ALBW_GAME_APP_APP_FRAMEWORK_H

#include <cstdint>

#include "game/app/main_singletons.h"
#include "game/sead/framework.h"

namespace albw {

// The game's framework (vtable 0x006E0850, 0x198 bytes); the name is ours.
class AppFramework : public sead::Framework105C64 {
public:
    static constexpr uint32_t k3dsSize = 0x198;

    struct Pair16C {        // 12 bytes zeroed by 0x00103D1C
        uint32_t words[3] = {0, 0, 0};
    };

    explicit AppFramework(const CreateArg& arg);   // 0x00102070
    ~AppFramework() override;   // 0x0054D2A8 (vtable slot 0): not ported, stops the program
    // 0x00103198: the top screen's display mode, 0x702 when asked with true, else 0x700 (it reads nothing of the
    // framework it is given).
    static void selectDisplayMode(bool second);

    int32_t m168 = 7;           // +0x168
    Pair16C m16C[2];            // +0x16C (made by the vector constructor 0x00100118)
    uint8_t m188 = 0;           // +0x188
    uint8_t m189 = 0;           // +0x189
    uint8_t m18A = 0;           // +0x18A
    uint8_t m18B = 0;           // +0x18B
    uint32_t m18C = 0;          // +0x18C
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
// display mode set; with the first root heap current, the resource root and the two small singletons made. Two calls
// are not ported and are skipped: the framework's slot +0x98 (0x00322CF4, the GPU's memory manager) and 0x00103230
// (the sound system's start).
StartUp runStartUp();

// 0x00101288: the framework's run (slot +0x10, 0x004A12E0) given the first root heap, the run's arguments and the
// framework: its method tree manager and task manager made, as far as ported (sead::Framework105C64::run).
void runFramework(StartUp& made);

}  // namespace albw

#endif
