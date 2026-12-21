# Texture files: BFLIM, CTPK and BCH

`src/platform/assets/` reads the headers of the three file kinds that hold the game's textures and says, for each texture:
its name (when the file has one), format (the PICA200 codes of `texture.h`), width and height as stored, level count and
where its bytes are. It copies nothing and changes nothing; `albw_gfx::decode` (docs/texture.md) turns the bytes into pixels.
Text and numbers below are the evidence; "not checked" means what it says.

    lim_read(bytes, n, &info)           // one texture
    ctpk_read(bytes, n, &textures)      // a pack
    bch_read(bytes, n, &info)           // info.textures

## What the dump holds (US cartridge, counted locally; counts only, no game bytes)

| kind | files read | textures | where |
|---|---:|---:|---|
| BFLIM | 868 | 868 | 30 loose, 838 inside archives |
| CTPK | 25 | 50 | 1 loose, 24 inside archives (each holds two small `LA4` textures, 8x16 and 8x8) |
| BCH | 3,157 (3,136 version 0x21, 21 version 0x20) | 15,435 | 426 loose or named `.bch`, the rest unnamed inside archives |
| BCH not read | 7 (6 of version 6, 1 of version 8) | | see "BCH versions" |

**16,353 textures, 51,576 levels (35,223 below a first level), 207,479,744 pixels: every level decoded with
`albw_gfx::decode`, zero failures.** Formats: BCH ETC1A4 10,962, ETC1 3,744, L8 262, A4 204, HILO8 182, RGB565 32, LA8 23,
RGBA4 21, RGBA8 4, L4 1; BFLIM ETC1A4 481, A4 134, LA4 110, RGBA4 84, L4 32, ETC1 18, RGBA8 6, LA8 2, RGB565 1; CTPK LA4 50.
Sides run from 8 to 1,024; the commonest are 64x64 (4,178 BCH) and 32x32 (3,836). No level of any chain is smaller than 8
(the smallest is 8x8), so the rule for levels under 8 below is not exercised by the dump.

Of the 3,157 BCH files, none has overlapping texture spans, every texture's data lies inside the raw or raw-ext section, and
every texture's data starts on a multiple of 128 bytes.

## BFLIM (layout images)

No magic at the start: the texture's bytes come first and a 0x28-byte footer follows.

| at (from the footer) | what |
|---|---|
| 0 | `FLIM`, u16 byte-order mark (bytes `FF FE`, little-endian), u16 header size (0x14), u32 version (bytes `00 00 00 03`), u32 file size (the whole file), u16 block count (1), u16 |
| 0x14 | `imag`, u32 block size (0x10), u16 width, u16 height, u16 alignment (0x80), u8 **format**, u8 **flags**, u32 data size |

The data size is the file's last word; the footer starts at that size rounded up to 4. In every one of the 868 files this is
also `file size - 0x28`.

**How the game reads it (USA `003FD738`, checks in `003E6600` and `003E6680`).** Last word of the file, rounded up to 4,
gives the header; `003E6600` needs the magic, the byte-order mark `0xFEFF`, the version's top byte 3 and its next byte at
most 0 (the requested minor), a file size of at least 0x14 + 8 and at least one block; `003E6680` walks the blocks from
the header size, each next at the previous one's size, none past the header plus the file size; the block whose first word
plus `0x989E9297` is zero (`imag`) gives width (+8), height (+0xA), format (+0xE) and flags (+0xF). The game then looks the
format up in a table of 20-byte rows at `006A8864` and starts each side at the row's minimum (8) and doubles it until it holds
the width and height: that is the **stored size**, a power of two of at least 8; the shown size is the footer's. It copies
bits 2 and 3 of the flags byte into the image object (byte +9).

**Format codes (our reading of the table).** Row = code: `0 L8, 1 A8, 2 LA4, 3 LA8, 4 HILO8, 5 RGB565, 6 RGB8, 7 RGBA5551,
8 RGBA4, 9 RGBA8, 10 ETC1, 11 ETC1A4`, then rows 12 to 17 hold filler (the same values as code 0, flagged unusable), and
**`0x12` and `0x13` are the 4-bit formats**.

