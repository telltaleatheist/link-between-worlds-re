# Inside the dump: file types, archives and compression

What the player's own dump holds, and the readers for its containers (`src/platform/fs/yaz0.*`, `sarc.*`, and the archive
paths in `game_files.*`). The survey was run once on a US cartridge dump, locally; **only counts are written here**, no
game bytes and no file names beyond extensions. A path that runs into an archive opens like any other path.

    GameFiles::open("/Actor/Foo.szs/some/name.bin")     // the file `some/name.bin` inside the archive Foo.szs

## What the dump holds (1,342 files in the RomFS)

| extension | files | bytes | what it is (by its first bytes) |
|---|---:|---:|---|
| .bcstm | 141 | 365,244,928 | `CSTM` streamed sound (read: `docs/sound.md`) |
| .szs | 380 | 255,069,284 | **Yaz0-compressed SARC archive**, every one |
| .bch | 426 | 37,032,572 | `BCH` 3DS model/texture container |
| .bcsar | 1 | 29,396,396 | `CSAR` sound archive (read: `docs/sound.md`) |
| .byaml | 334 | 5,157,716 | `YB` binary YAML (data) |
| .arc | 16 | 4,625,860 | plain (uncompressed) **SARC** archive |
| .bcma | 1 | 933,849 | `darc` archive (not read yet) |
| .cfa | 1 | 958,464 | not identified |
| .bflim | 30 | 523,440 | texture image; **no leading magic**, the `FLIM` footer is the last 0x28 bytes |
| .csv | 10 | 74,390 | text |
| .bsm | 1 | 1,788 | `DVLB` shader binary |
| .ctpk | 1 | 512 | `CTPK` texture pack |

**Compression: Yaz0 and nothing else.** All 380 `.szs` files start with `Yaz0` and each decompresses to a SARC; no other
compression magic was found loose, and none inside the archives.

## Inside the archives

396 archives (380 Yaz0 + 16 plain) hold **8,217 files**, 521,690,195 bytes decompressed (largest archive 6,711,848).

- **No archive holds another archive.** (Nested archives found: 0.) So one level of archive is enough.
- All archives are little-endian with hash key 0x65; every stored hash is the hash of its stored name (mismatches: 0).
- **5,624 of the 8,217 files have no name** in the archive: the SFAT node's attribute word is 0 and only the hash is
  kept (2,593 have a name). A nameless file is found by the hash of the name asked for, as the game does; it is never
  listed.
- No name holds a byte of 0x80 or more, so the signed-byte rule of the hash (below) is **not exercised by the real
  data**; it follows the sources and is tested with made-up names.

| kind (by first bytes, inside archives) | files | bytes |
|---|---:|---:|
| `BCH` model/texture (named or not) | 2,738 (17 of them named `.bch`) | 459,442,316 |
| `.bflim` (footer only) | 838 | 3,294,416 |
| KCL collision (`0x3C000000`, named or not) | 921 | 39,034,758 |
| message files (`MsgS`, `MsgF`, `MsgP`) | 1,936 | 8,387,920 |
| `.bflan` `FLAN` layout animation | 907 | 678,924 |
| `.bflyt` `FLYT` layout | 147 | 499,468 |
| `.byaml` binary YAML | 681 | 731,776 |
| `CTPK` texture pack | 24 | 12,288 |
| `SPBD`, `FFNT` (font), `SLNK`, `eflk`, `Acto`, `DVLB`, `Demo`, and two of no known magic | 25 | 9,154,734 |

Textures reachable once the archives open: **2,738 BCH inside archives + 426 loose, 838 BFLIM inside + 30 loose, 24
CTPK inside + 1 loose.** The local check (below) finds them by magic and footer, not by name.

## The readers

### Yaz0 (`yaz0.h`)

Header: `Yaz0`, the uncompressed size as a **big-endian** u32 at 4, eight reserved bytes (not looked at), 16 in all. Then
groups of one flag byte and the items it covers, **bit 7 first**: a set bit is one literal byte; a clear bit is a
back-reference of two bytes `N DD`: distance = (`N & 0xF` `DD`, 12 bits) + 1, length = (`N >> 4`) + 2; when that nibble is
0 a third byte follows and the length is that byte + 0x12 (18 to 273). Copies may overlap (a distance smaller than the
length repeats bytes just made).

