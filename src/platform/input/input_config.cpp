#include "input_config.h"

#include <SDL3/SDL.h>

#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>

#include "toml_lite.h"

namespace albw_input {

const char* const kActionNames[] = {"a", "b", "x", "y", "l", "r", "zl", "zr", "start", "select",
                                    "up", "down", "left", "right",
                                    "cpad_up", "cpad_down", "cpad_left", "cpad_right"};
const int kActionCount = 18;

namespace {

struct Default { const char* action; const char* key; const char* pad; };
// Gamepad defaults go by position (the 3DS's A is the right face button, as on a Switch Pro controller). Keyboard
// defaults follow albw-native's input.c: X Z S A for the face buttons, IJKL for the D-pad, arrows for the Circle Pad.
const Default kDefaults[] = {
    {"a", "X", "east"}, {"b", "Z", "south"}, {"x", "S", "north"}, {"y", "A", "west"},
    {"l", "Q", "leftshoulder"}, {"r", "W", "rightshoulder"}, {"zl", "E", "lefttrigger"}, {"zr", "R", "righttrigger"},
    {"start", "Return", "start"}, {"select", "Right Shift", "back"},
    {"up", "I", "dpup"}, {"down", "K", "dpdown"}, {"left", "J", "dpleft"}, {"right", "L", "dpright"},
    {"cpad_up", "Up", ""}, {"cpad_down", "Down", ""}, {"cpad_left", "Left", ""}, {"cpad_right", "Right", ""},
};

bool known_action(const std::string& a) {
    for (int i = 0; i < kActionCount; i++) if (a == kActionNames[i]) return true;
    return false;
}

std::string quote_list(const std::vector<std::string>& v) {
    std::string s = "[";
    for (size_t i = 0; i < v.size(); i++) s += (i ? ", \"" : "\"") + v[i] + "\"";
    return s + "]";
}

void apply_bindings(const TomlDoc& doc, const char* table, std::map<std::string, std::vector<std::string>>& into,
                    bool (*valid)(const std::string&), std::vector<std::string>& problems) {
    std::string prefix = std::string(table) + ".";
    for (const auto& kv : doc.values) {
        if (kv.first.compare(0, prefix.size(), prefix) != 0) continue;
        std::string action = kv.first.substr(prefix.size());
        if (!known_action(action)) continue;   // reported with the unknown keys below
        const TomlValue& v = kv.second;
        std::vector<std::string> names;
        if (v.type == TomlValue::kString) names.push_back(v.str);
        else if (v.type == TomlValue::kList) names = v.list;
        else { problems.push_back(kv.first + ": expected a name or a list of names; kept the default"); continue; }
        bool ok = true;
        for (const std::string& n : names)
            if (!valid(n)) { problems.push_back(kv.first + ": '" + n + "' is not a known name; kept the default"); ok = false; }
        if (ok) into[action] = names;
    }
}

}  // namespace

bool valid_keyboard_binding(const std::string& name) {
    return SDL_GetScancodeFromName(name.c_str()) != SDL_SCANCODE_UNKNOWN;
}

bool valid_gamepad_binding(const std::string& name) {
    if (name == "east" || name == "south" || name == "west" || name == "north" || name == "lefttrigger" ||
        name == "righttrigger")
        return true;
    return SDL_GetGamepadButtonFromString(name.c_str()) != SDL_GAMEPAD_BUTTON_INVALID;
}

InputConfig default_config() {
    InputConfig c;
    for (const Default& d : kDefaults) {
        c.keyboard[d.action] = {d.key};
        c.gamepad[d.action] = d.pad[0] ? std::vector<std::string>{d.pad} : std::vector<std::string>{};
    }
    return c;
}

InputConfig parse_config(const std::string& text, std::vector<std::string>* problems_out) {
    InputConfig c = default_config();
    std::vector<std::string> problems;
    TomlDoc doc = parse_toml(text);
    for (const std::string& e : doc.errors) problems.push_back(e);

    apply_bindings(doc, "keyboard", c.keyboard, valid_keyboard_binding, problems);
    apply_bindings(doc, "gamepad", c.gamepad, valid_gamepad_binding, problems);

    auto get_int = [&](const char* key, int lo, int hi, int& into) {
        auto it = doc.values.find(key);
        if (it == doc.values.end()) return;
        if (it->second.type != TomlValue::kInt || it->second.num < lo || it->second.num > hi)
            problems.push_back(std::string(key) + ": expected a whole number from " + std::to_string(lo) + " to " +
                               std::to_string(hi) + "; kept " + std::to_string(into));
        else
            into = (int)it->second.num;
    };
    get_int("gamepad.deadzone", 0, 99, c.deadzone);
    get_int("gamepad.outer", 1, 100, c.outer);
    get_int("gamepad.trigger_threshold", 1, 100, c.trigger_threshold);
    auto it = doc.values.find("gamepad.circle_pad");
    if (it != doc.values.end()) {
        const std::string& s = it->second.str;
        if (it->second.type == TomlValue::kString && (s == "left" || s == "right" || s == "none")) c.circle_pad = s;
        else problems.push_back("gamepad.circle_pad: expected \"left\", \"right\" or \"none\"; kept \"" + c.circle_pad + "\"");
    }
    // Keys that mean nothing here are reported and left alone (old and new files keep working).
    for (const auto& kv : doc.values) {
        const std::string& k = kv.first;
        bool known = k == "gamepad.deadzone" || k == "gamepad.outer" || k == "gamepad.trigger_threshold" ||
                     k == "gamepad.circle_pad";
        for (const char* t : {"keyboard.", "gamepad."})
            if (k.compare(0, strlen(t), t) == 0 && known_action(k.substr(strlen(t)))) known = true;
        if (!known) problems.push_back(k + ": unknown key, ignored");
    }
    if (problems_out) *problems_out = problems;
    return c;
}

InputConfig load_config(const std::string& path, std::vector<std::string>* problems) {
    std::ifstream f(path);
    if (!f) {
        if (problems) problems->clear();
        return default_config();
    }
    std::stringstream ss;
    ss << f.rdbuf();
    return parse_config(ss.str(), problems);
}

std::string default_config_text() {
    InputConfig d = default_config();
    std::string t =
        "# Controller and keyboard bindings. Edit by hand; a missing key takes its default and an unknown key is ignored.\n"
        "# Each action takes one name or a list: [\"X\", \"Space\"]. An empty list [] leaves the action unbound.\n"
        "#\n"
        "# Actions: a b x y l r zl zr start select (the 3DS's buttons), up down left right (its D-pad),\n"
        "# cpad_up cpad_down cpad_left cpad_right (the Circle Pad pushed fully, for keys or buttons).\n"
        "\n"
        "[keyboard]\n"
        "# Key names are SDL's: \"A\", \"Return\", \"Right Shift\", \"Up\", \"Left Ctrl\", \"F1\".\n";
    for (int i = 0; i < kActionCount; i++)
        t += std::string(kActionNames[i]) + " = " + quote_list(d.keyboard[kActionNames[i]]) + "\n";
    t += "\n[gamepad]\n"
         "# Face buttons go by position, not by the letter printed on them: \"east\" is the right face button, which is\n"
         "# the 3DS's A (a Switch Pro controller's A as well). Also: \"south\" \"west\" \"north\", \"leftshoulder\",\n"
         "# \"rightshoulder\", \"lefttrigger\", \"righttrigger\", \"start\", \"back\", \"guide\", \"leftstick\",\n"
         "# \"rightstick\", \"dpup\", \"dpdown\", \"dpleft\", \"dpright\". The right stick and the other buttons are unbound.\n";
    for (int i = 0; i < kActionCount; i++)
        t += std::string(kActionNames[i]) + " = " + quote_list(d.gamepad[kActionNames[i]]) + "\n";
    t += "\n# Which stick is the Circle Pad: \"left\", \"right\" or \"none\".\n"
         "circle_pad = \"" + d.circle_pad + "\"\n"
         "# Percent of the stick's travel that reads as centered (0 to 99).\n"
         "deadzone = " + std::to_string(d.deadzone) + "\n"
         "# Percent of the stick's travel that already counts as full (1 to 100).\n"
         "outer = " + std::to_string(d.outer) + "\n"
         "# Percent of a trigger's travel that presses ZL or ZR (1 to 100).\n"
         "trigger_threshold = " + std::to_string(d.trigger_threshold) + "\n";
    return t;
}

bool write_default_config(const std::string& path, std::vector<std::string>* problems) {
    {
        std::ifstream exists(path);
        if (exists) {
            if (problems) problems->push_back("the file already exists; not overwritten");
            return false;
        }
    }
    std::ofstream f(path, std::ios::binary);
    if (!f) {
        if (problems) problems->push_back("cannot write the file");
        return false;
    }
    f << default_config_text();
    return (bool)f;
}

}  // namespace albw_input
