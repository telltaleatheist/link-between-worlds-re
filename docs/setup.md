# The player's copy of the game

The program needs the player's own decrypted dump (docs/code-bin.md says which). The setup kit (`extern/re-setup-kit`, its DESIGN.md)
finds it, asks for it, remembers it and answers a launcher; `src/app/game_copy.*` is what the kit is told about this game, and
`src/app/setup.*` runs it. Nothing is ever fetched, and no text says where a game could be got: the player's dump is the only way in.

## A start

1. `ALBW_DUMP`, when set, is used as it is: a developer's.
2. The file the setup remembers (`setup-kit-own-file.txt` in the player's folder), if it is still the same file. A dump is one file
   of 700 MB or more, so it is read where the player keeps it and never copied or written.
3. Else the copy in `install/` in the player's folder: a dump that was inside a `.zip`, `.7z` or other archive, or one the player asked to have
   copied. It is named `game` with the dump's own ending.
4. Else the setup screen. It first looks for a dump by itself: files ending in `.3ds`, `.cci`, `.cxi` or `.cia` in
   Downloads and the folders in it, and on Windows and Linux in the Desktop and Documents too and on USB drives (a Mac asks the player
   about each such place, so there it is Downloads alone). A right one is used at once. With none, the player picks: in the system's file window, or in the
   kit's own list when a controller is in use or there is no desktop.

The code in the dump is checked at every start (its size and SHA-1). The rest of the dump is checked by the headers' hashes only, so a
dump damaged in the middle of its files is not noticed at the setup.

A run nobody is at (`--hidden`, or SDL's dummy or offscreen video) never opens the screen: it says that no copy is set up and ends
with 1. The player closing the setup screen ends the program with 0.

## What is said of a wrong file

Each is a row of `shared/strings.csv`: still encrypted (`setup.encrypted`), the game from another region (`setup.other_region`), another game
(`setup.other_game`), the right release with another program (`setup.other_version`), or not a readable dump (`setup.damaged`). A dump
inside an archive gets the same words. The screen's other words are the kit's own, in English.

## The command line

| option | what it does |
|---|---|
| `--status` | one line of JSON: whether a copy is set up, and what this program answers |
| `--setup` | the setup screen, then the end; 0 ready, 1 the player closed it, 2 it failed |
| `--setup --then-play` | the same, then the game |
| `--setup --describe`, `--search`, `--look <file>`, `--install <file>` | the setup without a screen, JSON lines (the kit's DESIGN.md, "The launcher contract") |
| `--windowed`, `--window WxH`, `--nosound`, `--hidden`, `--write-dir <folder>`, `--ready-file <file>` | how to play; the last is made when the first picture is shown |
| `--picture <file.png>` | the last picture, saved at the end |
| `--version`, `--help` | |

An option it doesn't know stops the program with 2. `--status` names `vulkan` in `needs` on Linux only, where the renderer has nothing
else to draw with; a launcher then checks for it before it starts the game.

`--update`, `--uninstall`, `--controls` and `--setup --configure` are not answered, and `--status` doesn't offer them.

## The look

The setup screen is drawn with `shared/setup/theme.json` and the fonts and sounds beside it, built into the program (`REKIT_FAMILY_THEME` in
`CMakeLists.txt`).

## Checks

`setup_*` in `tests/differential/test_setup.py`, on dumps made from nothing. The kit's screen has its own checks, driven by `REKIT_SETUP_*`
(`rekit/sdl/setup_screen.h`); they work here too, with `REKIT_PLACES` naming a folder that stands in for the player's.
