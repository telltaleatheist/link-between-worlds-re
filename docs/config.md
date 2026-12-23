# Config files

**Format: TOML** (chosen 2026-12-16, ALBW-33; no format was set before). People edit these files by hand, so each is
commented, and the rules are the playbook's: an unknown key is reported and ignored, a missing key takes its default, a
bad value keeps that key's default and is reported. A file that cannot be read at all gives the defaults.

Why TOML: it allows comments, has real lists (a key with several bindings), reads without quoting rules to learn, and
needs no library here (`src/platform/input/toml_lite.cpp` reads the small part we use: `[tables]`,
`key = "text" | whole number | true | false | ["a", "b"]`, and `#` comments). albw-native's own input file is a
custom `key = value` format; ours is TOML so other settings can share the format.

## One file: settings.toml (src/platform/settings)

The player has **one** settings file, `settings.toml`, with a table per module: `[keyboard]` and `[gamepad]` (input),
`[clock]`, `[audio]`, and later `[video]` and others as those modules arrive. "Stupid simple" (m1) means one place to
look.

- **Each module reads only its own tables** from the parsed document (`input_config_from_doc`, `clock_config_from_doc`)
  and judges only the keys inside them: a key it does not know in its own table is reported and ignored; another
  module's table is left alone.
- **A table nobody owns is reported once** (`document_problems`), however many keys it holds or times its header
  appears; a sub-table counts under its first name (`[extras.deeper]` is `[extras]`). A key outside any table is
  reported too. Modules register their tables in `builtin_sections()`; a module that arrives adds a line there and its
  own `default_settings_section()`.
- **The default file is put together from each module's section** (`default_settings_text`): a header comment, then each
  module's commented section in order. `write_default_settings(path, text)` writes it only when no file exists and never
  overwrites one (the check and the write are two steps, so the file is not created atomically). A missing file is an empty document, so every module takes its defaults (`load_settings_file`).
- Paths are UTF-8 everywhere and the files are opened through SDL, so a Windows user name with non-ASCII letters works.
- Paths are not fixed in code: the program passes the file's path in (the per-user folder comes from SDL's per-user path
  when the game is wired up).
- The old per-module files (`input.toml`, `clock.toml`) never shipped; there is nothing to migrate.

The input and clock sections below describe the tables each module owns.

## [keyboard] and [gamepad] (src/platform/input)

The commented section is `default_settings_section()` in the input module; this is what it holds.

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

## [clock] (src/platform/clock)

| table | key | meaning | default |
|---|---|---|---|
| `[clock]` | `stall_cap_ms` | the most real time one drawn frame can add to the game's owed time, so a stall (a debugger, a dragged window, a sleeping laptop) does not make the game race to catch up; 17 to 5000 | 250 |

`default_settings_section()` in the clock module gives its commented section. The same rules: an unknown key is
reported and ignored, a bad value keeps the default.

## [video] (src/platform/gfx/renderer/video_config)

| table | key | meaning | default |
|---|---|---|---|
| `[video]` | `window_width` | the window's width when the game starts, 400 to 16384 | 800 |
| `[video]` | `window_height` | its height, 240 to 16384; the picture keeps its shape, with black beside it when the window has another | 480 |
| `[video]` | `fullscreen` | `true` fills the whole screen | `false` |
| `[video]` | `vsync` | `true` shows each picture with the screen's refresh, so it never tears; `false` shows it a little sooner | `true` |

## [console] (src/platform/system/console_settings)

The 3DS's own system settings, which the game reads through nn::cfg when it starts (docs/fixes.md). The defaults are
what a US console gives this US copy, so nothing here needs setting.

