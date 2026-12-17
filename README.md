# A Link Between Worlds for PC (unofficial)

An unofficial PC port of *The Legend of Zelda: A Link Between Worlds* (Nintendo 3DS, 2013), built by decompiling the
game's code and rewriting it as readable C/C++ that plays the same as the original. It runs from **your own copy** of
the game. This project is not made by or affiliated with Nintendo.

## Status

**Groundwork. It is not playable yet.** The matching decompilation this project grew from covers 19,028 of the game's
26,009 functions. The rest of the game's logic, the
platform layer (graphics, sound, controllers) and the setup that finds your copy are still to be written.

## What I'm aiming for

- The game's logic decompiled and play-identical: same rules, timings and quirks. No emulation, no recompilation.
- Playable on Windows, macOS and Linux, with a controller.
- One screen: a proper HUD, with what the 3DS's touch screen showed turned into menus.

## What you need

Your own copy of the game, dumped from your own 3DS and **decrypted** (the US or the European release).
This project contains no game files, no keys and no firmware, and it never decrypts anything.
Decrypt your dump on your own 3DS with GodMode9, then check it:

```
python3 tools/dump_check.py YourGame.3ds --extract-code code.bin
```

`tools/dump_check.py` verifies a decrypted `.3ds`, `.cci` or `.cia` file, reports its title, region and version, and
extracts `code.bin`. It refuses an encrypted dump.

## For contributors

Upstream's decompilation is a pinned submodule in `extern/albw-decomp-ai`: fetch it with `git submodule update --init`
(docs/upstream.md). Its matching workflow (checking a source against the original's bytes with its `tools/fn.py`) is
described in its `docs/LESSONS.md`, and needs your own `code.bin` and your own armcc 4.1 compiler (neither is
included). Changes to the original's behavior are listed in `docs/fixes.md`; what I find along the way goes in
`docs/discoveries.md`.

## Credits

- **[albw-decomp-ai](https://github.com/7akeem0/albw-decomp-ai)** by 7akeem0 and its contributors, with matches
  from the forks by matthis ([mmaupas](https://github.com/mmaupas/albw-decomp-ai)) and
  [Zamanax](https://github.com/Zamanax/albw-decomp-ai): the matching decompilation this repository builds on, kept in `extern/albw-decomp-ai`.
  It drew on [rickfay/albw-decomp](https://github.com/rickfay/albw-decomp),
  [ShiromiyaG/Solstice](https://github.com/ShiromiyaG/Solstice), [open-ead/sead](https://github.com/open-ead/sead),
  [zeldaret/oot3d](https://github.com/zeldaret/oot3d), [3dsdecomp/asm-differ](https://github.com/3dsdecomp/asm-differ)
  and [Ghidra](https://github.com/NationalSecurityAgency/ghidra).
- **[albw-native](https://github.com/spacestate1/albw-native)** by spacestate1: a native port built on that decomp.
- **[A Link Between Screens](https://github.com/gminustwo/albs)** by gminustwo: a one-screen presentation of the game.

## License

GNU General Public License, version 2 or (at your option) any later version (`LICENSE`). The code that came from albw-decomp-ai keeps its MIT notice
(`LICENSE-UPSTREAM-MIT`); see `THIRD-PARTY.md`. The game, its code and its assets belong to Nintendo and are not
included.
