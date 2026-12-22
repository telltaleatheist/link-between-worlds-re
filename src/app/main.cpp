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
#include "../game/sdk/kernel.h"
#include "../game/sound/sound_library.h"
#include "../platform/audio/audio_output.h"
#include "../platform/audio/game_sound_library.h"
#include "../platform/audio/mixer/mixer.h"
#include "../platform/fs/code_bin.h"
#include "../platform/fs/folders.h"
#include "../platform/fs/rom_host.h"
#include "../platform/fs/romfs.h"
#include "../platform/input/game_input_library.h"
#include "../platform/settings/settings.h"
#include "../platform/system/console_settings.h"
#include "../game/sead/heap.h"
#include "../platform/clock/game_clock.h"
#include "../platform/clock/step_wait.h"
#include "../platform/ctr/ctr_host.h"
#include "../platform/ctr/gpu_driver.h"
#include "../platform/system/float_mode.h"

namespace {

void printHeap(const sead::Heap* heap, int depth) {
    std::printf("%*s%s: 0x%08X, 0x%X bytes\n", depth * 2, "", heap->name, static_cast<unsigned>(heap->start),
                static_cast<unsigned>(heap->size));
    for (const sead::ListNode* n = heap->children.front(); n != heap->children.end(); n = n->next)
        printHeap(static_cast<const sead::TListNode<sead::Heap>*>(n)->data, depth + 1);
}

}  // namespace

int main(int argc, char** argv) {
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
    // The game's nn::cfg: the console's settings from the [console] table of the player's settings file (read, never
    // written), the defaults a US console gives where the file has none (console_settings.h). The file is in the
    // folder --write-dir or ALBW_WRITE_DIR names, else the player's own folder (folders.h).
    albw_system::ConsoleSettingsConfig consoleConfig;
    {
        albw_fs::Folders folders;
        std::string whyFolders;
        std::vector<std::string> problems;
        if (albw_fs::resolve_folders(albw_fs::write_dir_from_args(argc, argv), &folders, &whyFolders, false)) {
            albw_input::TomlDoc doc;
            if (!albw_settings::load_settings_file(folders.settings_file, &doc, &problems))
                problems.push_back("the settings file could not be read; the console's defaults are used");
            consoleConfig = albw_system::console_config_from_doc(doc, &problems);
        } else {
            problems.push_back(whyFolders + "; the console's defaults are used");
        }
        for (const std::string& p : problems)
            std::fprintf(stderr, "settings: %s\n", p.c_str());
    }
    albw_system::ConsoleSettings console(consoleConfig);
    albw::setSystemSettings(&console);
    // The game's nn::hid: the gamepads and the keyboard (game_input_library.h).
    albw_input::GameInputLibrary input;
    albw::setInputLibrary(&input);
    input.pumpEvents();   // a state for the game's first read, before the first step
    albw_clock::GameClock clock(albw_clock::ClockConfig(), albw_ctr::startUpTickOrigin(SDL_GetTicksNS()));
    albw_ctr::installHost(&clock);
    // Each logic step is one 3DS refresh: both screens' vblanks counted, as the GPU's interrupts count them
    // (0x006020AC, 0x006020F0); the main loop's door reads them (0x005FF6E4). The sound library's update runs once a step
    // (the start-up stops before the game's own call, 0x0048ECF4), then the DSP frames the step owes are mixed and sent out.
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
    // The frame's wait for the screens takes the clock's next step (step_wait.h), on this thread, SDL's main one.
    albw_clock::StepWait steps(&clock, {[] { return SDL_GetTicksNS(); }, [](uint64_t ns) { SDL_DelayNS(ns); },
                                        [](int64_t ns) { albw::sdk::kernel::sleepThread(ns); }});
    albw_ctr::ClockedGpuDriver gpuDriver(&steps);
    albw::gpu::State::instance().driver = &gpuDriver;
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
