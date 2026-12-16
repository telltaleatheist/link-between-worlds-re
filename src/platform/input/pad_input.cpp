#include "pad_input.h"

#include <algorithm>
#include <cmath>

namespace albw_input {
namespace {

struct Action { const char* name; uint32_t bit; };
// The buttons the names drive. cpad_* are handled apart: they set the Circle Pad's values, and its direction bits
// follow from the values.
const Action kButtons[] = {
    {"a", kA}, {"b", kB}, {"x", kX}, {"y", kY}, {"l", kL}, {"r", kR}, {"zl", kZL}, {"zr", kZR},
    {"start", kStart}, {"select", kSelect},
    {"up", kDpadUp}, {"down", kDpadDown}, {"left", kDpadLeft}, {"right", kDpadRight},
};

bool gamepad_name_held(SDL_Gamepad* gp, const std::string& n, int trigger_percent) {
    SDL_GamepadButton b = SDL_GAMEPAD_BUTTON_INVALID;
    if (n == "east") b = SDL_GAMEPAD_BUTTON_EAST;
    else if (n == "south") b = SDL_GAMEPAD_BUTTON_SOUTH;
    else if (n == "west") b = SDL_GAMEPAD_BUTTON_WEST;
    else if (n == "north") b = SDL_GAMEPAD_BUTTON_NORTH;
    else if (n == "lefttrigger" || n == "righttrigger") {
        int v = SDL_GetGamepadAxis(gp, n == "lefttrigger" ? SDL_GAMEPAD_AXIS_LEFT_TRIGGER : SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);
        return v >= trigger_percent * 32767 / 100;
    } else b = SDL_GetGamepadButtonFromString(n.c_str());
    return b != SDL_GAMEPAD_BUTTON_INVALID && SDL_GetGamepadButton(gp, b);
}

bool any_gamepad_held(SDL_Gamepad* gp, const std::vector<std::string>& names, int trigger_percent) {
    for (const std::string& n : names)
        if (gamepad_name_held(gp, n, trigger_percent)) return true;
    return false;
}

bool any_key_held(const bool* keys, int num, const std::vector<std::string>& names) {
    for (const std::string& n : names) {
        SDL_Scancode sc = SDL_GetScancodeFromName(n.c_str());
        if (sc != SDL_SCANCODE_UNKNOWN && sc < num && keys[sc]) return true;
    }
    return false;
}

const std::vector<std::string>& names_of(const std::map<std::string, std::vector<std::string>>& m, const char* k) {
    static const std::vector<std::string> none;
    auto it = m.find(k);
    return it == m.end() ? none : it->second;
}

}  // namespace

// Adapted from albw-native's in_read_stick (native/platform/input.c, GPL-2.0-or-later): a circular dead zone and
// outer limit on the stick's length, the direction kept, the result scaled to the Circle Pad's +-156.
void stick_to_cpad(float x, float y, int deadzone_percent, int outer_percent, int* out_x, int* out_y) {
    stick_scaled(x, y, deadzone_percent, outer_percent, kCpadMax, out_x, out_y);
}

void stick_scaled(float x, float y, int deadzone_percent, int outer_percent, int range, int* out_x, int* out_y) {
    *out_x = *out_y = 0;
    x = std::max(-1.0f, std::min(1.0f, x));
    y = std::max(-1.0f, std::min(1.0f, y));
    float m = std::sqrt(x * x + y * y), d = deadzone_percent / 100.0f, o = outer_percent / 100.0f;
    if (m <= d || m <= 0) return;
    if (o <= d) o = d + 0.01f;
    float s = std::min(1.0f, (m - d) / (o - d));
    s *= range / m;
    *out_x = (int)std::lround(x * s);
    *out_y = (int)std::lround(y * s);
}

PadInput::PadInput(const InputConfig& config) : config_(config) {}

PadInput::~PadInput() {
    for (Pad& p : pads_) SDL_CloseGamepad(p.gp);
}

void PadInput::set_config(const InputConfig& config) { config_ = config; }

void PadInput::open(SDL_JoystickID id) {
    for (const Pad& p : pads_) if (p.id == id) return;
    if (SDL_Gamepad* gp = SDL_OpenGamepad(id)) pads_.push_back({id, gp});
}

void PadInput::close(SDL_JoystickID id) {
    for (size_t i = 0; i < pads_.size(); i++) {
        if (pads_[i].id != id) continue;
        SDL_CloseGamepad(pads_[i].gp);
        pads_.erase(pads_.begin() + i);
        return;
    }
}

void PadInput::scan_connected() {
    int n = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&n);
    if (!ids) return;
    for (int i = 0; i < n; i++) open(ids[i]);
    SDL_free(ids);
}

