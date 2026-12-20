// SPDX-License-Identifier: MIT
// The 3DS pad state's button bits, as the HID module reports them and the game reads them (docs/input.md, "Sources").
#pragma once
#include <cstdint>

namespace albw_input {

// The bits of the pad state word (libctru's public hid.h names the same bits).
constexpr uint32_t kA = 1u << 0;
constexpr uint32_t kB = 1u << 1;
constexpr uint32_t kSelect = 1u << 2;
constexpr uint32_t kStart = 1u << 3;
constexpr uint32_t kDpadRight = 1u << 4;
constexpr uint32_t kDpadLeft = 1u << 5;
constexpr uint32_t kDpadUp = 1u << 6;
constexpr uint32_t kDpadDown = 1u << 7;
constexpr uint32_t kR = 1u << 8;
constexpr uint32_t kL = 1u << 9;
constexpr uint32_t kX = 1u << 10;
constexpr uint32_t kY = 1u << 11;
constexpr uint32_t kClearedBit = 1u << 13;   // the game's pad read clears it (0x003D38A0)
constexpr uint32_t kZL = 1u << 14;
constexpr uint32_t kZR = 1u << 15;
constexpr uint32_t kCstickRight = 1u << 24;
constexpr uint32_t kCstickLeft = 1u << 25;
constexpr uint32_t kCstickUp = 1u << 26;
constexpr uint32_t kCstickDown = 1u << 27;
constexpr uint32_t kCpadRight = 1u << 28;
constexpr uint32_t kCpadLeft = 1u << 29;
constexpr uint32_t kCpadUp = 1u << 30;
constexpr uint32_t kCpadDown = 1u << 31;

// The Circle Pad's raw position runs from -kCpadMax to kCpadMax on each axis (y up). A direction bit is set when the
// position is more than kCpadDirectionRadius from the center, in the sector it points into (cpad_direction_bits).
constexpr int kCpadMax = 154;
constexpr int kCpadDirectionRadius = 40;

// A gamepad stick's axis at full deflection, as PadState gives the two sticks (SDL's range, held to be symmetric).
constexpr int kStickMax = 32767;

// One step's pad state, as PadInput (pad_input.h) makes it.
struct PadState {
    uint32_t held = 0;       // the bits held this step
    uint32_t pressed = 0;    // down this step, not the one before
    uint32_t released = 0;   // down the step before, not this one
    int16_t cpad_x = 0, cpad_y = 0;       // the Circle Pad, -kCpadMax to kCpadMax, y up
    int16_t lstick_x = 0, lstick_y = 0;   // the gamepad's sticks past the dead zone, -kStickMax to kStickMax, y up
    int16_t rstick_x = 0, rstick_y = 0;
};

// The Circle Pad's direction bits for a position: right or left within 60 degrees of the horizontal axis, up or down
// within 60 degrees of the vertical one, so a diagonal sets one of each.
uint32_t cpad_direction_bits(int x, int y);

}  // namespace albw_input
