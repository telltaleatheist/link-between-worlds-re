# The game's sound files: the sound archive, waves and streams

What `src/platform/audio/ctr_wave.*`, `csar.*` and `sound_player.*` read, from the player's own dump. **Only counts and
format names are written here**: no sound names, no game bytes. The layouts below were worked out from the dump itself and
checked against it (the counts at the end), with `albw-native`'s `native/audio/bcstm.c` (GPL-2.0-or-later, credited in
`THIRD-PARTY.md`) as the reference for the stream layout. The public 3DS format page for the sound archive refused the
request (HTTP 403) and was not used; the Wii U and Switch sound pages cover a different family and were not used either. **The
game's own sound code was not read for this story**: no address below is from the disassembly. Every layout below is
"checked against the dump", not "checked against the game".

All numbers are little-endian. Every file starts with a magic, the byte order mark `0xFEFF` (bytes `FF FE`), a header size, a
version, the file size, a block count and a table of blocks `{type u16, pad u16, offset u32, size u32}` at `+0x14`. A
reference is `{type u16, pad u16, offset u32}`. Offsets inside a block are from the places named below.

## CWAV (one wave) and CSTM (one stream)

Both hold DSP-ADPCM (the 3DS DSP's only compressed format) or PCM, one run of samples per channel, and share their info:

| field | CWAV (`INFO` block type `0x7000`, body at +8) | CSTM (`INFO` block type `0x4000`; stream info) |
|---|---|---|
| encoding u8 | +0: 0 PCM8, 1 PCM16, 2 DSP-ADPCM, 3 IMA-ADPCM | +0, the same |
| loop u8 | +1 | +1 |
| channels | the channel table's count (+0x14) | u8 at +2 |
| rate, loop start, length | u32 at +4, +8, +0xC (the length is the loop end) | u32 at +4, +8, +0xC |
| channel info | a table at +0x14: count, then a reference per channel, offsets from the count word | a table of channel references, the offset in `INFO`'s third reference |
| each channel | `{ref 0x1F00 sample offset from the DATA block's payload, ref 0x300 ADPCM info offset from the entry, u32}` | `{ref 0x300 ADPCM info offset from the entry}` |

DSP-ADPCM info (0x2E bytes): 16 s16 coefficients, then the first frame's header, the two history samples, the same three at the
loop start. Samples are 14 to a frame of 8 bytes (header byte, then 14 nibbles).

A CSTM's stream info also holds: block count, block size, samples per block, the last block's size, samples and padded size
(u32 at +0x10 to +0x24), a seek entry size and interval (+0x28, +0x2C) and the sample data's reference (+0x30, offset at +0x34
from the DATA block's payload). Sample data is block-interleaved: for each block, each channel's block in turn, the last block
padded. **The last block's stored size can stop mid-frame** (the unpadded byte count, in the dump one frame short of the whole
frames the sample count needs), so a reader takes the padded size. A `SEEK` block (type `0x4001`) holds the per-block
history; a `REGN` block (`0x4003`) would hold regions. Both are only noticed (flags), not read: playing from the start needs
neither, and the loop context is in the ADPCM info.

IMA-ADPCM is read but not decoded; none of the game's files use it.

## CWAR (a wave archive)

Blocks `INFO` (`0x6800`) and `FILE` (`0x6801`). `INFO` body: a count, then `{type 0x1F00, pad, offset, size}` per wave
(12 bytes), offsets from the `FILE` block's payload (block + 8). A wave is a whole CWAV. An entry whose type is not `0x1F00`
is not in this archive.

## The sound archive (CSAR)

Three blocks: `STRG` (`0x2000`), `INFO` (`0x2001`), `FILE` (`0x2002`).

- **STRG:** two references, a string table (`0x2400`) and a lookup tree (`0x2401`). The table is a count and `{0x1F01, pad,
  offset, size}` per string (size counts the NUL; offsets from the table). The lookup is a root index, a node count and 20-byte
  nodes `{leaf u16, bit u16, left, right, string id, item id}`. This reader walks no tree: it takes every leaf's
  (string, item id) pair into a map, which gives the same answers as the tree for names that are in it.
- **Item ids** are a type in the top byte and an index below: 1 sound, 2 sound group, 3 bank, 4 player, 5 wave archive,
  6 group. The type for each table is from counts: the number of leaves of each type equals the number of entries of one table
  (2,189 / 89 / 43 / 12 / 51; the 88 wave archives are named only in part).
  How an actor's kind finds which of these sounds are its own: docs/effects.md, "The links".
- **INFO:** eight references, by type: `0x2100` sounds, `0x2101` banks, `0x2102` players, `0x2103` wave archives, `0x2104`
  sound groups, `0x2105` groups, `0x2106` files, `0x220B` (the archive's own settings, not read). Each table is a count and a
  reference `{entry type, pad, offset}` per entry, offsets from the table.
- **Sounds** (entry type `0x2200`): `+0` file id, `+4` player item id, `+8` volume (u8, 0 to 127), `+0xC` reference whose type is
  the kind (`0x2201` stream, `0x2202` wave, `0x2203` sequence) and whose offset (from the entry) holds the kind's own data,
  `+0x14` a flags word (two values in the dump), `+0x18` the sound's own index. For a wave sound the kind's data starts with
  the index of its entry in the wave sound data file (CWSD).
- **Files** (`0x220A`): a reference whose type says where the file is. `0x220C` internal: `{u32, offset, size}` at the
  reference's offset, from the `FILE` block's payload; `0x220D` external: a NUL-terminated path under the sound folder at that
  offset; type 0 with offset -1: the file is stored only inside a group.
- **Banks, wave archives, groups:** the first word of each entry is the file id of the CWAR, CBNK or CGRP. Sound groups'
  first two words are item ids (first and last sound, or -1).
- **Groups** (CGRP, one per group, in the archive): blocks `INFO` (`0x7800`) and `FILE` (`0x7801`). `INFO` holds a count and
  references to `{file id, ref 0x1F00 offset from the group's FILE payload, size}`. This is where files that the archive's file
  table does not place live (the wave sound data files, 13 in the dump).
- **Wave sound data** (CWSD, in a group): one block `INFO` (`0x6800`) at `+0x20`. Its body has two references: `0x100` a table
  of `{wave archive item id, wave index}` pairs, and `0x101` a table of wave sound entries (0x8C bytes each). In an entry:
  `+0x20` a float pitch (1.0 is the wave's own), `+0x24` a byte pan (0x40, the middle, in every entry that was looked at), and
  at `+0x78` a one-entry table whose entry (type `0x4902`) begins with the row of the wave id table that names the wave.

So a wave sound is: sound entry -> its file (a group-held CWSD) -> entry -> row -> (wave archive, wave) -> the CWAR's wave
-> a CWAV.


## Stream tracks (game 0x41A728, 0x41AB88, 0x415838)

A stream's channels are split into up to four **tracks** of one or two channels. The stream file has no track table (every stream file
in the dump is version 2.2; the game reads a track table from the file only up to version 2.1, `0x56C934`), so the tracks come from
the stream's own entry in the sound archive. The kind's data of a stream sound (`+0x10` of the sound entry) is, from its start:

- `+0` the track mask (a bit per track) and `+2` the channel count; `+0x20` the track count, then a reference per track (type `0x220E`,
  offset from `+0x20`).
- A track's entry: `+0` volume, `+1` pan, `+2` span, `+3` flags (all 1 in the dump); `+4` a reference (type `0x100`) to a byte table
  (a count of one or two, then the stream's channel numbers); `+0xC` a reference (type `0x220F`) to its sends: main, A, B and a pad
  byte (127, 0, 0 in the dump); `+0x14` the one-pole filter's byte (0x40 = open, in all 184 tracks), `+0x15` the biquad's type and `+0x16` its
  value (both 0 in all 184). The sound's own detail has the same kind of sends at its `+0x10` (type `0x220F`: 127, 0, 0 in all 142 streams).
  The marshaller (`0x40B3A0` to `0x41AB88`) copies them into the 13-byte track record as main, A, B, filter byte, biquad type, biquad value.
  The player adds the sound's sends to the track's as the game's voice does (`game_sound_voice`).

What the dump has: 103 streams with one stereo track of channels 0 and 1; 19 four-channel streams with two stereo tracks (0,1 and 2,3);
one with volumes 90 and 110 (`BGM_Demo1`); one with six channels (three stereo tracks) and one with eight (four); and 17 two-channel
streams (all named `BGM_BARD_*`) made of **two mono tracks**, channel 0 and channel 1, each with pan 64 (the middle); in two of them
the second track's volume is 100 or 85 (127 in the others). Every other byte is 127 (volume, main send), 64 (pan) or 0.

What the game does with a track (`0x41A728`, differential-tested in `tests/differential/test_seq_math.py` as `seq_sound_voice`): each
channel of a track is a voice. A voice's volume is the track's volume byte over 127 times the sound's volume factor; its pan is the
track's pan byte (minus 64, over 63) plus the sound's pan; a mono track puts its voice at that pan, a stereo track puts its two voices
one pan unit to the left and one to the right of it; the main send is the track's send byte over 127 (and the sound's). Then the pan
curve and the mix matrix (`0x4138A8`, `0x414038`) turn the voice's pan into the gains of the speakers. So a stereo track plays its
first channel on the left and its second on the right at full level, and a **mono track is in the middle**: the sum of 0.7071 on each
side (stereo output). The 4, 6 and 8 channel streams are the sum of their stereo tracks: even channels on the left, odd on the right.
A channel that no track holds has no voice and is silent.

The bytes in the archive are read, not checked against the code that converts the archive's entry into the player's track records
(`0x41AB88` takes the records, the code that fills them from the archive was not read): the layout above is from the dump's bytes.
The game can change a track's volume while a stream plays (the voice update runs every frame); nothing in the dump or the code read
here says when, so a stream plays at the volumes of its entry.

## What was searched and not found (ALBW-67)

- **The writers of the sound player's volume factor** (`0x41712C`, slot `0x28` of the table at `0x6BB358`): the table is stored into a
  sound object by 12 constructors (`0x41B8AC` and its 11 siblings), nothing calls any of the table's functions directly, and of the
  150 virtual calls through slot `0x28` in the code (`ldr rX, [rY, #0x28]` then a call within a few instructions) none passes a float
  to this class (the one that loads one, `0x462B9C`, is another class). The calls that set it are therefore not found, and how the
  sound entry's volume byte reaches the player is not settled: the player applies it as the sound's volume over 127 at the end.
- **The pan curve bytes**: the voice's pan curve bytes `+0x190`, `+0x191` are
  copied from bytes `+0x34`, `+0x35` of a settings block the sequence player points to (`0x4179F8`, `0x418EC0`) and zeroed at
  `0x41D4E4`; what writes that block was not found. They stay assumed 0. The master volume is 1.0 (`0x3DD770` at start-up) and the output mode byte `0x7A3AA9` is the console's setting (`0x3DE120`); stereo is used.
- **Per-voice lowpass and the two aux sends** are applied (ALBW-68, `docs/audio.md`, the last section): the stream tracks' sends and filter
  bytes, the sound's own sends, and a sequence's commands go to the mixer's effect buses and filters. Streams use none of them in the dump
  (0 of 142). The wave sound entries' bytes `+0x30` to `+0x33` (127, 2, and values 0/10/20/40/50/80) may be sends or filter bytes: not
  decoded, the wave-sound marshaller was not found, so waves play without sends or filter.

## What is not checked

- **Priority, 3D parameters, the stream detail, the player's limits.** The sound entry's bytes `+9` to `+0xB` are zero in all
  2,189 entries, so the sound entry holds no priority there, and the words from `+0x1C` on (a wave sound's own detail) are not
  decoded; a stream's detail is read for its tracks (the section on stream tracks below), the rest of it is not. The player gives every wave and stream sound one priority; a sequence
  sound's priority, tracks, start and banks are read (`docs/sequencer.md`). The priority nw::snd compares to decide which
  sound gives way, and the players' limits, are read from the sound info and the player table (the section on priority and
  the limits, below).
- **Pan and pitch.** Read from the wave sound entry by their position and values (1.0 and 0x40 in most of the few entries looked at; one has a pitch of 1.6), not checked against the game. The player applies pitch; it does not apply the entry's pan byte. A mono wave or stream sits at the middle of the game's pan curve (0.7071 each side, `0x4138A8`, `0x414038`) and the two channels of a stereo one each go to their own side at full level; the game's wave-sound update (`0x41A728`) forms its pan as the note's plus the player's plus a byte over 63 (read, not applied here: the entry's own byte is not used). A stream's channels are routed by its tracks (the section on stream tracks below); a stream whose entry has none, with more than two channels, alternates its channels left and right at full level.
- **Sequences and banks:** their layouts, commands and the sequencer are in `docs/sequencer.md`, with what is not checked there. A sequence sound's own fields (+0x1C on) are read from the values in the dump, not from the game's loader.
- **The `0x220B` settings, the `SEEK` and `REGN` contents, the patricia tree's bit tests.**
- That the mixer's volume (volume / 127) is what the game applies to a sound's volume: not checked. The game's wave-sound volume is the note's factor times (a byte over 127) times the player's factor (`0x41A728`, not squared); the player's factor is stored by a virtual call (`0x41712C`, table at `0x6BB380`) whose callers were not found (the section on what was searched, below).

## The player (`sound_player.h`)

`SoundPlayer::play_by_name(name)` starts a wave, streamed or sequence sound. A sequence runs on the sequencer: the caller makes
`SoundPlayer::run_frame()` once before each mixer frame, and each note becomes mixer voices (`docs/sequencer.md`); `set_sequence_tables_from_code` reads the envelope tables from the player's own `code.bin` (if it cannot, it says so on stderr and sequences are refused with `NoTables`: there is no silent stand-in). A stream or wave
becomes one mixer voice per channel (every sound in the game is mono: `docs/discoveries.md`), the left channel to the front
left and the right to the front right through the game's pan and mix tables (they come from the same `SeqTables` as the sequences' and are read from `code.bin`: with none set every sound is refused with `NoTables`), volume = the sound's volume / 127, pitch = the wave sound's pitch, rate = the file's.
A looping sound is two buffers per voice: the part before the loop start, then the loop, which the mixer repeats, restoring
the stored history at the loop start every time round. A loop that starts inside an ADPCM frame (none in the dump) is played
from decoded samples. When all 24 voices are used the mixer takes back the oldest, and the sound that owned it stops whole.
Streams come through a callback that returns the file for the archive's path (`stream/<name>.bcstm` under the sound folder);
the player never touches a path itself. Not wired into the game.

## Room music (ALBW-99)

Which music a room plays is **chosen by code, from a row of `World/Byaml/Mapdata.byaml` and from event flags**; no stage, course or scene file names a sound.
Checked 2026-12-16: the stage files' top level holds `Objs`, `Rails` and `System`, the course files `FLR`, `ICN`, `KST` and `SET`, and the 195 sets of
`SceneEnv.byaml` use 32 keys in all, none of them a sound or music key (`amb`, `areaId`, `bg0`, `ch0`, `come`, `crs`, `fog0`, `isdark`, `stg`, `sw` and so on).

**The row.** `Mapdata.byaml`'s `scene` list has 502 rows of six fields: the name, a developer's description, the room's **kind** (0 Hyrule field, 1 Lorule
field, 2 indoors, 4 caves, 9 to 20 the dungeons; the kinds run to 61, the rule knows 0 to 26), its **number among those of its kind**, the author, and a **sound group** (0 to 36; 0 is none).
The reader `0x004AB7F0` (680 bytes; the file is named at `0x004ABA70`) puts each row into the array of its kind (`game + 0x44 + kind * 0x16C`, 32 bytes an
entry, `0x004ABA04` to `0x004ABA58`) with the group at +0, the name at +8, the description at +0x10 and the author at +0x18. `0x00582260` finds the entry
from a kind and a number. Beside the music table below there is a table of 37 names (`None`, `LinkHouse`, `Charch`, ... at `0x00712240`, under the label `GROUP_GameScene` at `0x0071222C`)
in the same 37 places; the rows agree with it by position (the house's group 1 is the second name, the castle field's group 30 the thirty-first), and what the game
does with the names is not traced.

**The choice.** The function at **`0x005382AC`** (3,156 bytes) takes the game object, a string buffer, the room (`s8` kind at +0, number at +4) and a flag
(always 1 at the four call sites read: `0x004EA0C8`, `0x004EC8BC`, `0x00537FB0`, `0x00538F48`; the fifth, `0x0025A118` in `0x00259E44`, was not read for it), and
writes a sound name into the buffer; it returns 0 and an empty buffer when it chooses nothing. At the end `0x00587FCC` asks the sound archive whether the
name exists and the name is thrown away when it does not. A name is passed to `0x004994B0`, a `printf`-style setter, as its format. The rule, in short:

- **Group 0** (the room has none): by kind. Kinds 4, 5, 22 and 23 take the cave entry of the field table; 0 and 2 the light-field rule; 1 the dark-field rule;
  7 an entry; 8 a name made from a format and the room's number plus one (rooms 0 to 9); 9, 10, 11 and 13 to 19 an entry of the dungeon table (kind 9 asks flag
  `0xFA` in its room 2 first); 12 the dungeon entry, or in its room 5 a field entry until flag `0x1A4` is set, and nothing after it is set; 20 the last castle's name with a level appended
  (`_Lv%d`, from four flags `0x2C6`, `0x2C8`, `0x2CA`, `0x2CC`); 24 to 26 an entry; 3, 6, 21 and 27 and up nothing.
- **A group:** a few groups run conditions (the house `1`, the castle town `10`, the spring `13`, the walkway `23`, `24`, `25`, the two `28` and `29`, `30`,
  `31`, `36`, and `27`), which set a name or mark the room light, dark or the last castle's; then, if no name is chosen yet, **the group's own entry** in the
  group table; then the light, dark or last-castle rule runs when marked.
- **The light field's rule** (`0x00538B5C` to `0x00538C9C`): the field name, replaced by the intro name when flag `0xA6` is not set, by the first-time name when
  flag `1` is set and `0xE1` is not, and by the intro name when it is already playing.
- **The dark field's rule** (`0x00538CAC` to `0x00538DE0`): the dark name, the intro name until flag `0x20A` is set, the final name when flag `0x29E` is set.

**The tables, in the player's own `code.bin`** (names are read at run time; none is in this repo): the field table of 27 pointers at `0x007121C0`, the dungeon
table of 12 at `0x00712390`, the group table of 37 at `0x007122D4`, and six literals (`0x005385F4` the telepathy sound, `0x0053860C`, `0x00538940` a format with
`%d`, `0x0053894C`, `0x00538960`, `0x00538EF8` the level format). The file leaves five group entries and dungeon entry 3 null; the start-up code at
**`0x005C1AE4`** fills them from the field table (so a null left over is not a guess we fill in: the viewer says so and plays nothing).

**The flags.** The rule asks `0x00584B94` about 25 flags. **What each flag means in play is not traced.** The viewer asks with a new file's flags, all clear
(docs/viewer.md). Which sounds are playing is also an input to the rule (the intro and the final names, the telepathy sound); a room that just opened has none
playing.

**Counts** (the player's own dump, 2026-12-16, with `--music-counts`; counts only): of the **292** scenes of the list that have an archive, with no flag set and
nothing playing, **267** choose a name and every one of those names is in `Jack.bcsar` (none missing), **25** choose nothing (13 of kinds 3 and 21 with no group, and
12 whose group has no name or whose conditions are not met), and **84** ask about at least one flag on the way. The other 210 rows have no archive. These
counts were made with the viewer's own model of the rule, since retired; the game's own choice (ALBW-184, 2026-12-19) gives the same 292, 267 and 25.

**In the viewer.** `--scene <stage>` runs the game's own choice (below) over the game's own Mapdata object and starts the name with
`SoundPlayer::play_by_name`; docs/viewer.md, "The room's music", says how the game's side is stood up.

**Ported** (ALBW-126, 2026-12-19): the chooser and everything it reaches run in the game code; see "The room's music,
ported" below. The viewer's model of it (`src/apps/viewer/room_music.cpp`, with `shared/room_music.toml`'s flags) is
gone since ALBW-184: the viewer asks the game's choice.

## Dump counts (a local check over the player's own dump, never committed; counts only)

- **Effects (ALBW-68):** each sound played alone on a fresh mixer, before and after the sends and filters: 699 of 1,442 sequences change, 0 of
  605 wave sounds and 0 of 142 streams. Sequences with a clipped sample: 61 (7,133 samples) before, 81 (30,704) after (the reverb's return adds
  to the peaks). Wave sounds 1 (612) and streams 20 (3,047) are the same. Which sequences use which command, and what a wave sound's bytes
  `+0x30` to `+0x33` do: not counted.
- **Archive:** 2,189 sounds (142 streams, 605 wave sounds, 1,442 sequences), all with a name; 2,386 strings; 412 files
  (141 external, 258 internal, 13 stored only in groups); 88 wave archives, 51 groups, 89 sound groups, 43 banks, 12 players.
  Internal and group-held files by magic: 88 CWAR, 51 CGRP, 58 CWSD, 43 CBNK, 31 CSEQ.
- **Wave sounds:** all 605 resolve to a wave. 405 distinct waves are used: all DSP-ADPCM, 394 mono and 11 stereo; rates 22,050
  (1), 32,000 (344), 32,728 (46), 44,100 (11), 48,000 (3); 3 loop (none starts off a frame). All 957 waves in the 88 archives
  read; 0 errors.
- **Streams:** 141 files, every one named by the archive (one is shared by two sounds); all DSP-ADPCM at 32,728 Hz: 119 stereo,
  20 four-channel, 1 six-channel, 1 eight-channel; 101 loop (none starts off a frame); every one has a `SEEK` block and none a
  `REGN` block. All decoded in full: 638,728,190 samples across the channels, 0 errors. (Samples are integers: there is no
  non-finite value to count.)
- **Loops are seamless:** in all 248 looping channels, the stored history at the loop start equals the two samples decoded just
  before it. In all 332 channels the first frame's header equals the stored first-frame header.

## Tests

`tests/audio/sound_tests.cpp` (ledger names `sound_*`, built under the address and undefined-behavior sanitizers): made-up
CWAV, CSTM, CWAR, CGRP, CWSD and CSAR files built from the layouts above; every expected sample is worked out by hand from the
ADPCM rule (with all-zero coefficients a sample is the signed nibble shifted by the scale; with a coefficient of 2048 it adds
the last sample). They cover each encoding, blocks across a seam, loops and their history, a last block that stops mid-frame, every table of the archive
and the wave sound chain, the player's routing, volume, pitch, loop context and voice take-back, and every prefix and
every damaged byte of each made-up file.

## The game's sound system (ALBW-119)

What `main` builds at 0x00103230 and what hangs off it, read from the disassembly (2026-12-17). Nothing here was run.
Surveyed by reading: a call-graph walk from 0x00103230 over `analysis-output/edges.txt` (direct calls only) reaches 121
functions, 22,420 bytes; 19 of them are already ported (shared heap code), leaving the 102 listed below (20,932 bytes
by the inventory's size column, which counts each function's literal pool and strings). The walk misses the code that
matters most, because the state machines' handlers are stored as data (see "The handlers").

### What it is

`0x00103230` makes the sound singleton once: a 0x84-byte object, allocated from a heap and built by `0x00105DBC`; its pointer is kept in the word at `0x00711F50` (`0x00103230` tests that word, stores the new object into it, and 475 functions load that word as a literal; ALBW-124). That constructor
makes fourteen member objects (at +0x20 to +0x54: record pools and lists, 0x00107CFC, 0x00107C90, 0x00109758, 0x001097A4,
0x001095EC, 0x001064F8, 0x001078C0, 0x00107AF8, 0x00106FC4, 0x00107AE0, 0x00107E6C, **0x00107018**, **0x00106714**,
0x00107D38), passes the archive path `rom:/World/Sound/Jack.bcsar` (string at 0x00106010) to `0x00109790`, which stores it
and sets a flag, and sets the word at `0x00714CB8` to 14. **It does not open the file here.** It only hands the path on; the
read happens later, in code this walk does not reach (not found yet).

Three sets of named states are built, each by a constructor that registers state names with `0x0010BEC4` and fills a
table of handler functions from the game's data:

| Builder | States | Handler table |
|---|---|---|
| 0x00106714 (2,224 B) | **19**: Exit, Normal, Demo, DungeonEast, DungeonWind, DungeonHera, DungeonCastle, CastleHyrule, WalkwayHyrule, WalkwayLowrule, ForestSword, ForestSwordEpilogue, HolyPlace, ZoraSpring, WaterFallPre, WaterFall, Mountain, Volcano, UnderBridge | 0x006A43D4 |
| 0x00107018 (2,216 B) | **3**: Normal, PlayerDown, PlayerDownResurge | 0x006A36D0 |
| 0x00109E58 (1,548 B) | **11**: Normal, BardSong, DemoFrameCheck, StaffCredit, Race, KinSta, EventZora, DungionCastle, EventTriforce, BossMediumGanon2nd, BossMediumGanon2ndEvent | 0x006A3720 and 0x006A3730 |

(The names are read from the player's own `code.bin`; "DungionCastle" is the game's spelling. They are listed here because
a name is not game content we copy; counts, not the file, go in the repo.) The first machine reads as the music: places and
story moments. The second looks like the player's own sound state (down, getting up); the third like events (a song, the
credits, a race, the last boss). That is the names' reading, **not verified against what the handlers do**.

