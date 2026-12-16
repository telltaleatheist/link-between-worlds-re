// The program: opens an SDL3 window, lets the event queue run once, and quits. With SDL_VIDEO_DRIVER=dummy and
// SDL_AUDIO_DRIVER=dummy it runs without a display or sound device.
#include <SDL3/SDL.h>

#include <cstdio>

int main() {
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO)) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
    SDL_Window* window = SDL_CreateWindow("A Link Between Worlds", 800, 480, 0);
    if (!window) {
        std::fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
    }
    std::printf("window opened (video driver %s)\n", SDL_GetCurrentVideoDriver());
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
