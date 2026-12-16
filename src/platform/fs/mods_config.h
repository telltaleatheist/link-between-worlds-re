// The [mods] table of settings.toml: whether mods are used and the extra folders to look in. Read from the parsed settings
// document like the other modules' tables (docs/config.md).
#pragma once
#include <string>
#include <vector>

#include "../input/toml_lite.h"

namespace albw_fs {

struct ModsConfig {
    bool enabled = true;                  // false: no mod folder is looked in
    std::vector<std::string> folders;     // extra mod folders, first wins; a relative one is taken from the write folder
};

extern const char* const kModsTable;   // "mods"

// Reads only [mods] over the defaults. Unknown keys and bad values are reported in `problems` (when not null); a bad value
// keeps the default. A folder entry that is empty is reported and skipped.
ModsConfig mods_config_from_doc(const albw_input::TomlDoc& doc, std::vector<std::string>* problems);
ModsConfig parse_mods_config(const std::string& text, std::vector<std::string>* problems);

// This module's commented section of the default settings file.
std::string default_settings_section();

}  // namespace albw_fs
