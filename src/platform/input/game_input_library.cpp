// The game's nn::hid on the PC (game_input_library.h).
#include "game_input_library.h"

#include <SDL3/SDL.h>

namespace albw_input {

GameInputLibrary::GameInputLibrary(const InputConfig& config) : pad_(config) {}

void GameInputLibrary::initialize() {
    pad_.scan_connected();
}

albw::AccelerometerReader* GameInputLibrary::makeAccelerometerReader() {
    return &accelerometer_;
}

void GameInputLibrary::pumpEvents() {
    SDL_PumpEvents();
    SDL_Event events[8];
    int n;
    while ((n = SDL_PeepEvents(events, 8, SDL_GETEVENT, SDL_EVENT_GAMEPAD_ADDED, SDL_EVENT_GAMEPAD_REMOVED)) > 0) {
        for (int i = 0; i < n; ++i)
            pad_.handle_event(events[i]);
    }
    // The rest is read by no one, and SDL takes no more events once 65,535 wait. A quit stays for the program's loop, and so does a gamepad
    // that came since the loop above.
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_QUIT - 1);
    SDL_FlushEvents(SDL_EVENT_QUIT + 1, SDL_EVENT_GAMEPAD_ADDED - 1);
    SDL_FlushEvents(SDL_EVENT_GAMEPAD_REMOVED + 1, SDL_EVENT_LAST);
    int keyCount = 0;
    const bool* keys = SDL_GetKeyboardState(&keyCount);
    const PadState s = pad_.update(keys, keyCount);
    std::lock_guard<std::mutex> held(lock_);
    state_ = s;
}

int32_t GameInputLibrary::readPadEntries(const void*, albw::PadStatus* out, int32_t count) {
    if (count <= 0)
        return 0;
    PadState s;
    {
        std::lock_guard<std::mutex> held(lock_);
        s = state_;
    }
    out->hold = s.held;
    out->trigger = s.pressed;
    out->release = s.released;
    out->stickX = s.cpad_x;
    out->stickY = s.cpad_y;
    return 1;
}

bool GameInputLibrary::readTouchPanel(albw::TouchPanelReader*, albw::TouchPanelStatus* out) {
    *out = {0, 0, 0};
    return true;
}

bool GameInputLibrary::readAccelerometer(albw::AccelerometerReader*, albw::AccelerometerStatus*) {
    return false;
}

void GameInputLibrary::convertAccelerometer(albw::AccelerometerReader*, float* out, int32_t count,
                                            const albw::AccelerometerStatus*) {
    for (int32_t i = 0; i < 3 * count; ++i)
        out[i] = 0.0f;
}

bool GameInputLibrary::readDebugPad(void*, void*) {
    return false;
}

}  // namespace albw_input
