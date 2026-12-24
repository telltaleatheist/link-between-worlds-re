// The program: opens a window with our renderer (docs/renderer.md), then runs the game from the player's
// dump (the copy the setup left, setup.h; its code.bin's tables and its files, the sound archive among them): main's start-up, whose heap tree
// it prints, then the framework's run, which never returns: the program ends where the ported code first stops, with
// that stop's line and exit code (docs/native-objects.md, "The start-up"), or when the player quits. What the player
// makes is kept in the folder --write-dir or ALBW_WRITE_DIR names, else the player's own (folders.h, player_files.h);
// when it can't be kept there the program says so and doesn't start. With SDL_VIDEO_DRIVER=dummy and
// SDL_AUDIO_DRIVER=dummy it runs without a display, graphics card or sound device; --hidden-window makes the window and
// its pictures without showing it. --picture <file.png> saves the top screen's last picture when the program ends. start_options.h has
// the other options, a launcher's questions among them.
#include <SDL3/SDL.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "../game/app/app_framework.h"
#include "../game/common/not_ported.h"
#include "../game/common/game_tables.h"
#include "../game/graphics/gpu_memory.h"
#include "../game/sdk/kernel.h"
#include "../game/sound/sound_library.h"
#include "../platform/audio/audio_output.h"
#include "../platform/audio/game_sound_library.h"
#include "../platform/audio/mixer/mixer.h"
#include "../platform/fs/code_bin.h"
#include "../platform/fs/data_files.h"
#include "../platform/fs/folders.h"
#include "../platform/fs/rom_host.h"
#include "../platform/fs/romfs.h"
#include "../platform/gfx/renderer/frame_drawer.h"
#include "../platform/gfx/renderer/renderer.h"
#include "../platform/gfx/renderer/screen_buffers.h"
#include "../platform/gfx/renderer/video_config.h"
#include "../platform/input/game_input_library.h"
#include "../platform/settings/settings.h"
#include "../platform/system/console_settings.h"
#include "../game/sead/heap.h"
#include "../platform/clock/game_clock.h"
#include "../platform/clock/step_wait.h"
#include "../platform/ctr/ctr_host.h"
#include "../platform/ctr/gpu_driver.h"
#include "../platform/system/float_mode.h"
#include "../platform/system/play_coins.h"
#include "../platform/text/string_table.h"
#include "player_files.h"
#include "setup.h"
#include "start_options.h"

