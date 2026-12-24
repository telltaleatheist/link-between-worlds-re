# Stage files, course files and the Maiamai (ALBW-82)

What the stage and course files hold, how the program reads them (stages: `src/game/common/stage_file.cpp` and `stage_object.cpp`, tests `stage_rails`,
`stage_numbers` and `stage_system`; courses: `src/game/common/map_course.cpp`, test `course_read`; both the game's own readers), and what was traced to the game's code. Everything about positions and flag ids of the game's objects is data from the player's copy: it is read at run time and is **not** written here (counts only).

## Where they are and what shape

`Byaml/<Name>_stage.byaml` (295 files in the US copy) and `Byaml/<Name>_course.byaml` (26 files) are BYAML (docs/assets.md). A stage's root is a hash with three
lists, `Objs`, `System` and `Rails`; the game's own loader of an `Objs` or `System` entry is `0x0027ACA4` (the keys are the strings at `0x0069E21C` to `0x0069E244`).
Every entry is a hash of:

| key | what | evidence |
|---|---|---|
| `ID` | the kind of actor: a number (545 different ones in the dump). It is not an index into the actor registration table (`0x0019B51C` calls) but a row of a table that gives one ("How an entry becomes an actor", below) | `0x003C79C0`, `0x003C5604` |
| `TYP`, `UNQ`, `SER`, `CLP`, `NME` | a type number, a unique number, an optional serial, a clip value, an optional name (4,535 of the 16,618 entries have one; the rest do not) | data |
| `SRT` | nine floats: scale, rotation, translation (scale first: the first three of a placed Maiamai are 1) | `0x0027BA50`: scale, rotation in degrees, position |
| `ARG` | 13 integers read by `0x0027ACA4` into a placement record (arg 0 to 3 as u16 at +0x28, +0x2A, +0x2C, +0x2E; arg 4 u8 +0x30; arg 5 u8 +0x31; arg 6 u16 +0x32; arg 7 u16 +0x34; arg 8 u8 +0x3C; arg 9 u8 +0x3D; arg 10 to 12 u16 at +0x3E, +0x40, +0x42), then the 14th as one float into +0x44 | `0x0027ACD8` to `0x0027AD88`; the float, index 13, `0x0027AD04` to `0x0027AD10` |
| `FLG` | four integers: u8 at +0x36, u8 at +0x37, **u16 at +0x38: a flag that must be set**, u16 at +0x3A: a flag that must not be; the two u8 say which set of flags each is in | `0x0027ADDC` to `0x0027ADF8`, `0x00547578` |
| `LNK`, `RIL` | links to other entries (up to 0x60, three numbers each) and to rails (up to four pairs) | `0x0027B58C`, `0x0027B680` |

**The third FLG number** is what the program calls the "appear flag": the entry is only made when that flag is set (`0x00547578`, read; "How an entry becomes an actor", below). It is 0, no flag, for
most entries. Which set the flag is in is the first number's: 4 is the save's flag array (docs/saves.md).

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

## Making a kind ready

`0x004AC000` (`Object0070C8E0::makeKindReady`, `src/game/common/kind_ready.cpp`, decompiled by hand, ALBW-321) runs when the player comes to another world, set of caves, set of interiors or dungeon. Its one caller is
`0x004EECD4`. In order:

1. The kind of the room at `0x00709DF8`'s +0x18 is made the current one (+0x40 of the object at `0x0070C8E0`).
2. When the engine's +0x25 is 2 (the file select), the shown place's flags are made first ("The place behind the file select", below).
3. The kind's own extra model (`0x0027A4DC`): `vr_Omote` for Hyrule, `vr_Ura` for Lorule, the audience for the battles (0x18 to 0x1A). They are in the kinds' own archives, so nothing is loaded without
   those.
4. A state row for each stage of the kind (0x38 bytes: a bit for each entry's serial, set once the thing is taken or used up), all clear (+0x769C how many, +0x76A0 the rows). `0x00581AD8` reads the current stage's
   ("What is in a room now, ported", below).
5. The course (`0x001BAD4C`, above).
6. Each list at +0x76AC made anew, all clear, 0xC bytes a place. A world, caves or interiors have a place for each room and one more. A dungeon has 11; the Tower of Hera, the Ice Ruins and Lorule Castle (0xB, 0x11, 0x14)
   have one for each floor of the course's `FLR` and two more. `0x002E011C` makes such a list and `0x004AD590` puts it there; whose they are was not traced.
7. The common model most of the kind's rooms share (`World/Course/...Common.bch`), picked by the kind and for some by the room, kept at +0x7728. Its file is looked for in the loaded archives, then on the cartridge.

With no room for the state rows or for a list, the earlier ones stay as they were (`0x004AC0C4`, `0x004AC18C`).

### A flag changes

`0x004AD9E8` (`setFlag`) sets or clears a flag of one of five sets: 0 the object's own 64, 1 the current row's, 2 and 3 the kind's (+0x13C and +0x11C), 4 the live event flags at `0x0070B728`. The id 0 does nothing.
When the flag was the other way, or the value given is above 1, `0x004C4D6C` tells the actors: each keeps two flags it waits on (+0x34 the sets, +0x36 the ids), and one of the class `0x006F64F4` has a part at +0x320 with a
function for each: the first set or cleared, the second set or cleared. When both of an actor's flags are the one that changed, only the first is told. An actor of the class `0x006F6314` stands for a group, each with two
flags of its own, and there both are told (`0x001E5374`). Those functions belong to the actors and are not ported: ours stops at the call, by the caller's address.

### The place behind the file select

`0x0029BD88` (`giveFlags`) makes up the flags the place behind the file select is shown with. The table at `0x00712978` has 27 rooms, 14 of Hyrule and 13 of Lorule; its flags are in code.bin, its rooms are written by the static
initializer `0x005CAAD4`. For the row of the room shown:

- the first of up to five event flags the save slot has, tried in the table's order: that flag and **every one numbered before it** are set, whatever the slot says of them;
- up to five event flags of the place itself, each as the slot has it;
- up to five of the kind's flags (+0x11C's), as the slot's entry for the kind has them.

They replace the live event flags (`0x0070B728`) and the kind's. A room the table lacks changes nothing. Then the slot's part at +0xE00 is given to the StreetPass manager there is (`0x004F042C`): the one in play, else the file
select's (docs/streetpass.md), else the staff roll's. The file select's (`0x0019CDBC`) takes the received Shadow Links in (docs/streetpass.md); the one in play's (`0x004C6A08`) is not ported and stops.

`0x0029C430` (`giveEventFlags`) gives the live event flags alone, made up the same way; the scene's prepare calls it.

Read only, not run: when a slot is picked, the room shown is the slot's first two words, its kind and number, and Hyrule's room 0x11 for a new game (`0x0029CFAC` to `0x0029CFF4`). Which rooms come after it: docs/title-scene.md, "The room behind".

**Tests** (`tests/differential/test_kind_ready.py`, with `tests/objects/kind_ready.py`), each against the original after main, every instruction and both ways of every condition covered but those no input can reach (each with its
proof in the test): `kind_ready` runs all 64 kinds on the player's own courses and models, with made-up courses for the 38 kinds the copy has none for, and compares the state rows, the lists, the kind, the model and the heaps;
`kind_story` runs each of the 27 rooms on saves at each part of the story, empty, full and drawn; `kind_flags` runs each set of flags with actors that wait on them.

## The game's stage loader

Written 2026-12-22, at af0da8f4 (ALBW-306). A survey, nothing ported: how the game reads a stage file and puts its actors, rooms and exits in place, cut into stories.
**Ran** is what the original did in the harness; **read** is from its code only. No position, flag id or list from a file is written here.

### How it was measured

The original in the test harness, booted by itself with the stand-ins of docs/startup-world.md, "TaskRender's calc (ALBW-278)" (the vblank wait, the services, an empty save, no sound
library). The static initializers run first; the same two (`0x005A39C8`, `0x005F30B8`) stop at system calls the harness doesn't answer. At calc 183 the game loads a stage by itself, the
one behind its title. For the others the next stage's three words were replaced as `0x004EECD4` read them (`0x004EED68`); everything after is the game's own code on the player's
own files. The trace covers one thread from each function's entry to its return, through the first pass of the actors' queue that finds something in it.

| run | kind, stage | `System` (rooms, entrances) | `Objs` | rails | dropped by the flags | kept | queued | at once | made | makers |
|---|---|---|---|---|---|---|---|---|---|---|
| the game's own, behind the title: an overworld room | 0, 17 | 90 (1, 17) | 164 | 13 | 48 | 113 | 3 | 0 | 123 | 32 |
| an overworld room | 0, 0 | 52 (1, 8) | 57 | 3 | 4 | 47 | 6 | 0 | 56 | 25 |
| an interior | 2, 11 | 16 (4, 12) | 100 | 28 | 31 | 66 | 3 | 0 | 42 | 16 |
| a dungeon | 9, 0 | 60 (9, 28) | 129 | 16 | 1 | 115 | 13 | 0 | 42 | 20 |
| another dungeon | 11, 0 | 96 (21, 24) | 313 | 39 | 0 | 306 | 7 | 0 | 52 | 18 |
| a cave | 4, 24 | 16 (2, 7) | 67 | 23 | 1 | 64 | 2 | 0 | 16 | 10 |
| an enemy battle | 24, 0 | 2 (1, 1) | 16 | 0 | 0 | 16 | 0 | 0 | 19 | 11 |
| a battle arena | 7, 1 | 22 (1, 1) | 6 | 0 | 0 | 4 | 2 | 0 | 5 | 5 |

"Kept" entries wait in the stage's own list until their room is entered; "queued" ones go straight to the actors' queue; "at once" ones are made inside the loader. "Made" is how many
actors the create functions were called for up to the end of that first pass (the game's own, which come from no stage file, included), and "makers" how many different create functions that was. The loader itself
returned in all eight. The pass over the queue did not in three: with no sound library an actor's first frame faults at `0x005697E8` (the second dungeon and the cave, their queue made by then), and in
the arena an actor's constructor faults at `0x002BAC20` with two of its five still to come.

**What the runs did not take**: an entry whose serial is already taken (the save is empty), walking from one stage into the next (`0x004EF7EC`), leaving a room (`0x0016E95C`), a demo running
(the queue's slow way). 20 of the stories' 111 functions never ran; the last table says which.

### Who calls it, and what must be there first

1. The world's scene object (`0x00709DF8`) holds the next stage: a kind at +0x48, the stage's number in the kind at +0x4C, the entrance at +0x50 (-1 for none). The stage being loaded is the
   same three at +0x18, +0x1C and +0x20.
2. **A new kind of place** is prepared by `0x004EECD4` (from `0x0014B0D0`; ported, docs/world-frame.md, "A kind made ready"): it copies the next stage's words to the current ones, mounts the kind's archive (`0x001E06D0`, record 3), makes the actors'
   heaps (`0x004C4708`), and calls `0x004AC000`, which makes one 0x38-byte state row for each stage of the kind (at +0x76A0 of the object at `0x0070C8E0`, how many at +0x769C), **reads the
   course** (`0x001BAD4C`, above) and loads the kind's common model ("Making a kind ready", above).
3. **The stage** is prepared by `0x004EE8DC` (from `0x00518C54`): its heaps, its own archive (record 4), the light set-up (`0x0027170C`), then `0x004ABA98`. Walking into the next stage goes through
   `0x004EF7EC` (read), which empties the old stage's heap and calls `0x004ABA98` too.
4. `0x004ABA98` (ported, "A place comes into being, ported", below) copies the stage's names from the kind's row to +0x5B54, notes it among the recently visited (`0x004AC884`), **looks the stage's origin up in the course's `SET` by its name**
   (`0x0052A0A0`, to +0x5B44; 0, 0, 0 with none), makes the stage object (0x15B74 bytes, `0x00277240`; it goes to +0x38 and the old one to +0x3C) and calls the loader `0x002761A0` with it. This is
   the loader's one caller (`0x004ABD30`). After it, the entrance's record is copied to +0x10.

So before the loader there must be: the scene object, the object at `0x0070C8E0` with the kind's rows, course and state rows, the stage's archive mounted, the stage heap current, the actors'
manager (`0x00706E20`) with its queue and heaps, the actors' profile table (`0x00727C28`, filled by static initializers), the light singletons (`0x0070BB18`, `0x0070BC60`) and, for a few actors only, the
HUD's and menus' holder (`0x007142C8`, docs/world-frame.md).

### What the loader does, in order

`0x002761A0` (ported, "A stage loaded, ported", below):

1. Loads `World/Byaml/<stage>_stage.byaml` (`0x001E1EDC`, ported). Every key below is read with the game's BYAML iterator, ported too.
2. `Rails` (`0x0027A604`), then `System` and `Objs` (`0x0027AE98`), each place moved by the stage's origin.
3. `0x0027B7B4`: the far scenery `MapVRSimple` queued, for a place whose file lists none. `0x0027AE1C`: the audience `MojColiseumAudience` made, for the kinds 0x18 to 0x1A.
4. A pool of 0x40 placement records for actors made later (0xB200 bytes, at +0x61C).
5. Finds the entrance's room, the entrance being the first with a `UNQ` of 0 or more when the one asked for has none, and enters it (`0x002769DC`). With no room at all it makes the entries kept for no room (`0x0027A3A8` with -1).
6. The scene's light environment (`0x0016B8DC`), the rooms put in order of height with a layer number each (+0x3FD), a camera area for each room (`0x00394834`, `0x0016E9D4`), and the rooms' lists of colliders (`0x004A872C`).

| what | made as | kept at (stage object) | read by |
|---|---|---|---|
| rails | 0x2C bytes each, placed by `UNQ` (a number no rail has gets an empty one): its place in the list, `RNG` (a closed ring), `ARG` (four ints, two floats), its points | list at +0x15B4C | `0x0027A604` |
| a rail's points | 0xB4 bytes each: scale +0, rotation +0xC, position +0x18, the two curve handles `CTL` +0x24 and +0x30, `ARG` +0x44, links `LNK` +0x5C and back +0x78, neighbors, first and last | the rail's +0x20 | `0x0027A604`; joined by `0x0027B0F0` |
| entrances (`System`, `ID` 7) | 0x28 bytes each, by number (`ARG`'s first); its room from `CLP`, a name from `NME` | +0xE3C, 0x40 of them | `0x0027BAFC`, `0x00276950` |
| rooms (`System`, `ID` 0x1B) | 0x50C bytes each: the entry's record, a box from its position and scale, its rails, its neighbors | +0x183C, 0x40 of them, how many at +0x15B3C | `0x0027BAFC`, `0x002767E8`; neighbors joined by `0x002766D0` |
| every other `System` entry: the scenery laid out in blocks (all 34 other `ID`s name an actor `Mass...`: grass, bushes, rocks, trees) | 0x38 bytes: numbers, place, scale and angles; who uses the list was not traced | list at +0x630 | `0x0027BAFC`, `0x00276EAC` |
| `Objs` entries that belong to a room | the 0x2C4-byte placement record | list at +0x10, 0x180 at most | `0x00279C14` |
| the room now, the room before | two shorts | +0x15B40, +0x15B42 | `0x002769DC` |
| the greatest `SER` and `UNQ` | two ints | +0x15B44, +0x15B48 | `0x00279C14` |

An `Objs` entry with no `ID` ends the list; one with a negative `ID`, or one the tables below do not know, is passed over.

**The placement record** (0x2C4 bytes, cleared by `0x002DFF7C`): the actor's profile +0, position +4, scale +0x10, angles +0x1C, `ARG` +0x28 to +0x44, `FLG` +0x36 to +0x3A, `TYP` +0x48, room +0x50
and +0x52, `UNQ` +0x54, `SER` +0x56, the count of links and up to 0x60 of them (three shorts each) +0x58 and +0x5A, the count of rails and up to four pairs +0x59 and +0x29C, `NME` +0x2BC.
**`SRT`** (`0x0027BA50`) is three floats of scale, three of rotation in degrees (turned into the game's 32-bit angles) and three of position. **`LNK`** is read by `0x0027B58C`, **`RIL`** by `0x0027B680` (-1 ends it).

### How an entry becomes an actor

**The class.** The `ID` is looked up in the table of 16-bit numbers at `0x0069E248` (`0x003C79C0`, 570 entries, the last not an `ID`). Its place there, through the table at `0x0070C998` (`0x003C5604` fills it the first
time, from constants), is the actor's number: the one its name, its models and its profile go by (docs/actors.md; `0x0019B04C`, ported). 567 rows have an actor, each a different one; the
rows of the two `System` `ID`s and the last have none (their words stay 0). The tables were worked out from the code alone and are the same, number for number, as the ones the running original had. The 292 stage files of Mapdata.byaml's list use
541 of the 567. **So the `ID` is a row of a table, and an entry's class and name are now known**: `ID` 308, the Maiamai, is the actor 127, `ObjKinSta`; the actor 173, `MojHeartPiece`, is
`ID` 99.

**Both are ported** (ALBW-310: `src/game/common/entry_actor.cpp`, `entryPlace` and `entryActor`; tests `entry_place`, `entry_actor`, `entry_actor_refused`). The numbers are never in the repository:
`albw::loadGameTables` reads them from the player's code.bin when the program starts, as it does the actors' names (docs/actors.md), into `GameTables::entryIds` and `entryActors`:

- **The `ID`s** are data in code.bin, 570 halfwords at `0x0069E248`.
- **The actors' numbers** are read out of `0x003C5604`'s literal pools. For each place, in order, the function loads a literal, loads the word it points at (the actors' numbers are constants in the read-only
  data) and stores it. The literals stand in the same order as the places, in two pools with three places left out, so four runs give them all: places 0 to 329 from `0x003C65B0`, 330 to 336 from
  `0x003C760C`, 338 to 420 from `0x003C7628`, 422 to 568 from `0x003C7774`. Only these four runs are in our source. A row for each place, as the actors' names have, would give the list away: the
  word a literal points at lies at `0x00693060` plus four times the number it holds.
- **A wrong reading is caught twice.** The load fails on a literal outside code.bin, a number that is no actor's (0x280 or more) or an actor with two places; and `entry_actor` compares the whole table with the one
  the original fills when it runs. A dump of another release is refused before that, by its SHA-1 (`load_code_bin`).

**At the ends.** The lookup looks at the first entry, then at two a step, places 1 to 568, so the table's last (0xFFFF) is never looked at. **An `ID` the table lacks gives place -1, and the original then reads the
word before the table** (`0x0070C994`), which the static initializer `0x005A14A0` sets to 0 (a search of the code for a store to it by its address, or by an offset from one near it, found no other): the entry becomes the actor
0, `MapFloatRoom`. No `Objs` entry of the player's files does this: the only `ID`s the table lacks are negative (25 entries, -1 and -2), and the loader passes over those first (`0x0027B014`). At any other place outside
the table the original reads what lies beside it, and ours stops (FIX (A), docs/fixes.md).

**Who asks.** `0x003C79C0` has one caller, the loader (`0x0027B020`); `0x003C5604` has six: the loader with that answer (`0x0027B02C`), and five with a place written in the code (`0x00371EC0`, `0x00372014`, `0x0059C6B0`,
`0x005B6378`, `0x005DEC8C`), for which the place is a name for the actor.

**The checks** (`0x00279C14`), in order; the first that fails drops the entry:

1. `UNQ` and `SER` can be read.
2. Its serial is not marked in the stage's state row (`0x00581AD8`) (by its use, what was taken or opened there and stays so).
3. `SRT` can be read, and the profile's byte +0x20 is 1 (`0x00547B0C`).
4. The flags (`0x00547578`). `TYP` 3 passes always. **The fourth `FLG` number (+0x3A) is a flag that must not be set, the third (+0x38) one that must be**, 0 being no flag; the second and the
   first say which set each is in (`0x005822A0`, ported: 0 the stage's own bits, 1 to 3 three sets of the kind's, 4 the save's flag array, `0x00584B94`). `TYP` 7 with one of four actors passes without the third.
5. `NME`, for `TYP` 7 (it names the model to load, `World/MapActor/<name>.bch`) and 0xA. For 3, 5 and 6 it is read when it is there. **`TYP` 0xA is dropped here in any case** (`0x0027A0AC`).
6. `LNK` and `RIL` can be read.

Between the last two, nine places of the `ID` table (the place, not the actor) set something in other objects. The room is the one a link names, else `CLP`, else none.

**When it is made:**

| the entry | what happens | where |
|---|---|---|
| has a room, a serial, and a profile whose byte +0x21 is 1 or 2 (`0x005474F0`, `0x00547550`) | kept in the stage's list, its models loaded (`0x0019B064`, ported); made when Link enters the room or one beside it, the flags asked again | `0x0027A3A8`, from the room's states `0x0016E8F8` and `0x0016E930` |
| one of seven actors (`0x00527AC0`) | made at once | `0x004C4AF4` |
| any other | its record copied into the queue | `0x004C43E0` |

One with a serial and such a profile but no room goes straight to the queue: the seven actors are asked about only when the serial is below 0 or the byte is another. The static initializers set the byte to 1 for all 640 profiles
(as +0x20), and no serial of the player's files is below 0. The player's `Archive/ActorProfile.szs` changes most profiles once the actors' object is there ("Who makes the actors' object"): with it, more of them are queued or dropped than the 295 files alone say.

**The queue** is a ring of placement records in the actors' manager (+0x28 its memory, +0x2C how many fit, +0x30 the first, +0x34 how many). The world's frame (`0x004EFB10`) calls `0x004C5100`, which empties it, or takes at most 8
a frame (3 in one mode) while a demo runs. For each, `0x004C4884` picks a heap and **calls the function at +4 of the profile** (`0x004C4A70`): the maker, a few instructions that allocate the
actor and call its constructor. `0x001E5884` gives the actor its number. Then the actor's own slots run: +0x14 and +8 (set-up), later +0x18 and +0x1C each frame.

**How many makers.** The 8 runs called **77 different create functions**, 5,132 bytes together (40 to 228 each), for 82 kinds of actor. Every kind in the 292 files together would need 464 (31,904 bytes). The makers
are small; the work is in the constructors and slots behind them, which this survey does not follow.

### The calls through pointers

In the loader's own functions, in all the traced stages: the loader, the spawner, `0x006890C8`, `0x00394834` and `0x0052A0A0` call only a text's slots (`0x006916EC`, `0x00691BD0`, ported). `0x002769DC` calls the
room's state (`0x0016E8F8`; the table is at `0x0069DFFC`), `0x0016E9D4` the camera area's type check (`0x0055A10C`), `0x004C4884` the makers, and `0x004C4AF4` and `0x004C5100` the actors' set-up slots (87 different functions, the actors' own,
not followed). The file's load goes through the type checks `0x00520B98` and `0x005709E8`, which the port does with dynamic_cast.

### The rails and an entry's numbers, ported

`src/game/common/stage_file.cpp` has L1's functions: a stage's rails (`StageRails`: `0x00279BDC`, `0x0027A604`, `0x0027B0F0`), an entry's place (`readPlace`, `0x0027BA50`: degrees, as in the file; its callers turn
them into angles) and its numbers (`Placement::readNumbers`, `0x0027ACA4`). `0x0048C22C`, which gives a list's buffer back, is `PtrArrayImpl::freeBuffer`.

The player's 295 stage files hold 805 rails (46 of them rings) with 2,294 points, 36 at most on one; 188 files have none. In them the numbers (`UNQ`) always rise, with 238 gaps, and no point has a link of its own (`LNK` is
always there and always empty). So the only links between points are those the game makes itself: each to the next, and a ring's last to its first. What a file of another shape would do:

- **A rail's numbers must rise.** Rails are made one after the other, each numbered in turn (`0x0027A768`), until one has the entry's number. A number at or below one already made, or below 0, never comes: rails are made until the heap is full, and the next is
  written through null (`0x0027A768`).
- **A point's second link goes to the wrong list.** The loop steps 0x1C bytes, a whole list, for each link (`0x0027ABE4`), where it should stay: the second goes among the links back, the third to the list of neighbors, which has no
  room yet, and the fourth past the point's end.
- **A link in the file is answered by a link back that names the point it goes to**, not the one it comes from (`0x0027B1AC`).
- **A point that is no hash or list empties its rail**: the list of points is given back (`0x0027AC80`), and the next rail is read.
- An entry with no `PNT`, or a point with no `SRT`, `ARG` or `LNK`, ends the reading: the answer is false, and the rails read so far are not joined. A rail with no `ARG`, or a short one, goes on.

**Tests** (`tests/differential/test_stage_file.py`, with `tests/objects/stage_read.py`): `stage_rails` reads every stage file of the player's and made-up ones on both sides and compares every byte of the rails, points and links, a pointer by
the block it names; `stage_numbers` compares an entry's nine floats and the record's bytes +0x28 to +0x48 for every entry of `Objs` and `System`, and that nothing beside them is written. The ways that fault on the original stop ours
(docs/fixes.md).

### The rooms, entrances and scenery blocks, ported

`src/game/common/stage_object.cpp` has L2's functions (the entry's links and rails, `0x0027B58C` and `0x0027B680`, are `Placement::readLinks` and `readRails` in `stage_file.cpp`), and with them `0x006890C8`, listed under L8: a text object made with a
copy of a text. A normal stage needs it: `0x0027BE04` calls it for each entrance with an `NME`, and 24 of the player's have one. `StageObject::readSystem` (`0x0027BAFC`) takes one `System` entry:

- **`ID` 0x1B, a room**, needs its `UNQ`, `SRT`, `ARG`, `FLG` and `RIL`. `ARG`'s first number is the room's. Its box stands on the entry's place: half its scale to each side, all of its height upward (`0x002767E8`).
- **`ID` 7, an entrance**, needs `UNQ`, `SRT`, `ARG`, `FLG` and `CLP`, its room. It turns by the second angle only. Its number goes into its room's list too.
- **Any other `ID`** is a block of scenery, needing `UNQ`, `SRT`, `ARG` and `FLG`. The `ID` itself is not kept.
- **Neighbors** (`0x002766D0`): a room's links name other rooms by their `UNQ`. Each room keeps two lists of four: the rooms it names, and the rooms that name it. The link need not go both ways.
- **A room's states** (the table at `0x0069DFFC`, the names in the code): `cState_Sleep`, `cState_FadeIn`, `cState_Active`, `cState_FadeOut`, `cState_Destroy`. A new room sleeps. The handlers of the others are L8's.

The player's 295 files have 523 rooms (26 at most in a stage; 42 stages have more than one), 1,357 entrances (50 at most in a stage, the numbers 0 to 63) and 4,612 blocks (291 at most). 54 rooms name neighbors, 72 in all and never more than four;
10 of those are named back. What the lists do when a file has more than fit:

| list | holds | one more | the player's most |
|---|---|---|---|
| a stage's rooms | 64 | written past the object's end from `0x00276844` on; a number below 0, over the entrances before them. Ours stops | number 25 |
| a stage's entrances | 64 | written over the rooms (`0x00276964`); below 0, over the end of the list of blocks. Ours stops | number 63 |
| a stage's blocks | 0x200 | made, and put in no list (`0x00276EAC`). Kept | 291 |
| a room's entrances | 64 | **the 65th goes over the count of them** (`0x0027BE54`): the count becomes that entrance's number, and the next go in from there, over those already there. Kept | 22 |
| a room's neighbors, and the rooms naming it | 4 | dropped (`0x00276774`, `0x00276798`). Kept | 4, 3 |
| an entry's links | 0x60 | not read (`0x0027B5C8`). Kept | 4 of a room, 1 of an entrance |
| a room's rails | 4 | not read (`0x0027B6BC`). Kept | 1 |

- An entrance in a room of 64 or more takes the count of entrances from past the object's end (`0x0027BE44`), whatever is there, and adds to it. Ours stops. One in a room below 0 is in no room's list.
- **Numbers are cut to 16 bits**: the room 0x10003 is the room 3.
- **A link to 0 or below ends a room's links** (`0x00276718`), so a room whose `UNQ` is 0 cannot be named, and what comes after such a link is not looked at.
- Two entrances with one number: the later one is kept (`0x00276950`), and both are in their rooms' lists. Two of the player's stages have such a pair.
- A link with fewer than three numbers repeats the last one it has (`0x0027B614` to `0x0027B668`). A rail entry with no first number is left at 0, 0, which reads as the rail 0 (`0x0027B720`).
- An entry's `UNQ` counts for the stage's greatest even when the entry is then passed over (`0x0027BB5C`).

**Test**: `stage_system` runs the original's own loop over `System` (`0x0027AE98` up to `0x0027AF50`, its join of the rooms included) on every stage file of the player's and on made-up ones, on a stage object made by `0x00277240`, and compares every byte of the
object, of what each of its 64 rooms allocates, and of the blocks and texts. The machine's change of state (`0x0065888C`) is also run between states whose enter handlers are ported, with handlers for leaving one that the game's rooms do not have,
and the links and rails of made-up entries are read into a record by themselves, for what a room passed over does not show.

### A place comes into being, ported

`src/game/common/stage_made.cpp` has L10: `Object0070C8E0::makeStage` (`0x004ABA98`) and what it calls. Two ask for it: `0x004EE8DC` (ported: docs/world-frame.md), for a place come to through a fade, and `0x004EF7EC` (not ported), for the next field
walked into. Both give it nothing but the map's object, so what differs is what that object holds: a stage already there or not, and which half of the memory is current. The loader (`0x002761A0`) is the
next section's; a test may answer it (`gStageParts`).

In order:

1. A frame heap "MapMgr" is made of all that is free in the current heap and is the current one until the end, when it is cut to what it holds.
2. The map's own 64 flags (+0x76A4) are cleared.
3. A demo's place (the kind 8, the numbers 2, 4 and 8) loads the common models of the dungeon or demo it is set in (+0x772C), and they take the place of the kind's (+0x7728). The kind's are not put back by a later place.
4. With Link in his state 0xA6, the halfword +0x30 beside the actors' lists of place flags is 0 (what reads it was not traced).
5. The place's row is the kind's current one (`setRow`, `0x001BBF24`), and its number, sound group and three texts are kept.
6. It is noted among those visited last (`visitPlace`, `0x004AC884`), below.
7. Its origin is looked up by its name in the course's `SET` (`stageOrigin`, `0x0052A0A0`) and kept at +0x5B44; 0, 0, 0 with none.
8. The stage there was goes to +0x3C and the new object to +0x38; the loader is called with it and the entrance's number, which it may change.
9. The entrance's record is copied to +0x10. Below 0 it is the first one's; when a place is kept (+0x7ABD), Link comes in there instead, once: its place, angle and room, and no `UNQ`.
10. The place to come back to (+0x24 of the object at `0x00709DF8`) is this one. In a dungeon (9 to 0x15) or a kind from 0x24 on it is only when the entrance's `ARG` 1 is 1.
11. Before that, but in those kinds, each `MapField` with "low" in its name, a field's simple map (+0x564, set by its maker at `0x004D21A8`), is shown or not (`showLow`, `0x004D15E8`): not when its number (+0x560) is the map Link is in (+0x7704) or the one he just left (+0x7708)
    (`isOtherMap`, `0x005821DC`).

**Who owns a stage**: the heap it is made in, not the map. The map only points at two: the one there is and the one before. When a heap is emptied its stage's end (`0x0027735C`) clears +0x3C, whichever of the two it is, and
leaves +0x38 as it is.

**The places visited last.** The kinds 0 to 5 and 0x16 to 0x1A (the fields, the houses, the caves and the battles) use the ring that a dungeon uses for its floors (+0x7684), with two places, by the number in the kind. A place that is in it becomes the
newest. For one that is not, with the ring full, the oldest goes with all that is remembered of it: its state row (the first row when it has none) and its place in each list of flags.

**Tests** (`tests/differential/test_stage_made.py`, with `tests/objects/stage_made.py`): `stage_made_0` to `stage_made_7` make every place the player's copy has a file for, with an entrance and without, and with one the file
lacks, the loader run whole on both sides. `stage_made` takes made-up states through each branch with the loader answered, `stage_made_stops` what is not there. The stage object is compared whole, then the map, then the world with its heaps.

### A stage loaded, ported

`src/game/common/stage_load.cpp` has the loader, `StageObject::load` (`0x002761A0`), its order that of the list above.

**The way in.** The entrance asked for counts when its `UNQ` is 0 or more. Otherwise the first that does takes its place, for the caller too; with none in the file the one asked for stays, with the room -1 when the file does not have it. Its room goes to +0x15B40 and +0x15B42.
A room below 0 is not entered: the entries kept for no room are made instead (`0x0027A3A8`). With no entrance asked for (below 0) the room is the one kept with the place to come back to (+0x771C of the object at `0x0070C8E0`): its lower half is the room's number and
the whole word's sign says whether there is one. In a dungeon (9 to 0x15 but 0xB, 0x11 and 0x14) the floor of the entrance's room, its `ARG` 2, is noted as visited (`0x004AD1F4`); not that of a room kept.

**The rooms' layers** (+0x3FD), which move a room's meshes to a later layer of the drawing (docs/bch.md). The rooms are sorted by the floor of their boxes, those of one height as the file has them, and a NaN is the same as anything. The number goes up by 2 after each room whose height is not
the last one's, so **the second of two rooms of one height has a number of its own, and the next higher room shares it**: the heights 0, 0, 5 give 0, 2, 2. Eight of the player's stages have such rooms (`CaveLight9` and seven dungeons).

**The actors no file lists.** `MapVRSimple` (351), the far scenery, is queued with the `UNQ` -351, bit 0 of its record's +0x2C0 and a model's name, unless the file has queued a `MapVRSimple`, `MapVRHera` or `MapVRSky` (+0x7ABE; eleven of the player's stages do):

| kind of place | the model |
|---|---|
| 0, Hyrule's field | `vr_Omote`; none for the number 0x2A |
| 1, Lorule's field | `vr_Ura` |
| 5, Lorule's caves | `vr_Black`; none for the number 9 |
| 7, the crossing battles | `vr_Black`; none for the numbers 0 and 3 |
| 2 to 4 and 9 to 0x1A: houses, Hyrule's caves, dungeons, games and battles | `vr_Black` |
| 6, 8 (the demos), and any other | none |

For the field 0x2A and the cave 9 the pictures of the three screens are not cleared to a color first either (`0x0014A998`). In the battles 0x18 to 0x1A (`EnemyAttackS`, `M` and `L`) `MojColiseumAudience` (243), the audience, is made at once with the `UNQ` -243.

**What stops.** An actor whose maker is not ported (`0x004C4A70`). In 289 of the player's 292 places the file lists one that is made at once: `MapDungeon` (348), `AreaChangeScene` (359), `MapField` (347), `MapFixed` (355) or the actor 0, so a real place stops while its `Objs` are read. Whether the save leaves each of them there was not checked.

**Tests**: `stage_made_0` to `stage_made_7`, above, with every actor's maker answered on both sides: the stage object, its rails, the free list of the spare records, the camera areas, the collision's list of rooms, each record queued and each actor asked for with its heap, in order. `stage_load` and
`stage_load_files` take made-up files: ways in that are there and not, rooms kept, rooms of one height, NaN heights, 64 rooms, every dungeon, missing and broken keys, each kind and number of place told apart. `stage_load_stops` has what is not there.

### What is in a room now, ported

`src/game/common/stage_entries.cpp` has L4's loop: `StageObject::readLists` (`0x0027AE98`, the whole file) and `StageObject::readObject` (`0x00279C14`, one entry), with what they ask of a record (`Placement::leftOut`, `taken`, `waitsAs`).
`actor_queue.cpp` has the queue's one way in, `Object00706E20::queueRecord` (`0x004C43E0`). The rest are where what they ask about is: `actorMadeAtOnce` and `actorIsMapVR` in `entry_actor.cpp`, `Object0070C8E0::serialTaken` in `world_objects.cpp`,
`RenderMgr::loadArg` in `render_mgr.cpp`. Making an actor at once (`0x004C4AF4`) is L5's, below.

The player's 295 files have 10,126 `Objs` entries, 408 at most in one. With a save in which nothing is set, 9,376 wait for a room, 140 are queued, 585 stay away for want of a flag and 25 have an `ID` below 0.
837 of those there have a flag that takes them away again. (Counted from the files by the rules above; the original, run over all of them, kept 9,372 and queued 140: the next list says where the four went.) The serials go to 407, and a state row holds 448.

What the loader does that a reader of the files should know:

- **An entry of `Objs` with no `ID` ends the reading** (`0x0027B00C`: the answer is false); an `ID` below 0 is passed over. In `System` an entry with no `ID` is passed over.
- **A serial is looked up before it is checked.** The stage's greatest serial counts it even when it is taken, and a serial below 0 is looked up all the same, far outside the rows, which faults (`0x00581B0C`). The record keeps
  its low 16 bits, so 0x8000 is looked up as itself and kept as below 0.
- **A serial of 448 or more is read from the next stage's row** (`0x00581AD8`). A stage number with no row uses the first row.
- **An entry with no room in a stage with no room 0 is given the room 0** (`0x0027A184`): whether there is one is told by its box, which a room not in the file has the wrong way round. All the player's stages have one.
- **A link to 0 or below ends an entry's links**, as it does a room's.
- **The kept list has 384 places, and the 385th entry is dropped without a word** (`0x0027A2AC`), its models loaded all the same. **It happens in the Ice Ruins** (`DungeonIce1`): with nothing set in the save 388 of its entries belong in the
  list, and the original drops the last four, one each of `MassTileIce`, `MassPotSkull`, `MassFloorBg` and `MassRupee`. 68 of the 388 have a flag that takes them away, so once a few of those are set the four fit. No other stage
  comes near (367 is the next). Not checked: what is set in a real save by the time Link first comes there, and whether anything else makes the four.
- **A full queue takes no more**: the actor is never made (`0x004C442C`).
- An entry that is dropped leaves its record in the stage's heap.
- For `TYP` 0xA the original makes the argument for a model's load and does not load it. No entry of the player's has it.
- `0x00547AC4` (L8) is called for an entry with no room; it changes nothing and its answer is not used. `0x0052FBDC` (L8) is asked for the actor of the number -351 after each queued entry; it answers none for any number of 0 or
  below, so the byte it would set never is. Neither call is in ours.

**What nine places tell other objects**, before the links are read, so an entry dropped for those has still told:

| the entry | what is set |
|---|---|
| `NpcCrossOldMan`, `MojCrossBoard`, `NpcShadowLink` | the bytes +0x10, +0x11, +0x12 of the part at +0x12C of the object at `0x007142C8` |
| `NpcShopManKinSta` | bit 0 of that object's +0x340 |
| `MiniGameRSMgr` | bit 2 |
| `NpcGameGiriGiri`, `NpcGameGiriGiriUra` | bit 3 |
| `ObjKokkoMiniGame` | bits 4 and 5, and the byte +0x7C of the part at +0x14 of the object at `0x0070FB60` (`0x00361580`) |
| `NpcShopManMagic` | bit 6 |

What reads them was not traced.

**Test**: `stage_entries` runs `0x0027AE98` whole on both sides, on every stage file of the player's under two saves (nothing set; half the flags and a fifth of the serials, drawn) and on made-up files, and compares every byte of the stage object, its
rooms, the kept records and their names, the queue with its records, what the nine places set, which model files each profile has, and the heap. For most cases no archive is there, so a model's load asks for its file and gets none; three of the player's stages are
read with their own archives. `MapPartsMove`, one of the four actors `TYP` 7 has a rule for, has no `ID` in the table: the test gives another actor's profile its number.

### The rooms' camera areas, ported

`src/game/common/camera_area.cpp` has the list at `0x00708974` (`CameraAreas`, one of the world task's singletons: made by `0x003947D0`, with `World/Byaml/CameraLimitArea.byaml` loaded) and the areas in it. The loader has one made for each room
(`CameraAreas::makeArea`, `0x00394834`) and gives it to the room (`StageRoom::setCameraArea`, `0x0016E9D4`, +0x3D0). An area is one of three:

| the area | when | what it holds |
|---|---|---|
| a box (`CameraBox`, 0x28 bytes) | the room's entry names no rail | the least and the greatest place: from the file, else 5,000 each way |
| a ring (`CameraRing`, `0x003A1FB0`) | one of its rails is a ring (`RNG`) | an edge from each point of all its rails to the next: its direction, its length and its normal, all flat |
| a path (`CameraPath`, `0x0037E190`) | it has rails and none is a ring | a stretch from each point to each one after it, and how they branch, as a tree |

**The file** has a list for each stage's name; an entry has the room's number (`uniqId`, its `UNQ`), a `type` and the box (`AABB`, six numbers). The first entry of the room that has a number and a type decides: a type of 0 with an `AABB` gives its box, each
axis put in order whichever way round the file has it; anything else gives the box of 5,000.

The player's 295 files have 523 rooms. 480 have a box in the file, 25 have none, and 18 name one rail each, all of them rings: 14 in the Tower of Hera (`DungeonHera1`), three in `DungeonWater2` and one in `FieldLight3`. **No room has a path**, so that code is run on made-up rails only.

What the original does that a reader should know:

- **A ring's byte +0x29 (`turned`) says which way round it goes** (it is 1 in six of the Tower of Hera's 14, 0 in the other rings of the player's): 1 when at least half of its edges (rounded down, but one at least) turn to the side where `z * x' - x * z'` is below 0. The room takes the byte at +0x3FF. With more than one rail the count is not right: each rail's
  starts at the number of edges before it, and its last edge is compared with the first edge of the first rail. No room of the player's has two.
- **An open rail beside a ring faults** (`0x00115C70`): its last point has none after it. So does a ring whose points are all missing (`0x003A237C`).
- **A path that comes back to a point of its own never ends** (`0x0043781C` calls itself for each point after): the original runs out of stack.
- **With no room for a box from the file, its place in the list is taken by nothing**, the room gets the plain box as well, and the next room with rails reads that place through null (`0x00394BF8`).
- A room with rails gets its area in the place it had before; one with none gets a new place each time. The list has 64, as the stage has rooms.

**The camera held in its area.** Each area has three slots for it, and the room Link is in is asked through `Object0070C8E0::holdCamera` (`0x00581DF8`) or, for a camera that comes from somewhere, `holdCameraMove` (`0x005820C8`). Each gives what to add to the camera's place.

| the area | a place held (+0x0C) | a move held (+0x10) |
|---|---|---|
| a box | back to the nearest side, along x and z only (`0x0037DC1C`) | the same, for where it goes (`0x0029FAA8`) |
| a ring | back over each edge it is past; a place in a corner gets the pushes of both walls (`0x003A11D0`) | the move cut to where it meets the nearest edge (`0x003A16F0`) |
| a ring turned the other way | the camera is outside the shape: a tenth off its walls, round its corners too, and back out when it went through a wall since the last place | the same, with each point's number saying from how near its edge counts |
| a path | to within its points' numbers of the nearest stretch, nine tenths of the way and 0.21 at most each time (`0x0037DE88`) | as for a place (`0x0029FAA8`) |

`StageRoom::forgetCamera` (`0x0016E87C`), which entering a room calls (`0x002769DC`, docs/world-frame.md, "Into the next room"), makes a ring and a path forget the last place.

**Who asks**: `0x003517A4`, a part of the camera that follows Link. With the place the camera had last it goes by `0x005820C8`, without one by `0x00581DF8`; the original was run through both, in a room with a box (`FieldDark10`) and in one of the Tower of Hera's rings. It is called by `0x0034F96C` and `0x0034F5B8`; `0x0034F96C` and `0x00120FBC` also call `0x00581DF8` themselves. `0x003517A4`, `0x0034F5B8` and `0x0034F96C` are ported (below).

**The floors visited last** (`Object0070C8E0::visitFloor`, `0x004AD1F4`): in a dungeon the loader gives it the entered room's floor (`ARG` 2), and it is put in a ring at +0x7684. A floor that is not in the ring yet, when two or more are, drops the oldest, and what the
game remembers of that floor's places is cleared (`0x004ACBA0`): in each list of place flags (+0x76AC) the place's three words, the first place's when the list has no such place. Coming back to one of the two oldest puts it after the other. How many places the ring has was not found: what makes its memory was not traced.
`MapKind::floorPlace` (`0x002E0024`) turns a floor into its place among the dungeon's.

**Tests**: `camera_areas` makes the area of every room of every stage file of the player's on both sides, and of made-up rooms and camera files; `camera_rails` makes rings and paths from made-up rails, several in a room, drawn at random, branching, empty, coming back;
`camera_hold` holds a camera in every room of the player's, at places drawn along its own walls, and in made-up boxes, rings and paths;
`dungeon_floors` walks the floors' ring. Each compares every byte of the list, the areas and what they make. The world task's own call of `0x003947D0` is not ported, and nothing in our program asks for an area yet.

### The play camera

`src/game/common/play_camera.cpp` has the camera the player sees a stage through (`PlayCamera`, the object at `0x00708998`) and `follow_view.cpp` the views it goes through: the one that follows Link, as far as putting it where a stage starts it, and one that looks at one place. Its frame is in `follow_step.cpp` and the parts of that in `follow_parts.cpp` ("The view that follows Link", below).

| part | bytes | what it is |
|---|---|---|
| the camera (`0x004ED898`) | 0x100 | which numbers it goes by (+0x10), its view (+0x18), what is laid on those numbers (+0x80 a distance) |
| its view, `CameraView` (`0x001222A0`) | 0x1F8 | a projection (near 0.2, far 40, 25 degrees) and a look-at camera, the pose they are made from (an eye, a target, degrees), two shakes and the states |
| its states, `CameraStates` (`0x001E8DA8`) | 0xF0C | a ring of up to five views, the newest one used, with rings of four poses and four vectors |
| a view that follows Link, `FollowView` (`0x00351964`) | 0x2D0 | two angles, how far away and how wide (+0x98), how far ahead of Link it looks (+0x44), what holds it in the room (+0x198, +0x290) |
| a view of one place, `PlacedView` (`0x002E1A5C`, not ported) | | a target (+0x20), a field of view (+0x2C), an angle down and one round, a distance (+0x38), how the 3D picture is made (+0x3C) and an offset that turns with it (+0x48) |

**A stage's numbers** are a row of 0x28 bytes in the object at `0x00708A50`, whose maker is `0x00328114` (docs/world-frame.md, "What is ported"): how far down it looks (degrees), how far away it is, how wide it sees (degrees), and bytes. There are three more rows for while Link is flat on a wall: `now`'s own +0x26 not 0 takes the one at +0x538; without it a place of the kind 0, 1 or 0x20 (`0x004ED868`) takes the one at +0x588 and any other the one at +0x560.

**Put for a stage** (`0x004ED2F4`): Link tells where he is, which way he goes and his room's least height (`0x0052E94C`). Every view is left and a new one made (`0x001E81A8`), which stands so (`0x0034F5B8`):

1. The target is Link's place, plus what the view looks ahead (nothing at first), 1.5 up (0.8 when he is flat).
2. The target is held in the room's camera area, as the eye that looks at it stands ("The camera held in its area", above). A room whose ring is turned holds it by a part of the way at a time, but the first time.
3. The eye goes as far from the target as the row says, up by its angle, toward +z (the yaw is 0 here). With the row's byte +0x24 set the eye's height is the row's distance itself (plus what is laid on it), whatever Link's height is, once the eye would stand at least that high: such a stage's camera does not rise and fall with him.

Then the top screen's camera set is given the projection and the look-at camera (`0x0013080C`, `0x0012FD38`).

**A frame** (`0x004ED740`):

1. The depth of the 3D goes to its row's (`0x0012219C`): at once when Link has just turned flat or back (+0x1F4), else over the frames in +0x1E0.
2. The current view says where it wants the eye, the target and the field of view (`0x001E8C8C`): the pose. A view of one place says how the 3D is made too. For the frames in the states' +0xEFC the view is also given a place it comes from and how much of it counts, a twentieth less each frame.
3. The pose is kept from standing straight over its target: it stays at least 0.2 behind it, or as it stood before when it would be right over it. The view's +0x188 can hold the eye (bit 0) or the target (bit 1) where it was.
4. The view goes to the pose: at once, or in one of two ways while +0x10C counts down. Way 0 starts from wherever the view is, slowly, and ends slowly (3t^2 - 2t^3 of the way at t). Way 1 is a straight line from a pose kept at +0xEC. Both take the field of view and the 3D's depth and strength along.
5. The two shakes, one up and down and one to the side of the picture (`0x00351CB0`), are laid on the eye and the target alike, so a shake never turns the camera. Each is a sine or a cosine whose swing falls in a straight line to 0.
6. The picture is told: near and far (`0x0012F75C` the projection's near, `0x0012F60C` always 5000), projection, look-at camera, the 3D's depth and strength (`0x0013031C`), and a lean (`0x0012FDD0`): a turn about the picture's own line across, 0 while the camera looks down by 55 degrees or less, 30 degrees from 85 on, evenly between. `0x0051E5F8`, `0x0051E84C` and `0x0051E8AC` read it (not ported).
7. The sound's listener is told (`0x00149D98`): docs/sound.md, "The game's engine".
8. What was laid on the camera for one frame (+0x80, +0x8C, +0x95) is taken off, and beside each is kept whether it was there in this frame or the last.

**A stage's start**: while a fader is busy (`0x00520B48`) the view is at the pose at once, as always when no change runs. In the first frame with none busy (+0x1AC) a change in way 0 starts, of 15 frames: 16 steps, from a hundredth of what is left of the way in the first to all of it in the last.

What the original does that a reader should know:

- **The view put for a stage is always a new one.** Its slot in the ring is used again, and the original does not clear it: `0x00351964` leaves a few numbers as the view before it had them. Ours are 0 (docs/fixes.md).
- **With +0x24 set, the distance used for holding the target is the height of the eye over it**, turned to above 0 when it is not. The eye itself is put by the row's distance.
- **`0x003517A4` with a last place** (which only `0x0034F96C` gives) starts from that place and adds eleven hundredths of what the area lets it move, 0.005 at least and 0.7 at most.

**A view of one place laid over the others** (`0x00120FBC`), moved (`0x001E8268`) and let go of (`0x001212EC`). The caller gives a place, how it is looked at (turned by how much, from how far, the field of view, the 3D's depth and strength) and keeps a number for the view. The states hold at most five views, the newest of them the one that is asked; with each laid on, the pose the camera had is kept, four at most, and with four kept no other view goes on. Letting go of one takes it out wherever it lies, and the camera goes back at once, or over the frames given, in either of the two ways above. Two things in the original's bookkeeping:

- **The 3D's numbers can be another view's.** When a view is let go of that has another over it (`0x001E8660`), its pose is dropped, but the 3D's depth and strength dropped are those kept for the *next* one. Ours does the same.
- **The place in the ring is not asked for.** `0x001E8270` and `0x001E8660` look for a view from the ring's first slot, though views are put from where the ring starts. It starts at 0, and nothing found moves it.

#### How far ahead the camera looks

`FollowView::Lead` (+0x44 of the view, 0x4C bytes), in `follow_lead.cpp`. The camera looks at a place ahead of Link: the lead is that place less his own, before the height is added. `0x0036FA58` works it out each frame. `0x0034F96C` calls it when Link's +0x00 (`CameraSubject::m00`, what he does as the camera sees it) is 0, 4, 5, 6 or 8, and `0x0036FA1C` (nothing ahead) for any other. It takes where the target was in the last frame (less the view's height +0x24 and, with +0x22 set, less what held it in the room, +0x290) and whether the first box of what must be kept in the picture (+0xB8) is empty; that counts only for 8.

**How far, at most**: upright, an ellipse on the ground, 2 along x and 2.5 along z (up and down the picture), so it looks farther ahead when he walks up or down. Flat on a wall 1.25 either way. Each is times his speed (`m08`), which past 1 reaches farther and below 1 less far.

**What it does in a frame**, by what Link does. The first that fits is taken:

| when | the lead |
|---|---|
| he aims: `m00` is 4, 5 or 6 (and +0x15 is 0) | at once 2.5 the way he aims (`0x0053F400`). For 5 it is 2, the way he looks (the Player's +0x3E8), turned to the nearest of eight. It keeps that place as a limit too |
| his sword is held ready or spins: 8, with nothing else to keep in the picture | at once 0 |
| it starts over: +0x11 is set; or the last frame's `m00` was none of 0, 4, 5, 6 and 8 and is 0 now; or it was 8 and that held the lead at 0 | from where the target was: that place less Link's, at most 0.5 up or down, less the two offsets below, cut to the reach |
| he stands: his speed is not above 0, or bit 0 of `m1C` is set, and nothing pushes him (`m10`, all 0) | it stays |
| he goes | nearer to a goal: the reach the way he goes, times his speed, plus 35 and 25 times `m10`'s x and z, and that cut to the reach times his speed (or 1, when he is slower), unless he aimed just before |

What gives the number: `0x002D12F8` asks Link's action now, each frame but while the +0x30 of the same object counts down (its slot +0x24, `0x0053F758`). Of the actions of docs/link.md, 4 is the bow's (`0x0053EEEC`), the hookshot's (`0x00559304`), the sand rod's (`0x005572E0`) and that of the `RS` ones (`0x00537C98`); 5 is the shield's (`0x005538D4`) and that of the `FireShot` ones (`0x00557208`); 8 is the sword's (`0x0054D130`) from `SwordWalk`'s 45th frame on, and in its two `Rolling` ones. None was found to give 6. These were read, not run.

**How fast**: each frame it goes a part of what is left of the way (+0x0C), 0.01 at least and 0.5 at most (`0x004D838C`). He stands: the part is 0.0408. He goes: it falls by a tenth (0.1056) of the difference each frame, to 0.0126 when he is upright and 0.0253 when he is flat. So the camera sets off quickest and then drifts: from nothing to 2.5 ahead takes it 149 frames, half of it 34; flat, 79 and 22.

- **After an aim** the lead is farther out than walking takes it (+0x12). While he stands, the part is then smaller the farther out it is, down to 0.01 at the aim's own 2.5 (2 for 5), so it sets off slowly. Going, it is not cut to the reach until it has come within it.
- **Flat on a wall** it may not swing round: when it moved aside of the line to its goal, five times that is taken back, and when it would cross the line then, it is put on it.
- +0x14 is set in a frame in which it jumps (an aim's first, or each of 6's; the sword's first; one that starts over). `0x003517A4` reads it: the room then holds the camera at once.

**The limit** (+0x40): an aim's place, which x and z of the lead with its two offsets may not pass (`0x005581D4`). When the aim is over (and in every frame that has nothing to hold), `0x0036F590` takes the limit off: where the sum was past it, the offsets are taken out of the lead, so the place looked at does not jump.

**Two offsets** are added when he is not flat. Both come from actors that show nothing (`camera_tags.h`):

- **Of a room or of all rooms**: a `TagCameraOffset` (the actor 0x99). In the lead's first two frames one is looked for. Its offset is taken and it goes away. It comes in over 45 frames, slowly at both ends (half a cosine). With its `ARG` 3 not 0 it counts only in the room it stands in (`0x0054729C`), else in all.
- **Of an area**: an `AreaCameraOffset` (0x9A), while Link is in its box. Each puts its number in the camera's +0xC0, eight at most, and the first whose box he is in counts (`0x00589050`, `0x00547D48`). It comes and goes by 0.08 a frame.

Their `ARG` 0 and 1 are the offset along x and z in hundredths. The player's files have 4 of the first and 10 of the second, all with x 0 and z from -1 to -2, so all look farther up: `CaveLight7`, `DungeonBoss1`, `DungeonEast1` (its own room only) and `FieldLight43`; `CaveLight1`, `CaveLight2`, `CaveLight25`, `DungeonDark2` (3), `DungeonEast1` (3) and `FieldDark18`.

**Which room a place is in** (`0x00581D48`, `0x0053B588`): the room whose box holds it, sides included; -1 for none. In several, the one for which half its size less (the place less its middle), squared in x and z, is least: the one whose corner at the greatest x and z is nearest.

**A change of distance** (`0x0029FA1C`, `FollowView::Zoom`, each frame after the lead): +0x18 counts down before it starts; then the distance and the field of view go to +0x04 and +0x0C in a straight line over the frames in +0x14.

**Off the picture's middle** (`0x00588F20`, and `0x00588F28` with a number for each way): Link's place through the top cameras' view and projection, from -1 to 1 each way, against a bound: bit 0 over it, 1 under it, 2 left, 3 right. `0x0034F96C` asks with 0.667.

What else changes what the camera looks at (the height of the ground, jumps, the edges of the room, doors and scenes) is in `0x0034F96C`, not here ("The view that follows Link: its frame", below): the lead's own height is only ever other than 0 after it starts over (0.5 at most), and goes to 0 as he walks.

**Tests**: `lead_parts` calls each of these by itself; `lead_step` runs `0x0036FA58` frame by frame on made-up walks and at each bound, with what is no number among them; `lead_stages` on the rooms of the player's 9 stages with the two actors, with their entries' own numbers. The actors' makers are not run: the test writes what they would.

**Stops, by name**: what the view that follows Link does when it touches or crosses something (`0x0034F760`, `0x003516F4`), and the eye for a flat Link (`0x00670D14`, and `0x0066FA50`, each over 4,500 bytes; what else its frame has not is under "The view that follows Link: its frame"): **a stage entered with Link flat on a wall stops there**. The world's scene makes the camera (`0x004EE6C8`, docs/world-frame.md).

**Who reads it**: the post-effect filter's scroll (`0x0016D47C`: whether the view's +0x10C is 0 or more) and the 3D sounds (`0x002569FC`: whether there is a camera at all) read this object. Link's states read the view's +0x188 and +0x1BC through his own host (`src/game/player/state_machine.h`), as they do all the world's objects.

**Test**: `play_camera` makes the camera and puts it, with made-up numbers for a stage, for each kind of place and of row, and at the edges of every number, and compares every byte of the four objects and of what the camera set is given; at a stop, what was done up to it. `play_camera_step` runs the frame some hundreds of times in a row, with and without shakes and changes of view, and at the edges of every number, and compares the same and what the picture and the listener are given after each. A stand-in on both sides takes the step of the view that follows Link, which `follow_step_walks` runs with the rest of the frame. It writes the fields of a change of view itself. `play_camera_look` lays views on, moves them and lets go of them, as many as there can be and in every order, frame by frame.

### The view that follows Link: which way it looks and what it keeps in sight

`src/game/common/follow_parts.cpp` has what the frame of that view (`0x0034F96C`, below) is made of beside the area's edges. **Only `0x003517A4` knows a room's edges**: it holds the target in the room's camera area ("The camera held in its area", above), and what a room smaller than the picture or a corner does is decided there. The functions here never look at a room. They work out three other things: a box of places the target is drawn to, how far from the picture's middle Link may get, and the angle the view stands at.

**The box** (`FollowView::Bounds`; the view has two, +0xB8 and +0xDC) is in the world's space. It holds the places that ask to be in sight in this frame.

1. `0x002E11AC` puts a place in it: the first one is the box, each later one makes it bigger. The most the target may be moved (+0x20) and the rank (+0x1C) are the highest given. Rank 0 is an empty box.
2. `0x002E15CC` draws the target to it. With `ease`, how much of the way counts (+0x18) first goes toward 1, or toward 0 for an empty box, by a twentieth of what is left for each point of rank, all of it from rank 20 on, and 0.005 at least. The box is then made to hold the target too, and the target goes toward its middle: that much of the way, less 0.5, and no further than the most given. Within 0.5 it stays. What the way is longer than 1.5 puts one and a half times as much on the view's distance, 5 at most, so things far apart are seen from further away. A target in the very middle of the box, or alone, is not moved. For places on both sides of it the two pulls are added up, so it settles between them.
3. With `whole` it goes at once, with no 0.5 and no distance added, and to the box's least corner. The one use of that is a box of one place, where the corner is the place.
4. With `forget` the box is empty after it. A box that was emptied keeps its old corners: with +0x18 still above 0 the target is drawn there until it has run down.

**The control pad looks about** (`0x002E1424`): held left or right it puts a place 10 from the target into a box, held up or down one 7 away, and both together one on the way between (7.07 and 4.95), with a most of 10 and rank 10000. Left and right at once count as neither. It does nothing in the places of the kinds 7 and 0x25, or while the engine singleton's +0x25 is not 0.

**Link stays in the picture** (`0x002E12C0`), which is asked after such a look. A point over his feet is looked at from the eye toward the target through the top screen's own projection (`0x00588CFC`), so this is in the picture's space: 0 in the middle, 1 at the edge. He may be 0.93 out to the side. Up and down it is 1, or 0.6 in the places of the kinds 7 and 0x25 while the view's +0x54 is 4, 5, 6 or 8 (`0x00558370`). In those two kinds, with any other +0x54, the limit up and down gets smaller while he moves out of the picture, by 0.02 for each hundredth he moves in z in the frame, down to 0.2: the view starts after him sooner when he runs.

- On the limit is inside. Inside, nothing is moved.
- Outside on one side, the target moves on that axis so that the way from it to Link is as much shorter as he is too far out: x for the side, **z for up and down**. The height never changes. That is right only about; the picture is not flat on the ground.
- At a corner both are done, each by itself.

**The angle it stands at** (`0x0034CE10`; 0 looks north). There are three ways, and in each the angle at +0x34 goes to the one at +0x38, and the view's (+0x0C) is that.

*Link stands* and there is no tower: it goes back to 0, by 0.15 of the way each frame, or by up to 90 degrees when the stage's row has its +0x25.

*Link stands and goes round a tower* (+0x264, the actor `TagTowerCamera`; `0x00541190` gives its numbers, one of two rows at `0x00712818`, while its first flag is set and its second is not). The angle wanted is the way from Link to +0x23C, which the frame puts the row's distance out from the tower's middle, plus the row's +0x30: nothing in the first row and half a turn in the second, so the two look from opposite sides. It turns by the row's most, times how fast Link goes over the row's full pace, times +0x254. With +0x250 not set he is too low (the row's +0x34) or within 1 of the middle. Too low, the row's own angle is wanted, at half the most; else the angle stays, as it does while there is no +0x23C (+0x248). A share of the turn (+0x25C, from -1 to 1) grows by the row's +0x24 each frame in the way it turns, so it starts softly; turned the other way, it first runs on the old way until the share is through 0. Within 100 degrees of the angle wanted the turn gets smaller with what is left.

| | row 0 | row 1 |
|---|---|---|
| looks down by; from how far | 30 degrees; 28 | 30 degrees; 28 |
| most turn in a frame | 1.5 degrees | 5 degrees |
| Link's full pace | 0.03 | 0.02 |
| how far from the middle he must be: at all, in full | 1, 3 | 1, 3 |
| how high he must be | -100, so always | -0.499 |
| the share grows by | 0.05 | 0.3 |
| its own angle | 0 | 230 degrees |

*Link is flat on a wall, or the view is held*: the angle is three added up: the way straight out of the wall, +0x40 and +0x3C. When the wall's way changes, +0x40 is changed by as much against it, so the picture does not jump, and then goes toward the turn wanted. The way out of the wall is halfway to the next wall's on the side Link looks to. The turn wanted is 0.4 or 0.7 of the way from there to a goal (`0x005549BC`: by +0x29C the angle he is told by, the wall's, 0, or half a turn). It goes there by 0.04 of the way each frame when he looks within 89 degrees of the goal, 0.15 from 91 degrees on, 0.065 or 0.04 between, times the +0x08 of what Link tells the camera, 1 degree at least and 2.1 at most. After 10 frames in his state 0x62 it is a side view, a quarter turn to one side or the other. With +0x137 it looks at a place (+0x158) and with +0x2A1 it is seen from one (+0x2A4). +0x3C always goes toward 0 by 0: what it was for is switched off by its own numbers. What these states are in play is not checked.

The distance, the height and the pitch are left alone by all of this; `0x0034F96C` reads the tower's from the row itself. A view held from a place (+0x29E and +0x2A1) turns with him by 0.9 degrees a frame at most, a number set at start-up (`0x00708A24`).

**Small helpers** in `src/game/common/angle_leaves.cpp`: an angle that goes to another the shorter way by so much (`0x0051D27C`) or by a part of the way between two bounds (`0x0051D2F4`), one between two others (`0x0051D0B0`), and an angle's size (`0x0058E2B8`).

**Test**: `follow_parts` calls each on made-up views, on both sides of every bound, at corners, and with numbers that are none or endless; and with the camera areas of three of the player's stages and Link going round the places where the Turtle Rock's own `TagTowerCamera` actors stand.

### The view that follows Link: its frame

`src/game/common/follow_step.cpp` has `0x0034F96C`, the frame of that view, whole: one function of 7,560 bytes there, cut into parts here (`FollowView::step`) in its own order. What it calls goes through a table (`gFollowParts`, `follow_step.h`), so the tests can answer in its place. It is given Link as the camera is told of him (`CameraSubject`) and the pose of the last frame, and moves the pose on.

1. **What is laid on the height and the pitch.** Whoever wants the camera farther off or steeper for a frame writes it on the play camera (+0x80, +0x8C). When either is new, or whether the view is steady, it goes there in 30 frames, in a straight line; in the first frame of a view at once.
2. **A flat Link: which way he is looked at from** (+0x29C, `0x00589170`; not ported). **Round a tower** the target of the last frame is put over its middle.
3. **The room's floor** (+0x104) goes to that of the room he is in, by a tenth of the way a frame, 0.01 at least; at once in the frame after the view was taken up again (+0x22).
4. **Another view's place** (+0x10) takes its share (+0x1C) of the target, for this one frame.
5. **How far down it looks.** Upright, the stage's own angle and what is laid on it, 89.9 degrees at most, reached by 2.5 degrees a frame. Round a tower the row's. Flat, 20 degrees after 30 frames in his state 0x62 and in some views from the side; else one of three numbers of the view's, 20 degrees less for a view held from a place.
6. **Which way it looks** (`0x0034CE10`, above), **how far ahead** (`0x0036FA58`, above) and a change of distance (`0x0029FA1C`).
7. **The target's height over his feet** goes to 1.5, flat to 0.8, by a fortieth of the way.
8. **How much of its way the target goes** (+0x108, from 0 to 1): see below.
9. **Where the target is to be**: his place, the lead and that height; round a tower its middle, at the row's height.
10. **How far off**: the row's distance. In a steady view it is counted from the room's floor, so the camera does not rise and sink with him; the change from one to the other takes the 30 frames of step 1. Round a tower the row's own, reached by 0.2 a frame.
11. **What else is to be in sight** draws the target (`0x002E15CC`, the first box). Upright, Link must then still be in the picture (`0x0036F874`; not ported); if not, the target is worked out once more.
12. **The room's edges and the control pad**, upright only: the target is held in the room's area, moved by the pad (the second box), Link kept in the picture, and held once more from where it was. Bit 2 of the subject's +0x1C leaves the area out.
13. **The target goes there**: a part of the way, by what he does (below), times +0x108.
14. **The eye** is put for that target (`0x0034DF14`). When the area moved the target, the eye is held in it too, and the target moves by as much. Round a tower the target is put so far from the eye that it is at the row's height.
15. **What is over**: a view of a flat Link that was held where it was (+0x164) ends when he moves by more than 0.003. When no event runs the tower is forgotten, and must be told again in each frame.

**How fast the target follows** (`0x00710CD0`). `m00` is what he does as the camera sees it; the share is how much of the way it goes in a frame at 60 frames a second. The table has the numbers of the second column: the share is 1 less the root of 1 less that, so two frames make the table's number.

| `m00` | in two frames | in one |
|---|---|---|
| 0 | 0.8 | 0.553 |
| 1, 4, 5 | 0.4 | 0.225 |
| 2 | 0 | 0: it stays |
| 3 | 1 | all of it |
| 6 | 0.12 | 0.062 |
| 7, and a flat Link in a view held where it was | 0.15 | 0.078 |
| 8 | 0.2 | 0.106 |

While something is laid on the pitch and on its way, it is 0.2 at least. Each entry has a least and a most length too, 0 and endless.

**After an event that brings him in** the camera does not swing to him: the event sets +0x108 to 0 (`0x001E8B28`; docs/world-frame.md, W7), and it gets more only as he moves. A frame in which he comes more than 0.02 adds 0.3 times that way, 0.2 at most. In the first five frames it always gets more, as if he had come 0.039 at least. After them, standing or slow, it gets a fiftieth *less* each frame, but in two cases: he stands on something of the kinds 0, 1, 2 or 5 (the first of the actor profiles), or he is past two thirds of the way to the picture's edge and goes farther out. The edges are asked left, right, then up, down, and up or down only when neither side said yes. While the player looks about, it is at least as much of the way as the pad moved the target.

**What the frame meets that is not ported**, each a stop by its address. An upright Link who walks through a room meets none.

| | what it does | when it is asked |
|---|---|---|
| `0x0034D780` | the view set for a Link who just went flat, or came off a wall | +0x21 is set: once each time, in the frame after `0x0034E344` |
| `0x00589170` | which way he is looked at from: 0 to 3 | flat, each frame while +0x22A is 1, or +0x22A is neither 1 nor 2 and +0x228 is below 10. With +0x22A at 1 once along the way he looks (6.76 far), and when that gives 0 or 1 once more the other way (13.25); else once, with the way out of the wall. Never with +0x22A at 2 |
| `0x0034EFB0` | the pitch eased | flat with none of step 5's 20 degrees (+0x228 below 30, +0x22A not 1, nor 2 with +0x22B below 5), +0x137, +0x139 and +0x164 all 0, while the angle at +0x174 is new or its change still runs |
| `0x0034E038` | the pose of a view held where it was | +0x164 is set: from the frame he goes flat until he moves along the wall |
| `0x0036F6C8` | the lead taken back before a wall, by a line through the collision (`0x004A8030`) | flat, each frame with +0x164 and +0x22A both 0, after the eye |
| `0x0036F874` | whether he is in the picture, and the lead moved if not | upright, while the first box (+0xB8) has something in it: some actor asks to be kept in sight (`0x002E11AC`) |
| `0x00670D14`, `0x0066FA50` | the eye for a flat Link (over 4,500 bytes each) | flat, in each frame with +0x164 at 0, through `0x0034DF14`: the first in the frame +0x21 was set in, the second in every other |

`0x0034E344` and `0x0012217C`, of the same part, are ported. So the rest of W13 (docs/world-frame.md) is a flat Link's view, all but `0x0036F874`.

**Two slips of the original's, kept**:

- What he does (`m00`) picks a row of the table with no look at whether there is one. There are nine, and nothing found gives more. Ours stops past them (docs/fixes.md).
- The compare that ends a held view (step 15) is one of whole numbers on a float's bits, as many here are: a way that is no number counts as far.

**Tests**: `follow_step_first` and `follow_step_second` run it with every call answered with drawn numbers, the same on both sides, at the edges of all it goes by: each call in order with what it is given and a check sum of the view and the pose at that moment, then every byte of the camera. `follow_step_drawn` draws whole views, subjects and rows. `follow_step_stops` has each read through null and each stop. `follow_step_walks` answers nothing: drawn walks with jumps, stops and looks about in a room of the player's with a box, three with a ring and one with a tower, and in a made-up room with a path, as no room of the game's has one; then the play camera's whole frame.

### The actors made, ported

`src/game/common/actor_queue.cpp` has L5: the actors' frame (`Object00706E20::frame`, `0x004C5100`), one actor made (`makeActor`, `0x004C4884`), one made and set up at once (`spawnActor`, `0x004C4AF4`), and what they keep: the lists (`0x004C4C80`,
`0x004C4674`) and the table (`0x001E5884`, `0x001E5810`). The object at `0x00706E20` (`actors.h`) has them all.

**One frame**, in order:

1. The actors gone since the last one are deleted: out of the table, their destructor (+0x0C), then their heap with all that was in it.
2. The queue's records become actors. All of them at once, those a maker adds meanwhile too; or a few a frame, when the engine singleton's +0x25 is 3 (3 a frame) or when the object at `0x0070B728` has a +0x44 of the type `0x006F650C` whose +0x7C is 2 or 3 (8 a
   frame). With 3 there, the `TYP` 9 ones are all made first, wherever they stand in the queue, and no other in that frame if there was one.
3. Each new one is set up (+0x14, then +8), once, and joins the living, which stand in the order of their kinds' numbers. **So an actor's place in the frame is its kind's number, not the order it was made in**; of one kind, the newest is last.
4. Each living one is asked whether it moves (+0x18), does its frame if so (+0x1C), and is told how it went (+0x20: 0 it did not move, 1 it moved and is gone, 2 it moved). One gone is deleted at the start of the next frame.

**A heap for each.** The actor 32 (`PlayerObject`), the `TYP` 9 ones, the small ones (`0x00547904`: `AreaGroundColor`, the three `NpcAttention`, and any other with a serial and a `TYP` of 5 or 6 but `AreaNoCalcWallNrm`) and all others each have their own parent heap. A `TYP` 9 one gets
4 KB and 4 KB more for each link (the profile's +0x28; 4 in all 640), or a unit of the parent at +0x18 when it is there. With no room the actor is not made, and nothing says so.

**A number for each**: its place in a table of 0x165 (the upper 10 bits) and a serial that goes up from 1 to 0x3FFFFF. After that they start again, and one still in use is passed over; but **when the passing over comes to 0x3FFFFF it goes on to 1 without looking** (`0x001E59C4`), so the next
actor may share a serial. **With the table full, the next actor takes the first place from whoever has it** (`0x001E58A0`): that one lives on, but can't be found by its number. Both kept.

**An actor made at once from inside another's maker** has the number of the one being made: the number is taken before the maker is called and the table moved on after it. The outer one then gets the next place with the first's number, and when it is gone the wrong place is emptied: the table keeps
a deleted actor. The original reads on in the freed heap; ours would too, with other bytes, and no guard was put in. **None of the three first makers does it**: `AreaChangeClip`'s (`0x00605758`) was traced whole and calls neither `0x004C4884` nor `0x004C4AF4`; those of
`MapVRSimple` (`0x006031E8`) and `MapVRSky` (`0x0060A858`) were traced to their models (`0x0014A9A0`, where the tests' harness has nothing to give them) and read from there on. The other kinds' makers are not checked: whoever ports one looks for a call of those two in its constructor.

**What stops.** A profile's `make` is null for each kind that is not ported, and `makeActor` stops at the call of the maker (`0x004C4A70`). In the player's 295 stage files with an empty save, and the profiles as the static initializers leave them, only three kinds are queued,
140 records: `MapVRSimple` (351), `MapVRSky` (353) and `AreaChangeClip` (360, ported). The 529 kinds that wait for their room (L8) have 457 makers and 353 classes, with 32 functions of their own at +0x14 and 6 at +8 (read from the makers' and constructors' code, not run).

**Test**: `stage_actors` (`tests/differential/test_stage_actors.py`, `tests/objects/actor_make.py`) runs the frame, the making at once and the maker on both sides with stand-in actors, whose maker and slots log each call with its order, the current heap and the number kept meanwhile, and do what a case asks: be gone, end another,
queue or make more, empty the queue. After each it compares the log, the three lists from both ends, the table, every record of the queue and the heaps. The queues are those L4 makes of each of the player's 295 files, and made-up ones. `stage_entries` makes the seven actors at once. The world's frame (`0x004EFB10`) is
not ported, so nothing in our program calls this yet.

### Who makes the actors' object

`src/game/common/actors_start.cpp`. The world's scene makes it as it prepares (`0x004EE6C8`, docs/world-frame.md, "What is ported"): `0x004C4808` in the current heap, then its heaps, `0x004C58F0`. The object is 0x3DBF0 bytes, nearly all of them the queue: 0x165 records. The table of the actors, as many again, is a block of
its own (`0x001E5A50`).

| heap | made by | what it is |
|---|---|---|
| +0x14, for Link | `0x004C58F0` | a unit heap: 1 of 0x24000 bytes |
| +0x20, small actors | `0x004C58F0` | a unit heap: 0x78 of 0x1800 |
| +0x24, the others | `0x004C58F0` | a unit heap: 0xD8 of 0x8000 |
| +0x18, `TYP` 9 | `0x004C4708` with 0, for each kind of place | a unit heap: 8 of 0x2A800, in the resource root's current heap |
| +0x1C, `TYP` 9 | `0x004C4708` with 1 | an ExpHeap of 0xB0000 instead |

**So there can be 337 actors at most outside the scenery**: Link, 120 small ones and 216 others. With the 8 of the scenery's unit heap that is fewer than the table's 0x165 places, so it can only fill where +0x1C is there instead. A unit heap (`sead::UnitHeap`, docs/native-objects.md) gives blocks of one size, so an actor's parts can use 0x8000 bytes together, whatever it is.

**The player's profiles.** `0x004C58F0` then opens `Archive/ActorProfile.szs` in a heap for the while and looks for `<name>.byaml` for each of the 640 actors (`0x00325004`). What a file says goes into the profile (`0x00324AC4`, `src/game/actor/profile_file.cpp`; ported and compared): it changes 607 of the 640 profiles, between +0x20 and +0x1C4, among them whether an entry is made at all (+0x20), whether it waits for its room (+0x21), how far off it is still seen (+0x34) and its shapes (+0x38). For `AreaChangeClip`: +0x20 1, +0x28 4, +0x30 0.5, +0x34 -1.0 (always seen),
and its shapes 0 and 1 are boxes of the entry's own scale.
The player's archive has 673 files, 630 of them for one of the 640 actors. Ten actors have none and keep what the start gives them.

| the file's | goes to | how |
|---|---|---|
| "General": "IsValid", "IsClip", "LightType", "GroundColor" | +0x20 to +0x23 | the low byte of each |
| "ExtraName" | +0x24 | its number in a list of 85 people and places (`0x00436824`); -1 for any other |
| "MassByteSize", "RotaionScale", "RotateNorthScale", "ExecutableDistance" | +0x28 to +0x34 | |
| "Collision", a list | the shapes, +0x38 | each: that it is there, "Type", "Scale" |
| "Shadow", a list | the shadows, +0x78 | each: that it is there, "Type", "IsXlu", "Scale", "Offset" |
| "Reaction", a list | the reactions, +0xE8 | each: that it is there, and below |

| a reaction's | goes to | looked up in | none of them |
|---|---|---|---|
| "A_Attack", "D_Life" | +0x00, +0x02 | a number | |
| "A_Group" | +0x04 | the fifteen lists of targets, `0x00434C3C` | 0, "Unknown" |
| "A_Damage" | +0x06 | the ten ways to be hurt, `0x0043377C` | -1 |
| "A_DmgAttr" | +0x08 | Normal, Fire, Sand, Ice, `0x00434AB8` | -1 |
| "A_Weapon" | +0x0A | the eighteen kinds of hit, `0x00433B08`; "None" is 0x1F | -1 |
| "D_Release" | +0x0C | the twenty-five things it may leave behind, `0x0011FBD4` | -1 |
| one key for each kind of hit ("Sword", "Arrow" ...) | +0x0E on, a halfword each | a number | |

- **What a file leaves out stays as it was**, and so does what has a value of another type. Two things are always written, 0 when they are left out: the "Type" of a shape or a shadow that is there, and the number for each kind of hit.
- **"Scale" and "Offset" are read by place, not by name**: the files have "X", "Y" and "Z", and a hash's entries are in the order of their names.
- **A list that is too long is not cut**: a fifth shape goes over the first shadow, a fourth number of a scale over the next shape's type. None of the player's is. Past the last reaction come the model files; there ours stops writing (docs/fixes.md).
- **Eight actors' files set +0x21 to 2**, so theirs are the entries that wait by floor (`0x00547550`): moving and floating floors, lifts, and a ball of iron.
- A shape starts as 0 wide, high and deep, as a shadow does (docs/discoveries.md): what both copy is filled in after the profiles are.

**Tests** (`tests/differential/test_actor_profile.py`): `actor_profile`, made-up files with each name and some that are none, each key with a value of each type, lists too short and too long; `actor_profile_player`, every file of the player's one after another, then all 640 profiles as `0x004C58F0` leaves them. Each compares the whole profile from +0x20 to the models.

**Its end** (`0x004C4D24`, `0x004C5C80`) comes with the heap it is in: every actor is deleted, those not set up yet first, then the table.

### What an actor is made of

`src/game/common/actors.h`, `src/game/actor/`. For whoever ports the next kind.

**Two classes under nearly every kind.**

- `Actor` (vtable `0x006ED844`, 0x320 bytes; `0x004ED00C`): its record, copied whole (+4), its heap, its number, its profile, four bytes of state (+0x2D6 set up, +0x2D7 to go) and its node in the lists. Its slots do nothing, or next to it.
- `Actor006F64F4` (vtable `0x006C7D70`, 0x40C bytes; `0x00150E40`): a place that moves (+0x3D0, from the record) and an angle, the place before it (+0x368), its sounds (+0x3F0 to +0x404), its effects (+0x324) and its model (+0x34C). Its part at +0x320 is told of the flags its record waits on.

**The slots**, by their offset in the vtable:

| slot | when | in the shared class |
|---|---|---|
| +0x0C | deleted | its sounds stopped, its effects ended |
| +0x14 | once, before its first frame | nothing |
| +0x08 | right after | `0x0014E5FC`: set up, then +0x3C and +0x40 |
| +0x18 | each frame: does it move? | `0x0014DDEC`: when it is in view (+0x34) and nothing holds the actors up; its place kept |
| +0x1C | its frame | nothing: a kind's own |
| +0x20 | the frame's end | `0x0014E138`: its sounds paused when it did not move, two counts (+0x395, +0x396) down |
| +0x24 | it is to go | `0x004ECDE8` |
| +0x34 | in view? | `0x0014F794`: no farther from the camera's middle than the profile's +0x34 (squared; below 0 any), across the screen's plane alone, and in a room that is shown (`0x00581C9C`) |
| +0x3C, +0x48 | its effects | those of its kind's name, unless +0x48 gives another or none |
| +0x40, +0x44 | its model | nothing without one |

**So nothing far from the camera moves**, but for the kinds whose profile says so.

**To port a kind**: a class of its own in `src/game/actor/`, its maker (`static Actor* make(const Placement&)`, with `k3dsSize`) given a line of its own in `kMakers` (`actor_profile.cpp`, by the kind's number), a slot for each function its vtable has in place of the shared one, and its maker in `PORTED_MAKERS` of
`tests/objects/life_run.py`, so that the tests let it run. What it asks of a part that is not here stops by that function's address: effects (`0x00544088`).

**The clips.** `ActorClip` (`0x001515F8`, vtable `0x006C7E28`) is an actor that is only a shape Link walks into: each frame it asks the collision's lists 8 and 14 whether anything touches it, and if so calls its slot +0x4C. `AreaChangeClip` (360) is one: a way on to another area. With an empty save, those made as a stage is read are in 23 dungeon stages, three caves, two houses and `AttractionDark2`. It compares two
ways, from Link to its middle and from its middle on to the entrance each of its links names, and **sends Link there only when the two are no more than a right angle apart** (`0x002611BC`; the sending, `0x00291CF0`, is not ported): once he is past its middle, the entrance behind him is no longer
where he is going. `AreaLoad` (358, `0x0060A600`) is the other that is ported: the strip along a field's edge that has the next field read (docs/world-frame.md, "Read ahead"). It takes its collider out of the lists as it is made
(`0x004A8304`): it asks what touches it, and nothing is told of it.

### Shapes, colliders and who touches whom

`src/game/collision/`. The names are ours: the binary has none for them.

- **A shape** (`shape.h`; `0x00435714` makes one by its type): a place, the one before it, and the box around it. A profile has four, each a type and a share of the entry's scale (`0x0054D978`): a point (1), a plane (5), a ball (6), a cylinder (7), a box (8) and a capsule (9). Balls, cylinders and boxes
  stand on the entry's place: they are raised by half their height, along their own up. A capsule goes from the entry's place straight up, by twice its height. The boxes of a box (`0x004364B0`), a ball (`0x00432F48`) and a cylinder (`0x00433694`, which takes it as standing upright, as deep as it is wide) are here; those of the other three in docs/collision.md, "Two plain shapes, neither a ball".
- **A collider** (`collider.h`, 0x48 bytes) is a shape put in a list for others to find.
- **The object at `0x00709D28`** (`collision_mgr.h`, 0xBFA8 bytes) has the lists. A collider goes in one of six of the cell it stands in: 26 by 26 cells of 2 by 2 about the room's middle, a place outside taking the nearest. One wider or deeper than 2 goes to its room's lists, or to every room's.
  **A quirk**: the cells are shared by all rooms, so two rooms' colliders can be in one cell.
- **What answers** when a shape is tried is another set of objects, in fifteen lists for each room and fifteen for every room (`0x004A8F40`). Each says whether the shape touches it and how far the place is to be moved out, until one ends the asking. Link has two (docs/link.md, "What can hit Link"). How one finds whether it is touched, and who is told, is in docs/collision.md, "Who is hit".
- The world's scene makes the object (`0x004A90B8`), with the loader of the collision files at +0xBF50. docs/collision.md has the files, how everything is asked, and what is left to port.

**Tests**: `actor_life` (`tests/differential/test_actor_life.py`, `tests/objects/life_run.py`) has the object made and deleted by the game's code on both sides, with actors of each class made from made-up records and every clip the player's stages make at once, set up, run and deleted; after each step it compares every byte of
the object, the actors, their shapes and colliders, every list and the heaps. `unit_heap` has the unit heap alone.

### The stories proposed

In porting order, 8 KB or less each, but for L3: one function of 9,148 bytes that only fills a table. L1 to L4 read the file; L5 to L8 make the actors, light, cameras and rooms, L8 being the loader itself; L9 and L10 are what comes before it. "Ran" is what the traces saw of it.

| story | what it is | bytes | fns | ran | entries | for players | the test that reaches it | needs |
|---|---|---|---|---|---|---|---|---|
| L1 (ported) | A stage file's rails and an entry's numbers | 3,524 | 6 | 3,480 | `0x0027A604`, `0x0027B0F0`, `0x0027ACA4`, `0x0027BA50` | the paths that platforms, guards and cameras follow; where each thing stands, how big, turned which way | a new op beside `course_read`'s (tests/objects/course_read.py): each function called on every stage file of the player's copy and on made-up ones, the lists compared byte for byte |  |
| L2 (ported, with `0x006890C8` of L8) | Rooms, entrances and scenery blocks | 4,592 | 14 | 4,592 | `0x0016ECBC`, `0x0027BAFC`, `0x0016EA5C`, `0x0065888C` | the rooms of a stage, the doors Link comes in by, and the grass, bushes, rocks and trees laid out by the block | the same op over every `System` entry, the whole stage object (0x15B74 bytes) compared | L1 |
| L3 (ported, ALBW-310) | Which actor an entry is | 9,244 | 2 | 9,244 | `0x003C5604`, `0x003C79C0` | every enemy and object in a file gets its class and name; heart pieces and Maiamai can be told by name | every number of 16 bits through `0x003C79C0` and every row through `0x003C5604`. Rows generated from the player's code.bin, as the actors' names are |  |
| L4 (ported) | Whether an entry is there now | 3,636 | 13 | 3,624 | `0x00279C14`, `0x0027AE98`, `0x004C43E0`, `0x00547578` | what is hidden, taken or not yet open stays away; the rest is lined up to be made | `0x0027AE98` on every stage with flags and state rows drawn, the kept list and the queue compared | L1, L2, L3 |
| L5 (ported, ALBW-327, with `0x003AF224`) | The queue that makes the actors | 4,084 | 8 | 3,804 | `0x004C5100`, `0x004C4884`, `0x001E5884`, `0x004C4AF4` | enemies, chests and people come into being, a few a frame during a scene | the queue filled by L4, with made-up profiles whose maker both sides answer; then with the first ported actor | L4 |
| L6 (part ported: `0x0016A91C`, `0x00270E38` and all it calls, `0x001E0B94`, `0x0026FB30`; docs/lighting-setup.md) | A room's own light | 6,712 | 18 | 6,712 | `0x00270E38`, `0x001B7070`, `0x001B7660`, `0x00272FA4` | light, fog and colors change with the room | an op on the light singleton after K4's set-up, over the player's environments | K4, K16 |
| L7 (ported, with the list's own `0x003947D0`, `0x00394B90`, `0x00394D28` and `0x00394794`; `0x004AD1F4` and its `0x004ACBA0`) | Each room's camera area | 5,316 | 13 | 3,692 | `0x003A1FB0`, `0x004AD1F4`, `0x00394834`, `0x0037E190` | the camera stops at a room's edges or follows its rail | the areas made for every room of every stage, compared; made-up rails for the two kinds | L2 |
| L8 (ported) | The loader itself and entering a room | 4,908 | 22 | 4,388 | `0x002761A0`, `0x002769DC`, `0x0027B7B4`, `0x006890C8` | a stage comes up at the right door, and a room's things appear as Link walks in | `0x002761A0` whole on stages of each kind, every entrance, `0x004C4884` answered; then each room entered and left | L4 to L7, K16 |
| L9 (ported, ALBW-321) | A kind of place made ready | 4,052 | 8 | 3,772 | `0x004AC000`, `0x004C4D6C`, `0x0029BD88`, `0x004AD9E8` | one world, cave set or dungeon: what was opened or taken in each of its stages, and its common model | `0x004AC000` for every kind with a course, the rows and lists compared | the course reader (ported) |
| L10 (ported) | A stage made ready | 2,716 | 7 | 2,552 | `0x004ABA98`, `0x004AC884`, `0x0052A0A0`, `0x004ACBA0` | the right stage, moved to its place in the world; the last visited ones remembered | `0x004ABA98` on stages of each kind after L9's, with and without an entrance; `startup_main_loop`'s door past calc 183 | L8, L9 |
| **all** | | **48,784** | **111** | **45,860** | | | | |

**Reading the file** is L1 to L4, 20,996 bytes, 9,148 of them the table's fill, which becomes rows. **Making what it names** is L5 to L8, 21,020 bytes, and then the actors themselves: every maker leads to a
constructor, its class's slots and what those call. That is the enemies' and objects' own work, not counted here.

**Left out, with their owners**: `0x0016B8DC`, `0x001DD0C0`, `0x00271AB8`, `0x00271D94`, `0x00272C20` and `0x0027355C` (K16, ported since) and `0x00273210` and `0x004ACC38` (K4) of docs/startup-world.md's cut; the
logger `0x0010BEB4`; C++'s runtime. The world task's own functions around the loader (`0x004EECD4`, `0x004EE8DC`, `0x004EF7EC`, `0x004EFB10`: 2,788 bytes) also start the messages, the menus, the sounds and the
lights: docs/world-frame.md has them, with the world's step and what takes a stage down.

### What the viewer takes from it

The map page (`map_load.cpp`: the Maiamai and heart pieces) and the drawn room (`scene_load.cpp`: names and places) read a stage with the game's iterator and L1's functions ("What the program reads", below); the loop over the entries is ours. Two
stories can take it further:

- **L3 gives each entry its actor** (ported): the map picks the Maiamai by the game's own table, and marks the heart pieces too.
- **L4 (with L2 and L3) is the game's own loop**, but it is not a drop-in for the map: it drops what the save's flags say is not there yet. Every one of the 100 Maiamai needs a save flag, so with an empty
  save the game places none of them. A viewer that uses it must answer the flags itself, give it a state row for the stage (L9 makes them), and let it load models (`0x0019B064`).

### Not checked

- The rest of what happens when Link takes an exit. The actor `AreaChangeScene` (359) reads its room from its entry with `0x0052138C` (ported: docs/map.md, "What lies in a cave or a house"), and on touch `0x005416A0` hands it to `0x004EF418`, which writes the next stage's three words. What happens from there is in docs/world-frame.md; the fades and sounds on the way are not traced.
- What the numbers of a room's and a rail's `ARG` mean beyond the uses named above, and what the rooms' layer numbers are for.
- Leaving a room, a demo's slow queue and a taken serial: read only. (Stepping over into the next stage ran since: docs/world-frame.md.)
- What sets the byte +0x7ABC of the object at `0x0070C8E0`, without which no camera is held, was not traced.
- What a ring turned the other way (six of the Tower of Hera's) has on its stack when the camera moves along its first edge: `0x003A16F0` reads a place there that it did not write (docs/fixes.md). Ours reads 0. Putting the camera for a stage does not go there (`0x0034F5B8` gives `0x003517A4` no last place); only `0x0034F96C` does. In 72 frames of a drawn walk in one of the six rooms both sides did the same (`follow_step_walks`); whether that edge was ever the one missed there was not looked at.
- What sets the byte +0x29D, +0x29C, +0x22A and +0x137 of the view that follows Link, and what each looks like in play. Which stage has a tower whose actor is of the second row.
- The play camera with a stage's real numbers, and what the numbers named only by their offset are for.
- What the constructors under the makers do, but for the ported kinds'.
- Whether any maker but the first three kinds' makes another actor at once from inside itself (see "The actors made, ported").
- What the queue holds with the profiles as the player's `Archive/ActorProfile.szs` changes them.
- Whether the state rows or the queue differ with a real save: every run had an empty one.

### The functions

"Ran" is in how many of the 8 runs. "From" is a function that calls it.

| story | address | bytes | subsystem | ran | from |
|---|---|---|---|---|---|
| L1 | 00279BDC | 56 | unknown | 8 | `0x002761A0` |
| L1 | 0027A604 | 1696 | unknown | 8 | `0x00279BDC` |
| L1 | 0027B0F0 | 1180 | unknown | 6 | `0x0027A604` |
| L1 | 0027BA50 | 172 | unknown | 8 | `0x0027A604` |
| L1 | 0027ACA4 | 376 | unknown | 8 | `0x0027BAFC` |
| L1 | 0048C22C | 44 | unknown | - | `0x0027A604` |
| L2 | 00277240 | 284 | unknown | 8 | `0x004ABA98` |
| L2 | 0016ECBC | 1152 | unknown | 8 | `0x00277240`, as the rooms' constructor |
| L2 | 0065888C | 324 | unknown | 8 | `0x0016ECBC` |
| L2 | 00234BEC | 68 | enemies | 8 | `0x00277240`, as the entrances' constructor |
| L2 | 00689C64 | 20 | unknown | 8 | `0x0016ECBC`, as a constructor |
| L2 | 00689C78 | 20 | unknown | 8 | `0x0016ECBC`, as a constructor |
| L2 | 0027BAFC | 1052 | unknown | 8 | `0x0027AE98` |
| L2 | 0027B58C | 244 | unknown | 8 | `0x0027BAFC` |
| L2 | 0027B680 | 308 | unknown | 8 | `0x0027BAFC` |
| L2 | 002767E8 | 168 | unknown | 8 | `0x0027BAFC` |
| L2 | 0016EA5C | 492 | unknown | 8 | `0x002767E8` |
| L2 | 00276950 | 140 | unknown | 8 | `0x0027BAFC` |
| L2 | 00276EAC | 40 | unknown | 6 | `0x0027BAFC` |
| L2 | 002766D0 | 280 | unknown | 8 | `0x0027AE98` |
| L3 | 003C79C0 | 96 | sdk/system | 8 | `0x0027AE98` |
| L3 | 003C5604 | 9148 | unknown | 8 | `0x0027AE98` |
| L4 | 0027AE98 | 480 | unknown | 8 | `0x002761A0` |
| L4 | 00279C14 | 1940 | unknown | 8 | `0x0027AE98` |
| L4 | 00547578 | 200 | unknown | 8 | `0x00279C14` |
| L4 | 00581AD8 | 76 | unknown | 8 | `0x00279C14` |
| L4 | 005474CC | 36 | unknown | 8 | `0x0027A3A8` |
| L4 | 00547B0C | 20 | unknown | 8 | `0x00279C14` |
| L4 | 005474F0 | 36 | unknown | 8 | `0x00279C14` |
| L4 | 00547550 | 40 | unknown | 8 | `0x00279C14` |
| L4 | 00527AC0 | 156 | enemies | 8 | `0x00279C14` |
| L4 | 00527B5C | 76 | enemies | 7 | `0x00279C14` |
| L4 | 00504BC4 | 152 | unknown | 8 | `0x00279C14` |
| L4 | 00361580 | 12 | unknown | - | `0x00279C14` |
| L4 | 004C43E0 | 412 | unknown | 8 | `0x00279C14` |
| L5 | 004C4884 | 624 | unknown | 8 | `0x004C4AF4` |
| L5 | 004C4AF4 | 396 | unknown | 8 | `0x00279C14` |
| L5 | 004C4C80 | 164 | unknown | - | `0x004C4AF4` |
| L5 | 001E5884 | 460 | enemies | 8 | `0x004C4884` |
| L5 | 001E5810 | 116 | enemies | - | `0x004C4674` |
| L5 | 00547904 | 144 | unknown | 8 | `0x004C4884` |
| L5 | 004C5100 | 2032 | unknown | 8 | `0x004EFB10` |
| L5 | 004C4674 | 148 | unknown | 8 | `0x004C5100` |
| L6 | 002724E0 | 144 | unknown | 8 | `0x002769DC` |
| L6 | 00272E30 | 372 | unknown | 8 | `0x002724E0` |
| L6 | 0016A91C | 264 | unknown | 8 | `0x00272E30` |
| L6 | 00272FA4 | 620 | unknown | 8 | `0x002724E0` |
| L6 | 0016B444 | 268 | unknown | 8 | `0x002724E0` |
| L6 | 0026FB30 | 48 | unknown | 8 | `0x0016B444` |
| L6 | 00270E38 | 1320 | unknown | 8 | `0x00272E30` |
| L6 | 0016B110 | 168 | unknown | 8 | `0x00270E38` |
| L6 | 0016C494 | 144 | unknown | 1 | `0x00270E38` |
| L6 | 0016C588 | 380 | unknown | 8 | `0x0016B110` |
| L6 | 001B7660 | 640 | unknown | 8 | `0x0016B110` |
| L6 | 0016B2E4 | 340 | engine | 8 | `0x0016C494` |
| L6 | 001B7070 | 784 | unknown | 1 | `0x0016C494` |
| L6 | 0053AD64 | 24 | unknown | 8 | `0x0016C588` |
| L6 | 001B78E0 | 160 | unknown | 8 | `0x001B7660` |
| L6 | 001E0B94 | 164 | engine | 8 | `0x0016B2E4` |
| L6 | 0039ABB8 | 568 | unknown | 1 | `0x001B7070` |
| L6 | 0039AE10 | 304 | unknown | 1 | `0x001B7070` |
| L7 | 00394834 | 860 | unknown | 8 | `0x002761A0` |
| L7 | 00394BC4 | 356 | unknown | 1 | `0x00394834` |
| L7 | 0016E9D4 | 136 | unknown | 8 | `0x002761A0` |
| L7 | 0055A10C | 180 | unknown | 8 | `0x0016E9D4`, a slot |
| L7 | 0055A1C0 | 180 | unknown | - | `0x0016E9D4`, a slot |
| L7 | 0055D970 | 180 | unknown | 1 | `0x0016E9D4`, a slot |
| L7 | 003A1FB0 | 1116 | unknown | 1 | `0x00394BC4` |
| L7 | 0037E190 | 832 | unknown | - | `0x00394BC4` |
| L7 | 0037DCFC | 396 | unknown | - | `0x0037E190` |
| L7 | 0043781C | 84 | unknown | - | `0x0037E190` |
| L7 | 0049FC64 | 68 | engine | - | `0x0037E190` |
| L7 | 004AD1F4 | 864 | unknown | 1 | `0x002761A0` |
| L7 | 002E0024 | 64 | unknown | - | `0x004AD1F4` |
| L8 | 002761A0 | 1220 | unknown | 8 | `0x004ABA98` |
| L8 | 0027B7B4 | 668 | unknown | 8 | `0x002761A0` |
| L8 | 006890C8 | 376 | engine | 8 | `0x0027BAFC` |
| L8 | 0014A998 | 28 | unknown | 8 | `0x0027B7B4` |
| L8 | 0027AE1C | 124 | unknown | 8 | `0x002761A0` |
| L8 | 002769DC | 932 | unknown | 8 | `0x002761A0` |
| L8 | 0016E87C | 28 | unknown | 8 | `0x002769DC` |
| L8 | 0016E8A8 | 80 | unknown | 8 | `0x002769DC` |
| L8 | 0016E8F8 | 56 | unknown | 8 | the room's states |
| L8 | 0016E930 | 44 | unknown | - | the room's states |
| L8 | 0016E95C | 116 | unknown | - | the room's states |
| L8 | 0016E834 | 72 | unknown | - | the room's states |
| L8 | 0016E820 | 20 | unknown | - | the room's states |
| L8 | 0016E7AC | 116 | unknown | - | the room's states |
| L8 | 0027A3A8 | 308 | unknown | 8 | `0x002761A0` |
| L8 | 00547AC4 | 36 | unknown | 8 | `0x00279C14` |
| L8 | 005821B4 | 40 | unknown | 8 | `0x0027A3A8` |
| L8 | 0052FBDC | 96 | unknown | 8 | `0x00279C14` |
| L8 | 0027B0A8 | 72 | unknown | - | `0x0016E95C` |
| L8 | 0052FD7C | 80 | unknown | - | `0x0027B0A8` |
| L8 | 004A8610 | 284 | unknown | 8 | `0x002769DC` |
| L8 | 004A872C | 112 | unknown | 8 | `0x002761A0` |
| L9 | 004AC000 | 2028 | unknown | 8 | `0x004EECD4` |
| L9 | 0027A4DC | 296 | unknown | 8 | `0x004AC000` |
| L9 | 0029BD88 | 492 | unknown | 8 | `0x004AC000` |
| L9 | 004ACDF4 | 44 | unknown | 8 | `0x0029BD88` |
| L9 | 004F042C | 52 | world | 8 | `0x0029BD88` |
| L9 | 004AD9E8 | 348 | unknown | 5 | `0x0029BD88` |
| L9 | 004C4D6C | 512 | unknown | 2 | `0x004AD9E8` |
| L9 | 001E5374 | 280 | enemies | - | `0x004C4D6C` |
| L10 | 004ABA98 | 1384 | world | 8 | `0x004EE8DC`, `0x004EF7EC` |
| L10 | 001BBF24 | 24 | unknown | 8 | `0x004ABA98` |
| L10 | 004AC884 | 796 | unknown | 8 | `0x004ABA98` |
| L10 | 004ACBA0 | 92 | unknown | - | `0x004AD1F4` |
| L10 | 0052A0A0 | 276 | enemies | 8 | `0x004ABA98` |
| L10 | 004D15E8 | 72 | enemies | 4 | `0x004ABA98` |
| L10 | 005821DC | 72 | enemies | - | `0x004D15E8` |

## The Maiamai

**They are the actor kind with `ID` 308.** Evidence (counts and checks only, from the local run over the whole dump, 2026-12-16):
- 295 stage files read with no failure, 16,618 entries (6,492 from `System`, 805 rails), 545 different kinds.
- Of all the kinds, **only 308 appears exactly 50 times in the Hyrule stages and exactly 50 in the Lorule stages**; the course tables list 50 and 50.
- The 50 in each world carry the numbers 1 to 50, **each once, with none missing and none repeated, and every KST number has its actor** (0 missing, 0 duplicates).
- The stages that hold the actors of one region group are neighbours: every group's stages are the ones the group's region would be (nine groups over 6, 3, 7, 3, 7, 5, 2, 2 and 3 stages in Hyrule; seven over 7, 3, 3, 11, 9, 2 and 3 in Lorule).
- Every one has the same third FLG number (100 of 100); `ARG[1]` takes 9 different values in Hyrule and 7 in Lorule (how it is hidden: not decoded).
- The game's own table makes `ID` 308 the actor 127, `ObjKinSta` ("How an entry becomes an actor", below). That it is the Maiamai is by the counts above; the name alone does not say so.

**Where the game remembers which are rescued:** each course keeps two small bitsets, filled by `0x001BBF3C` from the 0x40-byte entries at +0x18 of the save data at `0x00711DE8`
(docs/startup-world.md, "The save data"), one per room kind: 0x20 bytes of the kind's own entry into the course at +0x11C, and 16 bytes from +0x20 of an entry into +0x15C (the Maiamai
bitset: 128 bits, a number's bit). For the second a field kind (0 to 5, 0x16 to 0x1A) takes its world's entry: 1 for the kinds 1, 3, 5, 0x17 to 0x1A, 0 for 0, 2, 4, 0x16; any other kind
takes its own. Nothing is copied when the current save slot's byte at +0x1600 is set (a new game sets it, `0x0029386C`). How those entries get to and from the save file is not
traced: that they are the 32 x 0x40 block at slot offset 0x560 (docs/saves.md) is **a reading, not checked**. So **Progress still has no Maiamai count**: the program can list the Maiamai
but not say which are rescued without that link, and nothing was checked against a real save.

## Heart pieces

The actor `MojHeartPiece` is number 173, and the game's table gives it the `ID` 99 ("How an entry becomes an actor", below). The 292 stage files of Mapdata.byaml's list place 21 of them:
7 in the Hyrule field's stages and 6 in the Lorule field's, and 8 in caves; the map page marks all of them, those in caves at the door (docs/map.md). The other heart
pieces must come from somewhere else (`GetItem.byaml` lists `HeartPiece`): not traced. **Not done**: heart pieces in Progress.

## What the program reads

The courses are read by the game's reader above: the map page asks for them through `game_course` (`src/apps/viewer/game_side.h`). The stages
are read by `read_stage` (`src/apps/viewer/stage_places.cpp`): the game's BYAML iterator walks `Objs` and `System`, and the game's `0x0027BA50` and `0x0027ACA4` read each entry's place and numbers. It lists every entry's name and place,
and apart the `Objs` entries with their `ID`, first number and place, from which the map page picks the Maiamai and heart pieces by actor (`actorOfEntryId`, `src/game/common/entry_actor.h`), where each would lead if it is an exit, and the entrances. It refuses a file with no such list, or an entry with no kind, place or numbers. The game's reader checks a file's header and string tables only, so a file damaged past
those is read as it stands, as on the console, and opening the dump does not check every file's hash.
