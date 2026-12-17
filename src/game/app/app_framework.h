// The game's framework object and its main as far as the start-up is ported (docs/native-objects.md, "The start-up").
#ifndef ALBW_GAME_APP_APP_FRAMEWORK_H
#define ALBW_GAME_APP_APP_FRAMEWORK_H

#include <cstdint>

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

    int32_t m168 = 7;           // +0x168
    Pair16C m16C[2];            // +0x16C (made by the vector constructor 0x00100118)
    uint8_t m188 = 0;           // +0x188
    uint8_t m189 = 0;           // +0x189
    uint8_t m18A = 0;           // +0x18A
    uint8_t m18B = 0;           // +0x18B
    uint32_t m18C = 0;          // +0x18C
    uint8_t m190 = 0;           // +0x190
};

// What main has made by the point the port stops (0x00101140).
struct StartUp {
    sead::Heap* frameworkHeap = nullptr;   // "Framework"
    AppFramework* framework = nullptr;
};

// 0x00100F68 main, from its start to 0x00101140: the device memory sized, sead's start-up run, "RootHeapMemory" and
// "Framework" made, and the framework made in "Framework", which is then shrunk to it. The call into the graphics
// system at 0x00101058 (0x00101E00) is not ported and is skipped; what comes after 0x00101140 is not ported.
StartUp runStartUp();

}  // namespace albw

#endif
