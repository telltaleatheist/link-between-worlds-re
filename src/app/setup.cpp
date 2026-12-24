#include "setup.h"

#include <SDL3/SDL.h>

#include <csignal>
#include <cstdio>
#include <cstring>
#include <exception>

#include "rekit/family.h"
#include "rekit/sdl/pickers.h"
#include "rekit/sources.h"
#include "rekit/sdl/setup_serve.h"

namespace albw_app {

namespace {

// The folders and records the kit shares among a family's games.
constexpr rekit::Family kFamily{"retro-re", nullptr, "retro-re-root.txt", "launcher", "C:/Games/retro-re", nullptr, "saves and mods", "retro-re"};

void say(const std::string& line) { std::fprintf(stderr, "setup: %s\n", line.c_str()); }

}  // namespace

Setup::Setup(const albw_text::StringTable& strings, const std::string& user_folder, bool hidden)
    : strings_(strings), user_folder_(user_folder), unattended_(hidden) {
    const char* driver = SDL_GetHint(SDL_HINT_VIDEO_DRIVER);
    if (driver && (!std::strcmp(driver, "dummy") || !std::strcmp(driver, "offscreen")))
        unattended_ = true;
    rekit::use_family(kFamily);
    rekit::sdl::unattended() = [none = unattended_] { return none; };
}

rekit::sdl::SetupOptions Setup::options() const {
    rekit::sdl::SetupOptions o;
    const char* base = SDL_GetBasePath();
    o.program_dir = base ? base : "";
    o.user_folder = user_folder_;
    o.default_out = install_folder(user_folder_);
    o.hidden = unattended_;
    o.log = say;
    return o;
}

int Setup::serve(const std::vector<std::string>& words) {
#if !defined(_WIN32)
    std::signal(SIGPIPE, SIG_IGN);   // a launcher that has gone: the work goes on
#endif
    try {
        return rekit::sdl::serve_setup(setup_recipe(strings_), options(), words).exit;
    } catch (const std::exception& e) {
        rekit::SetupMessage m;
        m.done = true;
        m.summary = strings_.get("setup.failed");
        std::printf("%s\n", rekit::setup_message_json(m).c_str());
        say(e.what());
        return rekit::kSetupFailed;
    }
}

int Setup::show(bool then_play) {
    // With nobody there the screen is only for a check, which says when it ends.
    if (unattended_ && !SDL_getenv("REKIT_SETUP_FRAMES")) {
        std::fprintf(stderr, "%s\n", strings_.get("setup.no_copy").c_str());
        return rekit::kSetupFailed;
    }
    rekit::sdl::SetupOptions o = options();
    const GameCopy now = find_copy(user_folder_, rekit::OwnFileLook::kStart);
    std::string why = now.words;
    if (!now.path.empty() && is_the_game(now.path, Release(), strings_, &why)) {
        o.in_use = now.path;
        o.play_button = then_play;
    }
    o.notice = why;
    try {
        const rekit::sdl::SetupResult r = rekit::sdl::run_setup(setup_recipe(strings_), rekit::sdl::Theme(), o);
        if (r.exit == rekit::kSetupFailed)
            std::fprintf(stderr, "%s\n(%s)\n", strings_.get("setup.failed").c_str(), r.error.c_str());
        return r.exit;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "%s\n(%s)\n", strings_.get("setup.failed").c_str(), e.what());
        return rekit::kSetupFailed;
    }
}

int Setup::ready_copy(std::string* dump, std::vector<uint8_t>* code) {
    rekit::clear_unpacked();   // what a setup that crashed left
    for (bool asked = false;; asked = true) {
        std::string why;
        *dump = find_copy(user_folder_, rekit::OwnFileLook::kStart).path;
        if (!dump->empty() && albw_fs::load_code_bin(*dump, "", code, &why) == albw_fs::CodeBinStatus::Ok)
            return rekit::kSetupReady;
        if (!why.empty())
            say(why);
        if (asked)
            return rekit::kSetupFailed;
        const int end = show(false);
        if (end != rekit::kSetupReady)
            return end;
    }
}

}  // namespace albw_app
