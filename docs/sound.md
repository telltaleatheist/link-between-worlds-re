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
  sound's priority, tracks, start and banks are read (`docs/sequencer.md`). The game's own code was not read to find where it
  takes these from.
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
  `0xFA` in its room 2 first); 12 the dungeon entry, or in its room 5 a field entry until flag `0x1A4` is set; 20 the last castle's name with a level appended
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

**The flags.** The rule asks `0x00584B94` about 25 flags; `shared/room_music.toml` names each with an address of one place it asks. **What each flag means in
play is not traced.** The viewer takes none as set (the first visit) unless that file says `viewer_value = true`. Which sounds are playing is also an input to
the rule (the intro and the final names, the telepathy sound); a room that just opened has none playing.

**Not modeled** (the code is read; the inputs are the viewer's defaults): the master sword's variant of the light field (`0x00538B78` to `0x00538BB4`: it reads Link's
state at `[0x0070FB60]` through `0x00537B38`, and is skipped when there is no Link or no sword); the race object at `[0x0070D858]` (a stack of conditions at
`0x00538660`, `0x00538AD8` and `0x00538B14` that choose the race name only when that object is in state 4); the result of `0x0058843C` in the dark field's
rule (956 bytes, not traced: taken as false); what the callers do with an empty answer (whether the music keeps playing or stops) and where the running
game's kind and number come from (`[0x00709DF8] + 0x18`).

**Counts** (the player's own dump, 2026-12-16, with `--music-counts`; counts only): of the **292** scenes of the list that have an archive, with no flag set and
nothing playing, **267** choose a name and every one of those names is in `Jack.bcsar` (none missing), **25** choose nothing (13 of kinds 3 and 21 with no group, and
12 whose group has no name or whose conditions are not met), and **84** ask about at least one flag on the way. The other 210 rows have no archive.

The viewer's chooser (`src/apps/viewer/room_music.cpp`) is a model for the viewer, read from the disassembly and not tested against the original; the real `0x005382AC` gets ported and tested with the game code, and this model's result is then the check on it.

**In the viewer.** `--scene <stage>` looks the stage up in the list, runs the rule and starts the name with `SoundPlayer::play_by_name` (a stream loops, a
sequence runs on the sequencer); a stage not in the list, a room that chooses nothing, a null entry and a name the archive lacks each play nothing and say so
on the terminal, and nothing else is ever played in their place. The audio now runs in every mode (it ran only on the plain pages). **Checked** by reading
the disassembly; not run against the original's machine code (it needs the game's string, flag and sound objects), so a flag combination is as read, and the
tests are on made-up tables, rows and sounds.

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