### The state machine itself

`0x0010BEC4` stores a name in record `k` (0x24 bytes a record, each a 24-character fixed string: a longer name is cut to
23 characters, as "cState_BossMediumGanon2ndEvent" and "cState_PlayerDownResurge" are). `0x0010BB50` changes the state:
it reads the current state (a signed byte at +4, -1 for none), calls that state's exit handler from the table at +0x20,
stores the new state, and calls its entry handler from the table at +0x18; `0x0010BC94` is the same code for a second object
layout (0x144 bytes on). Each state has one 8-byte entry in each of three arrays (+0x18, +0x1C, +0x20; see "The loose ends" below for which is which). They are
8-byte pointer-to-member entries (a function address and an adjustment, always 0 here).

### The handlers: where the game's music choices are

The handlers are stored as data in the tables above, so no call edge reaches them. Read from the tables:

- **First machine (19 states): 21 functions, 5,032 bytes**, 0x00259350 to 0x0025B618: 0x0025B618, 0x00259350, 0x0025B614,
  0x00259D28 (284), 0x0025A258 (284), **0x00259E44 (1,044)**, 0x0025A668 (528), 0x0025A4B0 (188), 0x0025A878 (472),
  0x0025AC00 (648), 0x0025A374 (236), 0x0025AEE8 (92), 0x0025AE88, 0x0025AE8C (92), 0x00259800 (80), 0x00259C6C (80),
  0x0025A56C (224), 0x00259850 (232), 0x00259460 (236), 0x00259388 (216), 0x0025A460 (80). Four of them are 4-byte
  no-ops, already ported.
- **Second machine (3 states): 7 functions, 980 bytes**, 0x00293F30 to 0x00296434: 0x00293F30 (4), 0x00295ABC (176),
  0x00296434 (112), 0x002960B4 (188), 0x0029699C (156), 0x002968E0 (188), 0x00296844 (156).
- **Third machine (11 states): about 18 functions, 3,356 bytes**, 0x00257A38 to 0x0025915C: 0x00257A68 (1,012), 0x00258998,
  0x002587A8, 0x00258830, 0x002583E4, 0x00257E5C, 0x0025915C, 0x0025825C, 0x00258778, 0x0025808C, 0x002585A0, 0x0025862C,
  0x00258B2C, 0x00258890, 0x00258C68, 0x00258B6C and two 4-byte no-ops. The tables hold more rows than the 11 states'
  worth of handlers read here; what each row is was not decoded. A further run of handler-like addresses follows the
  second table (0x003217B0 to 0x0032181C): these are not state handlers; they are the entries of a seventeen-command table, see "The loose ends".

In all, about **9.4 KB** of handler code in three groups. **0x00259E44** is the handler in the second row of the first table
(the `Normal` state by table order, not checked against the registering code), and it calls `0x005382AC`, the room-music
chooser read in "Room music" above: so the room music of the viewer is today a model of one call out of this machine.
The handlers' own callees outside this walk are few and mostly known: 0x004EC988 and 0x005380E0/0x005381B4 (called by
the first handlers), 0x00539024/0x00539200 (the chooser's neighbors), 0x00584B94 (the flag query), 0x00294F4C, 0x00297448
and 0x00297138/0x00297298/0x00297474 (8-byte calls). Not read.

### What our audio layer already covers

`src/platform/audio` reads the archive (`csar.cpp`), the waves and streams (`ctr_wave.cpp`), the sequences (`ctr_seq.cpp`,
`sequencer.cpp`) and mixes (`mixer/`); `sound_player.h` plays a sound by name. Those are the **library**: nothing the
singleton's constructors do is needed to play a name, and none of them is on the path of a handler's choice. What a
handler produces is a **sound name** (and a few parameters), which the player takes.

### Classes

Class (a) means game logic that decides what plays, plus the engine helpers a handler needs. Class (b) is code the
platform layer already covers or replaces. Class (c) is not clear: mostly constructors of pools and lists that nothing
in the survey connects to a choice of sound. They may be the 3DS sound library's handle pools (their sizes, 96 records of
80 bytes, 128 of 312, 32 of 172, are the kind of per-voice records a sound library keeps), but **that is a guess**:
no function there names a sound, a voice or a wave.

#### (a) game logic to port by hand: 16 functions, 8,988 bytes

| Address | Size | What it does |
|---|---:|---|
| 0x00103230 | 100 | makes the 0x84-byte sound singleton at 0x00711F50 (0x00105DBC builds it) once |
| 0x00106714 | 2224 | builds the 19-state music machine: allocates the state tables (+0x18, +0x1C, +0x20) and 19 name records (0x24 bytes), registers cState_Exit, Normal, Demo, DungeonEast, DungeonWind, DungeonHera, DungeonCastle, CastleHyrule, WalkwayHyrule, WalkwayLowrule, ForestSword, ForestSwordEpilogue, HolyPlace, ZoraSpring, WaterFallPre, WaterFall, Mountain, Volcano, UnderBridge, and fills the handler table from 0x006A43D4 |
| 0x00107018 | 2216 | builds the second machine (cState_Normal, cState_PlayerDown, cState_PlayerDownResurge): pools of 8, 4 and 3 entries, three name records, handler table from 0x006A36D0 |
| 0x00109758 | 56 | empty list head |
| 0x00109E58 | 1548 | builds the third machine (11 states: Normal, BardSong, DemoFrameCheck, StaffCredit, Race, KinSta, EventZora, DungionCastle, EventTriforce, BossMediumGanon2nd, BossMediumGanon2ndEvent), tables from 0x006A3720 and 0x006A3730 |
| 0x0010B368 | 24 | empty list head |
| 0x0010BB50 | 324 | changes the active state: calls the old state's exit handler, stores the new one, calls its entry handler |
| 0x0010BC94 | 324 | the same state change for a second machine type (same code, offset 0x144) |
| 0x0010BEC4 | 152 | registers a state name: copies the string into record index k (up to 0x40 bytes) |
| 0x0010C7F8 | 108 | timed ramp: sets target and step count, steps (cur - target)/n, calls a callback at the end |
| 0x00110B44 | 440 | finds a record by name (binary search with strcmp) and makes a weighted random choice among the records of the matching range; own random state seeded from the tick |
| 0x001110BC | 204 | starts a ramp on a sub-object (floats, flags, a virtual call), skipping when the value is zero or a flag is set |
| 0x001114C0 | 336 | random float between bounds, by mode 1, 2 or 3 (range, range, sum of two draws); default generator 0x0079D770 |
| 0x00111610 | 340 | the same for a second float parameter (mode 3 is a product) |
| 0x00111764 | 340 | the same for a third float parameter |
| 0x001118F8 | 252 | the same as integers, clamped at 0 |

#### (b) library or system code the platform layer covers: 13 functions, 2,252 bytes

| Address | Size | What it does |
|---|---:|---|
| 0x0010818C | 24 | atomic test-and-set |
| 0x0010A938 | 84 | atomic negate; releases a waiter through svc 0x22 when the result is above 1 |
| 0x0010BE9C | 24 | svc 0x22 wrapper |
| 0x0010E3C4 | 352 | memcpy (forward, returns dst+n); misaligned-destination tail at 0x0010E524 is outside the listed size |
| 0x0010E524 | 172 | memcpy tail |
| 0x0010E5D0 | 156 | memcpy tail |
| 0x0010E66C | 224 | memcpy tail |
| 0x0010E74C | 372 | memmove (forward calls memcpy, backward copies from the end) |
| 0x0010E8C0 | 172 | memmove helper for a destination 1 byte off a word |
| 0x0010E96C | 156 | memmove helper, 2 bytes off |
| 0x0010EA08 | 224 | memmove helper, 3 bytes off, and the byte tail |
| 0x0010FBAC | 188 | strcmp |
| 0x00110FA0 | 104 | round-robin search for a free 72-byte slot in a pool |

#### (c) not clear yet: 48 functions, 8,072 bytes

| Address | Size | What it does |
|---|---:|---|
| 0x00105DBC | 628 | singleton constructor: fourteen member objects, passes "rom:/World/Sound/Jack.bcsar" to 0x00109790 (the archive object), links them; sets the word at 0x00714CB8 to 14 |
| 0x001064D0 | 40 | copies a word and sets a float through 0x0010B40C |
| 0x001064F8 | 484 | constructor of a 0xA4-byte object: three float blocks of 0x18 bytes, a 0x4C object (0x00109D78), floats at +0x5C..+0x9C |
| 0x00106FC4 | 84 | constructor: an empty ring, three indices set to -1/-1/0x00FFFFFF, three flag bytes set |
| 0x001078C0 | 544 | constructor of a 0x94-byte object with a pool of 0x60 records of 0x50 bytes |
| 0x00107AE0 | 24 | empty list head, record size 0x18 |
| 0x00107AF8 | 408 | constructor with a pool of 0x80 records of 0x138 bytes |
| 0x00107C90 | 108 | constructor of a 0x1A8-byte object over 0x0010B64C |
| 0x00107CFC | 60 | constructor of a 0x8C-byte object over 0x0010B6E0 |
| 0x00107D38 | 308 | fills a 0x110-byte block of 17 records from the table at 0x006A37F0 |
| 0x00107E6C | 420 | constructor with a pool of 0x20 records of 0xAC bytes |
| 0x001095EC | 48 | small initializer (a vtable word and zeros) |
| 0x00109730 | 40 | appends an entry to a list |
| 0x001097A4 | 88 | initializer of a 0x30-byte object (float 1.0 and constants) |
| 0x00109994 | 208 | constructor of an object with a 0x88-byte sub-object |
| 0x00109A64 | 776 | large constructor: array of five 0x10-byte parts, a free list of five nodes, a copy of the table at 0x006A44DC |
| 0x00109D78 | 108 | constructor with floats |
| 0x00109DE4 | 116 | initializer: indices -1, flags, a halfword 0x8000 |
| 0x0010A464 | 104 | constructor with indices -1 |
| 0x0010A4CC | 168 | constructor: an empty list and five floats |
| 0x0010A794 | 40 | initializer of a 0x14-byte object |
| 0x0010B3EC | 32 | array header (count and end) |
| 0x0010B40C | 12 | stores a float into a sub-object |
| 0x0010B418 | 100 | constructor with two sub-objects (0x3C and 0x6C bytes) |
| 0x0010B64C | 136 | constructor (vtable 0x006F56C4, zeros, a 0x230-byte object) |
| 0x0010B6E0 | 196 | constructor (vtable 0x006F572C; sizes 0x4000, 0x20000, flags) |
| 0x0010B7A4 | 52 | adds an entry to a list |
| 0x0010B7D8 | 88 | constructor with floats and a list head |
| 0x0010B85C | 36 | constructor over 0x0010C908 |
| 0x0010B8F0 | 64 | constructor with 250, 0.4, 0.5 |
| 0x0010B930 | 36 | constructor over 0x0010C3D8 and 0x0010C8F8 |
| 0x0010BA78 | 60 | allocation through a hook at 0x00715210 |
| 0x0010C3D8 | 80 | initializer with 60, 4000, 100 and four floats |
| 0x0010C428 | 92 | constructor: four 16-byte parts, floats |
| 0x0010C484 | 96 | constructor over 0x0010C428 |
| 0x0010C4E4 | 56 | four angle floats (pi/4, pi/6, 2pi/3, 0) |
| 0x0010C51C | 112 | constructor with two vtables and a list |
| 0x0010C58C | 96 | copies six parameters into a sub-object |
| 0x0010C5EC | 144 | float parameter block (zeros and ones) |
| 0x0010C67C | 356 | container with lists |
| 0x0010C864 | 48 | initializer with a float |
| 0x0010C8F8 | 16 | base constructor (vtable word) |
| 0x0010C908 | 40 | base constructor (vtable word, zeros) |
| 0x0010F9AC | 412 | walks a table by index and fills a flag byte array; calls six helpers (0x00110318 to 0x00110244) |
| 0x00110118 | 196 | walks a list; two virtual calls |
| 0x001108B0 | 216 | finds an entry by a key pair in a list; ends without a visible call |
| 0x00110988 | 312 | allocates an entry and registers it, with a counter at 0x00714D08 that wraps to 1; passes an integer where 0x00110EE8 reads a float |
| 0x00110EE8 | 184 | constructor of a parameter object: four range evaluators (0x00111764, 0x00111610, 0x001114C0, 0x001118F8) and defaults |

#### Reached, small, not read one by one: 25 functions, 1,620 bytes

0x0010B830 (44), 0x0010BEB4 (16), 0x0010C0B8 (8), 0x0010C160 (32), 0x0010CAAC (52), 0x0010CF7C (324), 0x0010D370 (64), 0x0010DA24 (24), 0x0010DBBC (176), 0x0010DEB0 (28), 0x0010DECC (36), 0x0010E294 (16), 0x0010EEE0 (8), 0x0010F958 (24), 0x00110080 (76), 0x001100CC (76), 0x001101DC (104), 0x00110244 (104), 0x00110318 (108), 0x00110AC0 (44), 0x00110AEC (88), 0x00110DDC (20), 0x001118B8 (64), 0x00111EF0 (44), 0x0011224C (40)

### Proposed porting stories for (a), sized from the tables (1 KB = 1,024 bytes)

| Story | What | Size |
|---|---|---:|
| The state machine core and the sound singleton's start | 0x0010BEC4, 0x0010BB50, 0x0010BC94, the ramp 0x0010C7F8, the list heads, and the three builders 0x00106714, 0x00107018, 0x00109E58 with their tables as data | about 8.2 KB listed (the builders' 6 KB is mostly pool and strings; the code is less) |
| The first machine's handlers, with the room-music chooser | the 21 handlers (4.9 KB) and 0x005382AC with its neighbors (about 3.5 KB, read in "Room music") | about 8.4 KB |
| The second and third machines' handlers | 7 handlers (1 KB) and about 18 (3.3 KB) | about 4.3 KB |
| The name lookup and the range evaluators | 0x00110B44 (weighted pick by name), 0x001110BC (ramp start), 0x001114C0, 0x00111610, 0x00111764, 0x001118F8 (random float and integer ranges) | about 1.9 KB |
| The sound command table | the 17 command functions at 0x006A37F0 (play by index, stop, set a flag, set a mode), with 0x0025BDA4 (play a name), 0x0025B970 and 0x00296D70 behind them; none of these was in the 102 | 1.2 KB for the 17; about 2.5 KB with the three behind them |
| Loose ends | where `Jack.bcsar` is opened (still not found, see below); what the pools hold (placed below) | none to place; the opener stays open |

A few facts that bear on the port, each marked as read:

- **The random numbers** are placed in "The loose ends" below: the range evaluators use the default generator at `0x0079D770`
  (a separate instance, seeded once from the system tick), the name lookup makes its own tick-seeded generator on its stack, and
  none of them touches the global generator at `0x00715388` (docs/native-objects.md), so the sound's draws do not move the
  game's random numbers that the glitch catalog depends on (docs/glitches.md, R-items).
- **What a handler gives back** is a sound name, passed on to the player.
- **No stream or file is opened by anything in this walk**, and ALBW-124 did not find the opener either (what was searched is
  under "The loose ends").

### The loose ends (ALBW-124)

Each item read from the disassembly and the data tables of `code.bin`; "not found" says what was searched.

**Which slot is enter, update and exit.** In `0x0010BB50` (and its twin `0x0010BC94`): the old state's handler is called from
the array at **+0x20** (exit), then the byte at +4 takes the new state, then the new state's handler is called from the array
at **+0x18** (enter). The arrays are indexed by the state number times 8 (one 8-byte pointer-to-member each). The first
machine's builder `0x00106714` allocates the +0x18 table as 0x130 bytes (two runs of 19 entries) and sets **+0x1C to the second
run**; it fills the +0x18 and +0x20 entries of every state with the table's first and third entries at `0x006A43D4` (both
all-zero, so enter and exit do nothing), and fills the +0x1C entry of each state from the following table entries
(`0x259350`, `0x25B614`, `0x259D28`, ...). So **for the first machine the 21 handlers are the +0x1C slot, which nothing in the
state change reads: by elimination the per-frame handler**. The code that calls the +0x1C slot was **not found**: a scan of
the 121 functions of this survey for a load from +0x1C followed by an index and an indirect call found only the builders. The
second and third machines share the same change code, but their builders fill the arrays in another layout and were **not**
read slot by slot, so the same split is **not checked** for them. (The earlier text of this doc, "two 8-byte slots in the
+0x18 table", was a misreading of that 0x130-byte allocation.)

**0x003217B0 to 0x0032181C.** They are entries of a **table of seventeen command functions** at `0x006A37F0` (8 bytes each,
the second word zero), copied into a 0x110-byte block of 16-byte records by `0x00107D38`, the object stored at +0x54 of the
singleton (0x00105F18 to 0x00105F28). Read: `0x003217B0` takes an index below 0x47, takes the name at that index of the table at `0x00711FC8` and passes it
to `0x0025BDA4` with the singleton's member at +0x40 (play a sound by name); `0x00321738` is the same shape; `0x00321800` passes
an index of 0 or more to `0x00297298`, which calls `0x00296D70` on the singleton's +0x4C member (the second machine);
`0x00321610` and `0x0032153C` set a halfword at +0x74 and +0x76 of the singleton to 0 or 1; `0x0032181C`, `0x0032140C` and
`0x00321690` take an index below 13 and build a name into a 0x40-byte buffer from a 12-byte-row table at `0x007120E4` before a
call. The nine entries after the first eight (`0x321634, 0x321560, 0x321570, 0x321650, 0x3213FC, 0x3214AC, 0x3214F4, 0x321678,
0x321660`) are small setters and getters of the singleton's fields (not read one by one). All seventeen: 1,248 bytes by the
inventory's sizes; **none was in the 102 above**. (Since ALBW-133 the caller is found and the commands are ported up to
their stops: "The sound commands, ported" below.)

**The (c) group (8 KB).** The singleton's members are made in the order of `0x00105DBC`; each (c) constructor is one of them:

| Offset | Constructor | What it makes |
|---|---|---|
| +0x20 | 0x00107CFC | 0x8C-byte object over 0x0010B6E0 |
| +0x24 | 0x00107C90 | 0x1A8-byte object over 0x0010B64C |
| +0x28 | 0x00109758 | list head (0x00105F80 to 0x00105F88 sets the +0x20 object as its second word, and 0x00105FB4 to 0x00105FE0 append the +0x2C and +0x34 objects to it) |
| +0x2C | 0x001097A4 | 0x30-byte object that holds the archive path (below) |
| +0x30 | 0x001095EC | 0x1C-byte object |
| +0x34 | 0x001064F8 | 0xA4-byte object with float blocks |
| +0x38 | 0x001078C0 | 0x94-byte object, pool of 96 records of 0x50 bytes |
| +0x3C | 0x00107AF8 | pool of 128 records of 0x138 bytes |
| +0x40 | 0x00106FC4 | the ring that the play-by-name calls fill (an empty ring, indices -1, -1, 0x00FFFFFF) |
| +0x44 | 0x00107AE0 | list, records of 0x18 bytes |
| +0x48 | 0x00107E6C | pool of 32 records of 0xAC bytes |
| +0x4C | 0x00107018 | the second machine |
| +0x50 | 0x00106714 | the first machine |
| +0x54 | 0x00107D38 | the seventeen-command block |
| +0x58 | none | set to 0 (0x00105F24); the third machines are made by the second (below, "The singleton's start, ported") |

So the pools belong to the singleton's sound-request side (the ring at +0x40 receives requests by name from the command
functions and the handlers: `0x0025BDA4` takes a name and an object, walks a free-record chain through the helpers `0x002DEB34` and `0x002DEAC8`, fills a record with `0x001E035C` and appends it to an array at +0x58 of its object; read only roughly). What each pool's
records hold (a voice, a request, a fade) was **not decoded**; "request records" is the best reading and is not checked. The
constructors stay (c)-sized (about 8 KB of pool and float constructors), to be ported as plain structures together with the
core story, since the game only reaches the members through the singleton.

**Where Jack.bcsar is opened: not found.** Searched: the string `rom:/World/Sound/Jack.bcsar` occurs once, in the literal pool of
`0x00105DBC` (read at 0x00105FA0, a stack record of a string-class vtable `0x006F5988` and the string pointer, handed to
`0x00109790`, which copies the string pointer to +0x24 of the +0x2C object and sets a flag byte at +4). A second, relative form
`Sound/Jack.bcsar` is in the literal pool of the static initializer `0x0059F24C`, which writes it as the second word of a small
record at `0x00711F88` (the first word zero; a 1 MB size and a destructor `0x00119024` registered next to it). No function
reads a literal for `0x00711F88` except that initializer, and a scan of the 121 functions of the survey for a read of +0x24 of
the +0x2C object found none. The system call that opens a file directly (`0x08030204`) is built only in `0x0010F7EC`, whose
callers (`0x0010DC6C`, `0x0010EC5C`, `0x003C8BF0`) are the log and print path and one function outside the sound code: **not
the sound archive**. So the archive is read through code that was not reached, most likely the sound library's own loader
(not located). Traced since (ALBW-144): the AudioTask's prepare opens it through the archive holder's slot +0x10
(`0x004991E4`), docs/startup-world.md, "The audio task's prepare, and the sound archive's open".

