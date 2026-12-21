// A walk over a GPU command list as NintendoWare's h3d runtime reads one (0x003FAFD8): each command's header, its
// register and where its parameters are. The binary has no type names: these names are ours.
#ifndef ALBW_GAME_SDK_COMMAND_ITERATOR_H
#define ALBW_GAME_SDK_COMMAND_ITERATOR_H

#include <cstdint>

namespace albw {
namespace display {

// 0x1C bytes on the 3DS: a list of `count` words from `base`, read from `cur` on.
struct CommandIterator {
    // 0x003FAFD8: the command at `cur`, or `valid` 0 at the list's end. A command is a parameter word, its header
    // (the register in bits 0 to 15, the byte mask in 16 to 19, the extra parameters' count in 20 to 27, bit 31 for
    // consecutive registers) and its extra parameters; the next one starts on 8 bytes from `base`, or at the end when
    // it would pass it.
    void next();

    const uint32_t* base = nullptr;          // +0x00
    uint32_t count = 0;                      // +0x04
    const uint32_t* cur = nullptr;           // +0x08
    uint8_t valid = 0;                       // +0x0C
    uint8_t mask = 0;                        // +0x0D
    uint8_t extra = 0;                       // +0x0E
    uint8_t consecutive = 0;                 // +0x0F
    uint16_t reg = 0;                        // +0x10
    const uint32_t* param = nullptr;         // +0x14: the command's first word
    const uint32_t* extraParams = nullptr;   // +0x18: its extra parameters, null with none
};

}  // namespace display
}  // namespace albw

#endif
