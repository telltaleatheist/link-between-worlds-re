#include "data_files.h"

#include <SDL3/SDL.h>

#include <cstdlib>

namespace albw_fs {

const char* const kDataDirEnvName = "ALBW_DATA_DIR";

std::vector<std::string> data_search_dirs(const std::string& base, const char* env) {
    std::vector<std::string> d;
    if (env && *env) {
        std::string e = env;
        if (e.back() != '/' && e.back() != '\\') e += '/';
        d.push_back(e);
    }
    if (!base.empty()) {
        d.push_back(base);
        d.push_back(base + "shared/");
        d.push_back(base + "../shared/");
        d.push_back(base + "../../shared/");
        d.push_back(base + "../share/albw/");
    }
    return d;
}

bool find_data_file(const std::string& base, const char* env, const std::string& name, std::string* out) {
    for (const std::string& d : data_search_dirs(base, env)) {
        SDL_PathInfo info;
        if (SDL_GetPathInfo((d + name).c_str(), &info) && info.type == SDL_PATHTYPE_FILE) {
            *out = d + name;
            return true;
        }
    }
    return false;
}

bool find_program_data_file(const std::string& name, std::string* out) {
    const char* b = SDL_GetBasePath();
    return find_data_file(b ? b : "", std::getenv(kDataDirEnvName), name, out);
}

}  // namespace albw_fs
