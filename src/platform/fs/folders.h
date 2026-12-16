// Where the program keeps what the player makes: settings, saves, logs and screenshots. One function gives the folders, so
// no other code decides a path. The base is, in order: the --write-dir argument, the ALBW_WRITE_DIR environment variable,
// then SDL's per-user folder for the app (SDL_GetPrefPath). Every test and every run of ours passes a scratch folder
// through the first two, so nothing touches a real user folder. Paths are UTF-8. docs/folders.md has the actual paths.
// Not called by the game yet.
#pragma once
#include <string>

namespace albw_fs {

struct Folders {
    std::string root;            // the base folder, no trailing separator
    std::string settings_file;   // root/settings.toml (the file itself is made by the settings layer)
    std::string saves;           // root/saves
    std::string logs;            // root/logs
    std::string screenshots;     // root/screenshots
    std::string mods_romfs;      // root/mods/romfs, made like the others; the mods layer only reads it
    bool overridden = false;     // the base came from --write-dir or ALBW_WRITE_DIR
};

// The one folder name under the per-user folder, as a player sees it. No organization folder above it.
extern const char* const kAppFolderName;     // "ALBW"
extern const char* const kWriteDirEnvName;   // "ALBW_WRITE_DIR"
// When this is set (not empty or 0) and no write folder was given, resolve_folders refuses instead of using the per-user
// folder: our test runs set it, so a missing override is an error and never a write to a real folder.
extern const char* const kNoUserFoldersEnvName;   // "ALBW_NO_USER_FOLDERS"

// The value of `--write-dir <folder>` or `--write-dir=<folder>` among the program's arguments (the last one wins); empty
// when there is none or the folder is missing.
std::string write_dir_from_args(int argc, const char* const* argv);

// Works out the folders and makes them (the base and the three sub-folders) when `create` is true. `arg` is the
// --write-dir value (empty: none). Returns false with *error set when no folder can be made. When `arg` and the
// environment are both empty, SDL's per-user folder is used: callers that must never touch it (tests) pass a scratch folder.
bool resolve_folders(const std::string& arg, Folders* out, std::string* error, bool create = true);

// The same, with the environment's value given (null: none), for tests.
bool resolve_folders_with_env(const std::string& arg, const char* env_value, Folders* out, std::string* error, bool create);

}  // namespace albw_fs
