#include "settings.h"

#include <algorithm>
#include <SDL3/SDL.h>

#include "../audio/audio_config.h"
#include "../clock/game_clock.h"
#include "../fs/mods_config.h"
#include "../gfx/renderer/video_config.h"
#include "../input/input_config.h"
#include "../system/console_settings.h"
#include "../system/play_coins.h"
#include "../system/shadow_links.h"

namespace albw_settings {

std::vector<Section> builtin_sections() {
    std::vector<Section> s;
    s.push_back({"input", {"keyboard", "gamepad"}, albw_input::default_settings_section()});
    s.push_back({"clock", {"clock"}, albw_clock::default_settings_section()});
    s.push_back({"video", {albw_gfx::kVideoTable}, albw_gfx::default_video_section()});
    s.push_back({"audio", {"audio"}, albw_audio::default_settings_section()});
    s.push_back({"mods", {"mods"}, albw_fs::default_settings_section()});
    s.push_back({"play_coins", {"play_coins"}, albw_system::default_settings_section()});
    s.push_back({"shadow_links", {"shadow_links"}, albw_system::shadow_links_default_settings_section()});
    s.push_back({"console", {"console"}, albw_system::console_default_settings_section()});
    return s;
}

std::string default_settings_text(const std::vector<Section>& sections) {
    std::string t =
        "# Settings for the game. Edit by hand: a missing key takes its default, a key or table that means nothing is\n"
        "# reported and ignored, and a value that does not fit keeps its default. This file is made once and never\n"
        "# overwritten; delete it to get a fresh one.\n";
    for (const Section& s : sections) {
        t += "\n";
        t += s.default_text;
        if (!t.empty() && t.back() != '\n') t += "\n";
    }
    return t;
}

static std::string first_segment(const std::string& name) { return name.substr(0, name.find('.')); }

std::vector<std::string> document_problems(const albw_input::TomlDoc& doc, const std::vector<Section>& sections) {
    std::vector<std::string> problems;
    std::vector<std::string> reported;
    for (const std::string& t : doc.tables) {
        std::string top = first_segment(t);
        bool owned = false;
        for (const Section& s : sections)
            owned = owned || std::find(s.tables.begin(), s.tables.end(), top) != s.tables.end();
        if (owned || std::find(reported.begin(), reported.end(), top) != reported.end()) continue;
        reported.push_back(top);
        problems.push_back("[" + top + "]: no module reads this table, ignored");
    }
    for (const auto& kv : doc.values)
        if (kv.first.find('.') == std::string::npos) problems.push_back(kv.first + ": a key outside any table, ignored");
    return problems;
}

// Paths are UTF-8 on every platform; SDL opens them correctly on Windows too (the standard streams would take the ANSI
// code page there).
bool load_settings_file(const std::string& path, albw_input::TomlDoc* doc, std::vector<std::string>* problems) {
    *doc = albw_input::TomlDoc();
    if (problems) problems->clear();
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(path.c_str(), &info)) return true;   // missing: an empty document, every default
    size_t size = 0;
    void* data = SDL_LoadFile(path.c_str(), &size);
    if (!data) return false;                                   // present but unreadable
    *doc = albw_input::parse_toml(std::string((const char*)data, size));
    SDL_free(data);
    if (problems) *problems = doc->errors;
    return true;
}

bool write_default_settings(const std::string& path, const std::string& text) {
    SDL_PathInfo info;
    if (SDL_GetPathInfo(path.c_str(), &info)) return false;   // a file (or folder) is there: never overwrite
    SDL_IOStream* f = SDL_IOFromFile(path.c_str(), "wb");
    if (!f) return false;
    bool ok = SDL_WriteIO(f, text.data(), text.size()) == text.size();
    return SDL_CloseIO(f) && ok;
}

bool remember_setting(const std::string& path, const std::string& table, const std::string& key, const std::string& value) {
    size_t n = 0;
    void* d = SDL_LoadFile(path.c_str(), &n);
    if (!d) return false;
    std::string text((const char*)d, n);
    SDL_free(d);
    std::string esc;
    for (char c : value) { if (c == '\\' || c == '"') esc.push_back('\\'); esc.push_back(c); }
    const std::string line = key + " = \"" + esc + "\"";
    // split into lines (keeping the file's line ending)
    const std::string nl = text.find("\r\n") != std::string::npos ? "\r\n" : "\n";
    std::vector<std::string> lines;
    size_t i = 0;
    while (i < text.size()) {
        size_t j = text.find('\n', i);
        if (j == std::string::npos) j = text.size();
        size_t e = j;
        if (e > i && text[e - 1] == '\r') e--;
        lines.push_back(text.substr(i, e - i));
        i = j + 1;
    }
    auto trimmed = [](const std::string& s) { size_t a = s.find_first_not_of(" \t"); return a == std::string::npos ? std::string() : s.substr(a); };
    long header = -1, found = -1;
    for (size_t k = 0; k < lines.size(); k++) {
        const std::string t = trimmed(lines[k]);
        if (!t.empty() && t[0] == '[') {
            if (header >= 0) break;                              // the next table: the key is not in ours
            if (t.compare(0, table.size() + 2, "[" + table + "]") == 0) header = (long)k;
        } else if (header >= 0 && t.compare(0, key.size(), key) == 0) {
            const std::string rest = trimmed(t.substr(key.size()));
            if (!rest.empty() && rest[0] == '=') { found = (long)k; break; }
        }
    }
    if (found >= 0) lines[(size_t)found] = line;
    else if (header >= 0) lines.insert(lines.begin() + header + 1, line);
    else { lines.push_back(""); lines.push_back("[" + table + "]"); lines.push_back(line); }
    std::string out;
    for (const std::string& l : lines) out += l + nl;
    return SDL_SaveFile(path.c_str(), out.data(), out.size());
}

}  // namespace albw_settings
