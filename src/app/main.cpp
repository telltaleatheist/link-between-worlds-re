// The program: runs the game's start-up as far as it is ported (docs/native-objects.md, "The start-up") and prints the
// heap tree it built, then opens an SDL3 window, lets the event queue run once, and quits. With SDL_VIDEO_DRIVER=dummy
// and SDL_AUDIO_DRIVER=dummy it runs without a display or sound device.
#include <SDL3/SDL.h>

#include <cstdio>
#include <string>

#include "../game/app/app_framework.h"
#include "../game/sead/heap.h"
#include "../platform/clock/game_clock.h"
#include "../platform/ctr/ctr_host.h"
#include "../platform/system/float_mode.h"

namespace {

void printHeap(const sead::Heap* heap, int depth) {
    std::printf("%*s%s: 0x%08X, 0x%X bytes\n", depth * 2, "", heap->name, static_cast<unsigned>(heap->start),
                static_cast<unsigned>(heap->size));
    for (const sead::ListNode* n = heap->children.front(); n != heap->children.end(); n = n->next)
        printHeap(static_cast<const sead::TListNode<sead::Heap>*>(n)->data, depth + 1);
}

}  // namespace

int main() {
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO)) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
    std::string why;
    if (!albw::enter_game_float_mode(&why)) {   // this thread runs the game's code: the 3DS's float mode, checked
        std::fprintf(stderr, "%s\n", why.c_str());
        SDL_Quit();
        return 1;
    }
    albw_clock::GameClock clock(albw_clock::ClockConfig(), albw_ctr::startUpTickOrigin(SDL_GetTicksNS()));
    albw_ctr::installHost(&clock);
    albw::StartUp made = albw::runStartUp();
    albw::runFramework(made);
    std::printf("start-up ran through the framework's run to its slot +0x2C (0x00496678, not ported); the framework was %s\n",
                made.framework ? "made" : "not made");
    for (int32_t i = 0; i < sead::HeapMgr::sRootHeaps.count; ++i)
        printHeap(sead::HeapMgr::sRootHeaps.items[i], 1);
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