**The generator at 0x0079D770.** It is a `sead::Random` (xorshift128: `0x00111A64` is its 32-bit draw, `0x0010FD28` its seed
from the system tick, a call to system call 0x28, with the usual 0x6C078965 multiplier; note #851). It is seeded **once, at
start**, by the static initializer `0x005B9704` (an entry of the initializer table, at `0x006FE210` as an offset), which also
clears two 8-byte globals at `0x00714CC8` and `0x00714CD0`. The literal `0x0079D770` occurs in exactly five functions:
`0x005B9704` and the four range evaluators `0x001114C0` (float between bounds), `0x00111610`, `0x00111764` and `0x001118F8`,
which use it when the generator they are given is null. Every call to the evaluators that was found passes null: `0x00110EE8`
(its calls to the evaluators), `0x00299C04` and its helper `0x0029A460`, `0x00391CEC` and its helper `0x0039222C`; `0x00110EE8` is reached from
`0x00110988` (callers `0x001100CC`, `0x00110244`, `0x004A6694`), `0x00299C04` from the vtable entry `0x002999EC` (data word at
`0x006DA754`), `0x00391CEC` from the data word at `0x006E70C8`. None of the callers loads the global generator's address
`0x00715388`. A corrected earlier claim: **the name lookup `0x00110B44` does not use 0x0079D770**: it seeds a generator on its
own stack with `0x0010FD28` (so from the tick, every call) and draws once with `0x00111A64`. So the sound's draws never touch the
game's global generator; `0x00111A64` itself is the shared `sead::Random` draw that about 600 functions call, so it is ported
once with the shared random code, not with the sound. Not checked: whether any caller that passes a non-null generator exists
(none found among the callers above); whether the callers of the vtable-entered functions pass anything else.

### The singleton's start, ported (ALBW-125)

`src/game/sound/` holds the start decompiled by hand: `sound_system.*` (0x00103230 and 0x00105DBC), `music_machines.*`
(the three builders and their tables of states as native arrays of pointers to members, every handler a member function
that stops the program with its address until it is ported, the seven that do nothing (`bx lr`) as empty bodies),
`sound_parts.*` (the members, named by their constructors' addresses until the code that uses them says what they are),
with `src/game/common/state_mgr.h` (the state machine core, one template for the three owners' copies 0x0010BB50,
0x0010BC94 and 0x0010CF7C) and `src/game/sead/obj_array.h` (sead's `ObjArray`, the pools' arrays). The startup_chain test
runs the start inside main and in a heap one word short of each of the 287 blocks it allocates, and compares every block and
every byte it writes with the original's (tests/objects/sound_image.h, startup_sound.py).

What the port showed, each read from the code and checked by the test:

- **The eight event machines.** The 11-state builder 0x00109E58 runs **eight times**, from the second machine's constructor
  0x00107018, which keeps them in an array of eight (its +0x00) and in the fifth of its five lists (+0x54), each set back by
  0x00109DE4 (which ends in a change to state 0). So the second machine (Normal, PlayerDown, PlayerDownResurge) owns eight
  copies of the third (BardSong, StaffCredit, Race, the last boss...). Why eight is not read; one machine for each sound
  that can play at once is a guess.
- **The second machine's other parts:** a tree of nodes, one root (+0x12C) with three children (+0x164); four ramps (+0x178);
  four callbacks on itself (+0xE8, the functions 0x002960B4, 0x0029699C, 0x002968E0, 0x00296844).
- **The first machine's +0x68 to +0x74** are four small objects with numbers that read as effect settings: 60, 4000 and 100 with
  0.5 and 0.4 (the second, with a pointer to the three sizes 0xBE0, 0xE60, 0x820 at 0x00716150), and 250 with 0.4 and 0.5 (the
  fourth), which look like a reverb and a delay. Checked by ALBW-138: they are the reverb's and the delay's holders and
  parameters (next section).
- **The command block** (+0x54) holds **seventeen** callbacks on itself, not sixteen.
- **The word at 0x00714CB8** (set to 14 at the start's end) is the word at +4 of a small global at 0x00714CB4, whose bytes +1
  and +2 are flags. Read: 0x00408030 (at 0x0040812C) and 0x00408468 (at 0x0040848C and 0x0040849C) load it from that base and
  pass it as the second argument to 0x00419A74 and 0x00417EB8. What those do, and so what 14 means, is not read. Searched: the
  word 0x00714CB8 occurs once in code.bin, in 0x00105DBC's literal pool; the bases 0x00714C90 to 0x00714CBC occur in about 60
  functions, of which only the two above use 0x00714CB4.
- **The 0xA4-byte member +0x34** (0x001064F8) holds an identity matrix, an up vector (0, 1, 0), three blocks of six numbers and
  an angles object: it looks like the listener (a position and an orientation for 3D sound). A guess.
- **Running out of memory:** of the 287 places the start can run out, 108 leave a null member and go on, and 179 fault on the
  3DS (17 different instructions). docs/fixes.md lists them; ours stops at the same instruction.

### The sound system's part of the prepare, ported (ALBW-138)

The root task's prepare calls `0x004EC564` once (from `0x004ECBA8`, with the singleton `*0x00711F50`), guarded by the
byte at +0x78. Ported by hand in `src/game/sound/` (`SoundSystem::prepare`), with `sound_effects.*` (the effects) and
`sound_library.*` (what the game asks of nw::snd). In order:

1. **A volume ramp for each sound player** (`0x00320F90` on the archive player, the singleton's +0x24). Three arrays at
   +0x16C, +0x180 and +0x194, each with a slot per player (the count at +0x1C): ramps made at 1.0; the players
   (`0x00588A64`, the table at +0x20, 0x5C bytes each, indexed as `(i + 0x04000000) & 0xFFFFFF` by `0x00409F74`); and a
   sead delegate for each (vtable `0x006F7BCC`, its call `0x0068BB24`, the pointer to member `{0x00320EBC, 0}` at
   `0x006A36C8`), which each ramp calls when it moves. `0x00320EBC` hands the ramp's value to the player's volume setter
   `0x00407F88` (below 0 becomes 0, at +0x3C).
   **Ramp callbacks carry the value.** `0x0010C7F8` (a ramp's set) calls its callback with the new value left in `s0`, and
   every callback the ramps are given reads `s0` (`0x002975CC`, `0x002974F0`, `0x0048BCD8`, `0x001DFEB4`, `0x001DF678`,
   `0x001DF968`, `0x001DF7F0`, `0x00320EBC`), so they are `sead::Delegate1<T, float>`; ALBW-125's model dropped the value,
   and `Ramp::onDone` is now `IDelegate1<float>*`.
2. **The effects** (`0x0025B324` on the first music machine, +0x50): a 0x34800-byte heap "SoundFxHeap" (`0x0010B954` in the
   current heap) at +0x64, then `0x0025B1B4`, then the byte at +0xD8. `0x0025B1B4` empties that heap, sets the reverb's
   parameters (early 5 ms, fused 1200 ms, pre-delay 15 ms, coloration 0.5, damping 0.75, the default filter sizes, early gain
   0.8, fused gain 0.9, no high pass), builds it through the factory `0x00493800` (kind 5) and, if its work buffer fits the
   heap (0x12700 bytes against 0x34800), hands it to aux bus 0; then the delay (260 ms, feedback 0.6, damping 0.6, all four
   channels; kind 6; 0x21200 bytes against what the heap has left) to bus 1. The factory makes a 0xC-byte wrapper (vtables
   `0x006F5AF8`, `0x006F5AD0`) and nn::snd's 0x14-byte DSP effect (`0x003DC2BC`, `0x003DBB54`); the bus hand-off
   (`0x0048CD04`) takes the work buffer from the heap (`0x0048C7F8`: a 0x1C-byte record, a disposer with vtable
   `0x006F5230`, and the buffer at 0x20 alignment), hands the effect on through the bus's owner (the audio manager, +0x04)
   to its framework part's slot +0x24 (`0x0048F0B0`: nw::snd's AppendEffect for a DSP reverb, `0x004082C8`, or delay,
   `0x00408254`, on bus 1 for the bus id 1 and bus 0 for any other), and keeps the holder in the bus's running list; a refusal gives the buffer back (`0x0048C91C`). A busy bus (an effect being taken off, or its flag at +0x3C) puts
   the holder in its waiting list instead. The sizes are nn::snd's (`0x003DBD18`, `0x003DB7C4`), with times turned into DSP
   frames as `((ms * 1000) * 0xD6853CC1 >> 32) >> 12`.
3. **"GROUP_STATIC" loaded**: the data manager's archive (`0x0057F260` on +0x140), the group's id (`0x0056D3E4`), and if it
   has one, its data loaded (`0x00495BD0` with -1, 0, 0; the answer is not used).
4. **The sound heap's level kept** (`0x0041E1C4` on +0x144): the level goes to +0x10 and -1 to +0x14, +0x18 and +0x1C.

#### The library's side

The archive player, the data manager's archive, the group load, the sound heap and the aux buses are nw::snd's objects,
which the platform layer replaces (the boundary approved on ALBW-138). The game-side code above is ported as it is; its calls into the library
go through `SoundLibrary` (`sound_library.h`): `hasArchive` (`0x0057F260`), `itemId` (`0x0056D3E4`), `loadData`
(`0x00495BD0`), `dataLoaded` (`0x0056BD28`), `saveHeapState` (`0x0041E1C4`), `appendDspReverb` (`0x004082C8`) and `appendDspDelay` (`0x00408254`).
The platform answers them since ALBW-146 ("The library on the PC", below); with none set, each stops the program as not
ported. ALBW-138 kept the bus's hand-off (slot
+0x24 of the bus owner's +0x14) behind the interface whole; it is game code (`0x0048F0B0`, the framework part's), ported
on ALBW-145, and only the two nw::snd calls it makes are the library's. The players, the sound heap and the buses are given
to the game's objects by whoever opens the archive (on the 3DS the archive's open: `0x004959A8`, `0x00495B14` or
`0x00495834`, reached from the archive holder's `0x004991F0`, set the data manager's +0x220). That runs inside the AudioTask's
prepare, before the root prepare reaches `0x004EC564`: docs/startup-world.md, "The audio task's prepare, and the sound
archive's open (ALBW-144)".

**The ids must be the original's.** The stand-in for `itemId` is `src/platform/audio/csar.h`'s `find`. The test
sound_archive_ids runs the original lookup (`0x0056D3E4` into the string tree's search `0x0056B544`) in Unicorn on the
string block of the player's own `Jack.bcsar` (ALBW_DUMP, read only, nothing kept) for every one of the archive's names
and for near misses of each kind the tree tells apart: all agree (3,727 names asked on the USA dump).

#### The sound heap's level (what the group load leaves)

`0x0041E1C4` locks the sound heap and calls the frame heap's save (`0x0041DCAC`), which answers the number of its
sections less one after making a new one, or -1 when it has no room for the state record (`0x003E6B78`) or the section
(`0x0041D87C`). The singleton's +0x10 to +0x1C are a stack of four such levels:

- `0x004EADBC` (`SoundSystem::keepHeapLevel`: save at depth k below 4) keeps a new level at depth k unless one above 0 is there, and clears the deeper ones;
- `0x004EAC54` (back to depth k; `SoundSystem::loadHeapLevel`) hands the level at k, or the nearest shallower one above 0, to the heap's load
  (`0x0041E178`, which frees what was loaded after it), and clears the deeper ones;
- `0x004EB9F4` (`SoundSystem::loadHeapStart`) hands back the level at +0x10 (the one the prepare kept) and clears the rest.

So later game logic reads the level twice: it compares it with 0 and hands it back to the heap. It never reads the heap's
room: no size check on the sound heap was found in these three or in the prepare. What the group load does to the room on
the 3DS (the heap's size less GROUP_STATIC's files and nw::snd's records) is **not checked**. `0x00495BD0`'s answer is
dropped here; a place's groups read it (`0x004EA028`): a load that failed keeps no level. The platform's `saveHeapState` must answer as the 3DS
does: the level its later load returns to, above 0 when it worked, -1 when it did not (docs/fixes.md).

#### Tests

startup_sound_prepare (tests/objects/startup_soundprep.py and soundprep_image.h): after main, the state the library leaves
once the archive is open is made up the same way on both sides (players, the sound heap, two buses, the library's
answers) and its calls are hooked and compared in order with their arguments. Cases: the whole prepare, twice; no group,
busy buses, no archive (the lookup reads through null on the 3DS), refused effects, no players, heaps too small for each
array and for the effects' heap; then the effect functions alone (the factory with each kind of parameters and no room,
the buffer's attach and release, the hand-off to a busy bus from either list, parameters at their edges). Every byte the
prepare writes into new blocks and objects made before it is compared, the buses' lists included. Since ALBW-145 the
buses' owner is a real audio manager whose framework part is the sound system's, so the hand-off (`0x0048F0B0`) runs as
it is on both sides and only nw::snd's AppendEffect calls are hooked; it is also called alone (a bus id past 1, no
holder, no wrapper, kinds recorded over a wrapper, which reach nw::snd's other overloads). Branches no case reaches are
listed with their reasons in tests/differential/test_startup.py (PREP_WAIVE).

### The processor-side effects, ported (ALBW-139)

The effect factory `0x00493800` can build four effects that run on the main processor: through its jump table at
`0x00493828`, kind 1 is nw::snd's reverb (`0x0040D2DC`), 2 nw::snd's delay (`0x0040CA14`), 3 nn::snd's reverb
(`0x003E099C`) and 4 nn::snd's delay (`0x003E00A8`). Kind 0 goes where 7 and up go (`0x00493C6C`): only the kind and the
parameters are recorded, so ours now does the same there (it stopped as not ported before).

**Never called; preserved.** A scan of code.bin for every BL and BLX to each address and every word equal to it finds:
the factory called only at `0x0025B24C` (kind 5) and `0x0025B2BC` (kind 6), both in `0x0025B1B4`, and named by no word;
each of the four constructors and four parameter functions called only from its own kind's case in the factory; each of
the four vtables (`0x006F045C`, `0x006F043C`, `0x006EFD80`, `0x006EFD70`) named once, in its constructor's literal pool;
the two filter updates reached only from those classes' members. So the game never makes one of these objects. They are
in src/game/sound/cpu_effects.h, compiled, tested, and called by nothing; the factory's kinds 1 to 4 still stop as not
ported (building them needs the wrappers' members, which are not ported).

**What they do.** Each reverb keeps its parameters (times in milliseconds, four levels from 0 to 1, a pointer to three
filter sizes: comb 0, comb 1, all-pass) and works out its filters from them in the mixer's integers: the early-reflection
and pre-delay lines at least 4.888 ms long (one frame of 160 samples), each comb's feedback `10^(-3 * length / (fused time
* 32728))` (a 60 dB fall over the fused time at the 3DS's sample rate) times 128, the gains and damping times 128 (the
damping at most 0.95, its two coefficients turned negative when the high-pass byte is 1), then clears its work buffer. A
parameter set is refused when a level is below 0 or (as a signed bit pattern) above 1, when a given filter size is 0, or,
once a work buffer is held, when a time or size passes what the buffer allows. The delays keep a delay in frames (at
least 1), a feedback and damping times 128 and a channel count of 2 or 4.

Two differences between the two libraries' copies, both kept: nw::snd's reverb takes the parameters' first 0x22 bytes
(through +0x21) and reads its high-pass byte at +0x21, its four-channel byte at +0x20; nn::snd's takes the word at +0x20
whole (its padding with it) and reads its high-pass byte at +0x20. nw::snd's delay takes 0x0D bytes of its parameters,
nn::snd's all 16. The default filter-size tables each reverb points at (`0x007A0694`, `0x007A3A98`) are BSS, filled at
start-up by `0x005B9764` and `0x005B9780` with 0xBE0, 0xE60 and 0x820; ours are constant tables with those values.

The constructors leave some bytes as they were (the largest times allowed, the work buffer's size, the four-channel
permission, padding); ours sets them to 0. Nothing in these classes reads them before the work buffer is handed out,
which sets them (not ported).

#### Tests

tests/differential/test_cpu_effects.py (its CLI tests/audio/cpu_effects_cli.cpp reads each effect from the 3DS layout into
our class and writes it back): the constructors over junk, with the bytes they leave checked on the original alone; the
parameter functions with every level at and past its bounds (NaNs, infinities, -0, denormals), filter sizes absent, the
effect's own, a start-up table or given, each limit met and passed, with and without a work buffer; the filter updates
alone with times around the floor and past 2^32 / 1000, a fused time of 0, negative and large filter sizes, every damping
bound and high-pass byte. Every byte of the effect, the parameters and the work buffer is compared, with the answer and
errno; every instruction and both outcomes of every condition are reached, except the delays' constructors' test of a
channel count they set to 4 just before.

### The audio manager, ported (ALBW-145)

The AudioTask's prepare (`0x004A081C`) makes the audio manager in the current heap (`0x0049E74C`, 0x3C bytes, vtable
`0x006F762C`, a sead singleton kept at `0x007165A0` with its disposer, vtable `0x006F761C`, at its +0x04) and starts it
(`0x0049E9DC`) with the task's parameter: the sound system's list object (Links109758), which the root prepare gives the
task through the sound system's preset (`0x00588054`). The path is in docs/startup-world.md, "The audio task's prepare,
and the sound archive's open (ALBW-144)". Ported in src/game/sound/audio_mgr.h and sound_parts.h:

- **The start** copies the list object's framework part, third part, archive player and archive holder (+0x04 to
  +0x10) into the manager's +0x14 to +0x20 and moves its members into the manager's own list. A part it lacks is made in
  the heap it was given and owned (+0x39 to +0x3B): the framework part's base (`0x0010B6E0`, 0x8C bytes), the archive
  player's base (`0x0010B64C`, 0x16C bytes), a third part (`0x00493EAC`, 0x10 bytes). The game's list object has no third
  part, so the manager always makes its own. Then, in order: the framework part's start, the player's (nothing), the
  third part given the manager, the holder's open, each member's start, the holder's set-up; the manager is started.
- **The framework part's start** (`0x00321368` over `0x0048EF78`) copies its settings into nw::snd's system parameters
  at +0x30, then either starts nn::snd, sizes nw::snd's work, takes it from its heap (+0x18, the current one when none)
  and starts nw::snd with it, or (with +0x5C set) only sizes and hands over the user work. It then sets the master volume
  to 1.0, sets `0x003DE2D0` to 0 and hands nn::snd's output mode to nw::snd when it is 0, 1 or 2.
- **The holder's open** (`0x004991F0`) keeps the manager and opens the archive by its kind byte (1 by path, the game's;
  2 from memory; 3 by path the third way). **Its set-up** (`0x004992F4`) sizes the archive player's memory (scaled by
  +0x14, or the need plus +0x10 when that is set), takes the stream buffer, the player's memory and the user area from
  the holder's heap (`0x0048EBE8`), sets the player up and makes the sound heap of +0x0C bytes.
- **The members**: the bus part (`0x0048CB18`) makes its aux buses once, each owned by the manager; the 3D part
  (`0x0048C6A0`) takes its work memory and starts nw::snd's 3D manager when the archive is available, and joins the
  listener to it (`0x00112364`).
- **Once a frame (ALBW-277)**, from the calc tree: the AudioTask's calc (`0x004A07E0`) runs the manager's
  (`0x0049E89C`), once started, in this order:
  - **the archive player's** (the game's `0x00320F20`), only with nw::snd's sound system running (`0x00408458`): a step of
    each sound player's volume ramp (`0x00489AD8`), the sound system's `0x004E9A08`, the library player's update
    (`0x0048ECF4`, under the player's lock when its +0x168 is set), the sound system's `0x0025BF64`. For the two of
    the sound system's own see "The start of the sound's frame" and "The end of the sound's frame", below;
  - **the third part's update** (`0x00493D8C`: once the fade at `0x007A3AAC` reaches 0 with its state 1 and +0x08 at 1,
    every sound player's sounds are stopped, `0x0048ED44`). The fade is part of an object of nw::snd's (`0x007A3AA8`),
    whose static initializer (`0x005F00A8` into `0x004188A4`) starts its four words at 0, as ours does;
  - **each member's**: the aux buses' (`0x0048CBFC`) and the 3D part's, which does nothing (`0x00491168`). On each bus
    nw::snd says is free (no effect on it and none fading out, `0x0056D50C` through `0x0048F1EC`), the effects being taken
    off give their work buffers back; then those waiting start (`0x0048CA2C`), each with a new buffer.
- **Never called; preserved**: the third part's slot +0x14 (`0x0057EE84`, with the members' slot +0x2C, `0x0057E050`).
- **The manager's stop and destructor** (`0x0049E92C`, `0x0049EC8C`, `0x0049EBF8`) and its delete (`0x0049E800`, and
  through its heap `0x0049E84C`) are ported, and so are the parts' own stops and the default player's destructor
  (ALBW-149). Nothing in the start-up stops or deletes the manager. In the stop's order:
  - **The archive player** (`0x0048ED90`) does nothing unless nw::snd's archive player holds an archive that is
    available (`0x00569F1C`). Then every sound player's sounds are stopped at once (`0x00407AB8` with 0, the loop of
    `0x0048ED44`), the data manager's +0x228 is set to 0 (`0x004957A8` with 0 stores it and returns), the sound heap is
    given back through its deleting destructor (`0x004945B0`: its memory, then itself), nw::snd's archive player is
    finished twice (`0x0040C0CC`; the second finds no players), the player's memory and stream buffer are given back,
    and the data manager lets go of what the archive's open left (`0x004957DC`: +0x220 to +0x22C, which only nw::snd's
    opens set; the library on the PC leaves them 0).
  - **Each member**: the bus part (`0x0048CEC0`), once started, clears each bus's effects through the framework part
    (`0x0048F094`, bus 1 as B and any other as A, then `0x00412E98` with 0 frames) when its running list has any, and
    empties its waiting, running and leaving lists. The 3D part (`0x0048C7A0`) finishes the 3D manager (`0x00409008`)
    and gives its work memory back.
  - **The framework part** (`0x0048F20C`) finishes nw::snd (`0x0040855C`) and nn::snd (its slot +0x40, `0x003D2F98` in
    both vtables), gives the work and user work back, and clears +0x54 and +0x5D.
  - **The default player's destructor** (`0x0048EEB0` over `0x0048EEC0`) gives back the stream buffer, the player's
    memory and the user area, the sound heap, and the data manager (its slot +0x04, `0x00495C2C`), then its own block.
  On the PC the library finishes nothing it does not own: the players and the sound heap's blocks are given back, the
  bus's effect is taken off the mixer at once (nw::snd would fade it over the frames; the game passes 0), and nw::snd's
  system, nn::snd and the 3D manager have nothing to finish.

The library's calls the start makes are on SoundLibrary (docs/fixes.md). Polymorphism is native: the parts are C++
classes (Part10B6E0 under Part107CFC, Part10B64C under Part107C90, the members under AudioMember) and the original's type
tests, which every object given passes, are the static types.

#### Tests

startup_audio_prepare (tests/objects/startup_audioprep.py and audioprep_image.h): after main, the library's calls are
hooked on the original's side and answered the same on both sides, and compared in order with their arguments. Cases:
the game's way; a user area, a size beyond the need, opens from memory and the third way, no open, no player memory, the
3D manager refused, the archive not available or none (read through null), the user work only, no room for the work,
the buffers and the buses, bus counts of 0, below 0 and too large, the manager's own parts beside the members, its own
player made in no room (the open, the 3D part's start and the set-up each read through null), heaps too small for the
manager and each part, a second prepare, the holder's own heap; then the third part's slot +0x14 and its update through
the fade's states, and the manager deleted directly or with its heap; then, once started, stopped and deleted (ALBW-149):
the game's way, with sound players, with effects running on both buses and on a third, with no buses, the archive not
available, each mix of work and user work, no player memory, and its own player with and without a user area or a data
manager. gamesound_finish checks the library on the PC's side of the teardown. Every byte the prepare writes into the blocks it
makes and into the sound system's objects is compared. Branches no case reaches are listed with their reasons in
tests/differential/test_startup.py (AUDIO_WAIVE).

### Anomalies noted, not chased

0x0010E3C4's misaligned tail is at 0x0010E524 (listed as its own function here); 0x001108B0 ends without a visible call or
branch before the next function; 0x00110988 passes an integer counter where 0x00110EE8 reads a float; 0x0010F9AC reads a
field before its null test. (0x00109A64's store to address 0x14 at 0x00109D48 cannot happen: with no ramps, the loop before
it has already faulted at 0x0010C7F8. ALBW-125.)

### The sound commands, ported (ALBW-133)

**Who runs them.** The event-script interpreter `0x0030A5B4` switches on the halfword at +0xA of the current record
([this+0xF0]); its case at `0x0030AEAC` reads the record's word at +4 (the low half is the command's index, the high half
its argument) and calls the dispatcher `0x0032178C` with the sound system. The dispatcher (an 8-byte stub at `0x0032178C`
falling into `0x00321794`) does nothing for an index of 17 or more; otherwise it calls the delegate at +0x54 plus 16
times the index through its vtable's invoke (`0x0068B714`), with the argument. Seen in play on the emulator reference
(docs/emulator.md): (0, 5) as the opening starts, and (7, 4) and (10, 4) in Gulley's wake-up scene, all from that case.

**The seventeen** (`src/game/sound/sound_commands.cpp`, `SoundSystem::runCommand`). Each is ported up to the first
function it calls that is not ported; there ours stops the program naming it, as `notPorted` does everywhere:

| Index | Command | What it does before its stop | Stops at (system) |
|---|---|---|---|
| 0 | `0x003217B0` | an argument below 0x47: the name at that index of `0x00711FC8`, its id from the archive (`0x00587FCC`: the archive player's data manager, `SoundLibrary::hasArchive` and `itemId`); an id of 0xFFFFFFFF ends it; then the ring (+0x40) checks whether it may start (`0x0025B970`, below) | `0x0025BDE0` when it may (the rest of `0x0025BDA4`: a free entry taken and begun); in the check, `0x002DF174` by the sound's user parameter (its bit 2 asks the sound system's pool, `0x00547224`, ALBW-181) |
| 1 | `0x00321738` | an argument below 0x47: the ring's sounds of that name stopped (`0x0025BCAC`, below, ALBW-163) | none |
| 2 | `0x0032181C` | an argument up to 12; 0 asks the first music machine for the room's music (`0x00539000`, ALBW-126), the others copy row n's name of `0x007120E4` into a 64-character string; nothing when the name plays already (`0x00540A70`); otherwise, when the second machine is busy (`0x00540980`, below) and the row's +4 is 0 or more, the music stopped as command 3 stops it with that many frames, then the name played over the row's +8 frames (`0x00259354`: the second machine's play with no marks, then the first machine's `0x00259384`, nothing) | none |
| 3 | `0x00321800` | an argument of 0 or more: `0x00297298`, the second music machine's stop of its third machines (`0x00296D70`, all of them, any music, the held ones kept, over the argument's frames; below, ALBW-177) | none |
| 4 | `0x0032140C` | as 2; then the second music machine's play by name (`0x00297138`, the same code as `0x004EA120`) | none |
| 5 | `0x00321610` | an argument of 0 or more: the sound system's +0x74 set to 1 above 0, else 0 | none |
| 6 | `0x0032153C` | the same for +0x76 | none |
| 7 | `0x00321690` | as 2; then `0x004EBB28` with the row's third word: the second music machine's play (`0x00294404`, below, ALBW-177) | none |
| 8 | `0x00321634` | (an argument below 0 taken as 0) `0x004EC4FC`: a 64-character string made (`0x00689024`) | none |
| 9 | `0x00321560` | `0x004EB4A4`: with the sound system's +0x7B clear, +0x7F set; otherwise the music stopped as command 3 stops it (`0x002972A0` with 0) | as 3 |
| 10 | `0x00321570` | as 2; then the third machines of the second machine's first three lists that play the name marked (+0x38 gets 0x100; `0x00296784`, below) | none |
| 11 | `0x00321650` | `0x00296A38`: every third machine in the second machine's first three lists marked (+0x38 gets 0x200, +0x6C 1) | none |
| 12 | `0x003213FC` | the second machine's call of that index (`0x002973C4`, below): its delegates 0 to 3; nothing for another | none |
| 13 | `0x003214AC` | an argument of 0: the second machine's play held (`0x002944C4`, below) with the name at `0x00711FB0` | none |
| 14 | `0x003214F4` | an argument of 0: `0x004EA120`, the second music machine's play by name (`0x00297140`, below) with the same name | none |
| 15 | `0x00321678` | the sound system's +0x80 cleared | none |
| 16 | `0x00321660` | and set | none |

**The names.** The 71 at `0x00711FC8`, the 13 rows of `0x007120E4` (a name and two words each) and the one at `0x00711FB0`
are read from the player's code.bin into `albw::GameTables` (none is in the repository). Rows 1 to 7 of `0x007120E4` have
no name in code.bin: the static initializer `0x005E3428` puts them there before main, from the eight words at `0x00711F90`
(row 1 the seventh word, rows 2 to 4 the third, second and first, rows 5 to 7 the fourth to sixth; `0x00711FB0` the
eighth), and the loader reads them the same way. `0x004994B0` formats a row's name into the 64-character string with the
name as the format; none of the 13 holds a '%' (checked), so ours copies it.

**Parameter ranges** (`src/game/sound/sound_ranges.cpp`). Four evaluators draw a value from an entry's range, a minimum
and a maximum: `0x001114C0` (floats at +0x30 of the first entry, +0x2C of the second), `0x00111610` (+0x28, +0x24),
`0x00111764` (+0x20, +0x1C) and `0x001118F8` (16-bit integers at +0x38, +0x34). The pair they get (`0x00110EE8` copies its
0x11 bytes) names the two entries (+4, +8) and a mode (+0x10): 1 the first, 2 the second, 3 both, added by the first
evaluator (and the integer one, kept at 0 or above) and multiplied by the other two; any other mode gives 0 (the first
and the integer one) or 1. A maximum of 0 gives the minimum with no draw; otherwise min + u * 2^-32 * (max - min) for a
draw u of sead::Random (`0x00111A64`), the integer one the high word of the product. With no generator given they draw
from the one at `0x0079D770` (seeded from the system tick by `0x005B9704`; ours when first used, docs/fixes.md). The
lookup `0x00110B44` finds a name by binary search (strcmp, `0x0010FBAC`) in a table of 12-byte rows (the name, the first
and last entry); among those 0x44-byte entries, when the weights (+0xC) of those marked (+0x42) sum above 0, one is drawn
from a generator seeded from the tick, the running sum counting every entry's weight, marked or not (so a negative weight
can leave none picked); otherwise the entry matching both keys (+0xC, +0x14) is taken at once, or the best of those with
a wildcard (0xFFFF) in one or both (10 for one key matching beside a wildcard, 1 for two wildcards). Who calls the
evaluators (`0x00110EE8`) and the lookup (`0x00110218`, `0x00110280`, `0x004A66D0`, `0x005817E0`) is not ported.

**Tests.** sound_ranges (tests/differential/test_sound_ranges.py): the four evaluators in every mode with each maximum
zero, -0, a NaN or drawn, a generator given or not, and the lookup over made-up tables (names with bytes above 0x7F,
missing names, counts of 0 and below, weights summing to 0, below 0 and past 2^31, every key form), on both sides, with
the generators' states and the tick after compared. startup_sound_commands (tests/objects/startup_soundcmd.py): after
main, each command through the dispatcher with arguments on each side of its tests, the three records seen in play, the
play-by-name path with the archive's answers (startup_soundprep.py's 'popen'; the sound's player and user parameter
by 'sinfo', ALBW-146) through each branch of the ring's check, the ring's flags and its list, the music
stop and the marking with the third machines moved between the second machine's lists and held; both sides stop at the
same function, and the words the commands may change are compared after each. What neither test reaches is listed with
its reason in the tests (WAIVE, SCMD_WAIVE).

**The ring's check** (`0x0025B970`, ALBW-146). With the ring's +0x84 clear it first asks the archive for the sound's
player (`0x005883B0`: the data manager's archive, then nw::snd's info read `0x00569710` into `0x0056CC94`, whose +4 is
the player; -1 when the id is not one of the archive's sounds): players 2 and 3 (ids 0x04000002, 0x04000003) go on,
4 never, 5 to 7 only with the ring's +0x85 set, any other (and none) is refused (the jump table at `0x0025B9A4`). Then
it reads the sound's user parameter (`0x00588174`: `0x00569884` into `0x0056CDA0` and `0x0056B904`: optional value 31
after the mask at +0x14 of the sound's info, -1 when absent, 0 when the id is not a sound) and acts on its bits: bit 2
asks the singleton (`0x00547224`; not 0 refuses), else bit 0 with the ring's list not empty asks each sound in it
(`0x0052EF04`; one that answers refuses); then bit 3 has the sound system's pool stop the sound at once (`0x002DF174`,
ALBW-183: below, "The first machine's field handlers"), else bit 1 has the ring stop the sound's entries at once
(`0x0025BCE8` with 0 frames, below); and it answers 1. Past the check (`0x0025BDE0` on, ALBW-183) `0x0025BDA4` takes a
free entry of the pool (`0x002DEB34`; one still in a list is given back and the next taken), begins the sound on it
(`0x001E035C`, on its own handle through the ring), puts it at the end of the ring's list and answers it; with no free
entry it answers 0, and an entry whose begin failed is given back.
Both archive reads first offer their answer to a hook object at the archive's +8 (nw::snd's parameters hook) when it is
there and on: ours has none (whether the game sets one is not checked).

### The music played by name and the ring's stop, ported (ALBW-163)

**The ring's stop** (`0x0025BCAC`, from command 1). The name's id from the archive (none: nothing), then `0x0025BCE8`
over the ring's list (+0x58; its offset +0x64 is 0 from the constructor `0x00106FC4`, so an entry starts with its node).
Each entry's next is read before the entry is looked at. An entry no longer in use (`0x0052EF6C`: its +0x109 clear and
its handle, the pointer at +0x24, holding no sound) is taken out; one that is the sound (`0x0052EF04`: in use, and the
id is its handle's sound's, or +0xE0 when the handle holds none, or its +0xE4) is stopped (`0x00110DB8`: +0x109
cleared, +0xF8 0, +0xF4 0x00FFFFFF, then the handle's sound stopped over the frames, `0x00110DDC`) and taken out when
the frames are 0. Both callers (command 1 and the ring's check) pass 0. What an entry is, its size and what makes one
are not traced.

**The second music machine's play by name** (`0x00297140`, from command 14 through `0x004EA120`). It looks the name up
twice. With an id: the first machine of the third list (+0x34) whose handle holds that sound (`0x00540568` over
`0x00537E04`) is the answer; then the first of the second list (+0x24) that holds it or waits to play it (+0x40,
`0x005405D4`). Otherwise the first free machine (the fifth list, +0x54; none: null) is used:

- with the second list not empty, or the first and the fourth both not empty, it is told what to play next
  (`0x00257FC4`: +0x40 the id, +0x48 the frames, +0x64 cleared; nothing waiting, +0x40 -1, when its handle already holds
  that sound) and moved to the end of the second list;
- otherwise it starts the music at once (`0x00258E74`, below); started, it moves to the second list. **A machine
  whose start fails is still the answer, and stays free.**

**The third machine's start** (`0x00258E74`, `0x00258F5C`). No item of that name (`0x005883F8`): no start. Else +0x44 is
cleared and the start runs with the id: +0x40 becomes -1; a start held back by +0x64 waits while the handle holds a
sound (and +0x64 is cleared when it holds none); the sound playing already is not started again. A sound the handle
still holds is stopped at once when its virtual at +0x14 answers true (**what that virtual is in nw::snd is not
checked**). Then nw::snd's `0x004090E0` (the actor's virtual +8; `prepareSound` in ours) starts the sound on the
second machine's actor (+0x64) into the handle (+0x0C), with a start info on the stack when the frames are above 0
(its words 1, 2, the frames, then -1 four times and 0xFF among zeros; what they mean is nw::snd's, not checked; +0x48
keeps the frames) or none. Its answer goes to +0x10; 0 is a start, and then the music's kinds are set.

**The music's kinds** (`0x0025716C`). The music's label from the archive (`0x00588154` over `0x0056CAD4`) is copied into
a 64-character string and looked for words in (`0x006916F0`, sead's SafeString include). The first that matches sets
a bit of +0x38: the field's music (the table at `0x00711EB0`'s first name, or the sound playing being the one its
sixth name has) 1; the dark field or the castle (its third and fifth names) 2; "BATTLE_ROOM_FIN" 8; "BATTLE_ROOM" 4;
"BOSS" 0x10, with 0x20 more for "BOSS_CLEAR"; "BARD" 0x40, with +0x6C set and +0x60 3. The table's 15 names are read
from the player's code.bin (none is in the repository). Then 0x80 when the room's kind (the byte at +0x18 of the
object at `0x00709DF8`, `0x004B083C`) is 8 or 0x26, or the engine singleton's +0x25 is 3; the user parameter's bits
0xC00000 set +0x6C, 0x800000 adds 0x200. With +0x6C set the second machine raises its second node to 1.0
(`0x0029740C`), over 30 frames when a machine of its first list is not held (+0x6A clear, `0x0054030C`) and at once
otherwise. Last, the stream's tracks: those of +0x60 to full volume and the others to silence, at once (`0x00258038`
each: nw::snd's StreamSoundHandle made from the handle, `0x00409BC8`, its SetTrackVolume `0x0040ECC8` when the sound is
a stream, then `0x00409B8C`), and +0x60 back to 1. With +0x60 at 1 when the start comes (as the reset `0x00109DE4` and
each kinds' pass leave it; whether the third machine's states change it is not checked), a bard's music plays its first two tracks and any other its first track only. What the bits of +0x38 do later is the third machine's states' (ALBW-126).

**The other roots.** `0x004EBB28` (command 7) is the second machine's play `0x00294404` with the row's third word and
both marks, then the first machine's `0x00259384`, which does nothing. `0x004EC4FC` (command 8) asks the first machine
for the room's music (`0x0053900C`) into a 64-character string and, when it names one, has the second machine play it
(`0x00294404`); the first machine's empty call after it is left out of the code. The room's music is a later story
(ALBW-126); ours stops at it.

**The library's side.** A sound is nw::snd's (a BasicSound; its id at +0xAC). The game holds sounds through handles
(4 bytes: the sound, or none) and asks the library about them; in ours `SoundLibrary` (`src/game/sound/sound_library.h`)
has a call for each: `prepareSound`, `soundId`, `soundVirtual14`, `stopSound` (0x001110BC, nw::snd's BasicSound::Stop),
`attachStream`, `setTrackVolume`, `detachStream` and `itemLabel` (and those of ALBW-177, below), with the handles as
native structs over an opaque sound. On the PC, starting the game's sounds is not wired to our sound player yet: the start stops the program as not
ported, and so the calls about a sound never see one (the table below).

**Tests.** startup_sound_commands answers the library on both sides with made-up sounds (an id each; tests/objects/
startup_soundcmd.py hooks nw::snd's functions on the original's side and our test library answers ours): the ring's
entries in each state, the play by name through each list, the play by name called alone with its answer compared (a refused start's machine
included), the start called alone with each held, playing and stopping case, the second node raised from below its
target, frames above, at and below 0 and a refused start, and the music's kinds by labels holding each word (the table's
read from the player's code.bin), a label of 63, 64 and 70 characters, each room kind and the engine's byte, the user
parameter's bits and streams or not. The handles, the lists, the second node's ramp and the words each changes are
compared after each.

### The second machine's play and the music's states, ported (ALBW-177)

**The play** (`0x00294404`, from commands 7 and 8). Nothing while the second machine's +0x1A4 is clear. With frames or
either mark (commands 7 and 8 pass both), the machine comes from the play by name (`0x00297140`, above); unless it
has started (+0x64), the marks set +0x68 and +0x69, and then it starts or waits (`0x00258520`): a started one does
nothing; a marked one waits the frames (+0x44; at least 1); frames above 0 are waited; otherwise a sound the handle
holds is started (`0x0040D80C`, nw::snd's StartPrepared by the reading below) and its state chosen. With none of the
three, the name's id (no such name: none) is played by id.

**The play by id** (`0x00293DC0`). Without the hold, nothing when a machine of the first list that is not held plays it
(`0x00540288`); with it, the held ones that play it are stopped over 10 frames first (`0x00295D34`, below). The machine
is the third list's playing it, the second list's playing or about to (as the play by name finds them), or the first
free one (none: no play). It leaves its list; the hold sets +0x6A. Then it starts now (`0x00258CF4`): started, it goes
to the end of the first list and, when Link's object (`0x0070FB60`) has a +0x28 whose
+0x04 is not exactly 1.0 (`0x00556E64`), the machine's sound gets nw::snd's command 0x0B and its +0xE4 set to 0.25
(`0x00258ED4`, not for a held machine; what either does is not checked); not started, it is reset and freed.

**The start now** (`0x00258CF4`). No id: no start. +0x40 becomes -1 and +0x44 0; a machine marked started waits while
its handle holds a sound (and is unmarked when it holds none); the sound playing already is started (`0x0040D80C`) and
its state chosen; otherwise nw::snd's `0x004090A0` (`startSound` in ours: `0x004090E0`, then `0x0040D80C` on success)
starts it, with the same start info as `0x00258F5C` when +0x48 is above 0, and its answer goes to +0x10; 0 is a start,
and then the music's kinds are set (`0x0025716C`) and its state chosen. The answer is +0x64.

**The music's states** (`0x00257528`). The machine is marked started when +0x10 is 0; +0x44, +0x48 and +0x50 to +0x5C
are cleared and +0x40 is -1. When the handle holds a stream that has read its info (`0x0056A1A4`, nw::snd's
ReadStreamSoundDataInfo by its shape: not checked), +0x6B takes its first byte (a loop flag, by its use) and +0x62 its
second word; with the loop, +0x50 is the fourth word less ten times +0x62, or the third word when that is larger
(compared unsigned; the subtraction wraps). Then, unless held, the state (the third machine's table at `0x006A3720`) is
chosen by the first of these that holds, the names being the table at `0x00711EB0`'s by index (read from the player's
code.bin) and one in the code (`0x00257918`):

| When | State, and what else |
|---|---|
| the engine singleton's +0x25 is 3 | 3 (StaffCredit), +0x6C set |
| the room's kind is 8 or 0x26 | with the stream's info read: 2 (DemoFrameCheck), +0x6C set, and for the code's name the first machine's bit 8; without it, nothing |
| names 6, 10, 3, 11 | 5 (KinSta), 6 (EventZora), 7 (DungionCastle), 8 (EventTriforce) |
| name 12 | no state; the first machine's bit 0x10 |
| name 13 | in a room of kind 2 to 5, 0x16 or 0x17 with +0x38's 0x100 clear, the second machine's third node lowered to 0.4 at once (`0x00293DA0`); then 4 (Race) |
| +0x38's 0x40 (a bard's music) | 1 (BardSong), and the third node raised to 1.0 at once (`0x00293CF0`) |
| names 7, 8 | 9 (BossMediumGanon2nd), 10 (BossMediumGanon2ndEvent) |
| name 1 | no state; event flag 0xA6 set in the save object (`0x0070B728`'s flags, `0x004CDF40` over `0x00120B44`'s table at `0x0069BC52`), when there is one |
| otherwise, in a room of those kinds | the third node lowered when +0x38 has 1 or 2 and not 0x100; otherwise raised |

Then, still unless held, when a machine of the first list has kind 4 or 8 (`0x00540368`) and +0x65 is clear, the
sound is paused (`0x0048BCBC` over `0x0040DA3C`, nw::snd's Pause by its shape: not checked) and +0x65 set. The first
machine's bits are `set_flag_of_96` (`0x00259CC4`, docs/discoveries.md). The states' starts: DemoFrameCheck and
StaffCredit (`0x00258998`, `0x00258830`, the same code) keep the sound system's +0x68 at +0x54 and clear +0x5C with a
demo (`0x0070A210`) or the engine's +0x25 at 3, and otherwise go back to state 0; Race (`0x00257E5C`) adds one to +0x3C
and sets +0x60 to 3 when the race object's (`0x0070D858`) fraction, +0x2C8 over +0x2C0 held to 0 to 1 (`0x00523958`; 0
when its +0x70 is 9 or +0x2C0 is -1, and a NaN passed through), has bits at or above 0.75's compared as signed words
(so a negative NaN is below); KinSta and EventZora (`0x0025825C`, `0x00258778`) set +0x60 to 2 and +0x6C when the save
object's +0x44 is not 0; the two Ganon states (`0x00258B2C`, `0x00258C68`) have the second machine play the table's
names 8 and 9 by name. What each state does every frame is ALBW-126's.

**The stops** (`0x00296D70`, command 3; `0x00295D34`). A third machine's stop (`0x00258CA8`) stops its sound over the
frames and clears +0x40 (-1) and +0x64. The music stop takes the first list's machines that play `which` (-1: any)
and whose kinds the mask picks (0x10000: all), the held ones kept when asked: each is stopped over the frames and moved
to the fourth list, or reset and freed with no frames. Of the second and third lists only machines waiting to start
(`0x00537D70`: a sound held or one asked for next, not started, frames to wait) are taken, stopped at once, reset and
freed. When a battle room's music (+0x38's 4) was among them and the mask lacks 4, the second and third lists' machines
of kind 8 (the battle room's end) are freed the same way (`0x00295E40`), +0x1A8 cleared and +0x128's 0x60 bits. The
stop by id (`0x00295D34`) takes the first list's machines that play the id (-1: any), only the held ones when its
fourth argument is set (as the play by id's hold sets it), and moves them as the music stop does.

**The library's side.** Seven more calls, each a replacement of nw::snd's code: `startSound` (`0x004090A0`),
`startPrepared` (`0x0040D80C`, the sound's +0x94 set), `soundCommand0B` (`0x0040D864`), `setSoundE4` (`0x0040D8C0`),
`pauseSound` (`0x0040DA3C`, through `0x0048BCBC`), `readStreamInfo` (`0x0056A1A4`) and `prepareSound` (the former
`startSound`, `0x004090E0`). On the PC each stops as not ported, like the others about a sound (the table below).

**Tests.** startup_sound_commands now runs commands 4 and 7 through; the music stop's second and third lists with
machines waiting or not, held, and a battle room's music freeing the battle ends; and calls alone, each with its
state and answer compared: the play with +0x1A4 clear, frames, each mark, no such name and none of the three; the play
by id held and not, from each list, with none free, refused, and Link's object in each form; the stop by id; the start
now and the start or wait in each case; the choice of state for every row above (each name by its own id among others',
each room kind at the edges, the stream's words with either side larger and wrapping, the save object or none, the
pause done once); each state's start with its objects (the race's fraction under, at and over 0.75, 0/0, 1/0, negative
and rounded); and setBit's quirk. Each third machine's +0x38 to +0x6C, the first machine's bits, the second machine's
second and third nodes, +0x128, +0x1A8, the save object's flags and nw::snd's calls are compared after each.

### The room's music, ported (ALBW-126)

The chooser **`0x005382AC`** and every function it reaches are decompiled by hand in `src/game/sound/music_choice.cpp`
(with `world_objects.cpp` and `safe_string.cpp`), tested against the original's code. Its callers so far are
`0x0053900C` (the room of the object at `0x00709DF8`, its +0x18) and `0x00539000` (the same with the flag 1), from
commands 2, 4, 7 and 10's row 0 and command 8 (`0x004EC4FC`), which now run through: command 8 plays the name with
`0x00294404` (arg, 1, 1), and command 2 ends when the name plays already and otherwise stops at `0x00540980` (the
second machine's, ALBW-181). The other callers (`0x00259E44`, `0x004EA08C`, `0x004EC784`, `0x00537F54`,
`0x00538F00`) are in the later parts.

**What the room is.** A kind (a signed byte), its number (a word at +0x04) and a halfword at +0x08 that only the dark
field's rule reads (what it is in play is not traced: it picks a smaller place inside an area). The row is the
object at **`0x0070C8E0`**'s (`0x00582260`): the kind's rows at +0x44 + kind × 0x16C (a kind of 0x40 or more is read
as 2), the number taken as 0 when below 0 or not below the kind's +0x00, the first row when not below its count. The
row's first word is the sound group. The row is read before the kind is tested, so kind -1 reads kind 2's.

**The rule, as ported** (the summary in "Room music" holds; these are the corrections and what it did not say):
- Kind 12's room 5 plays the field's entry 24 until flag 0x1A4 is set, and **nothing** after; kind 9's room 2 plays
  the text at `0x0053860C` until flag 0xFA is set.
- Kind 0 with no group plays **nothing** when flag 0xFB is set and 0x136 is not, or when flags 0x174 and 0x156 are set,
  0x175 and 0x176 clear and no entry of the sound system's pool (+0x3C, its second list) has the telepathy name
  (`0x005385F4`) in its label (`0x005471AC` over `0x0052EF94`: an entry in use, its +0xE0's label from the archive
  cut to 63 characters, sead's include). Otherwise the race, or the light field's rule.
- **The race:** with the flag (the caller's fourth argument) and the race object (`0x0070D858`) at +0x70 = 4 with its
  time above 0 (`0x00523718`: +0x2C0's low word less +0x2C8, as frames over 60; 0 when negative as a signed word,
  for +0x2C0 = -1 or +0x70 = 9), the field's entry 26. It is asked first for kind 2 or the groups 3 and 4, then by the
  race mark (group 36, and kind 2 with no group), then before the light field's rule.
- **The light field's rule:** Link's object (`0x0070FB60`) with a kind (`0x00537B38`: its +0x10's +0x40C's +0x28, 2 to
  5 giving 0 to 3, else 4) other than 0 and 4 gives the master sword's names: entry 4 when it is playing, else 3.
  Otherwise the intro (1) when playing; with the save object, entry 2 for flag 1 without 0xE1, the intro without
  0xA6, else the field (0).
- **The dark field's rule:** entry 5 while it plays; 7 while it plays or with flag 0x29E; 6 while it plays, at one of
  the places of **`0x0058843C`**, or without flag 0x20A; else 5. "Plays" is `0x00540A70`: a machine of the second
  machine's first list whose handle holds a sound whose id is the name's (`0x00537DB4`).
- **`0x0058843C`**, with the save object there, none of the three dark names (the words at `0x00711F58`, the same
  texts as the field's entries 5 to 7) playing and a room of kind 1 (read unsigned): by its number, +0x08 and a flag
  that must be clear: 0 (0x19, 0x230), 1 (3, 0x230), 3 (3 or 7, 0x258), 0xA (3, 0x20B), 0xB (0x14, 0x20B), 0xC (4 or
  2, 0x20C), 0xE (0, 0x20C), 0xF (0xD, 0x230), 0x12 (2, 0x20C), 0x15 (4, 0x20C), 0x1B (4, 0x280), 0x1C (5 or 3,
  0x280), 0x1D (0x14, 0x20C), 0x1E (1, 0xA, 0xB, 0xC, 0xD or 0xF, 0x26C), 0x22 (1, 2 or 0x14, 0x280), 0x23 (2 or 4,
  0x280), 0x24 (1 or 3, 0x26C).
- **The groups** 24 and 25 mark the room light in kinds 0, 2, 4, 9 to 12, 0x12 and 0x16 and dark in the rest; 27 marks
  it light unless the telepathy test above holds; 31 marks it dark with flag 0x20A; 23 marks the last castle, whose
  name in that group is kept only at the fourth level (four flags set), emptied otherwise.
- **The end:** an empty name is no music (false). Otherwise the archive is asked (`0x00587FCC`) and a name it lacks is
  emptied (false).

The names are the player's code.bin's, read by `albw::GameTables` (`roomFieldNames`, `roomGroupNames`,
`roomDungeonNames`, `darkFieldNames`, `roomTexts`), with the null entries filled as the static initializer
**`0x005C1AE4`** fills them: the group entries 3, 7, 10, 13 and 21 and the dungeon entries 3 and 11 (dungeon entry 11,
the field's entry 10, is never read by the chooser). The formats go through
`0x004994B0` and `0x0049940C` with the host's vsnprintf (docs/fixes.md); the names are passed as the format, as the
original passes them, and none holds a '%'.

**What the game state behind it is** (stand-ins until that code is ported): the save object's flags at `0x0070B728`
(+0x48, `0x00584B94` over `0x00120B44`), the Mapdata object at `0x0070C8E0` (filled by `0x004AB7F0`, ported: docs/assets.md), the
room at `0x00709DF8` + 0x18, the race object at `0x0070D858` (+0x70, +0x2C0, +0x2C8), Link's object at `0x0070FB60`
(+0x10's +0x40C's +0x28), and the sound system's pool entries (+0x3C). None of the objects is made by ported code yet:
the game's pointers are null until their code is ported, and the program stops where the original faults.

**Link and the race object may be null.** Every read of them in the choice is behind a null test of its own: Link's
object at `0x00538B70` (then `0x00537B38` on it), the race object at `0x00538660`, `0x00538AD4` and `0x00538B1C`. No
path reads either without one, so the viewer, which has neither (docs/viewer.md, "The room's music"), takes no stop.

**Tests.** startup_room_music (tests/objects/startup_soundcmd.py's 'sroomm' and 'sdark') runs the choice on both sides:
every kind with no group and every group, each over the flags it asks (all subsets of up to five, else each alone,
all and drawn ones), with the save object or none; the race on and off; Link's kinds; music playing by its id; the
telepathy label in pool entries in use or not, cut at 63 characters; the dark field's rule over its places with the
flags set and clear; a name the archive lacks; the Mapdata lookup at its edges; no string; and the stops. The answer,
the name and the sound commands' words are compared after each, and every branch of the functions is covered (the
waivers name what no input reaches). startup_sound_commands runs commands 8 and row 0 through.

### The second machine's handlers, ported (ALBW-181)

In `src/game/sound/music_machine2.cpp`, tested against the original's code. The names are the table at `0x00711E68`
(13, read from the player's code.bin; its static initializer `0x005CA1C4` sets only the words after it) and the text in
`0x00295ABC`'s code (`0x00295B54`).

**The states** (the second machine's handler table at `0x006A36D0`):
- PlayerDown (`0x00295ABC`): nothing while +0x1A5 is clear. Once it is set, it waits until the sound system's pool no
  longer has the sound the text names (`0x0058791C`: the archive's id, then `0x0054722C` over the pool's second list,
  each entry by `0x0052EF04`; a name the archive lacks counts as gone). Then it plays name 8 (`0x00294404`: the start waits 30
  frames, no marks), goes back to Normal and clears +0x1A5.
- PlayerDownResurge (`0x00296434`): waits for Link's object's +0x10 byte +0x598 (`0x005568B0`; what it is in play is
  not traced). Then the second ramp (+0x178's) is set to 1.0 over 60 frames, the state goes back to Normal, and the
  sound players 4, 8, 9 and 10 have their volume ramps raised to 1.0 over 60 frames (`0x004EB970`, the frames converted
  from the float 60.0).

What sets +0x1A5, or changes the state to either one, is not ported (callers not traced in this story).

**The calls** (the delegates at +0xE8, from the table at `0x006A36F8`; command 12 picks one by its argument through
`0x002973C4`/`0x002973CC`, nothing for 4 or more). Each takes the first machine of the first list that plays a name of
the table (`0x00537DB4`):
- 0 (`0x002960B4`, name 2) and 2 (`0x002968E0`, name 7): its track 1 lowered to 0.0 and track 2 raised to 1.0
  (`0x00258038`), over 30 frames (120 for call 2).
- 1 (`0x0029699C`, name 6) and 3 (`0x00296844`, name 7): one added to its +0x3C.

**Busy** (`0x00540980`/`0x00540988`, command 2): a machine of the first list not held, or one of the third or second
list that is not held and waits to start (`0x00537D70`).

**The mark** (`0x00296784`/`0x0029678C`, command 10): every machine of the first three lists that plays the name's id
(`0x00537E04`) gets +0x38's 0x100; nothing when the archive lacks the name.

**The play held** (`0x002944C4`/`0x002944CC`, command 13): a name the archive lacks sets +0x128's 0x10. Otherwise
`0x00294D18`, while +0x1A4 is set, does four things:
1. Pauses every machine of the first list that is not held, over 10 frames (`0x00257A40`: once, marked at +0x66;
   nothing is paused for a handle with no sound).
2. Sets +0x128's 0x10.
3. Plays the id held (`0x00293DC0`).
4. Sets the four players' volume ramps to 0.0 over 10 frames (`0x004EBFFC`).

**The players' volumes** (`0x00320E80`, on the sound system's +0x24). For a player id from 0x04000000 up to +0x1C's
count, it sets that player's ramp from the array at +0x16C over the frames. Any other id does nothing.

**The pool test in the ring's check** (`0x0025B970`): with the user parameter's bit 2, the start is refused while the
pool has the sound (`0x00547224`); otherwise it goes on to bit 3's call.

**Tests.** startup_sound_commands runs:
- commands 2, 10, 12 and 13 through, with the machines in each list, held or not, waiting or not, and the names
  playing or not;
- the states' handlers and the calls alone, with +0x1A5 clear and set, the pool holding the sound or not and the
  archive lacking it, and Link's byte clear and set;
- the players' ramps with 5 and 12 sound players;
- command 0's pool test.

It compares the second machine's state, +0x1A4 and +0x1A5, its second ramp and the four players' volume ramps, along
with the words it already compared.

### The third machine's handlers, ported (ALBW-180)

In `src/game/sound/music_machine3_frames.cpp`, tested against the original's code. These are the per-frame handlers
of the third machine's states (its state table, `music_machines.cpp`), each run on the machine whose state it is.
The names are the table at `0x00711EB0` (read from the player's code.bin), by index.

**Following the stream.**
- DemoFrameCheck (`0x002587A8`): it looks at the stream its handle holds. With no stream it goes back to state 0.
  With one, it reads where the stream plays (`0x0056A1C0`) and checks the loop (below). It goes back to state 0 when
  the position has gone back past +0x58, provided +0x6B is set and +0x50 is not after +0x58. It then keeps the
  position at +0x58.
- StaffCredit (`0x002583E4`): the same, written out a second time by the compiler. It first needs the engine's +0x25
  to be 3 and the object at `0x00709DF8` to have a +0x14; otherwise it goes back to state 0. Then, once the position
  (+0x58) reaches the next of twelve stream points (the words at `0x006A37C0`, read from the player's code.bin;
  +0x3C counts the points passed), it asks the credits object (+0x14's +0xF4) to move on (`0x0031D8C4`/`0x0031D8CC`).
  That object moves from state 3 to state 4 only when its +0x169 is set, and only then does +0x3C count one more.
  What the credits object is has not been traced: it is a stand-in whose state handlers are its own class's, not
  ported.

**The loop check** (`0x002589F8`). This only runs while +0x67 is set. Without a demo (`0x0070A210`) and with the
engine's +0x25 not 3, it goes back to state 0. Otherwise it compares the position with where the stream should be:
- The expected position is the sound system's frame count (+0x68) less the count kept at +0x54, times the rate +0x62,
  over 60 (a signed division).
- The slack is twice the rate over 60 (`(rate * 0x8889) >> 21`).
- Ahead by more than the slack, with `count` set and nothing paused (+0x65, +0x66, the archive player's byte +0x148),
  it counts at +0x5C and waits for the 15th time.
- Within the slack, or at the 15th, it lets go of the sound's pause over 30 frames (`0x0048BCF4`), when nothing is
  paused, and clears +0x67.

**Link's +0x1C value** (Link's object's +0x1C, its float +0x04; what it measures is not traced). The handlers compare its
bits as signed words, so a negative value counts as below every threshold and a NaN with a clear sign bit as above.
- DungionCastle (`0x002585A0`): once the first machine's +0x3C is 30 (`0x00588090`) and the value is below 1.0, it
  does three things. The room's music plays over 60 frames (`0x004EB908`: `0x0053900C` with the flag 1, then the
  second machine's play). The first machine's +0x58 to +0x63 are cleared (`0x0025A64C`). The fourth name stops over 30
  frames (`0x00296B84`: the second machine's stop of every machine that plays it, held ones too).
- EventTriforce (`0x0025862C`), step 0: the music's volume follows the value. It is full up to 8.0, then 1.0 less
  0.1 for each unit above 8 (the product rounded first), and silent above 18.0. It moves to step 1 once the 15th name
  plays held (`0x00540448`). Step 1: once that name no longer plays held, the volume goes back to full over 60 frames
  and the step moves on.

**The actors** (the object at `0x00706E20` keeps their slots at +0x3DBC0 to +0x3DBC8). `0x005841A8` finds the first
actor of a kind (`0x0052FCA4` with the predicate `0x0037C550` over `0x00588BE4`), passing over null slots and actors
with +0x2D7 set. `0x00584B1C` asks the object at `0x0070B728` whether an actor counts. Its +0x44 is a pointer to
another object (the music code only tested it against 0 before this). With no +0x44, no actor, or one passed over, it
does not. It does when the actor's +0x2E0 has bit 2, or when its +0x2CC is the word Link's object's +0x2C points to.
Otherwise the +0x44 object's virtual +0x2C decides; its class is not traced, so ours stops there.
- EventZora (`0x0025808C`, the actor kind at `0x00693700`): with +0x44 set, once (+0x60 bit 1), when the actor
  counts, track 1 is silenced and track 2 raised over 15 frames, and +0x6C is set. Then +0x60 becomes 2. With +0x44
  clear, once (bit 2), the tracks cross back, +0x60 becomes 1 and +0x6C is cleared.
- BardSong (`0x00257A68`, the kinds at `0x00693814` and `0x00693810`): it needs both actors. The second is kept only
  when its class is the one sead's run-time type at `0x006F64F4` names (on the PC a `dynamic_cast` to
  `Actor006F64F4`). With +0x44 set, once (bit 1), track 2 is silenced over 15 frames when either actor counts. With it
  clear, once (bit 2), track 2 comes back over 60 frames. Then it gives both actors its sound (the actors' sound
  start `0x001507D8`, below: the second actor with the first record, then the first with the second), and for each
  record that took an entry it sends the two floats at the entry's sound +0x38 and +0x3C to the stream's tracks
  (`0x0040EBA8`, `0x0040EE34`; 0.0 each for a record with no entry), the second machine's handle attached around each
  call. Then both records are dropped (`0x0025B84C`). The sound's name is read from the player's code.bin
  (`0x00257E44`).

**Race** (`0x0025915C`): in step 0, once the race's fraction (`0x00523958`) reaches 0.75 (its bits as signed words),
track 2 goes to full over 60 frames and the step moves on.

**The boss** (BossMediumGanon2nd `0x00258890`, its event `0x00258B6C`). In step 1 the music waits for a point in its
stream; then it stops over 60 (120) frames as stop (`0x00258CA8`) does, and the ninth (tenth) name is played by the
second machine (`0x004EC66C` over `0x00296D28`: by id, when +0x1A4 is set). It plays at once when the handle holds no
stream, or when the stream is before 0x33980 (0) samples. Otherwise it plays only within 0x442 samples after a
multiple of 27,272 (13,636) samples from 0x32EDB (-0xAA5), the remainder taken as C's.

**On the PC.** nw::snd's handle volume (`0x0048BD2C` over `0x0040E1BC`) and the stream's play position (`0x0056A1C0`)
are `SoundLibrary` calls; on the PC each is a stop. Null reads are FIX (A) stops at the original's faulting
instruction. So is a credits step below 0 (the original reads the stack below the copied table).

**Tests.** startup_sound_commands runs each handler alone (`sm3x`) and the loop check (`sm3l`) over drawn states:
- Link's value around each threshold, NaN and -inf;
- the stream positions around each boundary, negative and the largest;
- the actors counted each way, passed over, null, of the class or not;
- the credits' states;
- the objects missing.

The actor kinds and the credits' points are read from the player's code.bin on both sides. The words compared now
also take in the credits object's state.

### The first machine's dungeon handlers, ported (ALBW-179)

In `src/game/sound/music_machine1_dungeons.cpp`, tested against the original's code. They are the per-frame handlers of
the first machine's states DungeonEast, DungeonWind, DungeonHera, DungeonCastle and CastleHyrule. The texts they use
are read from the player's code.bin: four sounds in the handlers' own code, two names at `0x006A44A8` and
`0x006A44B8`, and the field table at `0x007121C0`.

**The three volumes.** With +0xDA set, each dungeon handler sets three volumes over 60 frames:
- the singleton's +0x38's first ramp (+0x5C, its value kept at +0x8C);
- +0x34's +0x18's ramp (+0x28, its value at +0x40, and at +0x44 too with no frames);
- +0x38's second ramp (+0x74, at +0x90).

With +0xD9 set the three are the handler's own: 0, 0 and none for East and Wind (which set only two), -0.2, 0.4 and
0.3 for Hera, -0.05, 0.2 and 0.1 for Castle. Without +0xD9 the first two come from the room and the machine's state
(`0x005380E0`, `0x005381B4`) and the third is 0:
- `0x005380E0` gives 1.0, or -0.05 for room kind 21 and kinds 2 and 3, or -0.1 for kinds 4, 5, 9 to 20, 22 to 26.
- `0x005381B4` gives 0, or 0.2 for kind 21, 0.04 for kinds 2 and 3, 0.4 for the others above.
- Then, in both, the machine's +0x3C overrides: 2, 7, 8, 9, 10, 23 and 33 give the second value (-0.1, 0.4), 22 the
  third (-0.05, 0.04).

The music's own volume is the second machine's third ramp (`0x00294F4C`).

**The record.** With +0xD9, East, Wind and Castle start their sound on the machine's record (+0x78), and Hera does
too when the field's 16th name is not playing. The start (`0x004EC988`) does nothing with no Link object or when
Link's +0x14's +0x42 is 0x62. Otherwise it asks the ring (`0x0025BAAC`, `0x0025BAE4`). The ring refuses unless its
+0x84 is set, or the sound's player is 3, or 5 to 7 with +0x85 set. It then restarts the list's entry that is the
sound (`0x001E0090`) or takes a free one (`0x002DEB34`), and the record takes the entry (`0x0025B6A8`,
`0x0025B74C`); "The sound entries" below has them.

When the record has an entry, Castle and Hera set its volume (`0x0025B838`, `0x001E0634`): 0.5 + 0.08 (Hera 0.05)
per +0x4C, held to 0.5 to 1.0, the product rounded first. The music is then held at 1.0 less 0.7 of it while +0x4C
differs from +0x50 or +0xDA is set and the music is busy; Hera skips this while a music of kind 0x10 plays. The
entry's `0x001E0634`:
- With +0x108 clear, nothing happens when +0x100 is below the volume.
- With +0x110 clear, +0x100 and +0x104 become the volume; with it set, +0x104 is +0x100 times it.
- Then the entry's sound, if its handle holds one, is given +0x104.

**Hera's music.** Without the save's flag 0x172, Hera reads a flag of the map object (`0x005822A0`, bank 1, flag
0x17, below).
- Set, with +0xDA: it plays the dungeon's name (`0x00539024`, with +0xD9) or the room's music (`0x005382AC`) when
  that is not playing (stopping the music over 30 frames, then `0x00259354` over 60), and sets the music's volume.
- Clear: once +0x4C is past +0x50 and at least 13, it stops the music and plays the dungeon's name (`0x00297138`).

`0x00539024` picks the name by the room's kind through a jump table: the field table's 16th, 18th (kind 1, 13 to 17,
19, 20), 19th or 20th (kind 21, by the save's flag 0x2D2), or the two texts (kinds 9 and 12). Kind -1 gives none.

**CastleHyrule** (`0x0025A4B0`) acts when +0x44 differs from +0x48:
- Not at 3: +0x58 to +0x63 are cleared.
- At 3: flag 0 of +0x58 is set (`0x00259CC4`) once the field's tenth name is on its way (`0x00540848`) and Link's
  +0x1C value is above 4.0 (its bits as a signed word).

"On its way" means one of:
- a machine of the second's first list, not held, plays it;
- one of its third or second list, not held, plays it and waits to start.

**The map object's flags** (`0x005822A0`) come in five banks:
- 0, its own bits at +0x76A4;
- 1 to 3, the bits of its +0x40 object, the current room kind (its current row's +0x1C, +0x13C, +0x11C);
- 4, the save's flags (by the id's low halfword; none with no save).

The id 0 and any other bank give false. The original reads a flag's word anywhere past the set. Bank 0 holds 64
flags. Banks 3 and 2 hold 256 each, in one run with a third set of 128 at +0x15C, and a flag past bank 3's set reads
on into bank 2's and the third, as in the original. Bank 1 holds 32, the current row's
one word (rows are 0x20 bytes, `0x001BAABC`); a flag past it reads the following rows' groups and words at +0x1C, as in the
original, and the setter `0x001BB754` writes them. At a row's strings, and past these, the port stops (FIX (A);
docs/fixes.md has the evidence).

**Tests.** startup_sound_commands calls each handler alone (`sm1x`) over drawn states:
- the record's start up to each stop, refused or finding no sound;
- an entry set by hand for the volumes;
- the room kinds and states of both volume functions;
- the map's banks (`smap1`, `smapb`, `sflagof`);
- the music playing, busy, held, waiting;
- Link's values.

The waivers say what no caller reaches.

### The first machine's field handlers, ported (ALBW-183)

In `src/game/sound/music_machine1_field.cpp`, tested against the original's code. They are the per-frame handlers of
the first machine's states Volcano, Mountain, HolyPlace, WaterFall, ZoraSpring, ForestSword, UnderBridge,
WaterFallPre, WalkwayHyrule and WalkwayLowrule, and ForestSwordEpilogue's enter and exit. Each plays a place's
environment sound by name: the twelve names sit in the handlers' own code and are read from the player's code.bin
(`GameTables::fieldSounds`). The sound goes on the machine's record (+0x78) through the ring's start by id
(`0x004EC988`, as the dungeon handlers), except ForestSword's and the epilogue's, which go through the ring's checked
start by name (`0x004E97BC` into `0x0025BDA4`), and HolyPlace's, ZoraSpring's and UnderBridge's, which start with no
record.

- **Volcano and Mountain** set the record's volume by Link's +0x1C's +0x04 (his height, by its use here: not checked): 1.0 above 20 (a signed
  compare of the float's bits), 0.5 at 0 or below, else 1 less (20 less it) times 0.025, each step rounded.
- **WaterFall and WaterFallPre** set it by his +0x08 with unsigned compares of the bits, so every positive value
  counts as above the bounds: WaterFall 1.0 below -80, 0.45 from -70 up, a line between; WaterFallPre 0.35 below
  -55, 0 from -40 up, a line between.
- Mountain, WaterFall and WaterFallPre also set the entry's auto-stop count to 5 frames (`0x0025B788` into
  `0x001DFEE0`: only for an entry the hold marked, +0x10D; `0x0040D9C8` in nw::snd).
- **The walkways** need the save object. In the machine's state 2 they set the record's volume to 1.0 and its
  entry's +0x11C, +0x124 and +0x12C to 0; in any other state the volume to 0.5, +0x124 to -0.5 and +0x12C to 0.8.
  They do it at once when the last hold started a new sound (+0x111, `0x005391D8`), over 60 frames when the state
  changed, and not at all otherwise. Each of those three values moves one of the entry's ramps (the first, third and
  fourth), whose end passes the value to the sound (`0x0040D5E4`, `0x0040E1B0`; the first ramp's `0x0048BCD8`
  is never reached: nothing here moves that ramp off 0). WalkwayLowrule in state 2, while a machine of the
  second machine's first list is not held (`0x00540304`), also sets the music's third ramp at once by Link's +0x00:
  0 above 60, 1.0 at 15 or below, (60 less it) / 45 between.
- **ForestSword** starts its sound once (+0x54 set) while the save's +0x44 is null and no such music is unheld, and
  stops it over 120 frames when either changes (`0x002DF0B0`: the pool's stop by name). The epilogue's exit stops its
  sound over 300 frames.

**The pool's stops** (`0x002DF0B8` by name, `0x002DF17C` by id): over the pool's list, an entry not in use is given
back, and one that plays the sound is stopped over the frames given, and given back too when that is 0.

**On the PC.** The auto-stop count and the float at +0xD0 are `SoundLibrary` calls (`setAutoStop`, `setSoundD0`),
stops on the PC like the other sound calls.

**Tests.** startup_sound_commands runs each handler (`sm1x`) over Link's place at and on each side of every bound
(NaNs of both signs included), with the sound missing, an entry kept whose sound has ended, the save, its +0x44 and
the music's machines drawn, each branch of the ring's check, and the pool run out.

### The sound entries, ported (ALBW-182)

In `src/game/sound/sound_entries.cpp`, tested against the original's code. A sound the game plays on its own (not the
music's machines) goes through an entry: one of the 0x80 entries of the sound system's +0x3C pool (`0x00107AF8`),
0x138 bytes each on the 3DS.

**The pool.** `0x002DEB34` takes the first free entry (none when all are out); `0x002DEAC8` resets one (`0x001E01C4`)
and gives it back. An entry still in a list (its first node linked) is not given back at all, so a free entry is
never in a list; the takers (the ring, an object's start) still test the entry they get and try the next.

**An entry's hold** (`0x001E0090`, `0x001E0628` with +0x110 set, both into `0x001E0098`). It notes whether the id
changed (+0x111), keeps the id at +0xE0 (and +0xE4 the first time), holds the sound on the handle given (its own at +0x20
by default) through the library (`0x00409100`), and keeps the answer at +0x30. The first time (+0x108 clear) it joins
the sound's group: the one the +0x48 pool has for the id (`0x00379AEC`), or a new one when the sound's user parameter
has 0x40 (marked 0x10) or 0x20 (marked 4). It answers whether the hold worked.

**An entry's begin** (`0x001E035C` into `0x001E0364`) does the same for a sound that starts now. An id of -1 does
nothing. The archive's word for the sound (`0x00588194`, the second user parameter) gives the byte kept at +0xE8 and
+0xEC, a count and a kind. A sound the system keeps (`0x00588250`) goes straight to the +0x44 list. Otherwise the
group is found, or made by the user parameter's 0x20 (marked 4) and 0x80 (marked 8) and by the word's count (marked
1, kept at the group's +0x2C) and kind (marked 2, at +0x2E). With no group the entry is kept by the +0x4C pool
(`0x004EB380`) and listed; a group whose marks have 1, 2 or 8 keeps it off the list. It answers 1 unless +0x10B is set
and the sound started.

**The groups** (`0x00107E6C`, 0x20 of them). `0x003223B8` marks a group. Mark 0x10 also names it: the format at
`0x00322458` (read from the player's code.bin) over the sound's label, whose id it keeps. A sound with no label faults
in the original's formatter, and ours stops there. Adding an entry that is already in a group (`0x00322274`) stops it
instead.

**The sound objects** (the +0x38 pool, 0x60 of them, 0x50 bytes). An actor's object is taken with `0x00297674`
(its +0x38 set to the actor's +0x2CC) and given back with `0x00297574`, which first stops its sounds (`0x0019A848`). An
object's start (`0x00199C7C`) refuses when its +0x4A or +0x49 is clear or the id is -1, or when +0x4B is set and the player is not 5
to 7. It uses the last of its entries that plays the sound, or takes a free one. It holds the sound there (kept with a
handle given), answers the entry's +0x30 (at most 0x15) when asked, and for a new entry lists it and sets its +0x128
and +0x130 from the object's +0x40 and +0x44, unless the user parameter has 0x40000000. The record given takes the
entry. A failed hold gives a new entry back and drops the record.

**An actor's sound** (`0x001507D8`). It takes the actor's object (+0x3F4) the first time, puts it at the actor's
position (+0x3D0), starts the sound by name there, and on success lists a new object in the actor's +0x3F8 list and
gives the entry to the record. A new object whose start fails is given back.

**The records** (`0x0010A464`: BardSong's two, the first machine's +0x78). A record takes an entry
(`0x0025B6A8`), dropping the one it had. With +0x14 bit 2 it passes its player (+0x20) to the entry (`0x001E0018`,
players 2 to 10). `0x0025B70C` drops it, `0x0025B74C` passes command 0x0B to its entry's sound, and its destructor
(`0x0025B84C`, the vtable's slot 0) drops it.

**The entry's fifth ramp** (`0x001DF7F0`) sets its sound's float at +0xE0 (`0x0040E1B0`).

**On the PC.** The archive's word (`0x005699DC`), the hold, the floats at +0xD8 and +0xE0, and the stream tracks are
`SoundLibrary` calls; on the PC each is a stop, like the other sound calls (below). Null reads are FIX (A) stops at
the original's faulting instruction.

**Tests.** startup_sound_commands calls each function alone with the entry ops (`sehold`, `sebegin`, `sring1`,
`segive`, `setake`, `sostart`, `sostop`, `soget`, `soback`, `sasnd`, `srtake`, `srdrop`, `srcmd`, `sgmark`; `sobj`,
`srecw`, `sebyte`, `sapos` and `ssp30` set the state) over drawn states:
- the pool, the groups and the objects run out;
- each user parameter bit and archive word field, alone and together;
- entries given back while listed, held twice, kept by a record;
- the players at and past each end;
- BardSong whole, and the dungeon handlers on to the ring's start.

The pools' entries are compared by slot after each op.

### A scene change, ported (ALBW-324)

When a scene is asked for (`0x0014AA1C`), the sound system is told (`0x004EB6BC`, `SoundSystem::sceneAsked`, `src/game/sound/
scene_sound.cpp`). In order:

1. +0x79 is cleared, and the music stops over 60 frames (`0x00296BD0`), held music too. The one exception is the staff credits'
   music (the name at `0x00711F6C`): while it plays and +0x81 is clear, it plays on.
2. Every machine about to play is stopped at once and freed (`0x0029450C`).
3. The sounds in play stop over 30 frames (`0x002DEBA0`), but for those of player 2.
4. The first machine decides how much of the sound heap the next room still needs (`0x0025B398`, below), and goes back to
   state 0.
5. The ring's +0x84 and +0x85 and every sound object's +0x4A are cleared (`0x00297648`): from here a new sound is
   refused, unless it is one of the players 2 and 3 through the ring, until they are set again. +0x81 is cleared.

**How much of the heap is kept.** The levels are those of "The sound heap's level". With the engine's +0x25 at 2 or 3
nothing is freed. Otherwise, by the room the game goes to (the object at `0x00709DF8`, +0x48 its kind and +0x4C its
number) and the sound group of that room's row (`0x00582260`):

| The next room | The heap goes back to |
|---|---|
| no such object, or this room or the next of kind 8 or 0x26 | the prepare's level (`0x004EB9F4`) |
| its group is 0xB | depth 1 (`0x004EAC54`) |
| the first machine's +0x3C is 0x1A | the prepare's level when +0x81 is set, else nothing is freed |
| its group is not the first machine's +0x3C | depth 2 |
| the same group, from the room 0x1E of kind 1 with +0x20 at 2 | depth 1 |
| the same group, from anywhere else | nothing is freed |

Before that, out of state 0, the first machine's +0x44 to +0x50 become -1, +0xD9 and +0xDA are cleared, and on the way to
a room of kind 0x15 its music is asked for at once: the field table's name 19 with the save's flag 0x2D2, else 18.

Asked for depth 0, `0x004EAC54` hands the level to the heap twice. Nothing found passes it 0: its direct calls pass 1 or 2.

### The buttons' sounds, ported (ALBW-324)

`0x00533078` starts a menu button's sound by its name: it hands the sound system to `0x00587BE0` (`SoundSystem::startOn`).
The sound goes through the ring's check like any other (`0x0025BE98`, the part `0x0025BDA4` shares). Then, unless the archive's 3D
information for the sound has bit 2 clear, it is heard left or right by where the button is (`0x00588004`): the root
pane's x, plus its parent's x when it has one, times 0.0025, held to -0.6 to 0.6. So a button 240 units from the middle is as far
to one side as any gets. A button with no layout to look at is heard in the middle.

#### A button's own sound

`0x00532F70` hands the sound system to `0x005887F8` (`SoundSystem::startOwn`), which looks for a version of the sound made for that button.
It asks the archive for three names in turn: the sound's name with the layout's and the root pane's, with the root pane's alone, and with
the layout's alone (`SE_S_DECIDE_Gm_GameOverBtn_L_Btn_00` is one of the first kind). The first name the archive has is
started as above, and if it doesn't start, the others are not tried. Its record is then told that it is the plain sound as well
(`0x0025B738`, `0x001DF8F8`: the entry's +0xE4 and +0x10F). With none of the three, the plain name is played only when the caller asks for
that. The file select's buttons don't, and a search of the cartridge finds no `SE_S_SELECT_` or `SE_S_DECIDE_` name for a layout of
theirs. Tests: `file_choice_sound`, on made-up names.

#### Tests

`scene_sound_change` (tests/differential/test_scene_sound.py, the ops in tests/objects/startup_soundcmd.py's SCENE_OPS) runs both
after main with music and sounds made up on both sides, and compares nw::snd's calls in order, the lists, and every word a call
may change: every kind of room on each side of the change, the groups against +0x3C, the engine's +0x25 in each kind of
state, each level kept or not; and a button's sound with each piece of its layout missing, at places on each side of
the ends, with no number, and with the pool run out.

### The pause (ALBW-341)

Each frame the root task runs the sound system's own step (`0x004E9A68`, `SoundSystem::step`, `src/game/sound/sound_pause.cpp`).
It compares the pauses asked for with what is held, and changes only what differs. Two bytes ask: +0x79 for everything, +0x7A for
the tracked sounds. What sets them was not looked for. What is held: the archive player's +0x148, and +0x34 of the pool of
tracked sounds.

| Asked and held | What the step does |
|---|---|
| +0x79 set, the players not held | every sound player paused at once (`0x0048EE5C`), player 2 let go again (`0x00407AF4`), and each aux bus's effect taken off, its running effects back among the waiting (`0x0048CE44`) |
| +0x79 set, held | nothing |
| +0x79 clear, held | every player let go over 30 frames (`0x0048EAC0`). Then what should still be quiet is paused again: the tracked sounds if +0x7A is set and they were held (`0x002DEA2C`), the actors' sounds (`0x002974A0`), and the second music machine's held music (`0x00294E2C`). The buses take effects again (`0x0048CE10`) |
| +0x79 clear, not held, +0x7A set | the tracked sounds paused at once, unless they are already, but for those of the players 2 and 3 |
| +0x79 clear, not held, +0x7A clear | the tracked sounds, if held, let go over 30 frames (`0x002DE9CC`), and the actors' sounds paused again |

An actor's sounds are paused only while its +0x48 is set, and not one whose archive entry has the user bit `0x04000000`.

After that, with +0x58 set and bit 2 of +0x60 clear, the 3D sounds take one of two sets of six settings: the second while
Link's `0x00556E64` answers 1, else the first (`0x0014A0FC`, `0x0014A098`), changed only when the answer does (+0x60 bit 0).

With +0x79 set and fewer than three sound players, the original reads the third's list past the end of the players. Ours stops
there (FIX (A), docs/fixes.md). The game's archive has more.

`startup_sound_pause` (tests/differential/test_root_step.py) runs each row, with effects on the buses, music, tracked sounds and an
actor's sounds, and compares nw::snd's calls in order. The library's own part of it is in gamesound_play.

### The start of the sound's frame (ALBW-363)

Each frame, before the library's update, the sound system does its own work (`0x004E9A08`, `SoundSystem::startFrame`,
`src/game/sound/sound_frame.cpp`), in this order:

1. **The place's music**, only with +0x83 set: `0x004EA1E4` ("The music as a place is entered" below), then +0x83 cleared.
   +0x83 is set as a kind of place is entered with +0x82 at 0 (`0x004E985C`), and as a stage is with +0x82 set
   (`0x004E9584`): another stage of the same kind, as `0x004EC784` sets +0x82 and a kind dropped clears it.
2. **The music's volume** (`0x00407F04` on the second machine). Its tree of ramps (+0x16C) steps, the parent before its
   children (`0x0048F288`), and the least value of the nodes that count is taken (`0x0057E558` in mode 2; the modes 0, 1 and
   3 are the product, the sum and the most): a node's own, its parent's when the parent's +0x18 is 1, and those of the
   children whose +0x18 is 2. It is multiplied by each of the four ramps at +0x178, each stepped first, and given to the
   machine's sound player (+0xBC).
3. **The room's own sound** (`0x0025AF44` on the first machine, in any state but 0). It keeps the room's numbers (the room
   record's +0x4A at +0x44, +0x46 at +0x48, whether +0x5C is 0 at +0xD9; the last frame's beside them), runs the state,
   and for a number of 4, 5 or 6 at +0x44 keeps the sound named at `0x0025B194` going on the record at +0x78, at volume 1,
   0.75 or 0.5: at once in the first frame, over 60 frames after a change. With 4, in a scene of kind 7 or 0x25, it isn't
   started while the object at +0x44 of the one at `0x0070B728` is the one Link's +0x14 keeps at +0x70 (`0x00556D48`).
4. **The sounds waiting to start** (`0x0049F5A8`, +0x44's list): each entry that isn't held back (+0x10A) and has no wait left
   (+0xF0, +0xE8) starts (`0x001DFB30`), and the list is emptied. A start lets go the sound that was prepared, or starts one
   through the actor with +0x34 to +0x7B as nw::snd's start info, and then gives it all that was set on the entry before:
   the volume, the pitch (`0x0040E1A8`), the five ramps, the main send and a sequence's tempo (`0x00410260`).
5. **The groups** (`0x00429AA4`): below.
6. **The 3D engine's ramp** (`0x00257130`): a step, its value kept at +0x44, and +0x1C
   is the height of the play camera's eye (`0x00588F14`, docs/stages.md, "The play camera"), once there is one. The 3D
   update measures a sound's height from it for the engine's own way of spreading sounds ("The 3D update", below).

**The groups.** A group with no sound left goes back to the free ones, set back (`0x003221DC`). The others step
(`0x003222C4`): the sounds no longer in use leave, and the rest are counted, but for one in the first frame of its start.
What happens then is up to the group's marks (+0x18):

| Mark | What it does |
|---|---|
| 0x10 (`0x00321A24`) | one sound, the archive's item the group is named for, is kept playing through the ring in the place of the group's: as loud and where they are together. Paused when they all are. |
| 8 (the first part of `0x00321D9C`) | several sounds that come in at once are stopped, and one is started for them: the archive's item for that many (the format at `0x00322140`), or else for any number (`0x00322148`). With neither they start as they are. |
| 1 | each new sound is quieter for those before it: times 0.9 less 0.2 for each, at least 0.3 |
| 2 | each new sound waits until two frames after the one before |
| 4 (`0x00321900`) | with volumes that add up to more than 1, each is multiplied by 1 / (ln(sum) + 1), moving there by 0.05 a frame |

Volumes together add up; above 1 the loudness is ln(sum) + 1, at most 1.3. The place, the surround pan and the sends are
the sounds' own, weighed by their volumes. For a sound that hasn't started, these come from the 3D engine asked by itself
(`0x002568BC` through `0x004EA174`). The logarithm is the engine's table one (`fast_log`).

**Tests.** `startup_sound_frame` (tests/differential/test_sound_frame.py) makes up the sounds, groups, trees and rooms on
both sides, runs the frame many times and each function by itself, and compares the whole entries, groups, ramps and
machines and nw::snd's calls in order. `startup_audio_calc` runs it inside the audio's frame.

### The end of the sound's frame (ALBW-364)

After the library's update the sound system does the rest of its work (`0x0025BF64`, `SoundSystem::endFrame`,
`src/game/sound/sound_frame_end.cpp`), in this order:

1. **The music** (`0x00294644` on the second machine): below.
2. **The sound entries** (`0x002DF220`, +0x3C's second list). One no longer in use is given back; the others step
   (`0x001DFA10`), unless every sound is paused (+0x79). A step does nothing while the entry's sound is paused. Before the
   sound plays it counts down the waits (+0xF0, then +0xE8) and starts the entry at their end. Once it plays it counts down
   to the stop it was given (+0xF4 frames, then a stop over +0xF8), steps the five ramps and counts the frame (+0xFC).
3. **The actors' sound objects** (`0x002977C8`, +0x38). The ramp at +0x74 steps, and tells each sound its value
   (`0x002975CC`: +0x130, but for a sound whose user parameter has 0x40000000). Then each object in use drops the sounds that
   ended, and one with none left, no actor's word (+0x38) and no +0x4D goes back to the free ones. `0x002974F0` does the
   same as `0x002975CC` for +0x128; its delegate (+0x38) is made and given to no ramp by what is ported.
4. **The ring** (`0x0025BF90`, +0x40), which `0x0025BF64` runs on into. The sounds that ended leave its list, the two counts
   at +0x68 and +0x6C go down and clear +0x70 and +0x74 at 0, and the sound asked for at +0x78 starts.

**The music's five lists.** Each of the eight third machines is one piece of music, and always in one of the second
machine's lists: playing (+0x14), waiting (+0x24), ready (+0x34), fading out (+0x44) or free (+0x54). Each frame:

- **Fading out:** one whose sound has ended is set back and freed.
- **Waiting:** the first in the line goes to the playing ones once its frames to wait are over (`0x0025828C`). If it has a
  piece asked for next (+0x40), that is prepared (`0x00258244`), as long as nothing plays or nothing fades out. If its sound
  answers its virtual +0x14, it goes to the ready ones; with no sound it is freed. When it leaves in either of the last two
  ways, the one behind it is prepared in the same frame. The others only count down.
- **Ready:** to the playing ones once the wait is over; freed when its sound has ended.
- **Playing:** its state's handler runs (`0x00257EA0`), and its frames are counted (+0x4C), but not while the pause it was
  given at its start (+0x65) has finished fading; freed when its sound has ended.

Nothing counts down with the second machine's +0x1A4 clear or every sound paused. A wait stands still with +0x68 set while a
held machine plays (`0x00540504`), and with +0x69 set while the object at `0x0070B728` has its +0x44 or the dark field's
music is due (`0x004EC178`: +0x7D, cleared once the room is no longer one of the dark field's).

The walk over the playing ones reads the next machine before the handler runs. A handler that stops that next machine moves
it to the fading list; the walk goes on there and takes the list's own head for a machine, and the original faults at
`0x0010CFA0`. DungionCastle's handler (`0x002585A0`) can do it when the fourth music name plays in the machine after its own.
Whether the game ever has the two in that order is not checked.

**Tests.** `startup_sound_end` (tests/differential/test_sound_end.py) makes up machines in every list, entries, objects and
the ring on both sides, runs the frame many times and each function by itself, and compares the whole objects and nw::snd's
calls in order. `startup_audio_calc` runs it inside the audio's frame.

### The world's part in the sound (ALBW-409)

As Link goes from place to place the world tells the sound so, one call for each step of a visit
(`src/game/sound/world_sound.cpp`; each is called with the sound system). In the order of a visit:

| When | Call | What it does |
|---|---|---|
| a kind of place is made ready | `0x004EA08C` `kindMade` | a cutscene (kind 8): the music its row names starts now. Any other kind: nothing |
| a stage of it is made ready | `0x004E9C00` `stageMade` | the place's sounds are loaded (below); +0x80 cleared |
| the kind is entered | `0x004E985C` `kindEntered` | the sound players' volumes put back, silent for the title and the room behind the file select, full otherwise; the room's volumes set at once; sounds may start again |
| the stage is entered | `0x004E9584` `stageEntered` | the first machine takes the room and its sound group (+0x24, +0x3C) and keeps the ones before (+0x30, +0x40); the volumes as above; the 3D sound's part put back and its set of distances chosen (the second one in kinds 8 and 0x26 and while Link is flat on a wall); the room's volumes brought up over 30 frames |
| each frame of the world | `0x004EA15C` `worldFrame` | below, while +0x58 is not 0 |
| another room of the same kind is asked for | `0x004EAD1C` `roomAsked` | the music goes on, or all of it stops over 60 frames; the place's sounds stop over 30 |
| another place is asked for | `0x004EB254` `placeAsked` | the same, but the staff credits' music plays on, and only what `0x00296190` stops goes |
| the stage is left | `0x004EC784` `stageLeft` | the machines about to play freed; all music stopped when the next place is the same one again, or Link's byte +0x598 is clear; the heap taken back (as at a scene change); a cutscene's music started when one comes next |
| the kind is dropped | `0x004E977C` `kindDropped` | the room's volumes let down over 30 frames; the heap taken back to depth 1, or to its start on the way to or from kinds 8 and 0x26 and out of the title. With the sound group 0x1A it stays as it is, unless +0x81 is set. In the room behind the file select too |

`0x004EF418` decides between the two that ask: `0x004EE86C` says whether the two places belong together. `world_kind.cpp`
calls the three about a kind, and `world_stage.cpp` the three about a stage (`0x00518C2C`, `0x004EE8DC`, `0x004EFCE8`).
`0x004AD81C` calls the world's frame, `0x004EF418` the two that ask.

**Whether the music goes on** (`0x00537F50`, which runs on into `0x00537F54`). The place asked for has music of its own or
not (`0x0053900C`, "Room music" above, with its flag 1). In order:

1. In the title, the file select and the room behind it, always.
2. Into a building with no music of its own: Hyrule's field music goes on into a house of Hyrule (kind 2), and Lorule's into
   one of Lorule (kind 3).
3. Into a place with music of its own: never out of a battle room's music, nor out of a boss's that hasn't been beaten.
   When that music is the one playing, it goes on.
4. Otherwise by a bit for each kind of place, the first machine's +0x58 and +0x5C. `setBit` ("The first machine's dungeon
   handlers") sets them. A kind of 0x40 or more has none: the code has a look at +0x60 for them that it can't reach.

When it goes on into a house of either world, the second machine's third volume is lowered to 0.4 over 60 frames. So the
field's music is still there indoors, only softer. Going on, it is never started again.

**What is loaded** (`0x0025954C`, which runs on into `0x00259550`). The sounds come in groups of the archive, named in the
code, at three depths of the sound heap ("The sound heap's level"), so that a change of place frees only what it must
(nothing in the room behind the file select):

- depth 1: one group every place shares, but for kinds 8 and 0x26 and the sound group 0x1A;
- depth 2: the kind's own, by its name; a cutscene's, by its number; the title's in the title. One stage of Lorule's field
  has a group of its own instead, and the bosses' rooms have another once the save's flag 0x2D2 is set. The sound groups
  0xB and 0x1A have none;
- depth 3: the sound group's, one of 37 names, when the room's row has a group above 0.

`0x0025B57C` loads one: not when the archive lacks it or it is loaded already (`0x00587BA8`), and the depth is kept only
when the load worked.

**Each frame** (`0x00293F60`), in order:

1. When a song held everything else back (+0x128's 0x10) and no held one plays any more, the others go on over 30 frames. If
   a battle's music is among them, the rest wait behind it again.
2. While a riddle is read (+0x128's 4), nothing; once neither of its two sounds plays, the fourth volume goes back to full
   over 120 frames. What sets the bit is not traced.
3. **Link flat on a wall**: the first sound player gets its +0x44 at 2 and +0x48 at 0.7, +0x50 and +0x54 at 1 and +0x4C
   at -0.1, the first volume goes to 0.8 over 10 frames, and each song's +0xE4 to 0.25. Back out, all of it is undone
   (`0x0029536C`). The same with other numbers while Link wears the Hint Glasses (his +0x14's byte +0xC0: +0x40 at -0.5,
   +0x50 at 1, the volume at 0.7). What a player hears of it is in "What a sound player does to its sounds" below.
4. The second machine's state runs.
5. +0x1A8 counts down while a battle's music plays. At 0 that music ends over 5 frames and the song waiting behind it
   starts (`0x0029669C`). If the battle's music is gone before, the others go on over 120 frames.

A slip of the original's is kept: `0x0029536C` asks whether any songs are fading out, and then tells the *playing* ones a
second time. The ones fading out keep the wall's sound to their end.

**Tests.** startup_world_sound (tests/objects/startup_world_sound.py, world_sound_ops.h): after main, with the library
answered by the test. One visit to a room of each kind and each sound group of the player's own Mapdata, in the game's
order, with the way to the next; made-up places, songs and sounds for each branch; 24 drawn chains of visits; each part
the sound system can lack. After each call: the answer, the library's calls in order, every machine, list, sound, volume
and the words the calls write. Every instruction of the functions runs, and every condition goes both ways but for those
the code rules out, listed in the test. gamesound_heap checks what our library answers to a load and to whether a group
is there.

### The music as a place is entered

`0x004EA1E4` (`SoundSystem::startPlaceMusic`, `src/game/sound/place_music.cpp`) chooses what is heard in the place Link has
come to. The sound's frame calls it after a place is entered, and `0x002976F8` (`walkedOver`) when he walks over
into the next field without a stop. In order:

1. In the title and the room behind the file select no music is chosen: the volumes go back to full at once, and that is all.
2. It asks whether the music goes on ("Whether the music goes on" above, for the room he is in now) and whether any is
   there that isn't held. If both, it plays on. When he comes out of a house, the volume lowered in it goes back to full
   over 45 frames.
3. The first machine's bits for the kinds of place (+0x58 to +0x60) are cleared: the place he left no longer counts.
4. With +0x82 set (another stage of the same kind) the tune after a boss's defeat plays on in the kinds 9 to 0x15, and
   nothing else is asked.
5. Otherwise the room's music is chosen ("Room music"). When it is the one playing, it plays on. If not, all music goes:
   over 60 frames, or 30 when he walked over or +0x82 is set. After a cutscene, and with the staff credits' music, what is
   held or a battle's may last (`0x00296190`), unless +0x7E is set. With nothing playing yet, music that only waits is
   stopped at once.
6. The room's own starts. Its name alone is asked for (`0x00297140`) in three cases: a battle with another Link, Link's
   +0x14 with 0x61 at +0x42, and in a cutscene's room or with +0x7F set. The dark field's intro, and that field where the
   intro is due, wait 60 frames with both marks (+0x68, +0x69). Any other waits 30 frames; or, when music was playing and he
   walked over or +0x82 is set, 10 frames longer than that takes to go.
7. When the music didn't go on, the second machine is put back over 30 frames (`0x00296C48`): its four volumes and three
   nodes to full, the wall's sound undone, its state Normal.
8. The sound players 4 to 10 go to full, over 15 frames when he walked over and at once otherwise.
9. The first machine notes where this music may go on (`0x0025AA50`), and takes its state for the place (`0x002599A4`).

The bits of step 9, which the next place is asked by:

| In | with the music | it goes on into the kinds |
|---|---|---|
| Hyrule's field (0) | the castle's | 2, 0xC |
| kind 0xC | the castle's, as the room's own | 0 |
| kind 0x10 | the escape's | 0x10 |
| the sound groups 4 and 6 | the intro with the Master Sword | 0, 2 |
| the sound group 5 | the same | 0 |

The state is 2 for a cutscene's room, 3 to 6 for the kinds 9 to 0xC, and else one for each sound group, a table of bytes at
`0x00712368` read from the player's code. The groups 0x11 and 0x13 also give the 3D sounds their second and third set of
distances, and keep them (+0x60's bit 2).

`0x002976F8` first stops the sounds that don't come along, over 30 frames (`0x002DEFD8`). At its end each actor's sound object
is marked (`0x00297724`, +0x4B): until `0x004EA118` clears that, it starts only sounds of the players 5 to 7.

**Tests.** startup_place_music (tests/differential/test_place_music.py): after main, with the names and ids of the music in the
player's own sound archive. Every kind and every sound group, entered and walked into, with nothing playing, with music that
gives way and with their own; each branch above; the player's rooms one after another in the game's order, the sound's
frames run in each; 60 drawn chains. The choice, what starts, stops and fades, and every machine, list, volume and mark are
compared after each call.

## A placed actor's sounds

An actor asks for a sound by name (`0x00150A84`, `src/game/actor/placed_sound.cpp`). What happens is written in the
sound itself: the archive's user parameter for it (`0x00569834`) is a set of marks.

| Mark | What it asks |
|---|---|
| `0x8000` | first try `<name>_<kind>`, with the actor's kind's name (its virtual +0x48) |
| `0x4000` | then `<name>_<material>`, the material named by the actor's byte +0x392 (`0x004B070C`) |
| `0x2000` | the same by its byte +0x393; not looked at with `0x4000` set |
| `0x4` | not started while the game plays it anywhere (`0x0058791C`); `0x1` is then not looked at |
| `0x1` | not started while one of this actor's sound objects plays it (`0x00527794`) |
| `0x8` | every sound of that name in the game stopped first (`0x002DF0B0`); `0x2` is then not looked at |
| `0x2` | this actor's own sounds of it stopped first (`0x0019A6DC`) |
| `0x10000000` | the sound goes with the actor |

The first part is `0x0014F0F8`. A name takes the place of the one asked for only when the archive has it, and then its
own marks count: the kind's sound can ask for a material's, or for any of the rest. The entry started also answers to
the name first asked for (`Entry109A64::alsoSound`), so a later stop or check by either name finds it.

**Which object.** The actor keeps two of the game's sound objects. One for sounds that go with it (+0x3F4,
`0x0014E670`): its position follows the actor each frame while it has sounds. One for sounds placed once (+0x3F0): put
where the actor is, given that place again at the frame's end and then let go of, so the next frame's sound takes a new
one where the actor is then. A second sound in the same frame uses the same object. An object is put at the actor's
position (+0x3D0) when it is taken, joins the actor's list (+0x3F8) once a sound of its has started, and is given back
when that first start fails.

**A link's sounds** (the link files' names; `docs/effects.md`, "The sounds that go") start through the object's
virtual: `0x0019A4D4` asks the archive for the sound's name, lets the actor's marks above change or refuse it, and
prepares it on the link's handle.

**The start on an object** (`0x0019A020`; `0x0019A014` with no handle and no answer) takes a free entry, begins it for
the name (`0x001E02B4`, or with a handle `0x001DF624`, which prepares the sound on it), lists it on the object, pauses
it when the object is paused (+0x48), and gives it the object's volumes (+0x40, +0x44) unless the marks have
`0x40000000`. Unlike the start by id (`0x00199C7C`, above) it does not ask +0x4A and does not reuse an entry already
playing the sound.

**At a place** (`0x0014DBF4`, `playSoundAt`): the marks are asked as before, but the sound always takes an object of its own, put at the place given,
and the actor keeps no hold of it. So two such sounds in a frame are two objects.

**Tests.** startup_placed_sounds calls the eleven functions on made-up actors, objects and archive, with names there
and not there, and compares every library call in order and the entries', objects' and actors' words.

## The library on the PC (ALBW-146)

`src/platform/audio/game_sound_library.h`, `albw_audio::GameSoundLibrary`, answers every `SoundLibrary` call. The program
(`src/app/main.cpp`) makes it over the player's dump (`ALBW_DUMP`: its RomFS for the game's files, its code.bin for the
game's tables), our mixer and the audio output, and sets it before the start-up runs. The program still ends at the
framework's slot +0x2C (ALBW-117), before the AudioTask's prepare that first calls it; the headless run through the
sound start-up is ALBW-117's.

| What the game asks | The answer on the PC | Checked by |
|---|---|---|
| the open (`0x004959A8` kind 1, `0x00495834` kind 3, by the holder's path) | the dump's file at the path after `rom:`, read with our reader; a path not in the dump, or bytes that are not an archive, leave none open | gamesound_open |
| the open from memory (`0x00495B14`, kind 2) | stops as not ported (the game opens by path) | gamesound_kind2 |
| a sound prepared or started on an actor (`0x004090E0`, `0x004090A0`), held (`0x00409100`), a prepared sound's start (`0x0040D80C`), its auto-stop count (`0x0040D9C8`), its id, its virtual +0x14, its stop (`0x001110BC`), its volume (`0x0040E1BC`), a stream handle made from it and let go (`0x00409BC8`, `0x00409B8C`), its tracks' volume (`0x0040ECC8`) | played through our sound player: "The sounds played (ALBW-178)", below | gamesound_play |
| the frames left of a sound's fade to a pause or back (`0x0056A10C`) | the pause ramp's frames less those done; 0 for a sound only prepared, which has no pause | gamesound_handle |
| where a sound's volume is (`0x0056A138`), its own pan and pitch (`0x0040DB44`, `0x0040E1A8`), a sequence's tempo ratio (`0x00410260`) | the volume's ramp (kept for a sound only prepared, whose steps begin with it); the pan is added and the pitch multiplied in command 8; the ratio goes to the sequence's clock (command 0x11), and to nothing before the start or for another kind of sound | gamesound_frame, sound_ambient |
| an item's label (`0x0056CAD4`), command 0x0B (`0x0040D864`), the sound's +0xD0, +0xD8, +0xDC and +0xE4 (`0x0040D5E4`, `0x0040D5EC`, `0x0040E1B0`, `0x0040D8C0`), its pause (`0x0040DA3C`), a stream's info and position (`0x0056A1A4`, `0x0056A1C0`), a start offset of a kind other than samples | stop as not ported: what each sets in nw::snd is not read yet | not run (a stop) |
| whether there is an archive (`0x0057F260`), whether it is available (`0x00569658`) | whether one is open | gamesound_open |
| an item's id by name (`0x0056D3E4`) | the reader's `find` | sound_archive_ids (every name, against the original), gamesound_open |
| a sound's player and user parameter (`0x005883B0`, `0x00588174`) | the sound's info: its player id, its optional value 31; -1 and 0 as the original for ids that are not sounds | gamesound_info (every sound and ids beside them, against the original's reads in Unicorn) |
| the archive player set up (`0x00409DE4`) | one sound player per player of the archive, at volume 1.0, at its +0x1C and +0x20; none without an archive | gamesound_players |
| the sound heap made (`0x00495760`), a load (`0x00495BD0`), its levels (`0x0041E1C4`, `0x0041E178`) | `GameSoundHeap`: sections as the frame heap's (below); a load goes in the top section and takes its file's bytes; one that does not fit, or is not the archive's, is refused | gamesound_heap |
| the DSP reverb and delay on a bus (`0x004082C8`, `0x00408254`) | the mixer's aux bus A or B with the same parameters (the filter sizes read through their pointer); refused for another bus, no parameters, or parameters the SDK refuses | gamesound_effects |
| nw::snd's and nn::snd's start, master volume, output mode (`0x00408030`, `0x003DE268`, `0x003DDB5C`, `0x003DE120`, `0x004102BC`) | the start opens the audio device; the volume goes to the mixer; the mode is stereo (1) | gamesound_system, gamesound_effects |
| every size the library asks for (`0x00408468`, `0x0040854C`, `0x0056A0D0`, `0x00569F3C`, `0x0056A0A0`, `0x00408F50`) | 0x20 bytes: ours keep their own memory (docs/fixes.md) | gamesound_system |
| the 3D manager's start (`0x00408EC4`) | taken when an archive is open | gamesound_system |
| a sound player's sounds stopped (`0x00407AB8`) | each sound on that player stopped as `0x001110BC` | gamesound_play |
| a sound player's sounds paused or let go of (`0x00407AF4`) | each of the same sounds, as `0x0040DA3C` | gamesound_play |

**The sound heap's sections** (`0x0041DB40` to `0x0041DCF0`): the frame heap is made with one section (`0x0041DB84`); a
save records the state, pushes a section and answers the count less one (`0x0041DCAC`: 1 the first time), or -1 when
there is no room for either; a load of level L (`0x0041DBD0`) with L = 0 frees everything and pushes one section again;
with L above 0 it pops every section above L, each disposing what was loaded into it, frees back to state L, records it
again and pushes a section, so the next save answers L + 1. GROUP_STATIC is loaded before the prepare's save, so it stays
in the first section, under every level the game keeps.

**The sound heap's size** (checked on 2026-12-18): the holder's +0x0C, which the set-up hands to `0x00495760`, is 0
from its constructor (`0x001097A4`), and the emulator reference stopped at `0x00495760` shows the game passing 0 (r1)
with the audio heap in r2. The heap's constructor (`0x00494510`) takes a size of 0 as all the given heap can give at
0x20 alignment, less 0x20 (its slot +0x3C, then `0x0010CEE0`), after the 0x30 bytes of the heap object itself
(`0x0010CF28`). Ours does the same from the game's heap (gamesound_heap), so the audio heap is left as on the 3DS.

### The sounds played (ALBW-178)

The game's sounds play through our sound player (`src/platform/audio/sound_player.h`, `start_item` and the calls after
it), which the library makes over the archive when it opens it, with the game's mixer and no effects of its own (the
game's start-up sets them). The library keeps one record per sound the game holds, nw::snd's BasicSound as far as the
game sees it: its item, the player's sound, the one handle and the one stream handle attached to it, and its auto-stop
count. What nw::snd does was read from the binary where named; the rest is marked.

- **Ramps.** A sound's volume, its fade and each of a stream's four track volumes are nw::snd's MoveValue<float, int>
  (origin, target, frames, count): `0x00111EA8` reads it as the target once the count reaches the frames, else
  origin + (target - origin) * count / frames in that order; `0x0040E1BC` and `0x0040ECC8` set one from where it is now,
  below 0 taken as 0 (a NaN kept). `Ramp` in `sound_player.h` is that.
- **The update** (`0x0040BE08`, SoundArchivePlayer::Update, which the game calls once a frame from `0x0048ECF4`,
  in its audio task): per sound (`0x0040DB4C`), a held sound's auto-stop count runs down, and at 0 the sound shuts down at once
  (`0x0040DBD8`, `0x0040DC2C`); then the fade, the volume and (for a stream, `0x0040ED7C`) the tracks it has each step
  (`0x0040D8C8`); then the loudness goes to the voices; then a stopping sound whose fade count has reached its frames
  shuts down (`0x0040DE90`).
- **Loudness** (`0x0040D65C`): the sound's player's volume (its +0x3C), times the volume ramp, times the fade, in that
  order; a stream's track ramp multiplies the voices of that track. The archive's own volume for the sound (and a stream
  track's) is applied as before (`build` in `sound_player.cpp`). The pause fade (+0x74) is below (ALBW-196), and a 3D
  sound's volume (+0x30) and its actor's (+0x58) in "A 3D sound each frame" (ALBW-259). nw::snd's other factors there
  (+0xC4, +0x84) are 1 here: the game's ported code sets neither (the calls that would stop as not ported).
- **Stop** (`0x001110BC`): the sound shuts down at once with no fade, when it is paused (+0x9D at 2) or when it was
  prepared but not started (its +0x94 and +0x95 clear). Otherwise its fade moves to 0 over the frames times where the fade
  is now (converted as vcvt.s32.f32 converts, truncated), so a stop during a fade-out takes the rest of it at the new
  rate. The sound's own priority becomes 0 (+0x99) and it is placed anew by priority on its sound player and in its pool
  ("Priority and the limits"). It is no longer held (+0x96), so a held sound's fade is not cut where the hold would end. A
  pause or resume under way is over (+0x9D and +0x9F at 0) with the pause ramp left where it is: a sound fading to a
  pause never pauses, and one resumed with no update since stays silent for the whole fade. +0x97 is set, for the update
  to shut the sound down when the fade is done, and the mute's state (+0x9E) is set to 0.
- **Handles.** A shut-down sound lets go of its handle and stream handle; a prepare lets go of what the handle held
  before (nw::snd's setup, `0x0040A818`, calls `0x00407A24` on a handle that holds a sound); a stream handle attached to a sound replaces the one before
  (`0x00409BC8`).
- **Prepare and start.** A prepare records the sound; the start (`0x0040D80C`) plays it. A start the player refuses (a
  file missing, no voice, a start offset past the end) leaves the sound to shut down at the next update. A start offset
  in samples (the start info's flag bit 0 and type 2, as `0x00258F5C` fills it, the music's resume point) starts a wave
  or a stream that many samples in, decoding ADPCM from the start so the decoder's history is right there; a start inside
  the loop plays to the end once, then loops. The start answer's refusals are nw::snd's setup's (`0x0040A7EC`): 3 when the
  archive has no sound info for the id (`0x0040B1A4`, after `0x00569710` fails), and 0xB with no archive or one not
  available (`0x0040A9CC`), which the library answers when it has no player (no mixer). The game's code tests the answer
  against 0, and one entry keeps it capped at 0x15.
- **How many play at once** and which gives way: the section on priority and the limits, below (ALBW-218). The pause
  and the sound's other parameters are below (ALBW-196).

gamesound_play runs it on the dump's own archive: a looping stream of two or more tracks and a short wave that does not
loop, chosen from the archive. It checks the ramps' values against the formula, the frames a fade-out takes (30 for 30,
and 10 for a stop of 20 frames halfway through a fade), the handles letting go, a held sound ending two updates after
its last hold, the player's volume in the loudness, a player's stop, the refusals, and the mixed samples: heard while
playing, silent at volume 0 or with every track at 0, and silent once stopped.

### The sound handle's other calls (ALBW-196)

The calls the game makes on a sound beyond its start, volume and stop, read from the binary and played through our
sound player. Each was a stop as not ported before.

- **The pause** (`0x0040DA3C`, BasicSound::Pause). The sound keeps a pause ramp (+0x74, a MoveValue like the others)
  and a state (+0x9D): 0 playing, 1 fading to the pause, 2 paused, 3 fading back in. A pause in state 0, 1 or 3 moves the
  ramp from where it is to 0 over `frames` times the ramp's value, converted as vcvt.s32.f32 converts and at least 1,
  sets state 1 and clears the resume flag (+0x9F). A resume in state 1, 2 or 3 moves it to 1 over `frames` times
  (1 - its value), the same way, sets state 3 and the resume flag. A pause while paused, or a resume while playing, does
  nothing.
- **The update's part** (`0x0040DB4C`). In state 1 only the pause ramp steps; in state 3 it steps and then the fade,
  the volume and a stream's tracks; in state 0 those step; in state 2 nothing does, so a volume move waits out a pause
  (a stop does not: it shuts a paused sound down at once). When the pause ramp reaches its frames in state 1 the voices pause (command 7 with 1) and the state
  is 2; in state 3 the state goes back to 0. A resume flag set resumes the voices at that update (command 7 with 0) and
  is cleared. A held sound's auto-stop count runs down whatever the state, but the shutdown at 0 happens only in state 0
  or 3 (`0x0040DC1C`), so a paused sound no longer held ends at the update after it is resumed. On the PC a paused
  sound's mixer voices are paused and a sequence does not advance.
- **The loudness** (`0x0040D65C`): the pause ramp multiplies it after the fade.
- **The sound's own parameters**, each kept by the library from the prepare on and handed to the player, whose voices
  take them at the next update as nw::snd's update sends them in its command 8 (`0x0040FC8C`):
  - +0xC8 (`0x0040DB44`), added to the pan (+0x1C);
  - +0xCC (`0x0040E1A8`), which the pitch (+0x18) is multiplied by;
  - +0xD0 (`0x0040D5E4`), added to the voices' one-pole filter value (the command's +0x24);
  - +0xD8 (`0x0040D5EC`), added to the main send (+0x30);
  - +0xDC and +0xE0 (`0x0040E1B0`), added to the sends to effect buses A and B (+0x34, +0x38, through `0x004195A8`);
  - +0xE4 (`0x0040D8C0`), added to the surround pan (+0x20), heard only in surround output.

  The ambient parameters they are added to (+0x30 to +0x54) are a 3D sound's (below, "A 3D sound each frame"); for
  any other sound they stay as `0x0040D440` sets them. The sound player's own (+0x40 to +0x54) are the next section. `0x001E007C` hands the game the ambient block, which
  `0x00257A68` reads at +0x38 and +0x3C (the pan and surround pan by their place in command 8).
- **Command 0x0B** (`0x0040D864`): a byte the sound thread keeps in the sound player (+0x2E, `0x0040FC7C`). The start
  sends it from the sound info's optional value 0x11, bit 0 (`0x0040ADA4`, read by `0x0056B928`). The sequence player
  copies it into each track it opens (+0x79, `0x0041BF28`), whose voices take it as the pan curve's byte +0x23
  (`0x00417A08`, `0x004143C0`; `PanCurve::first_set` in `seq_math.h`), which matters only in surround output. Whether
  the wave and stream players read +0x2E is not traced; on the PC only sequences use it.
- **A stream's tracks' pans** (commands 0x2C and 0x2D, `0x0040EBA8` and `0x0040EE34`, handled by `0x0041A294` and
  `0x0041AA08`): each track in the mask, while the mask has bits left and the track is below the stream's track count,
  takes the value as its pan (+0x320 of the track's 0x24-byte record) or surround pan (+0x324), added to the track's
  own. A stereo track's channels sit at -1 and +1 before it, so a pan of -1 moves its right channel to the middle.
- **What a stream says about itself** (`0x0056A1A4` through `0x0056D5AC`): its loop flag, rate, loop start and loop
  end (taken as the CSTM's sample count), once the stream's header is in: the section on when a stream's details are
  there, below (ALBW-219).
- **Where a stream is** (`0x0056A1C0`): on the PC, the first voice's buffer and its place in it: the first buffer starts
  at the start offset, the loop buffer at the loop start. -1 with nothing playing.
- **The archive's labels and second user parameter.** `0x0056CAD4` gives the label the archive's string tree gives an
  item of any type, null without one. `0x005699DC` with 1 reads the sound's optional value 30 (the table at
  `0x006BB3D8` maps 0 to 3 to bits 31 to 28; `0x0056D40C` finds a value by counting the flags' set bits up to its own),
  0 without it. Its second reader (`[+0x08]`'s virtual +0x40, OR'd into the answer) is not read on the PC: what it is is
  not checked.

gamesound_handle runs these on the dump's archive: the pause's frames, states and loudness (a resume partway through a
pause, a pause over 0 frames), the volume ramp and a stop's fade waiting out a pause, a held sound kept while paused
and let go after the resume, silence and a held stream position while paused, the parameters set on a prepared sound
reaching the started one, a main send taken down by 1 silencing the main bus and a lowpass taken down by 1 making it
quieter, the ambient values, the track pans by mask (heard on the left and right), the stream's details against its
file, its position a second and a half in after a start a second in, and the labels. gamesound_info checks the user
word and the byte for command 0x0B against the original's readers in Unicorn on every sound.

### What a sound player does to its sounds (ALBW-418)

A sound player of nw::snd's is a group of sounds with settings in common; the music is on the first one. Each sound on
it takes the player's settings at every update, in its command 8 (`0x0040D65C`), the only place between `0x00406000` and
`0x00421000` that was found to read them (a search for reads through a sound's +0x10; reads by another way: not checked). So a change
is heard at the next update, in the middle of a song or of a fade, and a sound that has left the player takes nothing more.

| The player's | How it joins the sound's own | What it does |
|---|---|---|
| +0x3C, volume (1) | multiplied | how loud |
| +0x40 (0) | added to the 3D part's and the sound's own +0xD0, then to the track's own by the voice (`0x0041A728`) | the one-pole filter: 1 is open, less takes the high notes away (`0x00413810` turns it into Hz) |
| +0x44 (-1) and +0x48 (0) | in place of the 3D part's and the track's, unless the sound has its own (+0x9A not -1, with +0xD4); -1 leaves them theirs | the second filter's kind and strength: 1 low notes only, 2 high notes only, 3 to 5 a band of them; strength held to 0 to 1, and at 0 it is off (`0x00414730`) |
| +0x4C (0) | added to the sound's +0xD8, then to the archive's own | the main send: how much goes straight to the speakers, held to 0 or more |
| +0x50, +0x54 (0) | added to the sound's +0xDC and +0xE0, a 3D sound's send to the first of them, then the archive's own | the sends to effect buses A and B, held to 0 or more: the reverb and the delay the start-up puts there |

In brackets, what the constructor (`0x00407FA4`) leaves.

**In a wall** the music plays at 80%, and the second filter takes its low notes away: by the filter's numbers, what is at 800 Hz
comes out about 16 decibels quieter and 200 Hz about 40, while 3,000 Hz and up stays. A tenth less of it goes straight to the
speakers, and all of it goes into the reverb and the delay as well. So the song turns thin and far away, and echoes.
Each song's +0xE4, 0.25 more surround pan, is heard only with the console set to surround; the library answers stereo.

**With the Hint Glasses on** it is the other way round: at 70%, with everything above about 800 Hz softened (the one-pole
filter's value at 0.5), and into the reverb but not the delay. The byte that says so is set as Link puts them on
(`0x0038BC30`, beside the sound SE_PL_Glasses_ON) and cleared as he takes them off (`0x0034A1B0`, SE_PL_Glasses_OFF).

**Back to neither**, `0x0029536C` leaves the second filter's kind at 2 with a strength of 0, not at -1: off, but from then
on a filter of the track's or of the 3D part's on that player isn't used. No track in the dump's streams has one.

**Ours.** The game's `SoundPlayer` (`sound_library.h`) holds the settings, the library hands them to our player at each update
(`PlayerSettings` in `sound_command.h`), and the mixer had the two filters and the sends already. A sound counts to the
player its start put it on: its entry's, or the start info's (flag 2).

**Tests.** gamesound_player_settings plays streams and a wave of the dump's archive through the library and lays the same sounds out
in Unicorn, where nw::snd's own code takes them from the settings to each voice's gains and to the filters' numbers the DSP is
given: into a wall and out, the glasses, one straight to the other, in the middle of a song and of a fade, sounds with values
of their own, 400 drawn settings with the edges each value is held to, a sound that ends in the wall, and
each player's sounds stopped by themselves. The filters'
numbers are the same; the gains agree to a millionth, since ours multiplies the volumes in another order. sound_ambient
compares command 8 itself, bit for bit.

### Priority and the limits (ALBW-218)

When too many sounds would play at once, nw::snd lets the one of lowest priority give way, or refuses the new one. Three
limits apply to every start, each with its own rule for equal priorities. Ours is `sound_limits.h`, over the library's own
lists; the start's order is in `GameSoundLibrary::prepare`.

- **The priority.** The sound info's option 2 (`0x0056B9D0` on the entry `0x0056AF9C` finds): its low byte is the
  priority (0x40 without it) and its next byte the actor player (0 without it). The start info's flag 4 gives a priority
  of its own (its +0x10), flag 8 an actor player (+0x14), flag 2 a sound player (+0xC). A hold (`0x00409100`) starts
  the sound one lower. The start adds the ambient priority (3D sounds only, `0x0040D9A0`; 0 through a plain actor) and
  compares `usat #7` of the sum, 0 to 127. The sound keeps the start's priority as a byte (+0x99) and the ambient one
  as a word (+0x50, both by `0x0040D650`), and every later comparison takes `usat #7` of their sum. So a priority the
  start gives past 255, or a held sound of priority 0 (one less is 255 as a byte), compares one way at the start and
  another after (docs/discoveries.md): the archive has four sounds of priority 0, all on actor player 0.
- **The order of the start** (`0x0040A7EC`): no archive, 0xB; the handle lets go of its old sound; no sound info, 3; an
  actor player of 4 or more, 0xE; the sound player has no room (`0x00407C04`) or the actor player has none
  (`0x00412814`), 1; the pool of the sound's kind has none to give, 0xD; the sound player or the actor player will not
  take it after all (`0x00407B44`, `0x00412744`, possible only when the two priorities differ as above), 0xFF, and the
  sound is let go. Through an actor not set up the actor's own start (`0x004078FC`) answers 0x10 before any of this,
  the handle keeping its sound.
- **The sound player** (0x5C bytes at the archive player's +0x1C, one per entry of the player table, constructor
  `0x00407FA4`). Its playable count (+0x30) is the entry's (`0x0040A180` through `0x00407C6C`, held to 0 and to +0x34,
  0x7FFFFFFF): in the dump 3, 2, 2, 6, 6, 5, 1, 1, 7, 7, 2 and 16 for the twelve players, none with a heap of its own.
  Full, it lets its lowest give way to a sound of the same or higher priority, else refuses; it keeps its sounds in
  order of priority, a new one after those of its own priority (`0x00112274`). Lowering the count shuts down the lowest
  until it fits. With its byte +0x58 set, an equal priority would stay and a new one go before its equals; nothing sets
  it (checked: nw::snd sets +0x58 only in the constructor, a byte store of 0, and none of the player's methods, the
  callers of the player getter `0x00409F74` (`0x0048EAC0`, `0x0048ED44`, `0x0048ED90`, `0x0048EE5C`, `0x004E9A68`,
  `0x00588258`, `0x00588A64`), `0x0040BE08` and `0x0040C0CC` stores there; not checked: what the game does with the
  player pointers `0x00588258` hands to MusicMachine2's +0xC0, whose user `0x00296AF0` has no store, and `0x00588A64`
  hands to `0x00320F90`, which keeps it in a list not followed). Both ways are ported, with the byte at 0.
- **The actor player** (the actor's four 0x10-byte parts at +8). The actor's set-up (`0x00407880`, whose last
  instruction runs on into `0x0040789C`, so a search for the init's callers misses it) sets actor player 0's limit to
  0x7FFFFFFF and 1 to 3 to one sound each (`0x00412868`), once. Full, the first of its lowest (`0x004128D8`, from 0x80
  down, strictly lower) gives way to one of the same or higher priority. Lowering the limit shuts down the lowest until
  it fits; below the sounds it holds, the original shuts down through null and faults (`0x004128C0`), as ours stops.
- **The pools** (the archive player's +0x20 sequences, +0x6C waves, +0xB8 streams; `0x0040C38C` sizes them from the
  archive player info, type 0x220B, its halfwords 0, 5 and 2: 48, 32 and 4 in the dump). Empty of free sounds, the
  lowest in use is stopped at once (`0x001110BC` with 0 frames) when its priority is the same or lower, else 0xD. A sound
  in use goes after those of its own priority.
- **A sound that is fading out gives way first.** A stop with a fade (`0x001110BC`, at `0x00111128`) makes the
  sound's own priority 0 and places it anew, after those of its own priority: on its sound player (`0x0011224C` into
  `0x00112274`), then in its pool (its virtual +0x24: `0x0041DE44` for a sequence, `0x004103A8` for a wave, `0x0040EE8C`
  for a stream). So a full player or pool cuts it for any new sound of the same or higher priority, 0 included, and of
  two fading sounds the one stopped first goes first; stopping one again puts it behind the other. Its ambient priority
  still adds to the 0. The actor player's list has no order: its lowest is found by reading +0x99 each time (`0x004128D8`).
  The other readers of +0x99 are the frame's sorts (`0x0040BE08`, `0x00407DD8`) and the start's choices; no voice takes
  its priority from it (every load of a byte at +0x99 in nw::snd's code was looked at).
- **What a full player's lowest is.** The original takes the first link of its list by priority less 0x104 with no
  check that the list is empty (`0x00407C28`, `0x00407B88`, `0x00407CA4`); the list and the count grow and shrink
  together, so a full player always has one. FIX (A): ours stops there (docs/fixes.md).
- **The ambient priority** of a 3D sound: "A 3D sound's start priority" below (ALBW-238). **Not ported:** a
  player heap (`0x0040A248`; the dump's players have none). The callers of the actor's set-up (`0x00296AF0` on
  MusicMachine2, `0x0025BC5C` on the ring) are ported (ALBW-222, "The sound system's actors set up").

sound_limits_player, sound_limits_actor and sound_limits_drawn (test_sound_limits.py) run the sound player's and actor
player's functions as the original in Unicorn on their own linked lists, and ours on the same moves, the sounds shut
down and every list compared after each. sound_limits_frame runs the frame (`0x0040BE08`) on both, with priorities changing in the
sounds' updates, and then who gives way on a full player and, through the start's own choice (`0x0040A9EC`), a full pool. gamesound_limit_info reads each sound's priority and actor player, each player's
entry and the archive player info with nw::snd's own readers against ours; gamesound_limits checks the start's answers
and who gives way on the dump's players. It also runs scripted starts, stops, pauses, holds and frames on both sides
through nw::snd's own code, fading sounds among them, and compares the sounds ended, every list, and each sound's
priority and pause after each line. The ambient priorities there come from a made-up 3D engine.

### A 3D sound's start priority (ALBW-238)

A sound started through a 3D actor (a torch, a waterfall: any `Part10C484`) gets a priority part from the 3D engine,
added to its own before the limits compare them. Read from the machine code:

- **Which start.** The actor's slot +0x08 (`0x0040793C`, which the library's prepare stands for) calls its slot +0x10
  with the hold flag. A plain actor's (vtable `0x006F0248`) is `0x004078FC`, a 3D actor's (`0x006F0268`) is
  `0x00408628`. Slot +0x14 of both is `0x00407970`: `0x004078FC` with ambient information. Both answer 0x10 when the
  actor is not set up (+0x54) and otherwise go to nw::snd's set-up (`0x0040A7EC`).
- **The 3D start** (`0x00408628`): 0x10 unless set up as a 3D actor (+0x81). It fills the sound's 3D parameters on its
  stack (0x2C bytes, the size at `0x006A8A68`; `0x004088D0` sets +0x18 to +0x29: 0, 0, 0, 0.5, 1, 0): the actor's position
  (+0x68) and step (+0x74), its +0x64; and, with an archive player (+0x60), the sound's 3D information (`0x005697E0`: the
  flags into +0x18, the ratio into +0x24, the curve byte as 2 when it is 2 and as 1 otherwise into +0x28, the last byte
  into +0x29) and its user parameter (`0x00569884`, read whether or not the sound has 3D information). The ambient
  information is the 3D manager (+0x5C), the actor's second part (+0x58), the manager's second part (+0x04, or none), the
  parameters and their size. After the set-up (`0x00407970`), when the handle holds a sound, it sends command 0x0A with 3
  (`0x0040D5F4`). The check is the handle's, not the answer's: a start refused because the actor was not set up still
  sends it to the sound the handle already held.
- **The ambient priority** (`0x0040D9A0`, from the set-up at `0x0040A8F8`): the manager's slot +0x0C (`0x00408F94`) on the
  parameters and the sound's id, 0 with no manager. The manager asks its 3D engine (+0x18), 0 with none; the engine's slot
  +0x0C (`0x00408BD8`, in both engines' vtables) makes an ambient block (volume and pitch 1.0, the rest 0), calls its slot
  +0x10 with the flags 0x1000000, or 0x1000002 when the parameters' flags have bit 1, and answers the block's +0x20. The
  set-up adds it to the start's priority (after the hold's -1) and compares `usat #7` of the sum ("Priority and the
  limits").
- **The engine.** The game's listener sets its manager's engine to its own (`Part109D78`, sound_system.cpp), whose slot
  +0x10 is the game's 3D update `0x002569FC` (1,760 bytes: the listener's distance, the volume, pan and priority), ported
  with nw::snd's own engine's (`0x00408C50`) in ALBW-239 ("The 3D update" below). At a start (flags 0x1000000) the game's
  gives only the priority, and only with flags bit 1: minus the quiet part of the manager's +0x1C at the listener's
  distance.
- **Command 0x0A.** The start sends the sound info's byte after the pan mode (`0x00412C0C` at `0x0040B1EC`) through
  `0x0040D5F4` at `0x0040B1F8`, so the byte is taken to be the pan curve (not checked). The library keeps the 3D start's
  3; the player does not use a sound's pan curve, and the start's own pan mode and curve are not carried.
- **Not ported here:** the set-up's copy of the parameters for the sound's 3D updates (`0x0040D818`: the manager's second
  part's slot +0x08, `0x0058E99C`, gives the memory; the information is kept at the sound's +0x1C to +0x2C). It cannot
  change the start's answer. It belongs with the 3D update (ALBW-239).
- **In the archive:** every one of the 2,189 sounds has 3D information (optional value 8): 1,602 with flags other than 0,
  1,055 of them with bit 1 set; 2,158 with curve 1 and 31 with curve 2; the last byte 0 in all.

sound_3d_start (test_sound_3d.py) runs the 3D start in Unicorn and ours on 89 cases. The engine is the game's own on
both sides (since ALBW-239), with an owner, one listener and the game's view as each case has them, so the priority is
the real one from the listener's distance. On the original's side, the
archive's reads and command 0x0A are answered at their entries, and the set-up's frame is laid out so its own code runs
the priority (`0x0040A8D4` to `0x0040A908`). Each line compares:
- the answer;
- the ambient information and the parameters' 42 bytes;
- what the engine was given and the block it started from;
- the held base, the ambient part and the clamped priority;
- the command.

The cases cover:
- the actor not set up, either way;
- the clamp at 0 and at 127 (each reached at least twice), a wrapped sum, and a hold from 0;
- no game view, the owner's +0xA2 clear, the engine's own place (+0x48), a listener nearer than its +0x4C, a NaN place;
- both flag values and the curve mapping;
- no 3D information, no archive player, no manager, no engine;
- a sound attached or held before;
- 60 random cases.

gamesound_3d_info (test_game_sound_library.py) checks our reader against nw::snd's copy (`0x0056CD54`) in Unicorn, on
every sound in the archive and on ids that are not sounds.

### The 3D update (ALBW-239)

How a 3D sound's volume, pan, pitch and priority follow the listener: an engine's slot +0x10, filling the 0x28-byte
AmbientParam (`sound_parts.h`) for the flags it is given. The engine's slot +0x08 (`0x00408E40`, in both engines'
vtables) asks for the sound's own flags (bits 0 to 4 of the 3D parameters' +0x18, and 0x20 when +0x29 is set); the
manager's slot +0x08 (`0x00408FD0`) passes a sound's update to its engine, nothing with none. All in
`src/game/sound/sound_3d.cpp`.

The flags: 1 the volume, 2 the priority, 4 the pan, 8 the span (the second pan value), 0x10 the filter, 0x20 the pitch.

**The helpers,** on one listener (`Params10C5EC`: its matrix, place, speed, +0x48 to +0x5C):
- `0x00409940`: the volume by distance. Up to the listener's +0x4C it is 1. Past it, with t the distance beyond over
  +0x50: curve 1 gives the ratio to the power t (powf), curve 2 gives 1 - t(1 - ratio), not below 0, any other curve 1.
  The priority is minus the quiet part of the manager's +0x1C: `-(int)((1 - v) * m1C)`.
- `0x00409A00`, `0x00409610` and `0x00409838`: the pan. The sound's place in the listener's matrix gives an angle round
  the listener (atan2f of across and minus ahead, the across and ahead scaled into the listener's +0x48 when farther)
  and a reach (how far out against +0x48). The engine's three angles (+0x08 to +0x10) split the circle into seven bands
  at -pi, -b, -pi/2, -a, a, pi/2, b, pi; in each, one value runs along a straight line (`0x0040C650`) and the other sits
  at 1 or -1. The pan is the side value times the manager's +0x20 times the reach; the span mixes the front value by
  the reach with a spread from the cosines of a and b, plus 1 and the third angle.
- `0x00409A64`: the pitch, a Doppler ratio. 1 when the manager's +0x24 (the speed of sound) is 0. The sound's and the
  listener's speeds along the line between them (or their whole speeds, the sound's taken as away, when they are at one
  place), times the parameters' +0x29 over 32: 0 when the listener's is above the speed of sound, 65535 when the
  sound's is at or above it, else (c - listener)/(c - sound).
- `0x004098FC`: the filter by distance past +0x4C, over +0x50 times +0x58, at most +0x5C.
- `0x0068B070` (a no-op before `0x0068B074`): where a line meets a plane, 1 with the distance along it; when the line
  runs beside the plane (its direction's dot with the normal within 2^-23), 3 when it lies in it and 0 otherwise.

**nw::snd's engine** (`0x00408C50`): the volume starts at 0, the priority at minus the manager's +0x1C and the filter
at 0, then for each listener on the manager's ring the volume and priority are kept at their largest, the filter at its
largest with its kind the manager's +0x28, and the pan, span and pitch taken from each in turn. With more than one
listener there is no pan, span or pitch.

**The game's engine** (`0x002569FC`, `Part109D78`): one listener, the ring's first. Without the game's view (the
play camera at `0x00708998`, which puts the listener each frame: docs/stages.md, "The play camera"; the world's scene makes it, `0x004EE6C8`: docs/world-frame.md) or with its owner's +0xA2 clear it only
sets the volume to 0. Otherwise:
- At a start (flags 0x1000000) every value is taken as it comes; the first update sets the block's +0x24 and does the
  same; after that each value steps toward its new one (the volume by 0.2, the pan by 0.4, the span by 0.1, the send by
  0.05), choosing the way by the difference's bits.
- With its +0x48 set, the engine hears the sound from where the line from the listener along its owner's +0x80 meets the
  sound's level, not from the listener: across the ground it takes off a spread (its +0x20 and +0x24 times the height
  between its +0x1C, the play camera's eye, and the sound), and a sound below the listener counts 0.75 of its depth, times a row of the table at
  `0x006A36AC` (0.9, 0.7, 0.5, 0.3, 0.1, 1.5, 2.0, then 0) picked by the user parameter's bits 18 to 21. Its own pan:
  the sound's side distance over the spread times 0.6 inside the spread, rising to the manager's +0x20 at 1.5 times the
  spread, the span 0. The user parameter's bit 29 drops the spread.
- A volume under 0.01 is made 0 and the update ends there.
- The pitch uses the true distance, not the heard one.
- The send (+0x10), except at a start or with the user parameter's bit 30: the engine's +0x44, rising by up to 0.2 from
  10 to 20 units (0 to 5 with +0x48), at most 1.

**Where the listener stands** (`0x00149D98`, each frame, from the play camera): with the owner's +0xA0 set, on the line
from the eye to its target, a tenth of the way past the target, looking on along it with +z up; clear, at the target
itself with +y up. The shakes are not in it. The engine's spread (+0x20, +0x24) is worked out again only when the field
of view changed: how wide the camera sees at the listener, over its height above it, times 400 over 240. An eye right at
the target, or a place that is no number, leaves the listener where it was. `0x00409258` gives it the matrix, its place
and how far it came since the last call. Tested by `play_camera_step`.

Each frame's update of a sound through the manager's slot +0x08, and what it does to the voices, is "A 3D sound each
frame" below (ALBW-259). Until the game's view is made, the game's engine keeps every 3D sound silent, as on the 3DS
without one.

**The disassembler.** The callee lists given for `0x002569FC` before (ALBW-238's notes) were the disassembler running
past the function's end: our quick disassembler stopped at the first `pop`, and the listing went on into the next
function. capstone over the function's true 1,760 bytes gives the callees above.

**Tests.** sound_3d_update (test_sound_3d_update.py, with tests/audio/sound_3d_update_cli.cpp) runs both engines,
straight and through the manager's slot +0x08, in Unicorn and ours on 4,149 cases and compares the AmbientParam's ten
words bit for bit: every flag and the start flag, with and without the view and +0xA2, the user parameter's bits, both
curves and others, listeners inside and past +0x4C, above and below, rotated, moving, one to three of them (none for
nw::snd's engine), the line along +0x80 crossing the sound's level, beside it and in it, each pan band and spread,
updates after the first, an angle of pi on the back edge (the only way `0x0040C650`'s two ends are equal), and NaN in
places. Every instruction of the thirteen functions runs and every condition both holds and fails, but the static's
guard answering 0 (another thread making the static) and a null place for `0x0068B074`'s distance (neither caller
passes one). Breaks caught: the step's direction, the spread's subtraction, the send's far end, the line's middle,
the filter's largest, atan2f; sound_3d_start caught the priority's negation.

### A 3D sound each frame (ALBW-259)

How the AmbientParam the engines fill ("The 3D update") reaches a sound's voices. Ours: `SoundAmbient3D` in
`src/game/sound/sound_parts.h` and `sound_3d.cpp`, kept in the library's sound (`game_sound_library.cpp`), and command 8 in
`src/platform/audio/sound_command.h`, which the sound player uses for every sound.

- **The set-up** (`0x0040D818`, from nw::snd's set-up at `0x0040AAD4`, `0x0040AC20` and `0x0040AD74`, one per kind of
  sound, when the start has ambient information): the allocator's slot +0x08 (`0x0058E99C`) gives a slot for a copy of
  the 3D parameters, but only for an argument of 0x2C bytes; with one, the parameters are copied into it (`0x001163A0`)
  and the sound keeps the manager (+0x1C), the actor's second part (+0x20), the allocator (+0x24), the copy (+0x28) and
  its size (+0x2C). Without one it keeps nothing and is never updated as a 3D sound. With no allocator (a 3D actor with
  no manager) the original reads the allocator's vtable through null (`0x0040D82C`); ours stops there (docs/fixes.md).
- **The pool.** The allocator's pool is at the manager's +0x08, made by the 3D start (`0x00408EC4`, through `0x0041D79C`)
  with 0x2C bytes for each sound the archive player can hold: `0x00408F50` sizes it from the archive player info's words
  0, 2 and 5 (`0x00569C64`), the same three counts `0x0040C38C` makes the three sound pools from. A sound gives its slot
  back at its shutdown (`0x0040E0AC`, the allocator's slot +0x0C), so the pool never runs out while sounds hold at most
  one each. Ours has no pool: the copy is part of the sound.
- **Each update** (`0x0040DD34` to `0x0040DE7C`, inside nw::snd's per-sound update `0x0040DB4C`, reached on every update
  of a started sound whatever its pause state, after the ramps' step and before command 8):
  - the actor's second part's slot +0x08 (`0x0058F414`, in both vtables a 3D actor has, `0x006F028C` and the game's
    `0x006F5A1C`) writes the actor's position (+0x68), step (+0x74) and +0x64 into the copy;
  - with a manager, an AmbientParam is filled on the stack from the sound's +0x30 to +0x54, handed to the manager's slot
    +0x08 (`0x00408FD0`) with the copy and the sound's id (+0xAC), and stored back. The update starts it from 1, 1 and
    0s instead when the sound's update count (+0xA4) is 0, but the count is raised before this part on every path that
    reaches it (`0x0040DC70`): +0x95 is set only at `0x0040DF00`, after +0x9C became 1 (`0x0040DC68`), and +0x9C
    changes only there, in the init (0) and in the shutdown (2, with +0x95 cleared): the byte stores to +0x95 and
    +0x9C between `0x00408000` and `0x00412000` are those six. So the first update starts from
    `0x0040D440`'s values: volume and pitch 1, the filter's kind -1, the priority the start's ambient priority;
  - the sound's actor (+0x14, set at `0x0040B230`) gives its +0x48, +0x4C and +0x50 to the sound's +0x58, +0x5C and
    +0x60.
- **The priority.** The AmbientParam's +0x20 is the sound's +0x50, the ambient priority the limits add to its own
  ("Priority and the limits"): the update changes it, and later comparisons take the new one. The original's
  update then puts the lists by priority in order again, lowest first and equals as they were: each sound player's after
  its sounds (`0x00407DD8`, which `0x00407D4C` runs on into), then the three pools' (`0x0040BE4C` to `0x0040C094`).
  Ours does the same at the end of the library's update (`sortByPriority`), so the first of a full list is the lowest, and
  a 3D sound that has gone far away gives way before nearer ones that started earlier (sound_limits_frame,
  gamesound_limits).
- **Command 8** (`0x0040D65C`): the volume is the player's volume, the volume ramp, the fade, the pause ramp, the
  AmbientParam's volume and the actor's volume, multiplied in that order; the pitch the AmbientParam's times the actor's;
  the pan the AmbientParam's plus the actor's; the surround pan the AmbientParam's span plus the sound's +0xE4; the
  one-pole filter value its +0x14 plus the sound's +0xD0; the send to bus A the sound's +0xDC plus the AmbientParam's
  send; the biquad filter's kind and value the sound's own (+0x9A, +0xD4), else its player's (+0x44, +0x48), else its
  +0x1C and +0x18, a kind of -1 passing on to the next and at last to the track's. The player's other settings join in the
  same sums ("What a sound player does to its sounds"). The sound thread (`0x0040FC8C`) copies these into the sound's
  player in place of its own, and the
  voices take them as the player's fields (`game_sound_voice`, `game_track_push`): a wave's or stream's voices take the
  new pitch each update (the wave's own pitch times the command's), a sequence's at its tracks' next push.
- **What is the same for other sounds:** with no 3D part every value is 1 or 0, so the command is what it was before.

On the PC the library makes the 3D part's update in its own update, for each sound playing, after the shutdowns and
before the player's update; the original makes it sound by sound in its update's loop, which gives the same values (the
update of one sound changes nothing another reads).

**Tests.** sound_ambient (test_sound_ambient.py, tests/audio/sound_ambient_cli.cpp) runs 320 runs of 1 to 16 frames,
2,318 in all, on the original in Unicorn and on ours: the set-up's copy, then each frame the listener and the actor
moved, nw::snd's per-sound update with its command 8 (the sound in the pause state 0, its other slots answered by the
test), and compares the sound's +0x1C to +0x60 and the command bit for bit: both engines and none, each part of the
ambient information missing, an argument of another size, the actor's own values, ramps on their way, the sound's own
parameters, NaN in places. Every instruction and both ways of every condition of `0x0040D818`, `0x0058E99C`,
`0x0058F414`, the update's 3D part and `0x0040D65C` run, but a pool with no slot, the update count at 0 and the mute
(+0x9E at 2, the state of a muted sound). A mute starts from state 1 or 3, and nothing stores either: the stores to a
sound's +0x9E are the constructor's 0 (`0x0040D4A0`), the stop's 0 (`0x00111160`) and the update's 2 once a mute in
state 1 is done (`0x0040E014`) and 0 once one in state 3 is (`0x0040E000`) (searched: every store with a fixed offset
that covers +0x9E in `0x00100000` to `0x00120000`, `0x00400000` to `0x00424000` and `0x00560000` to `0x00574000`; the
others there are on other objects). gamesound_3d starts a
wave of the archive's with 3D information through a 3D actor on the plain engine with one listener: near it the sound
is at full volume, moved away to one side it is quieter and heard on that side, the actor's own volume multiplies it,
the game reads the values back at +0x30 and +0x38, and the same wave through a plain actor is unchanged. Not checked by
a test: the voices' pitch through the mixer each update (the command's pitch is). Every check is caught by a break but
one equivalent: the AmbientParam's +0x14, added to the one-pole filter value, left out. Nothing in reach sets it from its
0: ours writes it nowhere, and sound_3d_update compares the AmbientParam bit for bit over every instruction of both
engines and the manager. A break that calls through a null manager is caught by the CLI's fault handler
(tests/native/quiet_faults.h), which ends the program with code 93.

### When a stream's details are there (ALBW-219)

The music machine's choice of state (`0x00257528`) asks the stream it just started for its loop flag, rate and loop
points (`0x0056A1A4`), and keeps them when the answer comes: the loop flag at +0x6B and the rate at +0x62 (0x8000 until a
read), and a loop point near the end at +0x50. The frame code uses them to see the music loop back (`0x002587A8`,
state 0) and to check the credits and demos against the music (`0x002589F8`). Nothing clears them when no answer comes, so a
missed read leaves what an earlier one stored. With an answer, and `0x004B083C` answering 8 or 26, the choice goes to state 2; without one it stays.

- **What the answer waits for** (read from the machine code): the sound's +0x98, cleared by its init (`0x0040D444`) and
  shutdown (`0x0040E028`), is written by the sound thread through a pointer the init's command carries (kind 3 of
  command 6, queued at `0x0040D5A8`; `0x00412C68` only adds a command to the list, which `0x00412C8C` sends once a
  frame or when the buffer runs out). Then `0x0056D5AC` checks the stream player's +0x51 (at the sound's +0x165) under
  a lock: set once the loading thread has read the header.
- **How long** (measured on the emulator, docs/emulator.md, from boot to Link's house, the third music machine's
  prepares `0x00258F5C`, starts `0x00258520` and `0x00258CF4`, and the once-a-frame sound update `0x0048ECF4`): +0x98
  in at the second or third update after the prepare, the header at the sixth (two streams, 0x1000000 in two runs and
  0x1000001; not at the fifth). The two delayed starts (60 and 120 frames) read the details; a start of 0x100004F 2
  frames after its prepare found +0x98 set and the header not, and read nothing.
- **Ours**: the library counts each sound's updates from its prepare and answers from the sixth on
  (`kStreamHeaderUpdates`, FIX (A) in docs/fixes.md). gamesound_handle checks none before the sixth and the details
  after it. Not checked: a read between the fifth and sixth update, and a real cartridge's timing.

### The ground under his feet

Link's step ends by telling the sound what he stands on (`0x003440E4`): the kind at +0x33C, given to `0x004EAA74`
(`sound::groundSound`). A kind of 0 is not told. Any other goes to `0x004102BC` as number 1, its low 16 bits.

`0x004102BC` writes **one of the 16 variables every sequence shares**: it queues the driver's command 0x14, which the
sound thread gives to `0x0041BAEC` (at `0x0040FE00`), the store into the variables at `0x007A3DC4` that a sequence reads
as its variables 16 to 31 (`0x0041B9E0`). The variables start at -1 (`0x0041BD4C`). So the ground is the sequences'
variable 17; the framework part's output mode is their variable 16 (`0x004102BC` with 0), and `0x004EAA8C` writes
variable 20. Not checked: which of the game's sequences read them.

Ours: `SoundLibrary::writeGlobalVariable` writes the sequencer's shared variable at once, where the original's command
waits for the frame's list to be sent. The queue itself (`0x00412A3C`, `0x00412BB4`, `0x00412C68`, `0x00412C8C`,
`0x00412D94`, `0x00412FD4`) is nw::snd's way from the game's thread to its sound thread, which the platform layer
replaces.

Compared: `link_ground_sound` (the number and value given to `0x004102BC`).

### The sound system's actors set up (ALBW-222)

The root task's enter (`0x004ECA20`), the first thing it does once its prepare is done, asks for the first scene
(`0x0014ADB4`, with the engine singleton at `0x00712468`) and then sets up the sound system's actors (`0x00296ACC`, whose
last instruction runs on into `0x00296AF0`):