Hostile input: the stated size is checked against the caller's limit, **and against what the input could possibly make**
(a flag byte with eight three-byte matches is 25 bytes for 2,184 output bytes, so a stream of n body bytes makes at most
(n / 25 + 1) x 2,184); a larger stated size is refused before anything is allocated. A truncated stream, a back-reference
before the start and a match that runs past the stated size are refused; the output is cleared on any error.

**Where ours departs from the game, on purpose.** The game's decompressor (USA `00115E38`) copies by the same rules, but it
does not check a back-reference before the start or a match running past the end; the only check around it is on entry
(`00492F80` to `00492FB8`: the magic `Yaz0` and the stated size against the destination buffer). Real data never triggers
either case (zero failures over all 380), so refusing them changes nothing in play. Not checked in the disassembly: what the
game does with the last item when it runs a few bytes past the end (not needed: ours refuses it).

### SARC (`sarc.h`)

Layout (all numbers in the byte order of the BOM; `FE FF` = big-endian, `FF FE` = little):

| at | what |
|---|---|
| 0 | `SARC`, header size u16 (0x14), BOM u16, file size u32, **data offset** u32, version u16 (0x100), u16 |
| 0x14 | `SFAT`, header size u16 (0xC), **file count** u16 (at most 0x3FFF), **hash key** u32 (0x65) |
| 0x20 | nodes, 16 bytes each, sorted by hash: name hash u32, attributes u32 (high byte 1 = has a name, low 24 bits = the name's offset in words from the name table's start), data begin u32, data end u32 (both from the data offset) |
| then | `SFNT`, header size u16 (8), u16; names NUL-terminated, each padded to 4 |
| data offset | the files |

The name hash is `h = h * key + (signed byte)` over the name's bytes, as a u32 (wraps). A file's name is its full path
inside the archive, with `/`.

