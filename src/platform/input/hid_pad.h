// The 3DS pad state as the game's HID layer delivers it, and the values it holds.
//
// Evidence for each value (docs/input.md has the full list):
//  - the bit layout of the button word, the Circle Pad range of +-156 and the digital-direction threshold of 40:
//    albw-native, native/platform/platform.h (KEY_* bits) and native/platform/input.c (CPAD_MAX, the 40 threshold),
//    GPL-2.0-or-later, adapted here (THIRD-PARTY.md). 3dbrew's HID page could not be read (HTTP 403), so the layout
//    is not cross-checked against it.
//  - the game's own reader (USA 003D3800, from code.bin) keeps three words per pad entry (held at +0, newly pressed
//    at +4, newly released at +8) and two signed 16-bit Circle Pad values (x at +0xC, y at +0xE); it clears bit 13 of
//    the held word, and derives pressed = held & ~previous and released = previous & ~held (003D38A0 to 003D38C0).
#pragma once
#include <cstdint>

namespace albw_input {

enum Button : uint32_t {
    kA = 1u << 0, kB = 1u << 1, kSelect = 1u << 2, kStart = 1u << 3,
    kDpadRight = 1u << 4, kDpadLeft = 1u << 5, kDpadUp = 1u << 6, kDpadDown = 1u << 7,
    kR = 1u << 8, kL = 1u << 9, kX = 1u << 10, kY = 1u << 11,
    kZL = 1u << 14, kZR = 1u << 15,
    kCpadRight = 1u << 28, kCpadLeft = 1u << 29, kCpadUp = 1u << 30, kCpadDown = 1u << 31,
};

// Bit 13 of the held word: the game's reader clears it (003D38A0), so this module never sets it.
constexpr uint32_t kClearedBit = 1u << 13;

constexpr int kCpadMax = 156;               // the raw Circle Pad's full deflection, each axis (albw-native input.c)
constexpr int kCpadDigitalThreshold = 40;   // |axis| above this sets the digital direction bit (albw-native input.c)

struct PadState {
    uint32_t held = 0;       // buttons down now
    uint32_t pressed = 0;    // down now, not at the last update
    uint32_t released = 0;   // down at the last update, not now
    int16_t cpad_x = 0;      // -156 (left) to 156 (right)
    int16_t cpad_y = 0;      // -156 (down) to 156 (up)
    // Both analog sticks of the controller, whatever the Circle Pad is mapped to (ours, for the menu: the game never reads them). Dead zone and outer limit
    // applied; -32767 (left, down) to 32767 (right, up). Keys bound to cpad_* move the left stick to full, keys bound to rstick_* the right.
    int16_t lstick_x = 0, lstick_y = 0;
    int16_t rstick_x = 0, rstick_y = 0;
};

constexpr int kStickMax = 32767;

}  // namespace albw_input
