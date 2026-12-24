// What the program is asked for on its command line (docs/setup.md): to play, or one of the setup kit's questions, which a
// launcher asks and a player can ask by hand.
#pragma once
#include <string>
#include <vector>

namespace albw_app {

struct StartOptions {
    enum What {
        Play,
        Status,       // --status: one line of JSON, no window
        Setup,        // --setup: the setup screen, then the end
        SetupPlay,    // --setup --then-play: the setup screen, then the game
        ServeSetup,   // --setup --look <file> and the like: the setup without a screen; `serve` has the words after --setup
        Version,
        Help,
    } what = Play;
    std::vector<std::string> serve;
    std::string write_dir;               // --write-dir (folders.h reads it from the arguments itself)
    bool windowed = false;
    int width = 0, height = 0;           // --window WxH; 0: the settings'
    bool nosound = false, hidden = false;
    std::string ready_file;              // made when the first picture is shown
    std::string picture;                 // --picture <file.png>: the last picture, saved at the end
    std::string unknown;                 // not empty: an option it doesn't know or one missing its value; nothing starts
};

StartOptions parse_start(const std::vector<std::string>& args);

}  // namespace albw_app