**Code 19 (`0x13`) is A4.** Evidence: the table's rows pair a GL-style format word with a data-type word. Code 0 (L8) is
`(0x6757, 0x1401)` and code 1 (A8) is `(0x6756, 0x1401)`: `0x6757` is luminance, `0x6756` is alpha. Code `0x12` is
`(0x6757, 0x6761)` and `0x13` is `(0x6756, 0x6761)`: the same two words with the 4-bit type, so `0x12` is **L4** and `0x13` is
**A4**. Sizes agree: 128x32 at 4 bits is 2,048 bytes, plus the 0x28 footer is the 2,088 bytes of the three `TheEnd_00` files
(one per language). albw-native's `lim_parse` reads it the same way (`0x12` L4, `0x13` A4) and our counts are 134 A4 and 32
L4 BFLIMs, in all 166. Not checked: that the words are DMP's named constants (they were not looked up in a public header).

Imag flag byte values in the dump: 4 (369 files) and 8 (499 files). The game keeps bits 2 and 3 (so 1 and 2). What they do to
the picture (a rotation or transpose of the stored image) was **not traced**; the decoded images here are as stored.

## CTPK (texture packs)

Header (0x20): `CTPK`, u16 version (1), u16 texture count, u32 texture section offset, u32 texture section size, u32 hash
section offset, u32 conversion-info offset, two reserved words. Then, from 0x20, one 0x20-byte record per texture:
u32 name offset, u32 data size (all levels), u32 data offset (from the texture section), u32 format (the PICA code), u16 width,
u16 height, u8 level count, u8 type, u16 cube direction, u32 a field of unknown meaning, u32 time stamp. After the records
come the level sizes (one u32 per level, texture after texture), then the NUL-terminated names, then the hash section (hash,
index pairs) and the conversion-info bytes; the texture section starts at the next 0x80.

In the dump's 25 packs the field at +0x18 counts up from `0x18` by one per texture (`0x18`, `0x19`). The game's own reader
settles what it is: `0x0011E4B4` reads a texture's level sizes at the file's start plus four times it, so it is the place of
the texture's first level size in words from the file's start (`0x18` * 4 = 0x60, just after the two records). Our reader
does not use it: it reads the level sizes from the table after the records, each checked against what the format and
dimensions need, and they must add up to the record's data size.
Source: the layout is the one 3dbrew and ctpktool describe, **not checked against them** (3dbrew refuses automated reads);
it was read from the dump's own packs and every rule is checked against all 25.

### How the game reads a CTPK

The .ctpk resource's slot +0x18, `0x0023480C` (src/game/graphics/render_mgr.cpp, `CtpkResource::create_`), turns a
pack into what the GPU is given, with no check of the file:

- the count at +0x06 (`0x0011E668`); for that many textures, two arrays from the load's heap: one 12-byte list of GPU
  commands each (+0xB4 its count, +0xB8 the array; `0x00103D1C` clears each) and one set of four texture units each
  (0xA8 bytes, `0x003CD3DC`; +0xBC, +0xC0);
