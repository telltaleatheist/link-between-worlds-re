#include "input_config.h"

#include <SDL3/SDL.h>

#include <cstdio>
#include <cstring>

#include "toml_lite.h"

namespace albw_input {

const char* const kActionNames[] = {"a", "b", "x", "y", "l", "r", "zl", "zr", "start", "select",
                                    "up", "down", "left", "right",
                                    "cpad_up", "cpad_down", "cpad_left", "cpad_right",
                                    "rstick_up", "rstick_down", "rstick_left", "rstick_right"};
const int kActionCount = 22;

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
    {"rstick_up", "Keypad 8", ""}, {"rstick_down", "Keypad 2", ""}, {"rstick_left", "Keypad 4", ""}, {"rstick_right", "Keypad 6", ""},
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

const char* const kInputTables[] = {"keyboard", "gamepad"};
const int kInputTableCount = 2;

InputConfig input_config_from_doc(const TomlDoc& doc, std::vector<std::string>* problems_out) {
    InputConfig c = default_config();
    std::vector<std::string> problems;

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
    get_int("gamepad.stick_threshold", 1, 100, c.stick_threshold);
    get_int("gamepad.repeat_delay", 1, 120, c.repeat_delay);
    get_int("gamepad.repeat_interval", 1, 60, c.repeat_interval);
    auto it = doc.values.find("gamepad.circle_pad");
    if (it != doc.values.end()) {
        const std::string& s = it->second.str;
        if (it->second.type == TomlValue::kString && (s == "left" || s == "right" || s == "none")) c.circle_pad = s;
        else problems.push_back("gamepad.circle_pad: expected \"left\", \"right\" or \"none\"; kept \"" + c.circle_pad + "\"");
    }
    // Keys in this module's tables that mean nothing are reported and left alone (old and new files keep working).
    for (const auto& kv : doc.values) {
        const std::string& k = kv.first;
        if (k.compare(0, 9, "keyboard.") != 0 && k.compare(0, 8, "gamepad.") != 0) continue;   // another module's table
        bool known = k == "gamepad.deadzone" || k == "gamepad.outer" || k == "gamepad.trigger_threshold" ||
                     k == "gamepad.circle_pad" || k == "gamepad.stick_threshold" || k == "gamepad.repeat_delay" ||
                     k == "gamepad.repeat_interval";
        for (const char* t : {"keyboard.", "gamepad."})
            if (k.compare(0, strlen(t), t) == 0 && known_action(k.substr(strlen(t)))) known = true;
        if (!known) problems.push_back(k + ": unknown key, ignored");
    }
    if (problems_out) *problems_out = problems;
    return c;
}

InputConfig parse_config(const std::string& text, std::vector<std::string>* problems) {
    TomlDoc doc = parse_toml(text);
    std::vector<std::string> p;
    InputConfig c = input_config_from_doc(doc, &p);
    for (const std::string& e : doc.errors) p.push_back(e);
    if (problems) *problems = p;
    return c;
}

std::string default_settings_section() {
    InputConfig d = default_config();
    std::string t =
        "# ---- Keyboard and controller. Each action takes one name or a list: [\"X\", \"Space\"]. An empty list []\n"
        "# leaves the action unbound.\n"
        "# Actions: a b x y l r zl zr start select (the 3DS's buttons), up down left right (its D-pad),\n"
        "# cpad_up cpad_down cpad_left cpad_right (the Circle Pad pushed fully, for keys or buttons; the menu reads them as the left stick),\n"
        "# rstick_up rstick_down rstick_left rstick_right (the right stick pushed fully: in the menu, left and right turn the pages).\n"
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
         "trigger_threshold = " + std::to_string(d.trigger_threshold) + "\n"
         "# The menu reads both sticks (the dead zone and outer limit above apply). A stick pushed this percent of its travel counts as a push (1 to 100).\n"
         "stick_threshold = " + std::to_string(d.stick_threshold) + "\n"
         "# Steps (1/60 s) a stick held in the menu waits before it repeats (1 to 120), and the steps between repeats after that (1 to 60).\n"
         "repeat_delay = " + std::to_string(d.repeat_delay) + "\n"
         "repeat_interval = " + std::to_string(d.repeat_interval) + "\n";
    return t;
}

}  // namespace albw_input
