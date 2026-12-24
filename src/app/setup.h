// The setup kit's setup, run for the player: its screen when the program has no copy of the game yet or is asked for it, and
// its answers without a screen, which a launcher asks for (docs/setup.md). Both leave the copy where game_copy.h finds it.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "game_copy.h"

namespace albw_app {

class Setup {
public:
    // `hidden`: nobody is at the screen (--hidden). So is a run on SDL's dummy or offscreen video.
    Setup(const albw_text::StringTable& strings, const std::string& user_folder, bool hidden);

    // Each gives the kit's rekit::SetupExit.
    int serve(const std::vector<std::string>& words);   // `--setup <words>`: JSON lines on stdout
    int show(bool then_play);                           // the screen, whatever is set up
    // The copy to play from and its code.bin, checked. With none, or one that is no longer right, the screen first.
    int ready_copy(std::string* dump, std::vector<uint8_t>* code);

private:
    rekit::sdl::SetupOptions options() const;
    const albw_text::StringTable& strings_;
    std::string user_folder_;
    bool unattended_;
};

}  // namespace albw_app