Refused: a wrong magic, header size, BOM, SFAT or SFNT magic or size, a count over 0x3FFF, tables past the end, a stated
file size over the data given or under a header, a data offset inside the tables or past the end, a file that ends before
it begins or runs past the end of the archive (computed without wrapping), attributes with an offset but no name flag, a
name outside the name table or with no end, a name that is empty, holds a control character or `\`, or has an empty, `.`
or `..` part, two files with one name, and **two files that share bytes** (touching, or empty ones, are fine). A hash
collision (two names, one hash) is handled: the name table decides. Bytes after the stated file size are ignored.

Lookup by name is exact (letter case counts), a leading `/` is optional. A name that is not in the table but whose hash
matches an unnamed file finds that file (the first, if several unnamed files share the hash).

## Through `GameFiles`

A path is looked up as a plain file first (mods, then the dump). If nothing is there, the longest prefix that is a plain
file is read as an archive (Yaz0 if it starts with `Yaz0`, then SARC) and the rest is the name inside. So:

- **A mod can replace a whole archive** by holding a file of the same path; its archive replaces the dump's entirely
  (the dump's other files in it are not seen). Replacing one file inside an archive is a later story.
- A mod archive that is not Yaz0 or SARC, or does not parse, or lies about its size, is logged once and the dump's
  archive is used. A file that is not an archive has nothing under it.
- `is_file`, `is_dir`, `exists`, `list` and `open` all work inside an archive. The archive file itself still opens as a
  plain file. `list` shows the named files and the folders between their `/`s; nameless files are never listed.
- One level only: an archive inside an archive is not read (none exist in the dump).
- Eight archives are kept open at once (the most recently used); an archive over 256 MiB, compressed or not, is refused.
- `..` never reaches into an archive (the path splitter refuses it before anything looks).

## The local check

`tests/fs/archive_tests.cpp` has a mode that is **not a registered test and never committed with a dump**: with
`ALBW_DUMP` set to a dump, `archive_tests local_dump` opens every `.szs` and `.arc`, decompresses, lists, opens every named
file through `GameFiles` and prints counts only. Result on the reference dump: 396 archives (380 Yaz0), **0 failures**,
8,217 files inside (5,624 unnamed), 725 top-level entries listed, 2,593 named files opened through `GameFiles`, 521,690,195
bytes decompressed; BCH 2,738, CTPK 24, BFLIM (footer found) 838 reachable inside.

## BYAML, and which files nothing reaches

`tools/byaml.py` reads BYAML for our own tools; it is not part of the program (the game parses BYAML itself: "The game's own
reader" below). Layout and sources are in the file's header. All 1,015 BYAML files in the dump (334 loose, the rest inside
archives: 673 actor profiles, and others) are **version 1, little-endian**, and every one reads; names and counts only are kept
here. Tests (`byaml_*`, 5 tests, 67 checks) use made-up files, in both byte orders and versions 1 to 3, with breaks for each
rule. Break results: every rule has a break that is caught, except four checks that are redundant on purpose (an early
"run past the end" refusal before reads that would refuse anyway). The game's own parser (its address) was **not** looked up:
the layout is from the public format description and the dump itself, so it is "not checked against the game's parser".

### The game's own reader

The game reads BYAML with an iterator over the file's bytes (`src/game/common/byaml_iter.h`, ALBW-184, decompiled by hand):
`0x003C7A20` makes it over a file, after `0x0032465C` checks the header (the magic `YB` as a half `0x4259`, version 1 only)
and `0x0032473C` each string table (type `0xC2`, a count above 0, each string ended by a zero, the offsets rising, the first
string right after the offsets, the strings sorted by `strcmp`); a file with no root is taken only when it has no tables.
A hash's key is found by a binary search of the key table (`0x00560DF0`), then of the hash's entries by key index
(`0x00560CC8`); an array's entry is its type byte and its word (`0x00560D98`). Quirks kept: the key table is read at the
header's `+0x04` even when that is 0 (the header itself then: its first word reads as a count of 0x142 keys, so the search
starts 0x288 bytes into the file, past the end of a small one), a hash's entry by index past its count is read where it
points (`0x00560D54`), and offsets wrap as 32-bit addresses. The game's reader takes version 1 only, which settles what
the dump has (all 1,015 files are version 1).

**A damaged file.** The original trusts every offset and count in the file. Our iterator also holds the file's size (a
field of ours after the original's two words, set where the file is opened from the resource's own size and copied with the
iterator; the game never looks at it), and no read leaves the file (`FIX (A)`, docs/fixes.md):

| read | where it is comes from | past the end |
|---|---|---|
| the header's 16 bytes | the file's start | not a BYAML file |
| a string table's first word, its offsets, each text's last byte, its texts compared | the header's `+0x04` and `+0x08`, the table's count and offsets | not a BYAML file |
| the root's first word | the header's `+0x0C` | a file with no node |
| a list's or hash's first word | the entry that names it | not found |
| a list's type and word, a hash's 8 bytes | the node, its count, the index | not found |
| a key's offset and its text | the header's `+0x04`, the table's count and offsets | the key is not there |
| a text's offset, and the text to its end | the header's `+0x08`, the entry's word, the offset there | not found |

Offsets are added in 32 bits as on the 3DS, so one that wraps back into the file is still followed. A count of more entries
than the file holds is 0 to who asks how many there are (`0x0056128C`), but an entry that is inside is still found. The
reader never goes down by itself: a node that names itself is one step for each call, and every caller goes a fixed number
of steps. What a caller does with a missing entry is as the original's with one the file doesn't have: most skip it or end
their list. These stop (`originalFaults`), as they do for a whole file that lacks it: a row of Mapdata's `scene` whose kind has
no rows because `numeric` is missing (`0x004ABA3C`), and a flow file with no name when the start-up looks for one after it
(`0x004AEF48`). tests/assets/damaged_byaml_tests.cpp asks every question of made-up damaged files under the address sanitizer.

**Mapdata.** `0x004AB7F0` reads `World/Byaml/Mapdata.byaml` through the resource root (archive `World`) into the object at
`0x0070C8E0`: its `numeric` list gives each kind's count of rows (`0x001BAC90` makes them in the current heap, 0x20 bytes
each), then each row of `scene` (name, description, kind, number, author, group) fills its kind's row of that number (row 0
when the number is past the count). A row that cannot be read ends the reading. The ways a file without these lists would
go fault on the original and stop ours (docs/fixes.md); the cartridge's file never takes them.

**Courses and message sets** are read with it too (`0x001BAD4C`, docs/stages.md; `0x004AE4E0`, docs/messages.md). So are
the stage files (`src/game/common/stage_file.cpp`; docs/stages.md, "What the program reads").

**Tests.** byaml_damaged_guards, byaml_damaged_cut and byaml_damaged_sweep are ours alone ("A damaged file"). startup_byaml runs both sides on files made up in the test (each header and string-table check failing at
each place, each call on each kind of node and at each edge of an index, binary searches over drawn hashes) and on the
real Mapdata read from the dump, every kind's rows and texts compared; every branch is covered but the waived ones
(the file-shape ways the fixed file never takes, and loop and null branches no input reaches).

The survey (local, never committed; counts only):

- **The scene list.** `World/Byaml/Mapdata.byaml` (named in code.bin at `004ABA70`) holds a list of 502 scene names with a
  description each. 292 of them have an archive of that name in `/Archive`. **210 have no file anywhere in the dump** (all
  of them the developers' test maps, E3 demo fields and similar). Six archives are not in the list: `ActorCommon.szs` and
  `ActorProfile.szs` (both named directly in code.bin, `0014C0CC`, `004C5AD0`) and **four that nothing in the list names:
  `DungeonWind4.szs`, `FieldDark41.szs`, `FieldDark42.szs`, `FieldDark43.szs`.** Those four are named only in the two camera
  tables (`CameraParamStage.byaml`, `CameraLimitArea.byaml`), which list every stage. Their sibling stages are also in the
  course file and `Mapdata`. `DungeonWind4.szs` holds 7 files (4 models, 3 collision files), `FieldDark41` 16, `FieldDark42` 2,
  `FieldDark43` 3: none of them holds a map.
- **Light sets.** 207 files in `World/Environment/LightSet`; 175 are named in `SceneEnv.byaml` and 5 more by strings in
  code.bin; **27 are named by neither** (the three old ones among them: `ch_dgn_Hera`, `ch_dgn_Cave`, `bg_dgn_Cave`).
- **Models and collision inside archives.** Most entries have only a name hash. Hashing candidate names (every string in the
  BYAML files and in code.bin, under `World/Actor/`, `World/MapParts/`, `World/MapActor/`, `World/Map/`) names 2,662 of the
  2,738 BCH entries and 590 of 921 KCL collision entries; 76 BCH and 331 KCL entries stay unnamed (the 76 are mostly in
  the `Demo` archives, which the folders tried do not cover).
- **Textures.** BFLIM files are used by layouts (BCLYT), which are not read yet; the BCH textures belong to their models.
  Nothing is said here about unused textures: not checked.

### The 7 old BCH files: not settled

Four are the models in `DungeonWind4.szs` (version 6); three are loose light sets (one version 8, two version 6).
What is **checked**: no light-set table names the three light sets; the `DungeonWind4` archive is not in the scene list;
a newer `DoorBoss.bch` (36,508 bytes against the old 14,512) ships in ten dungeon archives.
What is **not settled**: whether the game loads them. The earlier reading of `003FCD74` (a forward-compatibility byte under
0x21 sets an error flag, with bit 31, and the function stops before relocating) is correct as far as the instruction goes, but
**both callers (`00233CF8`, `00234378`) ignore the returned flag**, and the 21 files of version 0x20, which would be refused
the same way, include item models the game must show (the bee, the broken sword). So that check cannot be called a refusal
of the old files, and nothing here claims the game cannot load them. Names built at run time from tables we have not read
could also reach them.

## Sources

| tag | what | used for |
|---|---|---|
| **albw-native** | `native/assets/sarc.c` (GPL-2.0-or-later): the section layout, the 0x3FFF limit, the hash | the SARC rules, credited in `THIRD-PARTY.md` |
| **zeldamods** | the public `sarc.py` and the nintendo-formats text | the BOM, the attribute word, the hash being over signed bytes |
| **the game** | USA `00115E38` (decompress), `00492F80` to `00492FB8` (the entry check) | the Yaz0 loop and its stated-size check |

## Open

- Whether the game's own SARC lookup treats a name's bytes as signed (the survey's names are all ASCII): not checked in
  the disassembly.
- The `darc` archive (`.bcma`, 1 file) is not read; a later story. The `CSAR` sound archive and the `CSTM` streams are read: `docs/sound.md`.
- Whether the game reads `Mapdata.byaml`'s scene list as the only way to open a stage: not checked (its read is ported, its callers are not).