namespace {

const albw_clock::GameClock* sClock = nullptr;
// What draws, for as long as there is a renderer, and where its last picture is saved.
struct Drawing {
    albw_gfx::Renderer* renderer;
    albw_gfx::ScreenBuffers screens{renderer};
    albw_gfx::record::Recorder told;
    albw_gfx::FrameDrawer drawer{renderer, &screens, &told};
    albw_ctr::ClockedGpuDriver::Drawing parts{&told, &drawer, &screens};
    std::string picture;
};
constexpr int kBadOption = 2;
const Drawing* sDrawing = nullptr;

// What was drawn, and what wasn't and why (frame_drawer.h).
void sayDrawn() {
    if (!sDrawing)
        return;
    const auto n = [](uint64_t v) { return static_cast<unsigned long long>(v); };
    const albw_gfx::FrameDrawer::Report& r = sDrawing->drawer.report();
    std::printf("%llu pictures shown; %llu frames drawn: %llu draws, %llu fills, %llu copies; %llu left out\n", n(sDrawing->screens.pictures()),
                n(r.frames), n(r.draws), n(r.fills), n(r.copies), n(r.left_out));
    for (const auto& [why, times] : r.why)
        std::printf("  %llu times: %s\n", n(times), why.c_str());
    const int top = sDrawing->screens.shown(albw_gfx::ScreenBuffers::Top);
    if (sDrawing->picture.empty() || top < 0)
        return;
    albw_gfx::Image image;
    std::string problem;
    const albw_gfx::Renderer::Screen seen = sDrawing->renderer->make_screen(albw_gfx::ScreenBuffers::kTopHeight, albw_gfx::ScreenBuffers::kWidth);
    if (seen < 0 || !sDrawing->renderer->show_in(top, seen, true) || !sDrawing->renderer->read(seen, &image))
        problem = sDrawing->renderer->problem();
    else
        image.save_png(sDrawing->picture, &problem);
    if (!problem.empty())
        std::fprintf(stderr, "%s\n", problem.c_str());
}

// At a stop: how far the program got. A frame takes one step (docs/clock.md).
void printSteps(uint32_t, bool) {
    std::printf("stopped after %llu steps\n", static_cast<unsigned long long>(sClock ? sClock->steps_run() : 0));
    sayDrawn();
}

void sayProblem(const albw_text::StringTable& strings, const albw_app::FolderProblem& p) {
    std::fprintf(stderr, "%s\n(%s)\n", strings.format(p.key, {{"folder", p.folder}}).c_str(), p.detail.c_str());
}

void printHeap(const sead::Heap* heap, int depth) {
    std::printf("%*s%s: 0x%08X, 0x%X bytes\n", depth * 2, "", heap->name, static_cast<unsigned>(heap->start),
                static_cast<unsigned>(heap->size));
    for (const sead::ListNode* n = heap->children.front(); n != heap->children.end(); n = n->next)
        printHeap(static_cast<const sead::TListNode<sead::Heap>*>(n)->data, depth + 1);
}

}  // namespace

