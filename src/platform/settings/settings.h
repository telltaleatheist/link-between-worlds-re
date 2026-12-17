// One settings file for the player: settings.toml, a table per module ([keyboard], [gamepad], [clock], later [video],
// [audio] ...). Each module reads only its own tables from the parsed document; this layer reports a table nobody owns
// (once), builds the commented default file from each module's section, and never overwrites a file that exists.
// docs/config.md has the rules. Not called by the game yet.
#pragma once
#include <string>
#include <vector>

#include "../input/toml_lite.h"

namespace albw_settings {

// What a module contributes: the tables it reads and its commented section of the default file.
struct Section {
    std::string module;                  // for messages: "input", "clock"
    std::vector<std::string> tables;     // the table names it owns (the part before the first dot)
    std::string default_text;            // its commented section; starts at its first [table] header's comment
};

// Every module the program has today, in the order their sections appear in the default file.
std::vector<Section> builtin_sections();

// The commented default settings.toml: a short header and each module's section, separated by blank lines.
std::string default_settings_text(const std::vector<Section>& sections);

// Problems that belong to the document as a whole, one line each: a table no section owns (reported once, however many
// keys it holds or times its header appears) and a key written outside any table. Syntax errors are in doc.errors.
std::vector<std::string> document_problems(const albw_input::TomlDoc& doc, const std::vector<Section>& sections);

// Reads the file into `doc`. Paths are UTF-8. A missing file is not a problem: the document is empty and every module takes its defaults.
// Returns false only when the file exists and cannot be read. Syntax errors go to `problems`.
bool load_settings_file(const std::string& path, albw_input::TomlDoc* doc, std::vector<std::string>* problems);

// Writes `text` to `path` when no file is there; never overwrites. Returns true when it wrote.
// Sets `key` in `[table]` of the settings file to the string `value`, keeping every other line and comment as it is: an existing `key = ...` line is
// replaced, otherwise the line goes in under the table's header, and a file with no such table gets one at its end. False when the file cannot be read or written.
bool remember_setting(const std::string& path, const std::string& table, const std::string& key, const std::string& value);
bool write_default_settings(const std::string& path, const std::string& text);

}  // namespace albw_settings
