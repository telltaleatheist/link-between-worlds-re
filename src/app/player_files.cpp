#include "player_files.h"

#include <cstdio>
#include <cstring>

#include "../game/sdk/cec.h"
#include "../game/sdk/game_coin_library.h"
#include "../game/sdk/save_fs.h"

namespace albw_app {

using albw_fs::SaveStatus;

namespace {

const char* key_of(SaveStatus s) {
    switch (s) {
    case SaveStatus::ReadOnly: return "startup.folder_read_only";
    case SaveStatus::NoSpace: return "startup.disk_full";
    default: return "startup.folder_error";
    }
}

bool refuse(SaveStatus s, const std::string& folder, FolderProblem* problem) {
    *problem = {key_of(s), folder, albw_fs::save_status_text(s)};
    return false;
}

// Whether a file can be made in the store's folder: one is staged and dropped, so nothing is left there.
SaveStatus check_writable(albw_fs::SaveStore* store) {
    const SaveStatus st = store->create("WriteCheck", 1);
    store->rollback();
    return st == SaveStatus::Exists ? SaveStatus::Ok : st;
}

void log_line(const std::string& line) { std::fprintf(stderr, "saves: %s\n", line.c_str()); }

}  // namespace

bool choose_folders(int argc, const char* const* argv, const char* env, albw_fs::Folders* out, FolderProblem* problem) {
    const std::string arg = albw_fs::write_dir_from_args(argc, argv);
    if (arg.empty()) {
        for (int i = 1; i < argc; ++i) {
            if (argv[i] && !std::strncmp(argv[i], "--write-dir", 11) && (argv[i][11] == '\0' || argv[i][11] == '=')) {
                *problem = {"startup.no_folder_named", "", "--write-dir is empty"};
                return false;
            }
        }
    }
    std::string why;
    if (albw_fs::resolve_folders_with_env(arg, env, out, &why, true))
        return true;
    *problem = {"startup.folder_not_made", out->root, why};
    return false;
}

PlayerFiles::~PlayerFiles() {
    if (installed_) {
        albw::setSaveFileSystem(nullptr);
        albw::setGameCoinLibrary(nullptr);
        albw::setCecService(nullptr);
    }
}

bool PlayerFiles::open(const albw_fs::Folders& folders, const albw_system::PlayCoinsConfig& coins, FolderProblem* problem) {
    const std::string data = folders.saves + "/data";
    {
        albw_fs::SaveStore game;   // the game's own mount opens the folder again (GameSaveFs::mount)
        game.set_logger(log_line);
        SaveStatus st = game.open(data);
        if (st == SaveStatus::Ok)
            st = check_writable(&game);
        if (st != SaveStatus::Ok)
            return refuse(st, data, problem);
    }
    saves_ = std::make_unique<albw_fs::GameSaveFs>(data);
    saves_->store().set_logger(log_line);

    store_.set_logger(log_line);
    SaveStatus st = store_.open(folders.saves);
    if (st == SaveStatus::Ok)
        st = check_writable(&store_);
    coins_ = std::make_unique<albw_system::PlayCoins>(coins);
    if (st == SaveStatus::Ok)
        st = coins_->load(&store_);
    if (st == SaveStatus::Ok)
        st = coins_->flush();   // a new player's coins are in the file from the start
    if (st == SaveStatus::Ok)
        st = box_.load(&store_);
    if (st != SaveStatus::Ok)
        return refuse(st, folders.saves, problem);
    coins_->advance_to(0);
    game_coins_ = std::make_unique<albw_system::GameCoins>(coins_.get());
    return true;
}

void PlayerFiles::install() {
    albw::setSaveFileSystem(saves_.get());
    albw::setGameCoinLibrary(game_coins_.get());
    albw::setCecService(&streetpass_);
    installed_ = true;
}

bool PlayerFiles::flush() {
    const bool coins = coins_->flush() == SaveStatus::Ok;
    const bool box = box_.flush() == SaveStatus::Ok;
    return coins && box;
}

}  // namespace albw_app