- **Each sound object's 3D actor** (the pool at +0x38, always 0x60 objects): `0x00297750` takes each in turn
  (`0x0019A6C8`, `0x00588078`, the object's part's slot +0x10, `0x0049105C`), which hands the 3D actor (`0x004085E8`) the
  audio manager's archive player (its +0x1C, plus 4) and the 3D manager of the sound system's listener (+0x34's +0x0C).
  The actor is set up once: the first time it runs the actor's own set-up (`0x0040789C`) and marks +0x81; again, nothing.
  `0x0049105C` passes each through sead's DynamicCast; both are always of the types cast to.
- **The ring** (+0x40): its actor set up (`0x00407880`) and the id of its sound, the name at `0x006A44D0` (read from the
  player's code.bin), kept at +0x7C.
- **The second music machine** (+0x4C): its actor (+0x64) set up twice (the second call does nothing), the archive
  player's first two players kept at +0xBC and +0xC0 (`0x00409F64`, `0x00588258`, through `0x00409F74`), and the ids of
  the names at +0x2C and +0x30 of the table at `0x00711E68` kept at +0x194 and +0x198.

With no archive player, the ring's lookup of its sound reads through null first (`0x00587FF0`), so the two players'
reads through it are never reached that way. The first scene (`0x0014ADB4`) needs the screen faders TaskRender's prepare
makes, and is not ported: it stops the program. The 3D actor's start (`0x00408628`) and the ambient priority
(`0x0040D9A0`) are not reached from here; they are ported in "A 3D sound's start priority" (ALBW-238).

startup_root_enter (test_startup.py) runs the enter after the run and the root prepare (cut at TaskRender), with its
first call answered on both sides and logged, and the actors' set-up alone after the sound and audio prepares, twice,
with the manager's player null, and with no audio manager, pool, ring, second machine, archive player or listener; it
compares each actor's archive player, limits and flags, the 3D actors' managers, the ring's id and the second machine's
players and ids after each.
