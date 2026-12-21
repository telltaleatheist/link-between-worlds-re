// The GPU command lists the render singleton at 0x0070B960 builds when it is made (docs/render-task.md, "The render
// singleton"): pairs of a value and a PICA register header, from fixed values and from a StateBlock's bytes. Each
// writes from `out` and gives the word after the last it wrote.
#ifndef ALBW_GAME_GRAPHICS_STATE_COMMANDS_H
#define ALBW_GAME_GRAPHICS_STATE_COMMANDS_H

#include <cstdint>

#include "game/graphics/display.h"

namespace albw {
namespace display {

// 0x003CD000 (0x003CCFF4 enters it with `useFlag` 0 and `value` 3): 82 words: the register 0x25E (`value` << 8, or 0x300
// with the flag), 0x251's run of filler words (0xEAD0FEAD), 0x200's, the register 0x229 (2 with the flag, else 0)
// with its own, and 0x244 given the flag itself.
uint32_t* fixedCommands(uint32_t* out, uint32_t useFlag, uint32_t value);

// 0x00561EB4: from the block's first bytes, the registers 0x100, 0x101 (the bytes +1 to +6 packed, or 0x01010000 when
// +0 is clear), 0x102 and 0x103 (the bytes +7 to +0x0A) when +0 is set; with `more`, then 0x00562280 for +0x0C's
// block.
uint32_t* blendCommands(const StateBlock& block, uint32_t* out, bool more);

// 0x00562280: with `head`, 0x111 and 0x110 given 1; then 0x112 to 0x115 from the block's +0x18, +0x50, +0x00 to +0x06,
// +0x10, +0x11, +0x38, +0x39, +0x54 and +0x55.
uint32_t* writeMaskCommands(const StateBlock& block, uint32_t* out, bool head);

// 0x00562488, on the block's +0x54: the register 0x107 from +0x54, +0x55, +0x56 and the low four bits of +0x58's
// block's +0x50; with `more`, then 0x00562280 for that block's +0x7C.
uint32_t* depthCommands(const StateBlock& block, uint32_t* out, bool more);

// 0x003CD350: with `head` 0x080's 0 and two zeros; then 0x080 given 0x13000.
uint32_t* lightingHeadCommands(uint32_t* out, bool head);
// 0x003CBC1C: with `head` the same four; then 0x08F given 0, 0x1C6 given 1 and 0x1C2 given 0.
uint32_t* lightingEnableCommands(uint32_t* out, bool head);

}  // namespace display
}  // namespace albw

#endif
