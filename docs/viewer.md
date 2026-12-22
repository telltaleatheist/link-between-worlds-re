# The viewer

The first program you can run: the touch screen's pages drawn from your own game dump, paged and highlighted with a controller or the
keyboard, and the game's music through the mixer. It joins the platform modules (dump reader, settings, input, clock, focus navigation, the CPU
layout renderer, the sound player) in one window. It is a check that they work together, not the game: no game code runs in it.
Code: `src/apps/viewer`. Tests: `tests/viewer` (ledger names `viewer_*`).

## Build

The program needs SDL3 (Homebrew on macOS: `brew install sdl3`), CMake and Ninja.

```
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=/opt/homebrew
ninja -C build albw_viewer
```

The program is `build/albw_viewer`. (`-DCMAKE_PREFIX_PATH` is for macOS with Homebrew; elsewhere SDL3 is found as usual.)

## Run

You bring your own game: a decrypted `.3ds` image of your own cartridge, and nothing else. The program reads the game's code (`code.bin`) from inside
the dump, in memory, and checks it is the US release (docs/code-bin.md); the music's sound tables come from it.

```
build/albw_viewer --dump /path/to/your-game.3ds
```

The first time, give the dump on the command line; once it is read and checked, its path is written to the settings file under `[viewer]`
(`dump = "..."`), and after that the program needs no arguments. You can also write the path there yourself. `--dump` wins when both are given. The
settings file is `settings.toml` in the program's folder under your user folder (`--write-dir <folder>` puts it, and everything else the program
writes, somewhere else). It is made with every default the first time; the program changes only the `dump` line, and only to remember the path. It
writes nothing else: no save, no copy of any game file.

A dump that is still encrypted is refused with a plain message (dump it decrypted with GodMode9); the program never decrypts. For developers,
`--code-bin <code.bin>` (or `code_bin` under `[viewer]`) uses that file instead of the one inside the dump, unchecked.

If the dump is missing, damaged or not this game's, a plain message says so (on the terminal, and in a message box when a window would have
opened) and the program ends. A layout or sound that cannot be read is skipped with a note on the terminal; the rest still works.

## Controls

| | Controller | Keyboard (the default bindings, `[keyboard]` in the settings) |
|---|---|---|
| Next / previous page (of the 44 bottom pages, wrapping) | R / L | the keys bound to R and L |
| Move the highlight between a page's buttons | D-pad | the keys bound to the D-pad |
| Show the highlighted button's name in the corner | A | the key bound to A |
| Play the page's open animation again | Start | the key bound to Start |
| Next streamed music track | Y | the key bound to Y |
| Next of the first 16 sequence sounds | X | the key bound to X |
| Quit | | Esc, or close the window |

`docs/input.md` has the bindings. The window title says which page it is (`n/44`, and its name). A page with no buttons shows no highlight.

- **Pages:** a page is a layout 320 pixels wide that no other layout uses as a part (`docs/touch-screen.md`). A headless run over a real dump finds
  44 of them. Parts are expanded, the page's own open animation (by the name rule in `page_targets.h`) plays when the page opens, then the rows of `shared/page_states.toml` rest the buttons' states (docs/touch-screen.md, "What a page shows when it opens") and again on Start,
  and the buttons are the page's bounding boxes, joined by `focus_nav`. Each page is drawn at 1:1 and shown at the largest whole-number scale the
  window allows, centered (`scale` under `[viewer]` fixes it).
- **Text:** each text box shows the game's message for its label, in your language (`[text] language`, `--language`; `auto` is the system's, then
  English), from the page's message file (`docs/touch-screen.md`, "The text on the pages"). Colors and waits draw nothing; a value the game fills in (a
  name, a rupee count) shows as a marker such as `{1.5}`. A box with no message keeps the layout's own default text. The font is `MessageFont.bffnt`
  (`docs/fonts.md`).
- **Music:** Y cycles through the streams in `/World/Sound/Jack.bcsar`, X through its first 16 sequence sounds; each press stops what was playing.
  Loops repeat without a seam. The volume is `volume` under `[audio]` in the settings (0 to 100), and `mute` there silences it.
- **The clock:** the program runs on the game's clock (`docs/clock.md`): fixed 1/60 s steps owed from the display clock, with a 0.25 s stall cap. The
  pad is read once per step, animation advances one frame per step, and the audio is mixed at the cadence the game's sound library counts in game time
  (about 3.4 frames of 160 samples per step).
- **Strings:** the corner text (`viewer.button`, `viewer.music`, ...) is in `shared/strings.csv`. The program looks for `strings.csv` through
  `src/platform/fs/data_files`: in the folder `ALBW_DATA_DIR` names, then beside the program, in a `shared` folder beside it or one or two levels up,
  and in `../share/albw`. `--strings <file>` overrides all of that. With no table found the overlay shows the keys. No path from the build machine is
  compiled in: `tools/check_binary_paths.py <binary>` scans a built program for the source folder, the build folder (`--also`) and the home folder, and
  the ledger test `datapath_binary_clean` does it for the viewer.

## The one-screen menu

`--menu` shows the pages as the one-screen menu instead of one at a time: Select opens it, L and R turn the pages, B closes it (docs/menu.md); the right stick turns pages and the left stick moves the highlight. On the cutscene skip page (`Cm_SkipB`) the corner shows "[X] Skip", with or without `--menu`.
It works with `--headless --script` the same way; the picture is then 400 x 260.

## Every page at once

`--headless --pages [--dump-png <folder>]` draws every page after its open animation (pictures named `NN_<page>.png`) and prints one line per page with its
text counts (`message`, `marker`, `only_marker`, `empty_message`, `default`, `no_text`) and a `no message:` line for each label no message holds, then the
totals. That is how the counts in `docs/touch-screen.md` were made.

