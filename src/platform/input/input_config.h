// The input bindings and their config file (TOML, docs/config.md). Missing keys take the defaults, unknown keys are
// reported and ignored, a bad value keeps that key's default.
#pragma once
#include <map>
#include <string>
#include <vector>

namespace albw_input {

// The actions a binding can drive, in the order the file lists them. cpad_* are the digital Circle Pad directions.
extern const char* const kActionNames[];
extern const int kActionCount;

struct InputConfig {
    // action name -> bindings (any one held triggers it). Keyboard: SDL key names ("X", "Return", "Right Shift").
    // Gamepad: "south" "east" "west" "north" (by position), SDL's button names ("start", "back", "dpup",
    // "leftshoulder", ...), "lefttrigger", "righttrigger".
    std::map<std::string, std::vector<std::string>> keyboard;
    std::map<std::string, std::vector<std::string>> gamepad;
    std::string circle_pad = "left";   // the gamepad stick that is the Circle Pad: "left", "right" or "none"
    int deadzone = 15;                 // percent of full deflection that reads as centered, 0 to 99
    int outer = 95;                    // percent of full deflection that already counts as full, 1 to 100
    int trigger_threshold = 50;        // percent of trigger travel that presses ZL or ZR, 1 to 100
};

InputConfig default_config();

// Parses a config file's text over the defaults. Every problem is added to `problems` (when not null).
InputConfig parse_config(const std::string& text, std::vector<std::string>* problems);

// Reads a file; a missing file gives the defaults and no problem.
InputConfig load_config(const std::string& path, std::vector<std::string>* problems);

// The commented default file's text, and writing it (false when the file cannot be written; an existing file is
// never overwritten: false with `problems` saying so).
std::string default_config_text();
bool write_default_config(const std::string& path, std::vector<std::string>* problems);

// Does this name work as a binding? (true for a key name for keyboard, a button, trigger or position for gamepad)
bool valid_keyboard_binding(const std::string& name);
bool valid_gamepad_binding(const std::string& name);

}  // namespace albw_input
