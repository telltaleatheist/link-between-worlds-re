# code.bin from the dump

The program needs the game's `code.bin` (the music's sound tables now, more later) and gets it from the one file the player has: their decrypted dump.
There is one function for it, `albw_fs::load_code_bin` (`src/platform/fs/code_bin.{h,cpp}`); the viewer and every later program call that and nothing
else. The file is never written to disk.

## What it does

1. Opens the image (`.3ds`, `.cci`, `.cia` or `.cxi`) with the setup kit's 3DS reader (`rekit::ds::Dump`, `extern/re-setup-kit`). It tells an encrypted dump
   from a plain one by the hashes in the NCCH header and refuses an encrypted one with the kit's message ("This dump is encrypted, or damaged. Decrypt it
   on your own 3DS with GodMode9, then pick it again."). Nothing is decrypted and no key is held, here or anywhere in the program.
2. Takes the kit's `exefs/code.bin`: the ExeFS's `.code` with the compression already undone when the exheader says it is compressed (the kit does that;
   the reference dump's is stored uncompressed).
3. Checks the size (6,455,296 bytes, before reading it) and SHA-1 (`e6ab7d66ee62e879248b0660aaf38d22202e604b`), the US release, version 0 (CLAUDE.md). That
   check is ours, a rule of this game. If they differ, a plain message: another title is named by its product code, region and id ("CTR-P-BZLP, Europe,
   title ...", from the kit's Info) and "only the US release (title 00040000000ec300) is supported for now"; the right title with other code says it is
   not the supported version.

The ranges, truncated images and lying sizes are the kit's to check; a damaged image gives a message, not a crash.

`--code-bin <file>` (or `code_bin` under `[viewer]`) is for developers: the file is used as it is, with no check, instead of the dump's.

## The first run and the remembered dump

With no dump given and none in `settings.toml`, the program says in one message to run it once with `--dump <your decrypted .3ds file>` or to write
the path under `[viewer]` in the settings file (whose place it prints). Once the dump is read and its code checked, the program writes the path
(made absolute) into the settings file as `dump = "..."` (`albw_settings::remember_setting`: only that line changes), so the next run needs nothing.
A dump given with `--dump` that is the one already in the settings is not written again; a `--code-bin` run is not checked and does not remember.

## The setup kit

The kit is a git submodule at `extern/re-setup-kit`, pinned to one commit of its `main`; CMake builds only the parts the programs link: `rekit_3ds` and the
core library under it for `albw_fs`, and the setup screen for `albw_native` (docs/setup.md). The viewer has none of the setup. The test programs that
read a dump compile `ds_dump.cpp` and `hash.cpp` alone, with `tests/fs/kit_names.cpp` for the one function those call in the kit's `files.cpp`.
Our own ExeFS reader and unpacker were removed when the kit's was found. Nothing in the kit is changed here: a change it needs is written up for the kit's owner.
