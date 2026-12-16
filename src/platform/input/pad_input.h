// Turns SDL3 gamepads and the keyboard into the 3DS pad state. Self-contained: the game's HID boundary functions
// (docs/platform-replacements.md, the hid rows) will call update() once per refresh step.
//
// Usage: SDL_Init(SDL_INIT_GAMEPAD) first; call scan_connected() once, forward every SDL_EVENT_GAMEPAD_ADDED and
// SDL_EVENT_GAMEPAD_REMOVED to handle_event(), call update() once per step. The first connected gamepad plays;
// when it is unplugged the next one takes over. The keyboard always works.
#pragma once
#include <SDL3/SDL.h>

#include <vector>

#include "hid_pad.h"
#include "input_config.h"

namespace albw_input {

class PadInput {
public:
    explicit PadInput(const InputConfig& config = default_config());
    ~PadInput();
    PadInput(const PadInput&) = delete;
    PadInput& operator=(const PadInput&) = delete;

    void set_config(const InputConfig& config);

    void scan_connected();                  // opens the gamepads already plugged in
    void handle_event(const SDL_Event& e);  // hot-plug

    // `keys` and `num_keys` give the keyboard state (indexed by SDL_Scancode); null reads SDL's own.
    PadState update(const bool* keys = nullptr, int num_keys = 0);

    int gamepad_count() const { return (int)pads_.size(); }
    SDL_JoystickID active_gamepad() const { return pads_.empty() ? 0 : pads_.front().id; }

private:
    struct Pad { SDL_JoystickID id; SDL_Gamepad* gp; };
    struct Resolved;                        // the config with names turned into SDL ids
    void open(SDL_JoystickID id);
    void close(SDL_JoystickID id);

    InputConfig config_;
    std::vector<Pad> pads_;                 // in connection order
    PadState last_;
};

// The raw Circle Pad value for a stick position x, y in -1..1 (y up): inner dead zone, outer saturation, direction
// kept, scaled to -156..156. Exposed for the tests.
void stick_to_cpad(float x, float y, int deadzone_percent, int outer_percent, int* out_x, int* out_y);

// The same remap with the result scaled to -range..range (the menu's sticks use kStickMax).
void stick_scaled(float x, float y, int deadzone_percent, int outer_percent, int range, int* out_x, int* out_y);

}  // namespace albw_input