- for each texture, its record copied (`0x0011E5E0`) and its levels and image found (`0x0011E4B4`: the level count at
  +0x14, that many level sizes copied from the place +0x18 names, into 20 words of the caller's frame; the image at the
  file's start plus the header's +0x08 plus the record's +0x08); 0x100 bytes from the heap for its commands (room 0x40);
- the first unit given the image's physical address (`0x001139F8`), the width and height, the format's low byte, kind 0
  and two bytes 0; with more than one level also 3 at +0x0C, 1 at +0x0B and the level count at +0x15;
- its commands written by `0x00563710` (at most 52 words) and their count kept.

The level sizes are copied and not used. Where the original runs on (a file read past its end, more than 20 levels
copied over the stack, more than 0x7FFF textures, no room for an array or a texture's commands, written through null),
ours stops (docs/fixes.md). The test is startup_ctpk (tests/differential/test_ctpk.py): every .ctpk in the dump is the
same 512-byte pack (two `LA4` textures, 8x16 and 8x8, one level each), so its other cases change its bytes.

## BCH (nw::h3d models and textures)

Read raw: a pointer is stored as an offset inside its section, and a relocation table says which section's base to add. The
game's loader adds them in place; here the table is **looked up** (sorted by location), so a pointer is worked out as it is
read and the buffer is never written. Layout (little-endian), checked on the dump:

- Header: `BCH\0`, u8 backward-compatibility, u8 forward-compatibility, u16 converter version, then for version 0x21: offsets
  of contents, strings, commands, raw data, raw ext and relocations, the six lengths, a length of uninitialized data and of
  uninitialized commands, u16 flags, u16 address count (0x44 bytes). Version 0x20 has no raw ext (0x3C bytes).
- Relocation entry (u32): bits 0 to 24 location (in words, but in bytes when the target is the string section), bits 25 to 28
  target, bits 29 to 31 the section the word lives in. Bases: target 0 contents, 1 strings, 2 and 3 commands, 4 to 8 raw, 9 to
  13 raw ext, 14 and 15 raw; targets 7 and 12 also set bit 31 (16-bit indices). Source sections 0 contents, 1 strings, 2 and 3
  commands, 4 to 7 raw.
- Contents: fifteen `{table pointer, count, name tree}` entries; the fourth is the textures. A texture record (0x20): three
  command blobs `{pointer, words}` (one per unit; the first is the texture's), u8 format (0x18), u8 level count (0x19), name
  pointer (0x1C).
- Command blob: pairs of `[value][header]`, header = register | byte mask << 16 | extra count << 20 | consecutive << 31, then the
  extra values, padded to an even word count. The texture's registers: **0x82** size (height bits 0 to 10, width bits 16 to
  26), **0x85** address (a raw-section offset until relocated), **0x8E** format (low 4 bits).
- Levels: level k is the base side halved k times, rounded up to a multiple of 8 and at least 8; each level's bytes follow the
  last. In the dump the next texture starts at the next 128 bytes after the end of this one's levels (6,026 gaps of exactly the
  padding to 128, 6,848 of none, 84 where two textures share data, 1 other), which is what confirms the level sizes.

Sources and disagreements. **albw-native** `native/assets/bch.c` (GPL-2.0-or-later) is the base for the header, the relocation
table and the texture record; credited in `THIRD-PARTY.md`. Where ours differs: it works on a relocated **copy**; this reads the
file itself. It takes `0x0FFFFFFF`-masked addresses and reads any texture span inside the file; ours requires the span to lie
inside the raw or raw-ext section (true for all 15,435 textures). The record's format byte and the format register agree for
every texture in the dump (0 of 15,435 differ); the record's byte is used, and the register's low 4 bits when the record's is
14 or more (the albw-native rule; no file needs it).

### BCH versions

3,136 files are version 0x21 and 21 are version 0x20, all read. **Seven are not read**: six of version 6 (two textures each in
the ones that have any) and one of version 8. The version 6 files put the texture address word in a relocation with
target 3, which every loader we have treats as the commands section; no layout for them was worked out (not checked beyond that).
albw-native rejects them as well. The game's own check in `003FCCF8` sets an error for a forward-compatibility byte under
0x21 (`003FCD74`, flag `0x4`), which covers these seven and also the 21 files of version 0x20 (forward byte 0x20); whether the
game reaches them by another route is **not checked**. Both callers of `003FCCF8` (`00233CF8`, `00234378`) ignore its result, and the 21 version 0x20 files include item models the game shows (the bee, the broken sword), so this check is not shown to keep any of the files out of the game; see docs/assets.md. Reading the 21 version 0x20 files is ours.

Four files (the `bg_WaterField_dark` set) state a raw length a few bytes past the end of the file with no data in the excess;
the section is cut to the file and counted (`cut_sections`).

### What the game's in-place rewrite touches (not done here)

From the disassembly (read, not run):

- `003FCCF8` is the entry. It refuses (sets bit 31 of its result) when the caller's destination buffers are not aligned (flag
  `0x20`: commands to 16, raw to 128, and so on), when the magic is not `BCH\0` (`0x40`), when the backward byte is over 0x21
  (`0x2`), when the forward byte is under 0x21 (`0x4`), or when bit 1 of the byte at header +0x40 (the 0x21 flag word) is
  already set (`0x8`: already relocated). It adds the header's uninitialized lengths (+0x38, +0x3C) to the section sizes and
  takes the relocation count from the length at +0x34 divided by 4. After the pass it **sets bit 1 of the byte at +0x40**
  (`003FCE40` to `003FCE48`). No other header byte is written by this function.
