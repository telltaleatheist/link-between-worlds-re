# The actors

An actor is anything the game places in the world: Link, enemies, people, pots, doors, and parts of the map. The game
knows 640 kinds (ids 0 to 0x27F). This page covers what the start-up reads about them: their names, their profiles, and
the model files it loads for them. What each kind does is the actor stories'. Which
code belongs to which kind, and what the enemies share, is in docs/enemies.md.

## The actors' names

The static initializer `0x005D0FF8` (49 KB, no calls, 2,574 stores) names every kind and the model files it loads:

- the 640 sead::SafeStrings at `0x00729028` (8 bytes each: the vtable `0x006F5988` and the text's address), one per id;
- for each id with model files, an array of SafeStrings, one per file, which the word `0x00707C80[id]` points at (the
  arrays lie in `0x00706E78` to `0x00707C80` and `0x0072A428` to `0x0072AA58`);
- and four words that are not names, at `0x00707C70` to `0x00707C7C` (-1, -1, 0, 0).

How many files an id has is the byte `0x00693CE0[id]`; its load group is the signed byte `0x00693A60[id]`. Both are in
code.bin as it is loaded, not written by any initializer. 645 model files in all: group 0 has 50 actors with 81 files,
group 1 has 462 with 564, and 128 kinds have none. The names run 1 to 27 characters, the model names 2 to 22.

The port keeps these as rows, not as a decode at load: `src/game/actor/actor_names_0x005D0FF8.inc` holds, per id, the
3DS address of its name's text, and per id and slot, the address of each model name's text. `tools/gen_actor_names.py`
writes it by running `0x005D0FF8` over the player's code.bin in Unicorn and naming each store by what it fills; it
stops on any store the rows do not explain. The texts themselves are never in the repository: `albw::loadGameTables`
reads them from the player's code.bin when the program starts (`GameTables::actorNames`, `actorModelNames`, with the
groups and counts), and fails if a row is not a text or an id's rows are not its count.

## The profiles

Each kind has one profile, a static object made by `0x0019B51C` from one of 388 static initializers (640 calls in
all; every call site is in an initializer listed in the relative-offset table `0x006FD2C0` to `0x006FE5F8`). The
profile:

| Offset | What |
|---|---|
| +0x00 | vtable `0x006CE0B4` |
| +0x04 | the actor's create function (the initializer's second argument) |
| +0x08 | the id |
| +0x0C | a SafeString |
| +0x14 | a pointer to how big the kind's model is, a float (`0x0069305C`, 1, when given null) |
| +0x18 | an object `0x00325094` makes from `0x002E0180`'s answer (which reads `0x00729028[id]`) |
| +0x1C8 | 0x20 words, the loaded model files, cleared |

The constructor then puts the profile in the table at `0x00727C28` (`[id]`) and a float in `0x00728628[id]`.
Running the 388 initializers gives exactly one profile per id, each with its id at +8 (the test checks it every run).

The port's `albw::ActorProfile` (src/game/actor/actor_profile.h) holds the id, how big the model is (`tools/gen_actor_model_sizes.py` lists where
each kind's number is in code.bin), the 0x20 model slots and what the actor's
own file sets (docs/stages.md, "The player's profiles"), one per id in a table of 0x280 made in place of the initializers. It has no create function: the
actor stories give each profile a native one, in place of the original's code address at +4.

## Loading the model files

`0x002610A0(group)` goes through the ids 0 to 0x27F and, for each in the group with a profile, calls `0x0019B064`
(profile, 0, null). It reads the tick before and after (`0x0010DA24`, `0x005808BC`) and does nothing with the span.

`0x0019B064(profile, anyDevice, heap)`, for each of the profile's files whose slot is still empty: the path
"Actor/<name>.bch" (built in a 256-byte sead::FixedSafeString, copied and appended inline), loaded through the render
manager (`0x00504D48`) from the "World" archive with alignment 0x20, in `heap` (the current heap when null). The boot
record it looks in is 2 for group 0 and 4 for group 1 (every id is in one of the two); 0xFF, no record, when
`anyDevice` is not 0. With a record the file's device is looked for first (`0x001E2444`). The result goes in the slot.

The render task's prepare loads group 0 right (`0x0014BF84`) after it mounts "ActorCommon.szs" as boot record 2 (`0x0014BF78`):
the 81 files of the 50 actors the game keeps from the start.
