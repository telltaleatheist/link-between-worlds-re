// The input bindings and their config file (TOML, docs/config.md). Missing keys take the defaults, unknown keys are
// reported and ignored, a bad value keeps that key's default.
#pragma once
#include <map>
#include <string>
#include <vector>

namespace albw_input {

// The actions a binding can drive, in the order the file lists them. cpad_* are the digital Circle Pad directions (the left stick's, too), rstick_* the right stick's.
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
    int stick_threshold = 50;          // percent of a stick's travel (past the dead zone) that is a push in the menu, 1 to 100
    int repeat_delay = 24;             // steps (1/60 s) a stick held in the menu waits before it repeats, 1 to 120
    int repeat_interval = 6;           // steps between repeats after that, 1 to 60
};

InputConfig default_config();

// The tables this module reads from settings.toml; the settings layer reports every other table.
extern const char* const kInputTables[];   // "keyboard", "gamepad"
extern const int kInputTableCount;

struct TomlDoc;

// Reads only [keyboard] and [gamepad] from a parsed settings document, over the defaults. Every problem is added to
// `problems` (when not null). Keys in other tables are not this module's to judge and are left alone.
InputConfig input_config_from_doc(const TomlDoc& doc, std::vector<std::string>* problems);

// The same from a text holding just this module's tables (a convenience for tests and tools).
InputConfig parse_config(const std::string& text, std::vector<std::string>* problems);

// This module's commented section of the default settings file: the [keyboard] and [gamepad] tables.
std::string default_settings_section();

// Does this name work as a binding? (true for a key name for keyboard, a button, trigger or position for gamepad)
bool valid_keyboard_binding(const std::string& name);
bool valid_gamepad_binding(const std::string& name);

}  // namespace albw_input
