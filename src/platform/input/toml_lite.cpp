#include "toml_lite.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>

namespace albw_input {
namespace {

std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && isspace((unsigned char)s[a])) a++;
    while (b > a && isspace((unsigned char)s[b - 1])) b--;
    return s.substr(a, b - a);
}

// Reads a "quoted string" starting at s[i] (the opening quote); leaves i after the closing quote.
bool read_string(const std::string& s, size_t& i, std::string& out) {
    out.clear();
    i++;
    while (i < s.size()) {
        char c = s[i++];
        if (c == '"') return true;
        if (c == '\\' && i < s.size()) {
            char e = s[i++];
            out += e == 'n' ? '\n' : e == 't' ? '\t' : e;
        } else {
            out += c;
        }
    }
    return false;
}

void skip_space(const std::string& s, size_t& i) {
    while (i < s.size() && isspace((unsigned char)s[i])) i++;
}

// Parses the value part of a line; true when the whole of it (up to a comment) was understood.
bool parse_value(const std::string& s, TomlValue& v) {
    size_t i = 0;
    skip_space(s, i);
    if (i >= s.size()) return false;
    if (s[i] == '"') {
        v.type = TomlValue::kString;
        if (!read_string(s, i, v.str)) return false;
    } else if (s[i] == '[') {
        v.type = TomlValue::kList;
        i++;
        for (;;) {
            skip_space(s, i);
            if (i >= s.size()) return false;
            if (s[i] == ']') { i++; break; }
            if (s[i] != '"') return false;
            std::string item;
            if (!read_string(s, i, item)) return false;
            v.list.push_back(item);
            skip_space(s, i);
            if (i < s.size() && s[i] == ',') i++;
            else if (i < s.size() && s[i] == ']') { i++; break; }
            else return false;
        }
    } else {
        size_t j = i;
        while (j < s.size() && s[j] != '#' && !isspace((unsigned char)s[j])) j++;
        std::string word = s.substr(i, j - i);
        i = j;
        if (word == "true" || word == "false") {
            v.type = TomlValue::kBool;
            v.flag = word == "true";
        } else {
            char* end = nullptr;
            long long n = strtoll(word.c_str(), &end, 10);
            if (word.empty() || *end != 0) return false;
            v.type = TomlValue::kInt;
            v.num = n;
        }
    }
    skip_space(s, i);
    return i >= s.size() || s[i] == '#';
}

}  // namespace

TomlDoc parse_toml(const std::string& text) {
    TomlDoc doc;
    std::string table;
    size_t pos = 0;
    int line_no = 0;
    while (pos <= text.size()) {
        size_t nl = text.find('\n', pos);
        if (nl == std::string::npos) nl = text.size();
        std::string line = trim(text.substr(pos, nl - pos));
        pos = nl + 1;
        line_no++;
        if (line.empty() || line[0] == '#') continue;
        std::string where = "line " + std::to_string(line_no) + ": ";
        if (line[0] == '[') {
            size_t close = line.find(']');
            if (close == std::string::npos || (line.size() > 1 && line[1] == '[')) {
                doc.errors.push_back(where + "not a table header");
                table = "?";   // keys under a broken header are skipped
                continue;
            }
            table = trim(line.substr(1, close - 1));
            if (std::find(doc.tables.begin(), doc.tables.end(), table) == doc.tables.end()) doc.tables.push_back(table);
            continue;
        }
        size_t eq = line.find('=');
        if (eq == std::string::npos) {
            doc.errors.push_back(where + "no '='");
            continue;
        }
        std::string key = trim(line.substr(0, eq));
        TomlValue v;
        if (key.empty() || !parse_value(line.substr(eq + 1), v)) {
            doc.errors.push_back(where + "cannot read the value of '" + key + "'");
            continue;
        }
        if (table == "?") continue;
        doc.values[table.empty() ? key : table + "." + key] = v;
    }
    return doc;
}

}  // namespace albw_input
