// The small part of TOML the input config uses: [tables], key = "string" | integer | true | false | ["a", "b"],
// and # comments. Anything else on a line is reported and skipped.
#pragma once
#include <map>
#include <string>
#include <vector>

namespace albw_input {

struct TomlValue {
    enum Type { kString, kInt, kBool, kList } type = kString;
    std::string str;
    long long num = 0;
    bool flag = false;
    std::vector<std::string> list;
};

struct TomlDoc {
    std::vector<std::string> tables;           // every [table] header read, in order, once each
    std::map<std::string, TomlValue> values;   // keyed "table.key" (or just "key" before any table)
    std::vector<std::string> errors;           // one line each: "line N: what"
};

TomlDoc parse_toml(const std::string& text);

}  // namespace albw_input
