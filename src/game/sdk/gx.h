// The parts of the 3DS SDK's graphics layer the start-up reads before the GPU is started (docs/native-objects.md,
// "The start-up"): the size and end of the two VRAM banks, and the top screen's display mode. They hold numbers only;
// nothing here touches a GPU.
#ifndef ALBW_GAME_SDK_GX_H
#define ALBW_GAME_SDK_GX_H

#include <cstdint>

namespace nn {
namespace gx {

// The memory areas the game's graphics allocator is asked for (0x001B7C24): main memory, and VRAM's banks A and B.
constexpr uint32_t kAreaFcram = 0x10000;
constexpr uint32_t kAreaVramA = 0x20000;
constexpr uint32_t kAreaVramB = 0x30000;
constexpr uint32_t kVramStart = 0x1F000000;
constexpr uint32_t kVramBStart = 0x1F300000;

// The byte at +1 of the SDK's graphics state (0x00715918). 0 at load; the GPU's start (0x0010190C, through 0x00102A18)
// sets it to 1, which shrinks what the banks give (vramAreaSize). The start-up reads it before that.
extern int8_t sVramFlag;   // 0x00715919
int8_t vramFlag();         // 0x0010AEF8

// 0x00109904: the bytes the game takes from a VRAM bank: 0x300000 each while the flag is 0; 0x180000 of bank A and
// 0x280000 of bank B once it is set; 0 for any other area.
uint32_t vramAreaSize(uint32_t area);
// 0x0010BB14: a VRAM bank's last address (0x1F2FFFFF, 0x1F5FFFFF), 0 for any other area. It reads the flag and
// does nothing with it.
uint32_t vramAreaEnd(uint32_t area);

// 0x001139F8 (which falls into 0x001139FC): a virtual address's physical one: main memory from 0x14000000 for 0x08000000
// bytes is 0x0C000000 higher, the VRAM from 0x1F000000 for 0x00600000 bytes (and the address just past it) 0x07000000
// lower; any other address gives 0.
uint32_t virtualToPhysical(uint32_t address);

// What 0x001060C0 sets in the SDK's display state (0x0079CAB8, 0x168 bytes; the rest is the GPU's).
struct DisplayState {
    uint32_t m00 = 0;        // +0x00: 240 once the GPU manager is started (0x006006B0), as are +0x04 and +0x0C
    uint32_t m04 = 0;        // +0x04
    uint32_t m0C = 0;        // +0x0C: 320
    uint32_t topWidth = 0;   // +0x08: the top screen's columns
    uint32_t mode = 0;       // +0x164
};
extern DisplayState sDisplay;
// 0x001060C0: the top screen's display mode. 0x700 and 0x702 give it 400 columns, 0x701 800; any other mode, or the
// one already set, changes nothing.
void setDisplayMode(uint32_t mode);

}  // namespace gx
}  // namespace nn

#endif
