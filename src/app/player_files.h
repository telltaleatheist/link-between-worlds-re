// What the program keeps for the player, set up before the game's code first asks for it: the folders (folders.h), the
// game's save files in saves/data, and the Play Coins and the StreetPass mailbox in saves (docs/saves.md, "What the
// program sets up"). It answers the game's calls to nn::fs's save data, the Play Coin library and the StreetPass service.
#pragma once
#include <cstdint>
#include <memory>
#include <string>

#include "../platform/fs/folders.h"
#include "../platform/fs/game_save_fs.h"
#include "../platform/fs/save_store.h"
#include "../platform/system/game_coins.h"
#include "../platform/system/play_coins.h"
#include "../platform/system/streetpass_box.h"
#include "../platform/system/streetpass_service.h"

namespace albw_app {

// Why the program can't keep the player's files: a line of the string table (its {folder} is `folder`) and the system's
// own words.
struct FolderProblem {
    std::string key;
    std::string folder;
    std::string detail;
};

// The player's folders, made when missing. A --write-dir with no folder after it is refused: it never falls through to
// the player's own folder. `env` is ALBW_WRITE_DIR's value, or null.
bool choose_folders(int argc, const char* const* argv, const char* env, albw_fs::Folders* out, FolderProblem* problem);

class PlayerFiles {
public:
    ~PlayerFiles();

    // Opens the save folders, checks that a file can be made in each, and loads the coins and the mailbox. False when the
    // player's progress could not be kept there: the game must not start.
    bool open(const albw_fs::Folders& folders, const albw_system::PlayCoinsConfig& coins, FolderProblem* problem);
    // Gives the three services to the game. This object must outlive the game's use of them.
    void install();
    // The game clock's logic steps so far: what Play Coins are earned from.
    void advance_to(uint64_t steps_run) { coins_->advance_to(steps_run); }
    // On a normal exit: what is only in memory is written. False when some of it could not be.
    bool flush();

    albw_system::PlayCoins& coins() { return *coins_; }
    albw_system::StreetPassBox& box() { return box_; }

private:
    // Coins and mailbox share the folder and so the store: each reads its file once, in its load, under its own check.
    albw_fs::SaveStore store_;
    std::unique_ptr<albw_fs::GameSaveFs> saves_;
    std::unique_ptr<albw_system::PlayCoins> coins_;
    std::unique_ptr<albw_system::GameCoins> game_coins_;
    albw_system::StreetPassBox box_;
    albw_system::StreetPassService streetpass_{&box_};
    bool installed_ = false;
};

}  // namespace albw_app
