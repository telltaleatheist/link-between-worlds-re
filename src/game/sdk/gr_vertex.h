// The 3DS SDK's vertex attribute object (0x790 bytes; its constructor is 0x003CD328): which of the twelve vertex
// attributes are enabled, the twelve load arrays the enabled ones are read from, and the twelve constant attributes.
// It holds numbers only: the GPU commands made from it are written by the code that owns it. The binary has no type
// names: these names are ours.
#ifndef ALBW_GAME_SDK_GR_VERTEX_H
#define ALBW_GAME_SDK_GR_VERTEX_H

#include <cstdint>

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
    // 0x001138EC: the attribute in register `reg` disabled, when it is enabled: its constant cleared when it has one,
    // else its element taken out of the first array that reads it, and that array's address and sizes cleared when none
    // of its twelve elements is left (its types stay). The flags are read and written as bytes of the object for any
    // register (docs/effects.md, "The renderer").
    void disable(uint8_t reg);

    uint32_t m000 = 0;                // +0x000: 0 whenever an attribute changes
    uint8_t cleared[0x150] = {};      // +0x004
    uint8_t enabled[12] = {};         // +0x154: by register
    LoadArray arrays[12];             // +0x160
    ConstAttribute consts[12];        // +0x6A0: by register
};
static_assert(sizeof(Vertex) == 0x790, "the original's layout: the flags are bytes of the object by offset");

}  // namespace gr
}  // namespace nn

#endif
