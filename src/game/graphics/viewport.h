// A viewport over a screen target, and the render task's viewport that keeps its GPU commands (docs/render-task.md).
// The binary has no type names; these names are ours.
#ifndef ALBW_GAME_GRAPHICS_VIEWPORT_H
#define ALBW_GAME_GRAPHICS_VIEWPORT_H

#include <cstdint>

namespace albw {
namespace display {

class ScreenTarget;

// How the screens are turned (0x00715164, 1 at the start): which of a target's sizes a viewport takes as its width.
extern uint8_t gDevicePosture;

// 0x004A064C (vtable 0x006F7A20, 0x18 bytes): a rectangle on a screen target, from its smaller corner to its larger.
class Viewport {
public:
    // 0x004A064C: the rectangle the target's size gives, the posture copied.
    explicit Viewport(const ScreenTarget& target);
    virtual ~Viewport() = default;

    // 0x004A05A0: the rectangle from (0, 0) to the target's size (its sizes swapped for postures 1 and 2), each side's
    // smaller number first; postures 6 and up leave it.
    void setByTarget(const ScreenTarget& target);
    // 0x00580AE8: where the rectangle starts on the target's buffer, turned by the posture and scaled to its area.
    void positionOn(const ScreenTarget& target, float out[2]) const;
    // 0x00580C50: the rectangle's size on the target's buffer, likewise.
    void sizeOn(const ScreenTarget& target, float out[2]) const;

    // 0x00580CE4 (0x00580CDC enters it with the viewport in the second register): the display state's viewport and
    // scissor set to where `viewport` lies on the current target; nothing with no target.
    static void apply(const Viewport* viewport);

    float min[2];          // +0x04
    float max[2];          // +0x0C
    uint8_t posture;       // +0x14
};

// The words 0x00563170 writes for a scissor (its byte at +0x00 the mode: not 0 turns it on), the end returned.
struct Scissor {
    uint8_t enabled = 1;       // +0x00
    int32_t x = 0;             // +0x04
    int32_t y = 0;             // +0x08
    int32_t w = 0xF0;          // +0x0C
    int32_t h = 0x140;         // +0x10
    int32_t limitX = 0x100;    // +0x14
    int32_t limitY = 0x140;    // +0x18
};
uint32_t* scissorCommands(const Scissor& s, uint32_t* out);   // 0x00563170

// 0x003CC030: the two words that end a command list (1, then 0x000F023D; 0x000F023C when `flag` is 0), the end returned.
uint32_t* endCommands(uint32_t* out, bool flag);
// The zero words a list is given before 0x003CC030's two so that its length is a multiple of 16 bytes (inlined in
// 0x003FC8DC and 0x002C1754).
uint32_t* padCommands(uint32_t* out, const uint32_t* start);

// 0x0016E5A0 (vtable 0x006C8904, 0x4C bytes): a viewport with its viewport and scissor commands made once, kept in
// VRAM (`vram`) or in main memory.
class RenderViewport : public Viewport {
public:
    static constexpr uint32_t k3dsSize = 0x4C;
    RenderViewport(const ScreenTarget& target, bool vram);
    // Stops where 0x0016E5A0 reads a null target's size: the place depends on the device posture.
    static void checkTarget(const ScreenTarget* target);

    // +0x18: the commands, a 3DS address in VRAM (0 when there were no bytes) or a block of the current heap
    uint32_t commandsVram = 0;
    uint32_t* commands = nullptr;
    uint32_t words = 0;                    // +0x1C: how many
    int32_t rect[4] = {0, 0, 0xF0, 0x140};   // +0x20: x, y, width, height (0x00563A5C's rectangle)
    Scissor scissor;                       // +0x30
};

// The scratch the commands are written in before they are copied (0x0074F838, in the static memory).
constexpr uint32_t kCommandScratch3ds = 0x0074F838;
const uint32_t* commandScratch();

}  // namespace display
}  // namespace albw

#endif