- `003FCE5C` is the pass over the relocation table: per entry it splits source (bits 29 to 31), target (25 to 28) and location,
  makes the location bytes unless the target is 1, reads the word, adds the target's base (a jump table at `003FCEFC` maps
  targets 0 to 13 onto five bases: 0 contents, 1 strings, 2 and 3 commands, 4 to 8 raw, 9 to 13 raw ext), and writes it back.
  Targets 0xE and above are an error. The second table at `003FCF70` has a different step for targets 5 to 8 and 10 to 14:
  they store a **physical address** (the virtual-to-physical routine at `001139F8`, shifted right by 3 for target 5), and 7 and
  12 also set bit 31. The count of such address entries is compared with the header's u16 at +0x42; a difference sets a flag.
- `003FC8DC` walks the shader table (the contents block's third entry: pointer at +0x18, u16 count at +0x1C) and builds a runtime
  object for each: names, sampler-like defaults. It does not touch texture bytes. Only its first part was read.

So an in-place rewrite changes: every relocated word (adding a base, or turning a texture, vertex or index address into a GPU
physical address), bit 31 of the 16-bit index words, and one header bit. A reader that leaves the file as it is, as this one
does, has to do the base additions on reading and never sees a physical address.

## Hostile input

Every number is range-checked before it is used, in 64-bit arithmetic (no wrap): the footer's position, block sizes, a CTPK's
section offsets and level sizes, a BCH's section offsets, relocation locations (inside their source section), content
counts (at most 65,536), table and record ranges, blob word counts, register extra counts, the data span (inside the raw or
raw-ext section), and names (inside the file, ended, 255 bytes at most). The format code must be a known one and the sides must
be a multiple of 8 and at most 1,024. A refusal clears the output. Nothing is allocated from a stated count before the count is
checked against the file.

## The local check

`tests/assets/texture_files_tests.cpp` has a `local_dump` mode (not a registered test; needs `ALBW_DUMP`): it reads every `.bch`,
`.ctpk` and `.bflim` of the dump and every such entry of every archive (by magic, or by the footer for a `.bflim` and for
nameless entries), decodes every level of every texture, and prints counts per kind, format and size and a count of failures.
It writes no pixels. Result above.

## Sources

| tag | what | used for |
|---|---|---|
| **albw-native** | `native/assets/bch.c`, `texture.c` (GPL-2.0-or-later) | BCH layout and relocation, the FLIM footer and its codes |
| **the game** | USA `003FD738`, `003E6600`, `003E6680`, table `006A8864`; `003FCCF8`, `003FCE5C`, `003FC8DC` | the BFLIM loader, the format table, what the rewrite touches |
| **the dump** | the 4,050 files above | every layout rule is checked against all of them |

## Open

- What the BFLIM flag bits 2 and 3 do to the image, and the field of unknown meaning in a CTPK record.
- The seven BCH files of versions 6 and 8, and whether the game loads the 21 version 0x20 files.
- Levels smaller than 8 (none in the dump), and cube-map and other texture types (none seen: type byte 2 in every CTPK record).
