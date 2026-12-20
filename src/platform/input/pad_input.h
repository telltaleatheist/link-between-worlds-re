// SPDX-License-Identifier: MIT
// The 3DS pad state made from SDL3 gamepads and the keyboard (docs/input.md). The first connected gamepad plays; the
// keyboard always does. Bindings come from InputConfig (input_config.h).
#pragma once
#include <SDL3/SDL.h>

#include <cstdint>
#include <vector>

#include "hid_pad.h"
#include "input_config.h"

namespace albw_input {

// A stick's position (each axis -1 to 1, y up) as the Circle Pad: a round dead zone of `deadzone_percent` of full
// deflection reads as centered, `outer_percent` and beyond as full, and the travel between is spread over 0 to
// kCpadMax along the stick's own direction.
void stick_to_cpad(float fx, float fy, int deadzone_percent, int outer_percent, int* x, int* y);

class PadInput {
public:
    PadInput();
    explicit PadInput(const InputConfig& config);
    ~PadInput();
    PadInput(const PadInput&) = delete;
    PadInput& operator=(const PadInput&) = delete;

    void set_config(const InputConfig& config);
    // Opens every gamepad already connected (gamepads plugged in later arrive through handle_event).
    void scan_connected();
    // Gamepads added and removed.
    void handle_event(const SDL_Event& e);
    int gamepad_count() const { return (int)pads_.size(); }
    // The gamepad that plays: the earliest connected of those still there (0: none).
    SDL_JoystickID active_gamepad() const { return pads_.empty() ? 0 : pads_.front().id; }
    // One step's state from the keyboard (`keys` indexed by scancode, `count` of them) and the active gamepad.
    PadState update(const bool* keys, int count);

private:
    struct Pad { SDL_JoystickID id; SDL_Gamepad* gamepad; };
    void open(SDL_JoystickID id);
    void close(SDL_JoystickID id);
    // An action's bindings, resolved once per config: scancodes, gamepad buttons, triggers (0 left, 1 right).
    struct Binding { std::vector<SDL_Scancode> keys; std::vector<SDL_GamepadButton> buttons; std::vector<int> triggers; };
    bool held(const Binding& b, const bool* keys, int count, SDL_Gamepad* pad) const;

    InputConfig config_;
    std::vector<Binding> actions_;   // by kActionNames' order
    std::vector<Pad> pads_;          // in the order they connected
    uint32_t last_held_ = 0;
};

}  // namespace albw_input
