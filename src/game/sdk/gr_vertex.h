// The 3DS SDK's vertex attribute object (0x790 bytes; its constructor is 0x003CD328): which of the twelve vertex
// attributes are enabled, the twelve load arrays the enabled ones are read from, and the twelve constant attributes.
// It holds numbers only: the GPU commands made from it are written by the code that owns it. The binary has no type
// names: these names are ours.
#ifndef ALBW_GAME_SDK_GR_VERTEX_H
#define ALBW_GAME_SDK_GR_VERTEX_H

#include <cstdint>

#include "platform/gfx/record/draw_record.h"

namespace nn {
namespace gr {

// An attribute's symbol as a shader names it (8 bytes): its register is the byte at +2.
struct AttributeSymbol {
    uint8_t m0 = 0;
    uint8_t m1 = 1;
    uint8_t reg = 0xFF;   // +0x02
    uint8_t m3 = 0xFF;
    uint32_t m4 = 0;
};

// A load array (0x70 bytes, 0x003CD2EC): its address and up to twelve elements, each an attribute's register (-1 for
// none) with its type byte and its size in bytes.
struct LoadArray {
    uint32_t address = 0;   // +0x00
    uint8_t types[12] = {};     // +0x04
    uint32_t bytes[12] = {};    // +0x10
    int32_t regs[12] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};   // +0x40
};

// A constant attribute (0x14 bytes, 0x003CD2E0): set or not, and its four values.
struct ConstAttribute {
    uint8_t set = 0;           // +0x00
    float values[4] = {};      // +0x04
};

struct Vertex {
    // 0x00112D70: the attribute in the register `symbol` names read from a load array of its own at `address`, of `type`
    // (0 to 15; its size in bytes from the table at 0x00112D90, 0 for any other): the attribute disabled first
    // (0x001138EC), then the first array with no address taken. With none free, the original writes through null.
    void enableArray(const AttributeSymbol& symbol, uint32_t address, uint32_t type);
    // 0x00112EA0: the attribute given one value for every vertex, `values`' first `count` (0 to 4 and more), the rest of the four 0,
    // 0, 0 and 1: disabled first.
    void setConstant(const AttributeSymbol& symbol, uint8_t count, const float* values);

    // 0x001138EC: the attribute in register `reg` disabled, when it is enabled: its constant cleared when it has one,
    // else its element taken out of the first array that reads it, and that array's address and sizes cleared when none
    // of its twelve elements is left (its types stay). The flags are read and written as bytes of the object for any
    // register (docs/effects.md, "The renderer").
    void disable(uint8_t reg);
    // 0x00113388: the commands that give the GPU the enabled attributes (docs/bch.md, "Type 2's
    // commands"), from `out` on: the attribute count (0x2B9, 0x242), the input permutation (0x2BB, 0x2BC), the
    // attribute buffers (0x200: the base, the two format words, three words for each load array with an address) and a
    // constant (0x232) for each register whose constant is set, its four values as 24-bit floats. The end is returned.
    // The object is read only.
    uint32_t* makeEnableCommands(uint32_t* out) const;

    // 0x005630C8: the commands that take them back, from `out` on: each load array with an address emptied (four words),
    // each other one's size word alone (two), and each constant set given zeros (six). The end is returned.
    uint32_t* makeDisableCommands(uint32_t* out) const;

    uint32_t m000 = 0;                // +0x000: the words kept at +0x004; 0 whenever an attribute changes
    uint32_t commands[0x54] = {};     // +0x004: makeEnableCommands' words, once drawn
    uint8_t enabled[12] = {};         // +0x154: by register
    LoadArray arrays[12];             // +0x160
    ConstAttribute consts[12];        // +0x6A0: by register
};
static_assert(sizeof(Vertex) == 0x790, "the original's layout: the flags are bytes of the object by offset");

// What 0x001132E8 draws (12 bytes): the indices' physical address, their count, and whether they are bytes (else
// halfwords).
struct IndexStream {
    uint32_t address = 0;   // +0x00
    uint32_t count = 0;     // +0x04
    uint8_t bytes = 0;      // +0x08
};

// 0x007149BC, the attribute buffers' base: VRAM bank A's physical start in 8-byte units, as the static initializer
// 0x005A3960 sets it before main. The VRAM flag (0x00715919) is then still 0 (the GPU's start 0x0010190C sets it), so
// the base is bank A's flag-0 start whatever the flag is later (docs/gfx-memory.md).
uint32_t attributeBase();

// 0x001132E8: the 18 words that draw `s`'s indices (0x25F, 0x227, 0x228, 0x245, the kick 0x22F, 0x231, 0x25E twice)
// from `out` on; the end is returned.
// `from` (ours) is what the shape is of, for our renderer.
uint32_t* makeDrawCommands(uint32_t* out, const IndexStream& s, const albw_gfx::record::Piece& from = {});

}  // namespace gr
}  // namespace nn

#endif
