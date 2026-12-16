#include "folders.h"

#include <cstring>

#include <SDL3/SDL.h>

namespace albw_fs {

const char* const kAppFolderName = "ALBW";
const char* const kWriteDirEnvName = "ALBW_WRITE_DIR";
const char* const kNoUserFoldersEnvName = "ALBW_NO_USER_FOLDERS";

std::string write_dir_from_args(int argc, const char* const* argv) {
    std::string found;
    for (int i = 1; i < argc; i++) {
        if (!argv[i]) continue;
        if (!strcmp(argv[i], "--write-dir")) {
            found = i + 1 < argc && argv[i + 1] ? argv[i + 1] : "";
            i++;
        } else if (!strncmp(argv[i], "--write-dir=", 12)) {
            found = argv[i] + 12;
        }
    }
    return found;
}

static std::string trim_trailing_separators(std::string s) {
    while (s.size() > 1 && (s.back() == '/' || s.back() == '\\')) {
        if (s.size() == 3 && s[1] == ':') break;   // "C:/" stays
        s.pop_back();
    }
    return s;
}

bool resolve_folders_with_env(const std::string& arg, const char* env_value, Folders* out, std::string* error, bool create) {
    *out = Folders();
    std::string base;
    if (!arg.empty()) {
        base = arg;
        out->overridden = true;
    } else if (env_value && *env_value) {
        base = env_value;
        out->overridden = true;
    } else {
        const char* guard = SDL_getenv(kNoUserFoldersEnvName);
        if (guard && *guard && *guard != '0') {
            *error = std::string("no write folder was given, and ") + kNoUserFoldersEnvName + " forbids the per-user folder";
            return false;
        }
        char* p = SDL_GetPrefPath("", kAppFolderName);   // no organization folder; this creates the folder
        if (!p) {
            *error = std::string("the per-user folder cannot be made: ") + SDL_GetError();
            return false;
        }
        base = p;
        SDL_free(p);
    }
    out->root = trim_trailing_separators(base);
    out->settings_file = out->root + "/settings.toml";
    out->saves = out->root + "/saves";
    out->logs = out->root + "/logs";
    out->screenshots = out->root + "/screenshots";
    out->mods_romfs = out->root + "/mods/romfs";
    if (create) {
        for (const std::string* d : {&out->root, &out->saves, &out->logs, &out->screenshots, &out->mods_romfs}) {
            if (!SDL_CreateDirectory(d->c_str())) {
                *error = "the folder \"" + *d + "\" cannot be made: " + SDL_GetError();
                return false;
            }
        }
    }
    return true;
}

bool resolve_folders(const std::string& arg, Folders* out, std::string* error, bool create) {
    return resolve_folders_with_env(arg, SDL_getenv(kWriteDirEnvName), out, error, create);
}

}  // namespace albw_fs
