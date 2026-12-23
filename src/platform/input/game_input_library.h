// The game's nn::hid on the PC (game/sdk/input_library.h), answered from SDL3's gamepads and the keyboard through
// PadInput (docs/input.md, "The pad read"): the HID layer's pad entry is PadInput's state for the step, which the
// game's own pad read then clamps and turns into a stick, as on the 3DS.
#ifndef ALBW_PLATFORM_INPUT_GAME_INPUT_LIBRARY_H
#define ALBW_PLATFORM_INPUT_GAME_INPUT_LIBRARY_H

#include <mutex>

#include "game/sdk/input_library.h"
#include "pad_input.h"

namespace albw_input {

class GameInputLibrary final : public albw::InputLibrary {
public:
    // SDL's gamepad layer must be started (SDL_INIT_GAMEPAD) before the game starts nn::hid.
    explicit GameInputLibrary(const InputConfig& config = default_config());

    // On SDL's main thread, once per step (the platform's loop): SDL's events pumped, gamepads plugged in or out taken
    // in, and the step's pad state kept for readPadEntries. Every other event but SDL_EVENT_QUIT is thrown away, so the
    // queue never fills. SDL wants its events pumped on the thread that started
    // video; the game's pad read may run on any of its threads, so it only takes what this kept.
    void pumpEvents();

    void initialize() override;
    const void* padDevice() override { return &pad_; }
    const void* touchPanelDevice() override { return &touchDevice_; }
    albw::AccelerometerReader* makeAccelerometerReader() override;
    // One entry: the buttons held and the Circle Pad (-154 to 154, y up) of the last pumpEvents, as the HID layer's
    // newest.
    int32_t readPadEntries(const void* device, albw::PadStatus* out, int32_t count) override;
    // Nothing on the PC stops the pad read or clears its status.
    albw::PadSystemState padSystemState() override { return {}; }
    // The touch screen is never touched: its contents are our menus (docs/input.md).
    bool readTouchPanel(albw::TouchPanelReader* reader, albw::TouchPanelStatus* out) override;
    // No accelerometer: its read gives nothing.
    bool readAccelerometer(albw::AccelerometerReader* reader, albw::AccelerometerStatus* out) override;
    void convertAccelerometer(albw::AccelerometerReader* reader, float* out, int32_t count,
                              const albw::AccelerometerStatus* in) override;
    bool readDebugPad(void* reader, void* out) override;

private:
    PadInput pad_;
    std::mutex lock_;          // the kept state, between SDL's thread and the game's
    PadState state_;
    int touchDevice_ = 0;
    albw::AccelerometerReader accelerometer_;
};

}  // namespace albw_input

#endif
