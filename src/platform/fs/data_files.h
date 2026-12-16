// Finds the program's own data files (shared/strings.csv and the like) without any path compiled in: relative to the program's folder, or in the
// folder ALBW_DATA_DIR names. Nothing from the build machine is in the binary (docs/viewer.md).
#pragma once
#include <string>
#include <vector>

namespace albw_fs {

extern const char* const kDataDirEnvName;   // "ALBW_DATA_DIR"

// The folders searched, in order, for `base` (the program's folder, with a trailing separator, or empty) and `env` (the value of ALBW_DATA_DIR, or null):
// the env folder, `base`, `base`shared, `base`../shared, `base`../../shared, `base`../share/albw.
std::vector<std::string> data_search_dirs(const std::string& base, const char* env);

// The first existing file `name` (such as "strings.csv") in those folders; false when there is none.
bool find_data_file(const std::string& base, const char* env, const std::string& name, std::string* out);

// The same for the running program: SDL's base path and the environment.
bool find_program_data_file(const std::string& name, std::string* out);

}  // namespace albw_fs