| table | key | meaning | default |
|---|---|---|---|
| `[console]` | `language` | the console's language: `japanese`, `english`, `french`, `german`, `italian`, `spanish`, `chinese`, `korean`, `dutch`, `portuguese`, `russian` or `chinese_traditional`. This copy has English, French and Spanish and shows English for any other | `"english"` |
| `[console]` | `user_name` | the console's user name, up to 10 characters (longer is cut and reported) | `"Link"` |
| `[console]` | `region` | 0 Japan, 1 the Americas, 2 Europe, 3 Australia, 4 China, 5 Korea, 6 Taiwan | 1 |
| `[console]` | `country` | the console's country code, 0 to 255 | 49 (the United States) |
| `[console]` | `state` | the console's state or province code, 0 to 255 | 0 |
| `[console]` | `eula_accepted` | whether the console's user agreement was accepted | `true` |
| `[console]` | `parental_restriction` | bit 5 of the console's parental restrictions | `false` |
| `[console]` | `stereo_camera` | the console's stereo camera settings (nn::cfg block 0x50005): eight numbers in one quoted string, separated by spaces. Anything else keeps the default and is reported. The stereo cameras' set-up uses the fifth; what reads the others (four more places in the code) is not checked yet. The one-screen port draws no stereo. The default is the values commonly quoted for the block, not checked against a console | `"62.0 289.0 76.80 46.08 10.0 5.0 55.58 21.57"` |

`console_default_settings_section()` gives its commented section. The same rules: an unknown key is reported and
ignored, a bad value keeps the default.

## [audio] (src/platform/audio)

| table | key | meaning | default |
|---|---|---|---|
| `[audio]` | `volume` | percent of full amplitude, 0 to 100 | 100 |
| `[audio]` | `mute` | `true` silences the game without changing the volume | `false` |
| `[audio]` | `target_ms` | sound kept ready before playing starts, 10 to 1000 | 50 |
| `[audio]` | `max_ms` | the most sound that may wait before the oldest is dropped, 20 to 5000, at least `target_ms` + 20 | 250 |

`default_settings_section()` in the audio module gives its commented section; `docs/audio.md` explains the buffer policy.

## [mods] (src/platform/fs)

| table | key | meaning | default |
|---|---|---|---|
| `[mods]` | `enabled` | `false` looks in no mod folder and plays the game's own files | `true` |
| `[mods]` | `folders` | a list of extra mod folders, the first winning; a relative one is taken from the folder holding `settings.toml`; a folder that is missing is logged once and skipped | `[]` |

The per-user `mods/romfs` folder is always looked in first while `enabled` is true. `docs/mods.md` is the player's page.

## [viewer] (src/apps/viewer)

The viewer program only (`docs/viewer.md`): `dump` (the game dump's path), `code_bin` (the code.bin's path) and `scale` (0 sizes the picture to the window,
1 to 8 fixes it). The game itself does not read this table. The viewer's `[text]` table has `language` (`auto`, or `English`, `French`, `Spanish`, ...: the language of the game's text; a language the dump lacks falls back to English).

## The string table: shared/strings.csv (src/platform/text)

Every piece of text we write (menus, options, the HUD, setup, messages) lives in `shared/strings.csv`; code refers to
the key, never the text.

- **UTF-8 CSV**, opened in any spreadsheet app and diffed in git. Columns: `key`, `context` (a note for translators: where
  it appears, what a placeholder is), then one column per language, `en` first. A spreadsheet app may write a
  byte-order mark and CRLF line ends; both are read.
- **Quoting** is standard CSV: a field with a comma, a quote or a newline is in double quotes, a quote inside is doubled.
- **Lookup** (`StringTable::get`): the requested language; if that cell is empty or the language has no column, `en`;
  if that is empty too, **the key itself**, so a missing string shows on screen instead of hiding.
- **Placeholders** are named, `{count}`, filled by `format(key, {{"count", "3"}})`, so a translation can reorder them. A
  name with no value is left as written (the gap shows); `{{` and `}}` are literal braces.
- A repeated key keeps the first and is reported; a row with no key is skipped and reported; a file with no `key` column
  is refused.
- **The game's own dialogue never goes here.** It is the game's data, read from the player's copy. Whether a fan
  translation of it may ship is decided per project.
- Today the file holds one example row (`example.items_found`) that shows the format; delete it when the first real
  string is added.
