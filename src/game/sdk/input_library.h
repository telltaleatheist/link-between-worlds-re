// What the game's input code asks of nn::hid: the library started, and the readers of the circle pad and buttons, the
// touch panel and the accelerometer. On the 3DS the readers are nn::hid's objects built inside the game's CTR device
// (sead::CtrDevice, docs/input.md); here the platform layer answers them (SDL's gamepad layer on the PC).
#ifndef ALBW_GAME_SDK_INPUT_LIBRARY_H
#define ALBW_GAME_SDK_INPUT_LIBRARY_H

#include <cstdint>

namespace albw {

// nn::hid's accelerometer reader: the library's own object, which the game only keeps the address of. Its pad reader is
// decompiled (game/sdk/pad_reader.h).
class AccelerometerReader {};

// nn::hid's touch panel reader as the CTR device builds it inline (0x10 bytes at +0x54).
struct TouchPanelReader {
    const void* device = nullptr;   // +0x00: 0x003D37F4's answer
    int32_t m04 = -1;               // +0x04
    int32_t m08 = -1;               // +0x08
    int32_t m0C = -1;               // +0x0C
};

// What the readers fill each frame, in the CTR device (0x10, 8 and 6 bytes on the 3DS).
struct PadStatus {
    uint32_t hold;      // +0x00: the 3DS's button bits
    uint32_t trigger;   // +0x04
    uint32_t release;   // +0x08
    int16_t stickX;     // +0x0C: the Circle Pad, raw
    int16_t stickY;     // +0x0E
};
struct TouchPanelStatus {
    uint16_t x;         // +0x00
    uint16_t y;         // +0x02
    uint8_t touch;      // +0x04: 1 while touched
};
struct AccelerometerStatus {
    int16_t x, y, z;    // +0x00
};

// Three bytes of the 3DS's system state that the pad read looks at (their meaning is not checked): the read gives
// nothing while the first is 4 (0x003D5638 over 0x003CD750), and clears its status when the second is set and the
// third is not (0x00102AA8, 0x0010939C).
struct PadSystemState {
    uint8_t at7258EB = 0;   // the byte at 0x007258EB
    int8_t at71483A = 0;    // 0x0071483A
    int8_t at714859 = 0;    // 0x00714859
};

class InputLibrary {
public:
    // 0x00101434: nn::hid started (its answer is not used).
    virtual void initialize() = 0;
    // 0x003D55A8: the pad's device (0x0079D098 on the 3DS), which the pad reader keeps and hands back to readPadEntries.
    virtual const void* padDevice() = 0;
    // 0x003D37F4: the touch panel's device, which the CTR device's inlined touch panel reader keeps.
    virtual const void* touchPanelDevice() = 0;
    // 0x003D52C4 over the accelerometer device 0x003D48E8 gives: an accelerometer reader, built at +0x64 of the CTR
    // device on the 3DS.
    virtual AccelerometerReader* makeAccelerometerReader() = 0;

    // Each frame (the CTR device's calc, 0x0048BDDC). Each answers whether it read something.
    // 0x003E5F2C: up to `count` of the HID layer's newest pad entries (each its buttons held and the Circle Pad's raw
    // numbers: the status's +0x00, +0x0C and +0x0E; the pad read works out the rest) into `out`, newest first.
    // Answers how many there were; `out` is left as it was for 0 or fewer. The pad read asks for one.
    virtual int32_t readPadEntries(const void* device, PadStatus* out, int32_t count) = 0;
    // 0x003CD750, 0x00102AA8, 0x0010939C: the bytes the pad read looks at.
    virtual PadSystemState padSystemState() = 0;
    // 0x003D48F4: the newest touch panel status.
    virtual bool readTouchPanel(TouchPanelReader* reader, TouchPanelStatus* out) = 0;
    // 0x003D4D38: the newest accelerometer status.
    virtual bool readAccelerometer(AccelerometerReader* reader, AccelerometerStatus* out) = 0;
    // 0x003D4DFC: `count` statuses turned into accelerations in g (three floats each).
    virtual void convertAccelerometer(AccelerometerReader* reader, float* out, int32_t count,
                                      const AccelerometerStatus* in) = 0;
    // 0x003D3904: the debug pad's status (0x3C bytes); the CTR device's constructor makes no debug pad reader.
    virtual bool readDebugPad(void* reader, void* out) = 0;

protected:
    ~InputLibrary() = default;
};

// The library the game's code calls, set by the platform layer (or a test). With none set, a call stops the program as
// not ported at the library function it stands for.
InputLibrary& inputLibrary();
void setInputLibrary(InputLibrary* library);

}  // namespace albw

#endif