int main(int argc, char** argv) {
    // The player's folders first: with nowhere to keep the player's progress, nothing starts.
    albw_text::StringTable strings;
    std::string stringsPath;
    if (albw_fs::find_program_data_file("strings.csv", &stringsPath))
        strings.load_file(stringsPath, nullptr);
    const albw_app::StartOptions options = albw_app::parse_start(std::vector<std::string>(argv + (argc > 0), argv + argc));
    if (!options.unknown.empty()) {
        std::fprintf(stderr, "%s\n", strings.format("startup.unknown_option", {{"option", options.unknown}}).c_str());
        return kBadOption;
    }
    if (options.what == albw_app::StartOptions::Help || options.what == albw_app::StartOptions::Version) {
        std::printf("%s\n", options.what == albw_app::StartOptions::Help ? strings.get("startup.help").c_str() : ALBW_VERSION);
        return 0;
    }
    if (options.hidden)
        SDL_SetHint(SDL_HINT_MAC_BACKGROUND_APP, "1");
    if (options.nosound)
        SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
    albw_fs::Folders folders;
    albw_app::FolderProblem problem;
    if (!albw_app::choose_folders(argc, argv, SDL_getenv(albw_fs::kWriteDirEnvName), &folders, &problem)) {
        sayProblem(strings, problem);
        return 1;
    }
    // ALBW_DUMP: a developer's dump, used as it is in place of the copy set up.
    const char* dumpEnv = SDL_getenv("ALBW_DUMP");
    std::string dump = dumpEnv ? dumpEnv : "";
    albw_app::Setup setup(strings, folders.root, options.hidden);
    if (options.what == albw_app::StartOptions::Status) {
        std::printf("%s\n", rekit::status_json(albw_app::status_of(folders.root, dump, ALBW_VERSION)).c_str());
        return 0;
    }
    if (options.what == albw_app::StartOptions::ServeSetup)
        return setup.serve(options.serve);
    // Its settings (read, never written): the console's, the Play Coins' and the picture's tables, the defaults where it has none.
    albw_system::ConsoleSettingsConfig consoleConfig;
    albw_system::PlayCoinsConfig coinsConfig;
    albw_gfx::VideoConfig videoConfig;
    {
        std::vector<std::string> problems, more;
        albw_input::TomlDoc doc;
        if (!albw_settings::load_settings_file(folders.settings_file, &doc, &problems))
            problems.push_back("the settings file could not be read; the defaults are used");
        consoleConfig = albw_system::console_config_from_doc(doc, &more);
        problems.insert(problems.end(), more.begin(), more.end());
        coinsConfig = albw_system::play_coins_config_from_doc(doc, &more);
        problems.insert(problems.end(), more.begin(), more.end());
        more.clear();
        videoConfig = albw_gfx::video_config_from_doc(doc, &more);
        problems.insert(problems.end(), more.begin(), more.end());
        for (const std::string& p : problems)
            std::fprintf(stderr, "settings: %s\n", p.c_str());
    }
    albw_app::PlayerFiles files;
    if (!files.open(folders, coinsConfig, &problem)) {
        sayProblem(strings, problem);
        return 1;
    }
    // The player's copy of the game, asked for when there is none; its code, checked, has the game's tables.
    if (options.what != albw_app::StartOptions::Play) {
        const int end = setup.show(options.what == albw_app::StartOptions::SetupPlay);
        if (end != rekit::kSetupReady || options.what == albw_app::StartOptions::Setup)
            return end;
    }
    std::vector<uint8_t> code;
    if (dump.empty()) {
        const int end = setup.ready_copy(&dump, &code);
        if (end != rekit::kSetupReady)
            return end == rekit::kSetupCancelled ? 0 : 1;   // the player closed the question
    } else {
        std::string whyCode;
        if (albw_fs::load_code_bin(dump, "", &code, &whyCode) != albw_fs::CodeBinStatus::Ok) {
            std::fprintf(stderr, "ALBW_DUMP: %s\n", whyCode.c_str());
            return 1;
        }
    }
    const bool hidden = options.hidden;
    if (options.windowed || options.width > 0)
        videoConfig.fullscreen = false;
    if (options.width > 0) {
        videoConfig.window_width = options.width;
        videoConfig.window_height = options.height;
    }
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD)) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
    const SDL_WindowFlags shape = hidden ? SDL_WINDOW_HIDDEN | SDL_WINDOW_NOT_FOCUSABLE : videoConfig.fullscreen ? SDL_WINDOW_FULLSCREEN : 0;
    SDL_Window* window = SDL_CreateWindow("A Link Between Worlds", videoConfig.window_width, videoConfig.window_height,
                                          SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | shape);
    if (!window) {
        std::fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    std::printf("window opened (video driver %s)\n", SDL_GetCurrentVideoDriver());
    albw_gfx::NoRenderer none;
    std::unique_ptr<albw_gfx::Renderer> renderer = albw_gfx::Renderer::open(window, videoConfig, &none);
    if (renderer) {
        std::printf("the pictures are made with %s\n", renderer->api());
    } else if (none.no_graphics) {
        std::printf("no picture is made (%s)\n", none.why.c_str());
    } else {   // ours is broken: the game would run behind a black window
        std::fprintf(stderr, "%s\n(%s)\n", strings.get("startup.no_picture").c_str(), none.why.c_str());
        SDL_Quit();
        return 1;
    }
    std::string why;
    if (!albw::enter_game_float_mode(&why)) {   // this thread runs the game's code: the 3DS's float mode, checked
        std::fprintf(stderr, "%s\n", why.c_str());
        renderer.reset();
        SDL_Quit();
        return 1;
    }
    // The game's tables from the dump's code.bin, its files from its RomFS.
    albw::loadGameTables(code.data(), code.size());
    albw_fs::RomFs romfs;
    if (!romfs.open(dump))
        std::fprintf(stderr, "the dump's files: %s\n", romfs.error().c_str());
    // The game's own file devices read the RomFS through nn::fs, answered over the same dump (rom_host.h).
    albw_fs::RomHost romHost;
    std::string whyRom;
    if (romHost.open(dump, &whyRom))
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
    // The save files, the Play Coins and the StreetPass mailbox (player_files.h), and nn::cfg: the console's settings
    // (console_settings.h).
    files.install();
    albw_system::ConsoleSettings console(consoleConfig);
    albw::setSystemSettings(&console);
    // The game's nn::hid: the gamepads and the keyboard (game_input_library.h).
    albw_input::GameInputLibrary input;
    albw::setInputLibrary(&input);
    input.pumpEvents();   // a state for the game's first read, before the first step
    albw_clock::GameClock clock(albw_clock::ClockConfig(), albw_ctr::startUpTickOrigin(SDL_GetTicksNS()));
    albw_ctr::installHost(&clock);
    sClock = &clock;
    albw::setStopHook(printSteps);
    // Each logic step is one 3DS refresh: both screens' vblanks counted, as the GPU's interrupts count them
    // (0x006020AC, 0x006020F0); the main loop's door reads them (0x005FF6E4). Then the DSP frames the step owes are mixed and
    // sent out; the sound library's update is the game's own call (0x0048ECF4).
    // The input's events are pumped here too, once a step: the hook runs on the thread that steps the clock, which must
    // be SDL's main thread (game_input_library.h).
    bool ready = options.ready_file.empty();
    clock.set_refresh_hook([&](uint64_t step) {
        if (!ready && (!sDrawing || sDrawing->screens.pictures() > 0)) {   // a launcher waits for the first picture
            ready = true;
            if (!SDL_SaveFile(options.ready_file.c_str(), "ready\n", 6))
                std::fprintf(stderr, "--ready-file: %s\n", SDL_GetError());
        }
        input.pumpEvents();
        files.advance_to(step);
        if (SDL_HasEvent(SDL_EVENT_QUIT)) {   // the store keeps a save whole, whatever is under way
            const bool kept = files.flush();
            if (!kept)
                std::fprintf(stderr, "%s\n", strings.format("exit.not_saved", {{"folder", folders.saves}}).c_str());
            std::printf("quit after %llu steps\n", static_cast<unsigned long long>(step));
            sayDrawn();
            std::fflush(stdout);
            renderer.reset();
            SDL_Quit();
            std::_Exit(kept ? 0 : 1);   // the game's own loop never returns, and its threads still wait for their turn
        }
        albw::gpu::countVBlank(0);
        albw::gpu::countVBlank(1);
        int16_t lr[2 * albw_audio::kFrameSamples];
        for (int i = output.frames_owed_this_step(); i > 0; i--) {
            sound.mixFrame(lr);
            output.submit_frame(lr);
        }
    });
    // The frame's wait for the screens takes the clock's next step (step_wait.h), on this thread, SDL's main one.
    albw_clock::StepWait steps(&clock, {[] { return SDL_GetTicksNS(); }, [](uint64_t ns) { SDL_DelayNS(ns); },
                                        [](int64_t ns) { albw::sdk::kernel::sleepThread(ns); }});
    std::unique_ptr<Drawing> drawing;
    if (renderer) {
        drawing.reset(new Drawing{renderer.get()});
        drawing->picture = options.picture;
        sDrawing = drawing.get();
        albw_gfx::record::told = &drawing->told;
    }
    albw_ctr::ClockedGpuDriver gpuDriver(&steps, drawing ? &drawing->parts : nullptr);
    albw::gpu::State::instance().driver = &gpuDriver;
    albw::StartUp made = albw::runStartUp();
    std::printf("main's start-up ran; the framework was %s\n", made.framework ? "made" : "not made");
    for (int32_t i = 0; i < sead::HeapMgr::sRootHeaps.count; ++i)
        printHeap(sead::HeapMgr::sRootHeaps.items[i], 1);
    std::fflush(stdout);
    if (!made.framework) {
        renderer.reset();
        SDL_Quit();
        return 1;
    }
    albw::runFramework(made);   // never returns
}
