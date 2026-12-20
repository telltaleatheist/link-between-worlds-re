// SPDX-License-Identifier: MIT
#include "pad_input.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>

namespace albw_input {

namespace {

// kActionNames' order (input_config.cpp): the buttons first, then the three digital sticks' directions.
const uint32_t kButtonBits[] = {kA, kB, kX, kY, kL, kR, kZL, kZR, kStart, kSelect,
                                kDpadUp, kDpadDown, kDpadLeft, kDpadRight};
constexpr int kButtonActions = 14;
constexpr int kCpadActions = 14;     // cpad_up, cpad_down, cpad_left, cpad_right
constexpr int kRstickActions = 18;   // rstick_up, rstick_down, rstick_left, rstick_right

SDL_GamepadButton button_named(const std::string& n) {
    if (n == "east") return SDL_GAMEPAD_BUTTON_EAST;
    if (n == "south") return SDL_GAMEPAD_BUTTON_SOUTH;
    if (n == "west") return SDL_GAMEPAD_BUTTON_WEST;
    if (n == "north") return SDL_GAMEPAD_BUTTON_NORTH;
    return SDL_GetGamepadButtonFromString(n.c_str());
}

float axis(SDL_Gamepad* pad, SDL_GamepadAxis a) {
    const float v = (float)SDL_GetGamepadAxis(pad, a) / (float)kStickMax;
    return std::max(-1.0f, std::min(1.0f, v));
}

// The length 0 to 1 a stick of length `m` (0 to about 1.41) reads as, past the dead zone and up to the outer limit.
float travel(float m, int deadzone_percent, int outer_percent) {
    const float dz = (float)deadzone_percent / 100.0f, outer = (float)outer_percent / 100.0f;
    if (m <= dz) return 0.0f;
    if (m >= outer || outer <= dz) return 1.0f;
    return (m - dz) / (outer - dz);
}

// A stick's position scaled to `full` along its own direction, after the dead zone and the outer limit.
void scale_stick(float fx, float fy, int deadzone_percent, int outer_percent, int full, int* x, int* y) {
    const float m = std::sqrt(fx * fx + fy * fy);
    const float t = travel(m, deadzone_percent, outer_percent);
    if (t == 0.0f) {
        *x = *y = 0;
        return;
    }
    *x = (int)std::lround(fx / m * t * (float)full);
    *y = (int)std::lround(fy / m * t * (float)full);
}

// Four digital directions (up, down, left, right) as a stick of length `full`: a diagonal keeps that length.
bool digital_stick(const bool dir[4], int full, int* x, int* y) {
    const int dx = (dir[3] ? 1 : 0) - (dir[2] ? 1 : 0), dy = (dir[0] ? 1 : 0) - (dir[1] ? 1 : 0);
    if (!dx && !dy) {
        *x = *y = 0;
        return false;
    }
    const double len = (dx && dy) ? (double)full / std::sqrt(2.0) : (double)full;
    *x = (int)std::lround(dx * len);
    *y = (int)std::lround(dy * len);
    return true;
}

}  // namespace

uint32_t cpad_direction_bits(int x, int y) {
    const long long xx = (long long)x * x, yy = (long long)y * y;
    if (xx + yy <= (long long)kCpadDirectionRadius * kCpadDirectionRadius) return 0;
    uint32_t bits = 0;
    if (x != 0 && yy < 3 * xx) bits |= x > 0 ? kCpadRight : kCpadLeft;    // |y / x| below tan 60
    if (x == 0 || 3 * yy > xx) bits |= y > 0 ? kCpadUp : kCpadDown;       // |y / x| above tan 30
    return bits;
}

void stick_to_cpad(float fx, float fy, int deadzone_percent, int outer_percent, int* x, int* y) {
    scale_stick(fx, fy, deadzone_percent, outer_percent, kCpadMax, x, y);
}

PadInput::PadInput() : PadInput(default_config()) {}

PadInput::PadInput(const InputConfig& config) { set_config(config); }

PadInput::~PadInput() {
    for (const Pad& p : pads_) SDL_CloseGamepad(p.gamepad);
}

void PadInput::set_config(const InputConfig& config) {
    config_ = config;
    actions_.assign(kActionCount, Binding());
    for (int i = 0; i < kActionCount; i++) {
        Binding& b = actions_[i];
        auto k = config.keyboard.find(kActionNames[i]);
        if (k != config.keyboard.end())
            for (const std::string& n : k->second) {
                const SDL_Scancode s = SDL_GetScancodeFromName(n.c_str());
                if (s != SDL_SCANCODE_UNKNOWN) b.keys.push_back(s);
            }
        auto g = config.gamepad.find(kActionNames[i]);
        if (g != config.gamepad.end())
            for (const std::string& n : g->second) {
                if (n == "lefttrigger") b.triggers.push_back(0);
                else if (n == "righttrigger") b.triggers.push_back(1);
                else if (button_named(n) != SDL_GAMEPAD_BUTTON_INVALID) b.buttons.push_back(button_named(n));
            }
    }
}

void PadInput::open(SDL_JoystickID id) {
    for (const Pad& p : pads_)
        if (p.id == id) return;
    if (SDL_Gamepad* g = SDL_OpenGamepad(id)) pads_.push_back({id, g});
}

void PadInput::close(SDL_JoystickID id) {
    for (size_t i = 0; i < pads_.size(); i++)
        if (pads_[i].id == id) {
            SDL_CloseGamepad(pads_[i].gamepad);
            pads_.erase(pads_.begin() + (long)i);
            return;
        }
}

void PadInput::scan_connected() {
    int n = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&n);
    for (int i = 0; ids && i < n; i++) open(ids[i]);
    SDL_free(ids);
}

