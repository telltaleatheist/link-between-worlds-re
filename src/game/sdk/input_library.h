// What the game's input code asks of nn::hid: the library started, and the readers of the circle pad and buttons, the
// touch panel and the accelerometer. On the 3DS the readers are nn::hid's objects built inside the game's CTR device
// (sead::CtrDevice, docs/input.md); here the platform layer answers them (SDL's gamepad layer on the PC).
#ifndef ALBW_GAME_SDK_INPUT_LIBRARY_H
#define ALBW_GAME_SDK_INPUT_LIBRARY_H

#include <cstdint>

namespace albw {

// nn::hid's readers, the library's own objects.
class PadReader;
class AccelerometerReader;

class InputLibrary {
public:
    // 0x00101434: nn::hid started (its answer is not used).
    virtual void initialize() = 0;
    // 0x003D5684 over the pad device 0x003D55A8 gives: a pad reader. The original builds it at +0x14 of the CTR device
    // and keeps that address.
    virtual PadReader* makePadReader() = 0;
    // 0x003D37F4: the touch panel's device, which the CTR device's inlined touch panel reader keeps.
    virtual const void* touchPanelDevice() = 0;
    // 0x003D52C4 over the accelerometer device 0x003D48E8 gives: an accelerometer reader, built at +0x64 of the CTR
    // device on the 3DS.
    virtual AccelerometerReader* makeAccelerometerReader() = 0;

protected:
    ~InputLibrary() = default;
};

// The library the game's code calls, set by the platform layer (or a test). With none set, a call stops the program as
// not ported at the library function it stands for.
InputLibrary& inputLibrary();
void setInputLibrary(InputLibrary* library);

}  // namespace albw

#endif