## Headless (for tests)

```
SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy build/albw_viewer --headless --frames 120 --script keys.txt --dump-png out/ --write-dir scratch/ --dump game.3ds
```

No window and no sound device. It runs `--frames` steps on the clock with scripted presses, writes a picture of each `shot` frame and of the last frame
to the `--dump-png` folder (`frame_NNNNN.png`), and prints one line: frames, steps, page, focus, the shown name, the music, the audio frames made and
the loudest sample. The script is one press a line, `<frame> <button>`, the button being `L R UP DOWN LEFT RIGHT A B X Y START SELECT`, or `shot`; a number after it holds the button for that many steps (`62 RSTICK_RIGHT 40`), and
`LSTICK_UP`, `LSTICK_DOWN`, `LSTICK_LEFT`, `LSTICK_RIGHT` and the same with `RSTICK_` push a stick fully for the steps given (one, if none). `#` starts a comment. An agent never runs the windowed program: only this mode, with the dummy drivers.

## Tests

`tests/viewer/viewer_tests.cpp`, through the ledger as `viewer_pages`, `_focus`, `_refusals`, `_music`, `_headless`, `_args`, `_text`, `_map_marks` (how many Maiamai and heart pieces the map marks, and how many of them at a door, over the player's own dump), `_map_doors` (which door a thing in a cave is marked at) and `_room_music` (the room's music over the player's own dump: ALBW_DUMP and ALBW_CODE_BIN) (labels, parts, markers and the language fallback, on a made-up message file and map) (and `datapath_finder`, `datapath_binary_clean` for the data-file lookup). Every dump is made up
in the test but the room music's (`tests/viewer/maker.h`: a made-up RomFS with one page archive of one layout, and a sound archive with one stream, one wave and one
sequence, built by the sound tests' own builders), so no game byte is in the repo. They check the page order and wrapping, the highlight and the
d-pad, the name overlay, the refusals (missing, damaged and wrong dumps, a damaged layout skipped), the music (refused without sound tables, a
stream heard, the audio cadence), and the headless run end to end (frame and step counts, scripted input, pictures written).

Not checked by the tests: a real window, a real audio device, a real controller; the pages with a real dump beyond the headless run's page count
and a look at some of its pictures; the music on a real dump beyond a headless run hearing a nonzero signal.

## Our HUD

`--hud` draws our HUD (hearts, the rupee counter, the energy gauge and the X and Y items) over a stand-in game view, 400 by 240, from the game's own art (docs/hud.md). With `--menu` too, the HUD is under the menu: hidden while it is open, or dimmed (shared/hud.toml, `under_menu`). Where each element sits is in shared/hud.toml.

The pad changes the HUD's values so every state can be seen (with `--menu`, these work while the menu is closed): D-pad up and down, a quarter heart; D-pad left and right, the hearts held (1 to 20); A and B, one rupee; R and L, a hundred; X and Y, a tenth of the gauge; Start, the large gauge; the left stick, the X item (left and right) and the Y item (up and down).

## A room behind the HUD and the menu

`--scene <stage> [room]` draws a room from your copy under the HUD (it turns the HUD on) and the menu, instead of the solid stand-in color: the
stage's static models and Link, through the game's camera, drawn once and kept. A room that cannot be drawn falls back to the stand-in color with a
note on the terminal. `docs/scene.md` says how a room is chosen, what is left out and what is a stand-in.

### The room's music

The room also **plays its music**, the name the game's own code chooses for it (`0x005382AC`, docs/sound.md, "The room's music, ported"), started
through the sound player. A room the game chooses nothing for, or a stage that is not in the game's Mapdata, plays nothing and says so on the terminal. The
headless summary adds a line, `room music: <name>` or `none`. `--music-counts` (developers) prints, instead, how many scenes of the dump that have an
archive choose a name and how many choose none.

The choice is asked of the game's own objects, stood up once per run over the player's dump (`src/apps/viewer/game_side.h`):

- main's start-up as the game program runs it (`albw::runStartUp`, `0x00100F68` to the framework's run): the heaps, the resource root, the sound system;
- the audio task's prepare (`0x004A081C`), which opens the sound archive, in a 6 MB task heap (`0x600000`, from `0x00588054`) made as the task manager
  makes one (`0x0049CEC8`) in the first root heap; its parameter the sound system's links, as the root task presets it;
- `Mapdata.byaml` read into the Mapdata object at `0x0070C8E0` by the game's own reader (`0x004AB7F0`, docs/assets.md, "The game's own reader");
- the save object at `0x0070B728` with **a new file's flags: all clear.** A new game clears the slot's flags (`SaveSlot::newGame` `0x001DF478`, at
  `0x001DF564`), the save object is made with its flags cleared (`0x004CD6EC`, at `0x004CD780`) and the load copies the slot's into it (`0x004C3A70`,
  at `0x004C3AC8`), so a fresh file has none set;
- the save data at `0x00711DE8` (`0x004C3914`) as a new game makes it (`0x0029386C`), which a course's read looks at first (docs/stages.md);
- no Link and no race object: the choice tests both for null before every read of them and takes the ways with none (docs/sound.md, "The room's music,
  ported").

The map page's courses are read by the same game's side, the first time each world is shown (`game_course`, `0x001BAD4C`): the stages' origins and how many Maiamai there are.
When it cannot run, the page says so and has no markers.

The game's side does not play: the viewer's own player does. The sound library tests (`tests/audio/game_sound_library_tests.cpp`) stand up only main's
start-up on the SDK's stand-ins and open the library themselves, so they keep their own two lines rather than this helper.