void PadInput::handle_event(const SDL_Event& e) {
    if (e.type == SDL_EVENT_GAMEPAD_ADDED) open(e.gdevice.which);
    else if (e.type == SDL_EVENT_GAMEPAD_REMOVED) close(e.gdevice.which);
}

PadState PadInput::update(const bool* keys, int num_keys) {
    if (!keys) keys = SDL_GetKeyboardState(&num_keys);
    SDL_Gamepad* gp = pads_.empty() ? nullptr : pads_.front().gp;

    uint32_t held = 0;
    for (const Action& a : kButtons) {
        if (any_key_held(keys, num_keys, names_of(config_.keyboard, a.name)) ||
            (gp && any_gamepad_held(gp, names_of(config_.gamepad, a.name), config_.trigger_threshold)))
            held |= a.bit;
    }

    // Circle Pad: the stick, else the digital directions (keys or buttons) at full deflection. A key or button
    // overrides the stick on its axis. A diagonal from two keys is scaled to the same full length as one direction.
    int cx = 0, cy = 0;
    if (gp && config_.circle_pad != "none") {
        bool left = config_.circle_pad == "left";
        float sx = SDL_GetGamepadAxis(gp, left ? SDL_GAMEPAD_AXIS_LEFTX : SDL_GAMEPAD_AXIS_RIGHTX) / 32767.0f;
        float sy = -SDL_GetGamepadAxis(gp, left ? SDL_GAMEPAD_AXIS_LEFTY : SDL_GAMEPAD_AXIS_RIGHTY) / 32767.0f;
        stick_to_cpad(sx, sy, config_.deadzone, config_.outer, &cx, &cy);
    }
    auto digital = [&](const char* name) {
        return any_key_held(keys, num_keys, names_of(config_.keyboard, name)) ||
               (gp && any_gamepad_held(gp, names_of(config_.gamepad, name), config_.trigger_threshold));
    };
    int dx = (int)digital("cpad_right") - (int)digital("cpad_left");
    int dy = (int)digital("cpad_up") - (int)digital("cpad_down");
    if (dx || dy) {
        float len = (dx && dy) ? 0.70710678f : 1.0f;
        if (dx) cx = (int)std::lround(dx * kCpadMax * len);
        if (dy) cy = (int)std::lround(dy * kCpadMax * len);
    }

    // Both sticks as the menu reads them: the pad's sticks whatever the Circle Pad is, a key bound to cpad_* (left) or rstick_* (right) overriding its axis.
    auto sticks = [&](SDL_GamepadAxis ax, SDL_GamepadAxis ay, const char* up, const char* down, const char* left, const char* right, int* ox, int* oy) {
        *ox = *oy = 0;
        if (gp) stick_scaled(SDL_GetGamepadAxis(gp, ax) / 32767.0f, -SDL_GetGamepadAxis(gp, ay) / 32767.0f, config_.deadzone, config_.outer, kStickMax, ox, oy);
        const int kx = (int)digital(right) - (int)digital(left), ky = (int)digital(up) - (int)digital(down);
        if (kx || ky) {
            const float len = (kx && ky) ? 0.70710678f : 1.0f;
            if (kx) *ox = (int)std::lround(kx * kStickMax * len);
            if (ky) *oy = (int)std::lround(ky * kStickMax * len);
        }
    };
    int lx = 0, ly = 0, rx = 0, ry = 0;
    sticks(SDL_GAMEPAD_AXIS_LEFTX, SDL_GAMEPAD_AXIS_LEFTY, "cpad_up", "cpad_down", "cpad_left", "cpad_right", &lx, &ly);
    sticks(SDL_GAMEPAD_AXIS_RIGHTX, SDL_GAMEPAD_AXIS_RIGHTY, "rstick_up", "rstick_down", "rstick_left", "rstick_right", &rx, &ry);

    if (cx > kCpadDigitalThreshold) held |= kCpadRight;
    if (cx < -kCpadDigitalThreshold) held |= kCpadLeft;
    if (cy > kCpadDigitalThreshold) held |= kCpadUp;
    if (cy < -kCpadDigitalThreshold) held |= kCpadDown;
    held &= ~kClearedBit;

    PadState s;
    s.held = held;
    s.pressed = held & ~last_.held;
    s.released = last_.held & ~held;
    s.cpad_x = (int16_t)cx;
    s.cpad_y = (int16_t)cy;
    s.lstick_x = (int16_t)lx;
    s.lstick_y = (int16_t)ly;
    s.rstick_x = (int16_t)rx;
    s.rstick_y = (int16_t)ry;
    last_ = s;
    return s;
}

}  // namespace albw_input
