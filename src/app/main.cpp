// The program: opens an SDL3 window, lets the event queue run once and closes it, then runs the game from the player's
// dump (ALBW_DUMP: its code.bin's tables and its files, the sound archive among them): main's start-up, whose heap tree
// it prints, then the framework's run, which never returns: the program ends where the ported code first stops, with
// that stop's line and exit code (docs/native-objects.md, "The start-up"). With SDL_VIDEO_DRIVER=dummy and
// SDL_AUDIO_DRIVER=dummy it runs without a display or sound device.
#include <SDL3/SDL.h>

#include <cstdio>
#include <string>
#include <vector>

#include "../game/app/app_framework.h"
#include "../game/common/game_tables.h"
#include "../game/graphics/gpu_memory.h"
#include "../game/sound/sound_library.h"
#include "../platform/audio/audio_output.h"
#include "../platform/audio/game_sound_library.h"
#include "../platform/audio/mixer/mixer.h"
#include "../platform/fs/code_bin.h"
#include "../platform/fs/rom_host.h"
#include "../platform/fs/romfs.h"
#include "../platform/input/game_input_library.h"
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
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD)) {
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
    std::string why;
    if (!albw::enter_game_float_mode(&why)) {   // this thread runs the game's code: the 3DS's float mode, checked
        std::fprintf(stderr, "%s\n", why.c_str());
        SDL_Quit();
        return 1;
    }
    // The player's dump (ALBW_DUMP): the game's tables from its code.bin, its files from its RomFS.
    const char* dumpEnv = SDL_getenv("ALBW_DUMP");
    const std::string dump = dumpEnv ? dumpEnv : "";
    std::vector<uint8_t> code;
    {
        std::string whyCode;
        if (albw_fs::load_code_bin(dump, "", &code, &whyCode) == albw_fs::CodeBinStatus::Ok)
            albw::loadGameTables(code.data(), code.size());
        else
            std::fprintf(stderr, "code.bin: %s\n", whyCode.c_str());
    }
    albw_fs::RomFs romfs;
    if (!dump.empty() && !romfs.open(dump))
        std::fprintf(stderr, "the dump's files: %s\n", romfs.error().c_str());
    // The game's own file devices read the RomFS through nn::fs, answered over the same dump (rom_host.h).
    albw_fs::RomHost romHost;
    std::string whyRom;
    if (!dump.empty() && romHost.open(dump, &whyRom))
        albw::setRomFileSystem(&romHost);
    // A game path is "rom:/..." on the 3DS: the RomFS's own path after the colon.
    auto readGameFile = [&romfs](const std::string& path, std::vector<uint8_t>* out) {
        const std::string::size_type colon = path.find(':');
        if (!romfs.is_open() || colon == std::string::npos || path.compare(0, colon, "rom") != 0)
            return false;
        auto file = romfs.open_file(path.substr(colon + 1));
        if (!file)
            return false;
        out->resize(size_t(file->size()));
        return file->read_at(0, out->data(), out->size()) == out->size();
    };
    albw_audio::mixer::Mixer mixer;
    albw_audio::AudioOutput output;
    // The sound system's start opens the device; with none, the sound is counted and dropped (audio_output.h).
    albw_audio::GameSoundLibrary sound(readGameFile, &mixer, [&output] {
        if (!output.is_open())
            output.open();
    });
    albw::sound::setSoundLibrary(&sound);
    // The sound tables every sound needs (envelopes, decibel gains, pan curves) come from the same code.bin.
    if (!sound.setSequenceTablesFromCode(code.data(), code.size()))
        std::fprintf(stderr, "sound: the sound tables could not be read from code.bin; no sound will play\n");
    // The game's nn::hid: the gamepads and the keyboard (game_input_library.h).
    albw_input::GameInputLibrary input;
    albw::setInputLibrary(&input);
    input.pumpEvents();   // a state for the game's first read, before the first step
    albw_clock::GameClock clock(albw_clock::ClockConfig(), albw_ctr::startUpTickOrigin(SDL_GetTicksNS()));
    albw_ctr::installHost(&clock);
    // Each logic step is one 3DS refresh: both screens' vblanks counted, as the GPU's interrupts count them
    // (0x006020AC, 0x006020F0); the main loop's door reads them (0x005FF6E4). The sound library's update runs once a step
    // (the game's own call, 0x0048ECF4, is not ported), then the DSP frames the step owes are mixed and sent out.
    // The input's events are pumped here too, once a step: the hook runs on the thread that steps the clock, which must
    // be SDL's main thread (game_input_library.h).
    clock.set_refresh_hook([&sound, &output, &input](uint64_t) {
        input.pumpEvents();
        albw::gpu::countVBlank(0);
        albw::gpu::countVBlank(1);
        sound.update();
        int16_t lr[2 * albw_audio::kFrameSamples];
        for (int i = output.frames_owed_this_step(); i > 0; i--) {
            sound.mixFrame(lr);
            output.submit_frame(lr);
        }
    });
    albw::StartUp made = albw::runStartUp();
    std::printf("main's start-up ran; the framework was %s\n", made.framework ? "made" : "not made");
    for (int32_t i = 0; i < sead::HeapMgr::sRootHeaps.count; ++i)
        printHeap(sead::HeapMgr::sRootHeaps.items[i], 1);
    std::fflush(stdout);
    if (!made.framework) {
        SDL_Quit();
        return 1;
    }
    albw::runFramework(made);   // never returns
}
