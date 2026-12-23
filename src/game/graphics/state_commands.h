// The GPU command lists the render singleton at 0x0070B960 builds when it is made (docs/render-task.md, "The render
// singleton"): pairs of a value and a PICA register header, from fixed values and from a StateBlock's bytes. Each
// writes from `out` and gives the word after the last it wrote.
#ifndef ALBW_GAME_GRAPHICS_STATE_COMMANDS_H
#define ALBW_GAME_GRAPHICS_STATE_COMMANDS_H

#include <cstdint>

#include "game/graphics/display.h"

namespace nn {
namespace gr {
struct Combiner;
}
}  // namespace nn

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

// The other writers of a block's parts, each with `more` going on into 0x00562280 for the part's own block (its
// back pointer's +0x7C), as 0x00561EB4 does:
// 0x00561F74, on +0x5C: the register 0x040 (0 when +0x5C is clear; else 2 when +0x5D and +0x5E are both 0 or both 1,
// otherwise 1).
uint32_t* cullCommands(const StateBlock& block, uint32_t* out, bool more);
// 0x00561FF0, on +0x10: when +0x10 is set, 0x100 given 0x00E40000, 0x101 0x01010000 and 0x102 the byte +0x11.
uint32_t* logicOpCommands(const StateBlock& block, uint32_t* out, bool more);
// 0x00562530, on +0x18: when +0x18 is set, 0x100 given 0x00E40103; with `head` the register 0x080's 0 and two zeros;
// 0x08B from +0x19 and +0x1C (above 0 and finite: times 2^24, truncated, 0xFFFFFF from 2^24 on); 0x130 the halves of
// +0x24 + +0x28 and of -+0x24 (pica16, below).
uint32_t* depthRangeCommands(const StateBlock& block, uint32_t* out, bool more, bool head);
// 0x00562430, on +0x30: the register 0x104 from +0x30 to +0x32.
uint32_t* alphaTestCommands(const StateBlock& block, uint32_t* out, bool more);
// 0x00561E28, on +0x38: 0x105 from +0x38, +0x39, +0x3C, +0x40 and +0x44; 0x106 from +0x48 to +0x4A.
uint32_t* stencilCommands(const StateBlock& block, uint32_t* out, bool more);
// The 16-bit float 0x00562530 makes of a float, inline: the bits from the 13th on, the exponent less 112 from the 10th
// and the sign at the 15th, kept to 16 bits (so a large exponent wraps, and the bits 29 and 30 land on 16 and 17
// before the cut); 0 below the smallest, the sign alone; zero, its sign.
uint16_t pica16(float f);

// 0x00563918: the combiner's six stages, six words each (their sources, operands, operations, color, scales and
// register), then 0x0E0 from the four middle stages' +0x08 and +0x11 and 0x0FD the four bytes at +0x90. Gives the
// end.
uint32_t* combinerCommands(const nn::gr::Combiner& c, uint32_t* out);
// The padding the constructors that build lists inline (0x00132A20, 0x002C2610): zero words after `end` to a
// multiple of 16 bytes, counted from the list's length from `start` plus `extra` bytes.
uint32_t* padList(const uint32_t* start, uint32_t* end, uint32_t extra);

// 0x003CD350: with `head` 0x080's 0 and two zeros; then 0x080 given 0x13000.
uint32_t* lightingHeadCommands(uint32_t* out, bool head);
// 0x003CBC1C: with `head` the same four; then 0x08F given 0, 0x1C6 given 1 and 0x1C2 given 0.
uint32_t* lightingEnableCommands(uint32_t* out, bool head);

// 0x00562060, on +0x64: the register 0x06D (1 when +0x64 is 0.0, else 0), then 0x04D and 0x04E as 24-bit floats: with
// +0x64 at 0.0, +0x70 less +0x74 and +0x70 (less, with +0x68 set, that difference times 128 times +0x6C over 2^+0x78
// less 1); else -+0x64 and, with +0x68 set, +0x6C over 2^+0x78 less 1 (times 128 over 2^24 less 1 at 24), or 0.
uint32_t* depthMapCommands(const StateBlock& block, uint32_t* out);
// 0x00561C34: the whole block's commands, as the writers above with no `more` (cull, blend, logic op, depth range
// with its head, alpha test, stencil, depth), 0x00562060 and 0x00562280 for the block's +0x7C with `head`.
uint32_t* stateBlockCommands(const StateBlock& block, uint32_t* out, bool head);

// 0x003CBA44: 0x040 given 0, 0x100 (mask 3) 0xE40100, 0x101 0x01010000, 0x104 and 0x105 0, 0x107 0xF40; with `head`
// 0x111 and 0x110 given 1; then 0x112 to 0x115 given 0xF, 0xF, 0 and 0, and a padding word.
uint32_t* stateDefaultCommands(uint32_t* out, bool head);
// 0x003CBF44: the fixed commands (0x003CCFF4), the eight-word header with twelve entries (as the render singleton's
// state list), 0x0E0 given 0, the lighting's (0x003CBC1C, then 0x003CD350, each with its head), 0x062, 0x118 and
// 0x047 given 0, 0x003CBA44 with its head, and 0x11B given 0.
uint32_t* shaderStateCommands(uint32_t* out);
// Ours: our renderer told of the words that take every input away and set its value to 0 (0x201 to 0x232), which three lists have.
void tellNoInputs();

}  // namespace display
}  // namespace albw

#endif