void PadInput::handle_event(const SDL_Event& e) {
    if (e.type == SDL_EVENT_GAMEPAD_ADDED) open(e.gdevice.which);
    else if (e.type == SDL_EVENT_GAMEPAD_REMOVED) close(e.gdevice.which);
}

bool PadInput::held(const Binding& b, const bool* keys, int count, SDL_Gamepad* pad) const {
    for (SDL_Scancode s : b.keys)
        if ((int)s < count && keys[s]) return true;
    if (!pad) return false;
    for (SDL_GamepadButton btn : b.buttons)
        if (SDL_GetGamepadButton(pad, btn)) return true;
    for (int t : b.triggers) {
        const int v = SDL_GetGamepadAxis(pad, t ? SDL_GAMEPAD_AXIS_RIGHT_TRIGGER : SDL_GAMEPAD_AXIS_LEFT_TRIGGER);
        if ((long)v * 100 >= (long)config_.trigger_threshold * kStickMax) return true;
    }
    return false;
}

PadState PadInput::update(const bool* keys, int count) {
    SDL_Gamepad* pad = pads_.empty() ? nullptr : pads_.front().gamepad;
    PadState s;
    for (int i = 0; i < kButtonActions; i++)
        if (held(actions_[i], keys, count, pad)) s.held |= kButtonBits[i];

    bool cpad_dir[4], rstick_dir[4];
    for (int i = 0; i < 4; i++) {
        cpad_dir[i] = held(actions_[kCpadActions + i], keys, count, pad);
        rstick_dir[i] = held(actions_[kRstickActions + i], keys, count, pad);
    }
    int lx = 0, ly = 0, rx = 0, ry = 0, cx = 0, cy = 0;
    if (pad) {
        scale_stick(axis(pad, SDL_GAMEPAD_AXIS_LEFTX), -axis(pad, SDL_GAMEPAD_AXIS_LEFTY), config_.deadzone,
                    config_.outer, kStickMax, &lx, &ly);
        scale_stick(axis(pad, SDL_GAMEPAD_AXIS_RIGHTX), -axis(pad, SDL_GAMEPAD_AXIS_RIGHTY), config_.deadzone,
                    config_.outer, kStickMax, &rx, &ry);
        if (config_.circle_pad == "left" || config_.circle_pad == "right") {
            const bool left = config_.circle_pad == "left";
            stick_to_cpad(axis(pad, left ? SDL_GAMEPAD_AXIS_LEFTX : SDL_GAMEPAD_AXIS_RIGHTX),
                          -axis(pad, left ? SDL_GAMEPAD_AXIS_LEFTY : SDL_GAMEPAD_AXIS_RIGHTY), config_.deadzone,
                          config_.outer, &cx, &cy);
        }
    }
    // A bound key or button pushes its stick fully, over whatever the analog stick says.
    int dx, dy;
    if (digital_stick(cpad_dir, kStickMax, &dx, &dy)) {
        lx = dx;
        ly = dy;
        digital_stick(cpad_dir, kCpadMax, &cx, &cy);
    }
    if (digital_stick(rstick_dir, kStickMax, &dx, &dy)) {
        rx = dx;
        ry = dy;
    }
    s.lstick_x = (int16_t)lx;
    s.lstick_y = (int16_t)ly;
    s.rstick_x = (int16_t)rx;
    s.rstick_y = (int16_t)ry;
    s.cpad_x = (int16_t)cx;
    s.cpad_y = (int16_t)cy;
    s.held |= cpad_direction_bits(cx, cy);

    s.pressed = s.held & ~last_held_;
    s.released = last_held_ & ~s.held;
    last_held_ = s.held;
    return s;
}

}  // namespace albw_input
