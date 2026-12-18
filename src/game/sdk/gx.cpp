// The SDK's graphics numbers the start-up reads, decompiled by hand.
#include "game/sdk/gx.h"

namespace nn {
namespace gx {

uint32_t virtualToPhysical(uint32_t address) {   // 0x001139F8, 0x001139FC
    if (address - 0x14000000u < 0x08000000u)
        return address + 0x0C000000u;
    if (address - 0x1F000000u < 0x00600000u || address == 0x1F600000u)
        return address - 0x07000000u;
    return 0;
}

int8_t sVramFlag = 0;
DisplayState sDisplay;

// 0x0010AEF8
int8_t vramFlag() { return sVramFlag; }

// 0x00109904
uint32_t vramAreaSize(uint32_t area) {
    if (area == kAreaVramA)
        return vramFlag() ? 0x180000 : 0x300000;
    if (area == kAreaVramB)
        return vramFlag() ? 0x280000 : 0x300000;
    return 0;
}

// 0x0010BB14
uint32_t vramAreaEnd(uint32_t area) {
    if (area == kAreaVramA) {
        vramFlag();
        return 0x1F2FFFFF;
    }
    if (area == kAreaVramB) {
        vramFlag();
        return 0x1F5FFFFF;
    }
    return 0;
}

// 0x001060C0
void setDisplayMode(uint32_t mode) {
    if (sDisplay.mode == mode)
        return;
    if (mode == 0x700 || mode == 0x702)
        sDisplay.topWidth = 0x190;
    else if (mode == 0x701)
        sDisplay.topWidth = 0x320;
    else
        return;
    sDisplay.mode = mode;
}

}  // namespace gx
}  // namespace nn
