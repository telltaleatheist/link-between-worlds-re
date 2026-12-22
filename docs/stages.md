# Stage files, course files and the Maiamai (ALBW-82)

What the stage and course files hold, how the program reads them (stages: `src/platform/assets/byaml`, `stage`, tests `stages_*`; courses: the game's own
reader, `src/game/common/map_course.cpp`, test `course_read`), and what was traced to the game's code. Everything about positions and flag ids of the game's objects is data from the player's copy: it is read at run time and is **not** written here (counts only).

## Where they are and what shape

`Byaml/<Name>_stage.byaml` (295 files in the US copy) and `Byaml/<Name>_course.byaml` (26 files) are BYAML (docs/assets.md). A stage's root is a hash with three
lists, `Objs`, `System` and `Rails`; the game's own loader of an `Objs` or `System` entry is `0x0027ACA4` (the keys are the strings at `0x0069E21C` to `0x0069E244`).
Every entry is a hash of:

| key | what | evidence |
|---|---|---|
| `ID` | the kind of actor: a number (545 different ones in the dump), **not** an index into the actor registration table (`0x0019B51C` calls) nor into the order of `Archive/ActorProfile.szs`: both were tried and do not fit (see below) | data |
| `TYP`, `UNQ`, `SER`, `CLP`, `NME` | a type number, a unique number, an optional serial, a clip value, an optional name (4,535 of the 16,618 entries have one; the rest do not) | data |
| `SRT` | nine floats: scale, rotation, translation (scale first: the first three of a placed Maiamai are 1) | data; the order of the last six is the usual one, not read from the code |
| `ARG` | 13 integers read by `0x0027ACA4` into a placement record (arg 0 to 3 as u16 at +0x28, +0x2A, +0x2C, +0x2E; arg 4 u8 +0x30; arg 5 u8 +0x31; arg 6 u16 +0x32; arg 7 u16 +0x34; arg 8 u8 +0x3C; arg 9 u8 +0x3D; arg 10 to 12 u16 at +0x3E, +0x40, +0x42), then the same list read again as 13 floats into +0x44 (the file's ARG has 14 entries; the 14th is not read by this routine) | `0x0027ACD8` to `0x0027AD88`, floats `0x0027AD04` to `0x0027AD10` |
| `FLG` | four integers: u8 at +0x36, u8 at +0x37, **u16 at +0x38 (the one that holds a save flag id in the data)**, u16 at +0x3A | `0x0027ADDC` to `0x0027ADF8` |
| `LNK`, `RIL` | links to other entries and to rails | not decoded |

**What the third FLG number means is not traced to the game's actor code.** In the data it is 0 for most entries and a save flag id (the ids the flag array uses, docs/saves.md) for
others; the stored copy at +0x38 of the placement record was not followed to a call of the flag getter `0x00584B94`. The program keeps the number and calls it the
"appear flag" (a name for where it sits, not a claim).

A course file (`FieldLight_course.byaml`, `FieldDark_course.byaml`, and the others) holds `FLR`, `ICN` (map icons), `CLP`, `SET` (the stages in the course with an origin each) and, in the
eleven field kinds' courses (the two overworlds', and the caves', interiors', attractions' and enemy battles' of each world), **`KST`: 50 entries, each a Maiamai's number (1 to 50) and a region group (0 to 8 in Hyrule, 0 to 6 in Lorule)**. The game's reader of `KST` is `0x001BB788`
(string at `0x0069E208`): it makes nine counters, one per group, and for each entry that is not yet in the course's collected bitset adds one to its group's counter and
remembers the group of that number (u16 at +0x1C + 2 x number); `0x001BAD00` marks a number collected (sets its bit in the bitset at +0x15C, takes one off the group's counter).

## The game's course reader

`0x001BAD4C` (`MapKind::readCourse`, decompiled by hand, ALBW-195) reads a room kind's course into the kind's 0x16C-byte part of the object at `0x0070C8E0`
(`src/game/common/world_objects.h`); its one caller is `0x004AC0D8`, in `0x004AC000`. In order:

1. The kind's save flags (`0x001BBF3C`, below), then room in the current heap for as many stages as the kind has rows in Mapdata.byaml.
2. `World/Byaml/<name>_course.byaml`, the name the kind's (`0x00120024`), read with the game's BYAML iterator (docs/assets.md).
3. For a field kind (0 to 5, 0x16 to 0x1A): the Maiamai (`0x001BB788`), and the icons of the other world's field course (`0x001BB924`) into the list at +0x10C.
4. For a dungeon's kind (9 to 0x15): a room written at +0x30 of the object at `0x00709DF8`, from constants in the code, a different one for each dungeon.
5. `FLR`: up to five numbers at +0x04. `SET`: each stage's name and origin into a string tree map at +0xF0 (keys cut to 0x40 characters; a name twice keeps the later origin; an
   entry with no `POS`, or a short one, keeps the entry before's numbers). `CLP`: pairs of numbers at +0x118. `ICN`: the course's own icons at +0x104.

An icon is 0x38 bytes: its place (`POS`), a pair (`SCR`), a bit for its kind (`ARG`'s first number through the table at `0x001BBB28`), `ARG`'s other seven numbers, its message's
name (`MSG`) and its place in the list. The dungeons' `RETRY` is not read here. Where the original goes through null, or past a list, ours stops
(FIX (A), docs/fixes.md); the cartridge's files take none of those ways.

`course_read` compares both sides byte for byte on the player's 26 courses and on made-up ones, every instruction and both ways of every condition covered but the waived ones (each
with its proof in `tests/differential/test_course.py`).

## The Maiamai

**They are the actor kind with `ID` 308.** Evidence (counts and checks only, from the local run over the whole dump, 2026-12-16):
- 295 stage files read with no failure, 16,618 entries (6,492 from `System`, 805 rails), 545 different kinds.
- Of all the kinds, **only 308 appears exactly 50 times in the Hyrule stages and exactly 50 in the Lorule stages**; the course tables list 50 and 50.
- The 50 in each world carry the numbers 1 to 50, **each once, with none missing and none repeated, and every KST number has its actor** (0 missing, 0 duplicates).
- The stages that hold the actors of one region group are neighbours: every group's stages are the ones the group's region would be (nine groups over 6, 3, 7, 3, 7, 5, 2, 2 and 3 stages in Hyrule; seven over 7, 3, 3, 11, 9, 2 and 3 in Lorule).
- Every one has the same third FLG number (100 of 100); `ARG[1]` takes 9 different values in Hyrule and 7 in Lorule (how it is hidden: not decoded).
- Its actor name is **not** known: the registration table's entry for 308 is an unrelated name, so the stage `ID`s are not those numbers. That 308 is the Maiamai is by the counts above, not by a name.

**Where the game remembers which are rescued:** each course keeps two small bitsets, filled by `0x001BBF3C` from the 0x40-byte entries at +0x18 of the save data at `0x00711DE8`
(docs/startup-world.md, "The save data"), one per room kind: 0x20 bytes of the kind's own entry into the course at +0x11C, and 16 bytes from +0x20 of an entry into +0x15C (the Maiamai
bitset: 128 bits, a number's bit). For the second a field kind (0 to 5, 0x16 to 0x1A) takes its world's entry: 1 for the kinds 1, 3, 5, 0x17 to 0x1A, 0 for 0, 2, 4, 0x16; any other kind
takes its own. Nothing is copied when the current save slot's byte at +0x1600 is set (a new game sets it, `0x0029386C`). How those entries get to and from the save file is not
traced: that they are the 32 x 0x40 block at slot offset 0x560 (docs/saves.md) is **a reading, not checked**. So **Progress still has no Maiamai count**: the program can list the Maiamai
but not say which are rescued without that link, and nothing was checked against a real save.

## Heart pieces: not found

The actor profile named `MojHeartPiece` exists, and `GetItem.byaml` lists `HeartPiece`, but no kind of `ID` was tied to it: the registration ids do not match the stage ids, and no count
(a heart piece has no table in the course files like `KST`) singles one out. Kinds with a plausible count were not guessed at. **Not done**: heart pieces in Progress.

## What the program reads

The courses are read by the game's reader above: the map page asks for them through `game_course` (`src/apps/viewer/game_side.h`). The stages are not yet: the game's stage loader
(`0x002761A0`, `0x0027AE98`, `0x00279C14` and what they call) is not ported, so for them `byaml_parse` (`byaml.h`) is the runtime reader, with the rules of `tools/byaml.py`: it refuses on any offset or size past the buffer, a container holding itself, nesting deeper than 64,
more than 5,000,000 nodes, a wrong table type, an out-of-order table and an unterminated string; version 4 is refused as the tool does. One difference: text that is not UTF-8 is kept as
bytes (the tool tries Shift-JIS first). `stage_from_byaml` (`stage.h`) turns the tree into actors; `maiamai_in_stage` lists a
stage's Maiamai by kind 308 with number, hiding kind, position and the third FLG number.
