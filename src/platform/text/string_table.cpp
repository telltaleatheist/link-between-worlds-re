#include "string_table.h"

#include <SDL3/SDL.h>

namespace albw_text {

std::vector<std::vector<std::string>> parse_csv(const std::string& text_in, std::vector<std::string>* problems) {
    std::vector<std::vector<std::string>> rows;
    std::string text = text_in;
    if (text.compare(0, 3, "\xEF\xBB\xBF") == 0) text.erase(0, 3);
    std::vector<std::string> row;
    std::string field;
    bool in_quotes = false, quoted_field = false, row_started = false;
    auto end_field = [&]() {
        row.push_back(field);
        field.clear();
        quoted_field = false;
    };
    auto end_row = [&]() {
        if (row_started || !row.empty() || !field.empty() || quoted_field) {
            end_field();
            rows.push_back(row);
        }
        row.clear();
        row_started = false;
    };
    for (size_t i = 0; i < text.size(); i++) {
        char c = text[i];
        if (in_quotes) {
            if (c == '"') {
                if (i + 1 < text.size() && text[i + 1] == '"') { field += '"'; i++; }
                else in_quotes = false;
            } else {
                field += c;
            }
            continue;
        }
        if (c == '"' && field.empty() && !quoted_field) { in_quotes = true; quoted_field = true; row_started = true; }
        else if (c == ',') { row_started = true; end_field(); }
        else if (c == '\n') end_row();
        else if (c == '\r') { if (i + 1 < text.size() && text[i + 1] == '\n') i++; end_row(); }
        else field += c;
    }
    if (in_quotes && problems) problems->push_back("a quoted field is not closed before the end of the file");
    end_row();
    return rows;
}

bool StringTable::load_text(const std::string& csv, std::vector<std::string>* problems_out) {
    std::vector<std::string> problems;
    rows_.clear();
    languages_.clear();
    std::vector<std::vector<std::string>> rows = parse_csv(csv, &problems);
    int key_col = -1, context_col = -1;
    std::vector<std::pair<int, std::string>> lang_cols;
    if (!rows.empty()) {
        for (size_t i = 0; i < rows[0].size(); i++) {
            const std::string& h = rows[0][i];
            if (h == "key" && key_col < 0) key_col = (int)i;
            else if (h == "context" && context_col < 0) context_col = (int)i;
            else if (!h.empty()) { lang_cols.push_back({(int)i, h}); languages_.push_back(h); }
        }
    }
    bool ok = key_col >= 0;
    if (!ok) problems.push_back("the header row has no \"key\" column");
    for (size_t r = 1; ok && r < rows.size(); r++) {
        const std::vector<std::string>& row = rows[r];
        std::string key = (size_t)key_col < row.size() ? row[key_col] : "";
        if (key.empty()) {
            problems.push_back("row " + std::to_string(r + 1) + ": no key, skipped");
            continue;
        }
        if (rows_.count(key)) {
            problems.push_back("row " + std::to_string(r + 1) + ": key \"" + key + "\" is repeated, the first one is kept");
            continue;
        }
        std::map<std::string, std::string>& cells = rows_[key];
        for (const auto& lc : lang_cols)
            if ((size_t)lc.first < row.size()) cells[lc.second] = row[lc.first];
    }
    if (problems_out) *problems_out = problems;
    return ok;
}

bool StringTable::load_file(const std::string& path, std::vector<std::string>* problems) {
    size_t size = 0;
    void* data = SDL_LoadFile(path.c_str(), &size);   // UTF-8 path, correct on Windows too
    if (!data) {
        rows_.clear();
        languages_.clear();
        if (problems) *problems = {path + ": cannot be read"};
        return false;
    }
    std::string text((const char*)data, size);
    SDL_free(data);
    return load_text(text, problems);
}

std::string StringTable::get(const std::string& key) const {
    auto it = rows_.find(key);
    if (it == rows_.end()) return key;
    for (const std::string& lang : {language_, std::string("en")}) {
        auto c = it->second.find(lang);
        if (c != it->second.end() && !c->second.empty()) return c->second;
    }
    return key;
}

std::string StringTable::format(const std::string& key, const std::map<std::string, std::string>& args) const {
    return fill(get(key), args);
}

std::string StringTable::fill(const std::string& text, const std::map<std::string, std::string>& args) {
    std::string out;
    for (size_t i = 0; i < text.size(); i++) {
        char c = text[i];
        if (c == '{' && i + 1 < text.size() && text[i + 1] == '{') { out += '{'; i++; }
        else if (c == '}' && i + 1 < text.size() && text[i + 1] == '}') { out += '}'; i++; }
        else if (c == '{') {
            size_t close = text.find('}', i + 1);
            if (close == std::string::npos) { out += c; continue; }
            std::string name = text.substr(i + 1, close - i - 1);
            auto a = args.find(name);
            out += a != args.end() ? a->second : text.substr(i, close - i + 1);
            i = close;
        } else out += c;
    }
    return out;
}

}  // namespace albw_text
