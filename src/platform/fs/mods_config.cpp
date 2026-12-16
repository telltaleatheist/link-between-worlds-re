#include "mods_config.h"

namespace albw_fs {

const char* const kModsTable = "mods";

ModsConfig mods_config_from_doc(const albw_input::TomlDoc& doc, std::vector<std::string>* problems_out) {
    ModsConfig c;
    std::vector<std::string> problems;
    auto e = doc.values.find("mods.enabled");
    if (e != doc.values.end()) {
        if (e->second.type == albw_input::TomlValue::kBool) c.enabled = e->second.flag;
        else problems.push_back("mods.enabled: expected true or false; kept true");
    }
    auto f = doc.values.find("mods.folders");
    if (f != doc.values.end()) {
        if (f->second.type == albw_input::TomlValue::kList) {
            for (const std::string& s : f->second.list) {
                if (s.empty()) problems.push_back("mods.folders: an empty folder name was skipped");
                else c.folders.push_back(s);
            }
        } else {
            problems.push_back("mods.folders: expected a list of folder names, like [\"mods2\", \"D:/more\"]; none used");
        }
    }
    for (const auto& kv : doc.values) {
        if (kv.first.compare(0, 5, "mods.") != 0) continue;   // another module's table
        if (kv.first != "mods.enabled" && kv.first != "mods.folders") problems.push_back(kv.first + ": unknown key, ignored");
    }
    if (problems_out) *problems_out = problems;
    return c;
}

ModsConfig parse_mods_config(const std::string& text, std::vector<std::string>* problems) {
    albw_input::TomlDoc doc = albw_input::parse_toml(text);
    std::vector<std::string> p;
    ModsConfig c = mods_config_from_doc(doc, &p);
    for (const std::string& e : doc.errors) p.push_back(e);
    if (problems) *problems = p;
    return c;
}

std::string default_settings_section() {
    return "# ---- Mods.\n"
           "[mods]\n"
           "# true looks for replacement files in the mods folder (mods/romfs, in the folder this file is in) and in the\n"
           "# folders below; false uses only the game's own files.\n"
           "enabled = true\n"
           "# More folders to look in, the first one winning, each laid out like the game's own files. A relative name is\n"
           "# taken from the folder this file is in. Example: folders = [\"my-mods\", \"D:/more-mods\"]\n"
           "folders = []\n";
}

}  // namespace albw_fs
