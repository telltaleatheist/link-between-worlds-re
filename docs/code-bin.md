# code.bin from the dump

The program needs the game's `code.bin` (the music's sound tables now, more later) and gets it from the one file the player has: their decrypted dump.
There is one function for it, `albw_fs::load_code_bin` (`src/platform/fs/code_bin.{h,cpp}`); the viewer and every later program call that and nothing
else. The file is never written to disk.

## What it does

1. Finds the main NCCH in the image (`.3ds`, `.cci`, `.cia` or `.cxi`: the RomFS reader's own finder, `src/platform/fs/romfs.cpp`).
2. Refuses an image whose NCCH is not marked NoCrypto (flags byte 7, bit 2, at `0x18F`) with: "This dump is still encrypted. Dump your cartridge
   decrypted with GodMode9 and use that file." Nothing is decrypted and no key is held, here or anywhere in the program.
3. Reads the ExeFS (NCCH `0x1A0`/`0x1A4`, in media units), finds the file `.code` in its header (ten entries of name, offset, size) and reads it
   into memory (`read_exefs_file`).
4. If the exheader's flag byte (`0x0D` of the exheader at NCCH + `0x200`, bit 0) says the code is compressed, unpacks it (`blz_decompress`, the 3DS's
   reverse LZ77: the last eight bytes hold the compressed size, the footer length and the extra size). **Not checked against a real compressed
   `.code`**: the reference dump's is stored uncompressed (flag 0); the unpacker is tested on streams built by hand from the format's description.
5. Checks the size (6,455,296 bytes) and SHA-1 (`e6ab7d66ee62e879248b0660aaf38d22202e604b`), the US release, version 0 (CLAUDE.md). If they differ, a
   plain message: another title is named by its id and "only the US release (title 00040000000ec300) is supported for now"; the right title with other
   code says it is not the supported version.

Every number in the image is treated as hostile, as in the RomFS reader: ranges are checked, a truncated image or a lying size gives a message.

`--code-bin <file>` (or `code_bin` under `[viewer]`) is for developers: the file is used as it is, with no check, instead of the dump's.

## The first run and the remembered dump

With no dump given and none in `settings.toml`, the program says in one message to run it once with `--dump <your decrypted .3ds file>` or to write
the path under `[viewer]` in the settings file (whose place it prints). Once the dump is read and its code checked, the program writes the path
(made absolute) into the settings file as `dump = "..."` (`albw_settings::remember_setting`: only that line changes), so the next run needs nothing.
A dump given with `--dump` that is the one already in the settings is not written again; a `--code-bin` run is not checked and does not remember.

## The setup kit

The setup kit's 3DS reader was to be used through a general hook if it could read the ExeFS. In the kit's local checkout no 3DS, NCCH or ExeFS code
was found (searched for ncsd, exefs, .3ds, cartridge and romfs in its sources, headers and docs, 2026-12-17), so this is our reader, in
`src/platform/fs`. For the kit: an ExeFS `.code` read with the compression undone, checked against a size and SHA-1 the game supplies, would be the
general piece; the NCCH finder, the NoCrypto test and the unpacker here are what it would take.
