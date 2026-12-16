# Config files

**Format: TOML** (chosen 2026-12-16, ALBW-33; no format was set before). People edit these files by hand, so each is
commented, and the rules are the playbook's: an unknown key is reported and ignored, a missing key takes its default, a
bad value keeps that key's default and is reported. A file that cannot be read at all gives the defaults.

Why TOML: it allows comments, has real lists (a key with several bindings), reads without quoting rules to learn, and
needs no library here (`src/platform/input/toml_lite.cpp` reads the small part we use: `[tables]`,
`key = "text" | whole number | true | false | ["a", "b"]`, and `#` comments). albw-native's own input file is a
custom `key = value` format; ours is TOML so other settings can share the format.

Paths are not fixed in code: the program that uses a module passes in the file's path (the per-user folder comes from
SDL's per-user path when the game is wired up). A missing file means defaults; `write_default_config(path)` writes the
commented default file once and never overwrites a file that exists.

## input.toml (src/platform/input)

The full commented default is written by `default_config_text()`; this is what it holds.

| table | key | meaning | default |
|---|---|---|---|
| `[keyboard]` | `a b x y l r zl zr start select` | the 3DS's buttons; one key name or a list | X Z S A Q W E R Return, Right Shift |
| `[keyboard]` | `up down left right` | the 3DS's D-pad | I K J L |
| `[keyboard]` | `cpad_up cpad_down cpad_left cpad_right` | the Circle Pad pushed fully | the arrow keys |
| `[gamepad]` | the same action names | button names, by position | see below |
| `[gamepad]` | `circle_pad` | which stick: `"left"`, `"right"`, `"none"` | `"left"` |
| `[gamepad]` | `deadzone` | percent of travel read as centered, 0 to 99 | 15 |
| `[gamepad]` | `outer` | percent of travel that already counts as full, 1 to 100 | 95 |
| `[gamepad]` | `trigger_threshold` | percent of a trigger's travel that presses ZL or ZR, 1 to 100 | 50 |

Keyboard names are SDL's key names (`SDL_GetScancodeFromName`). Gamepad names: `east south west north` (the face
buttons **by position**), `leftshoulder rightshoulder lefttrigger righttrigger start back guide leftstick rightstick
dpup dpdown dpleft dpright` and the other names SDL knows. An empty list `[]` leaves an action unbound.

Gamepad defaults: A = `east`, B = `south`, X = `north`, Y = `west`, L and R = the shoulders, ZL and ZR = the triggers,
Start = `start`, Select = `back`, the D-pad = the D-pad, the Circle Pad = the left stick. The right stick and the other
buttons are unbound; the one-screen menus (ALBW-14) will take some.

No text in these files or in the module is shown to a player: the comments in the written file are for the person
editing it. Anything the game later shows about input goes in the string table.

## clock.toml (src/platform/clock)

| table | key | meaning | default |
|---|---|---|---|
| `[clock]` | `stall_cap_ms` | the most real time one drawn frame can add to the game's owed time, so a stall (a debugger, a dragged window, a sleeping laptop) does not make the game race to catch up; 17 to 5000 | 250 |

`default_clock_config_text()` gives the commented file. The same rules: an unknown key is reported and ignored, a bad
value keeps the default.
