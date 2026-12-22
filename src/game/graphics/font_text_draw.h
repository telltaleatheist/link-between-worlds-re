// A built text drawn (docs/text.md, "Text drawn"): the state, matrix and colors around the text's own command list.
#ifndef ALBW_GAME_GRAPHICS_FONT_TEXT_DRAW_H
#define ALBW_GAME_GRAPHICS_FONT_TEXT_DRAW_H

#include <cstdint>

namespace nw {
namespace font {
struct DispStringBuffer;
}
}

namespace albw {

struct FontDrawerBase;

// What a text is drawn with (0x58 bytes on 0x00400C80's stack).
struct TextDrawParams {
    nw::font::DispStringBuffer* buffer = nullptr;   // +0x00
    const float* projection = nullptr;              // +0x04: a 4x4 to send first; null keeps the drawer's
    const float* matrix = nullptr;                  // +0x08: the text's 3x4
    const float* second = nullptr;                  // +0x0C: a 3x4 the text's is multiplied by
    float black[4] = {0.0f, 0.0f, 0.0f, 0.0f};      // +0x10: added where a glyph is clear (its fourth is not read)
    float white[4] = {1.0f, 1.0f, 1.0f, 1.0f};      // +0x20
    float shadowBlack[4] = {0.0f, 0.0f, 0.0f, 0.0f};   // +0x30: the same two for the shadow
    float shadowWhite[4] = {1.0f, 1.0f, 1.0f, 1.0f};   // +0x40
    const uint32_t* colors = nullptr;               // +0x50: the text's top and bottom; null for the buffer's own
    uint32_t bits = 0;                              // +0x54: bit 0 picks the combiner stages' 0x2200 over 0x1100
};

// Where a command list called from another is written: the pieces before and after the call, each a multiple of 16
// bytes, and where each piece's length goes (the drawer's +0x60C to +0x618).
struct CommandCalls {
    // A caller's own list (0x14 bytes; +0x618). No code found sets it.
    struct List {
        uint32_t* end = nullptr;           // +0x00
        uint32_t* start = nullptr;         // +0x04
        uint32_t* piece = nullptr;         // +0x08: where the piece being written starts
        uint32_t* lengthSlot = nullptr;    // +0x0C
        uint32_t firstBytes = 0;           // +0x10: the first piece's length
    };
    uint32_t* first = nullptr;        // +0x60C: after the first call
    uint32_t* piece = nullptr;        // +0x610: after the last call
    uint32_t* lengthSlot = nullptr;   // +0x614: the last call's word for the length of what follows it
    List* list = nullptr;             // +0x618
};

// Slot +0x14 of the font code's drawers (0x0041F970): `params`' text drawn from `commands`, its shadow first when it
// has one; the end.
uint32_t* drawText(FontDrawerBase& drawer, uint32_t* commands, const TextDrawParams& params);

// 0x0041F83C: a call of the `bytes` of commands at `target` written at `commands`; the end.
uint32_t* callCommands(CommandCalls& calls, uint32_t* commands, const uint32_t* target, uint32_t bytes);

}  // namespace albw

#endif
