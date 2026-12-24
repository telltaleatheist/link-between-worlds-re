# The enemies

How the game's enemies are built, what they share, and an order to port them in. Every table here is made by
`tools/actor_map.py --write` from the player's code.bin, his stage files and docs/port-inventory.tsv; the text between
the tables is by hand, from reading the machine code. Sizes are bytes of the original's code. How actors are made,
stepped and removed is in docs/actors.md and docs/stages.md; what they stand on, in docs/collision.md.

In short: 98 makers make the 127 kinds that are enemies or built as one. All but one maker stand on one class; its own
code and what that needs is about 90 KB, nearly all of it still to do. An ordinary enemy is 5 to 12 KB more and shares nothing with most
others, so once the base is there many can be ported at once.

<!-- actor_map: enemies -->
| Of the enemies | Functions | Bytes | Matched upstream | Ported | Left | Labeled unknown |
|---|---:|---:|---:|---:|---:|---:|
| The base (stories B1 to B16) | 308 | 74,176 | 14,608 | 34,276 | 39,900 | 49,516 |
| Shared by some enemies only | 484 | 109,888 | 34,656 | 1,312 | 108,576 | 20,368 |
| One enemy maker's own | 3,765 | 923,488 | 272,520 | 8,152 | 915,336 | 279,816 |
<!-- end -->

Not in that table: Togegoma, a boss on another class; TainonFake, which one of the walls' makers makes; and the shots and
blasts enemies fire (part 4).

## How it was measured

- **Kinds and makers.** Running the 1,230 static initializers gives each of the 640 kinds its maker: 551 makers.
- **Classes.** Each maker is run in the emulator with only its constructors real. The class tables written to the new
  object's first word, in order, are its classes from the bottom up, and the first `new` is its size. 69 constructors
  stop early (3 of them enemies'), so for those the last class may be missing; the bases come first and are there.
- **Calls.** Branches, addresses in literal pools, and the tables those name (class tables, states). A table is taken
  to reach to the next address that code names, so one can be read too long. Calls through a pointer that is only worked
  out while the game runs are not seen.
- **Whose a function is.** *One maker's own*: only that maker leads to it. *Shared*: two or more do. *The game's*: the
  program leads to it from its entry without any maker. *A base's*: it lies in the run of addresses that is that class's
  own (`RUNS` in the tool). A base's method that one kind alone uses is counted with that kind.
- **How sure.** The linker keeps a class's functions side by side, which nothing above uses, so it is a check: 7,555 of
  the 9,933 functions given to one maker (85% of the bytes) have one of the same maker right beside them. The rest are
  likely but rest on the calls alone. What nothing leads to is counted as unknown.

<!-- actor_map: whole -->
| Whose | Functions | Bytes | Matched upstream | Ported | Of it labeled enemies | Labeled unknown |
|---|---:|---:|---:|---:|---:|---:|
| The enemies' base class | 145 | 34,512 | 6,400 | 21,980 | 14,236 | 20,276 |
| The enemies' reactions to being hit | 134 | 34,300 | 4,840 | 10,524 | 9,664 | 24,636 |
| The class of every actor | 13 | 1,100 | 564 | 740 | 164 | 936 |
| The class of everything placed in a room | 79 | 14,400 | 7,656 | 10,540 | 1,324 | 12,668 |
| One maker's own | 9,933 | 2,321,384 | 833,744 | 77,348 | 872,308 | 1,015,192 |
| Shared by two makers or more | 2,602 | 552,476 | 217,464 | 30,960 | 183,036 | 245,580 |
| The game's: used without any actor too | 10,432 | 2,373,314 | 597,164 | 1,185,842 | 45,892 | 1,352,818 |
| Static initializers of the kinds' files | 388 | 228,376 | 133,232 | 0 | 15,128 | 175,000 |
| The other static initializers | 842 | 213,384 | 107,896 | 57,976 | 0 | 163,688 |
| Reached by nothing found: unknown | 1,509 | 67,926 | 44,916 | 17,248 | 3,636 | 54,804 |
| **All** | 26,077 | 5,841,172 | 1,953,876 | 1,413,158 | 1,145,388 | 3,065,598 |
<!-- end -->

The label "enemies" of docs/inventory.md is not the same set: part of it belongs to other actors, and much of the enemies'
code is labeled unknown.

`--kind NAME`, `--story B5` and `--function ADDRESS` list what a table only counts.

## 1. The base

| Class | Its table | Constructor | Object | Makers on it | Its own functions |
|---|---|---|---:|---:|---|
| Every actor | `0x006ED844` | `0x004ED00C` | 0x320 | 551 | `0x004ECDE8` to `0x004ED214` |
| Everything placed in a room | `0x006C7D70` | `0x00150E40` | 0x40C | 535 | `0x0014D9D8` to `0x00151788` |
| Enemy | `0x006EDB00` | `0x004FD464` | 0x8BC | 97 | `0x004F48F0` to `0x004FDDCC` |
| Poes | `0x006CE9D0` | | 0x9C4 | 5 | in the family |
| Jellyfish (the Bari) | `0x006D24AC` | | 0x940 | 5 | in the family |

**Ported today:** actors made, set up, stepped, held and removed; their models loaded; the lists of collision; shadows; the state machine
kinds use; and an enemy made, set up, shown, put in its place each frame and destroyed (`src/game/enemies/enemy.h`, `enemy.cpp`, `enemy_draw.cpp`), with what that asks of the placed
actor (`src/game/actor/placed_actor.cpp`): its models, its targets, and the ground looked at under it; and an enemy moved, put on the ground and kept out of walls and others
(`enemy_move.cpp`, `src/game/actor/placed_move.cpp`), with what it notes of the ground, what may hit it and what it notes of a hit (`enemy_hit.cpp`); and which reaction a hit gives it, and which way it goes (`enemy_react.cpp`). **A stop today:** the rest of the
class and its reactions. Each of those functions is declared and
stops at its address in the file of the story that ports it, so a story touches no other's file.
What belongs to another object (`0x004F790C`, `0x004F8738`, `0x004F9434`, `0x004FC158` and the like) is not declared: its story adds it.
`0x002AB1CC` is `step_index` (`float_leaves.h`).

### How one is made

A kind's constructor calls the class's (`0x004FD464`) with the entry and 0x48 bytes of its own (`EnemySpec`): what it doesn't have (bit 0 no
model, 1 no shapes, 2 no shadow), its model's flags, which of the profile's files the model is in, which model in it (by its place, or by name
when that is below 0), which of the profile's four shapes each of its own is, and what is done with the model. Of the 97 makers all give
the file 0, the model's flags 1, and shown, colored, and colored always; 20 name the model.

1. The placed actor, then the class's fields.
2. Its first target (0x64 bytes), what its sight touched (0xC), what hit it (0x48) and its reactions (0x2C4), in that order, from the current heap. With no
   room for one that one is null.
3. The model, unless the spec says none. It leans as the kind's profile says, and is put in the list of what is shown and colored.
4. The shapes (`0x004F9A2C`): what others touch, with its target, put in the list the profile's first reaction names; what it finds Link
   with; the ball that goes against walls, as wide as the shape for it and resting on the ground; and for some a second of the first two.
5. The shadow, by the first of the profile's four rows.
6. Its life, as its profile's reaction (+0x3A4) says; and whether it is in a room of the kind 0x14 or 0xB.

Its set-up (`0x004F500C`): what it hurts is multiplied by what the kind says (+0x50, 1 for the class); in rooms of the kinds 0x18 to 0x1A it falls or
not by its mode; its most life is what the kind has made of it; its model is as high as the camera's pitch asks and posed; all that it has is
shown; and the ground under it is asked for.

The constructor leaves 58 bytes of its own as the heap's memory was. Those between fields are never read by the class; +0x78C to +0x797 are
written by `0x004F9F40` before they are read. Ours are 0.

The class's slots:

| Slot | What | The class's |
|---|---|---|
| +0x14 | set up | `0x004F500C` |
| +0x18 | may it move this frame | `0x0014DDEC`, the placed actor's |
| +0x1C | its frame | the kind's own |
| +0x20 | after its frame | `0x004F68AC` |
| +0x34 | is it in view | `0x004FA0B8` |
| +0x4C | it came down on the ground | `0x004FB158`, the sound of it |
| +0x50 | how much more it hurts than its reaction says | `0x0058A45C`: 1 |
| +0x54 | how much more a hit takes of its life | `0x004F81E4`: 1 |
| +0x58 | which way a blow sends it | `0x0058A7E8`: the blow's own way |
| +0x5C | which reaction it has in place of another | `0x004FC204`: the same |
| +0x60, +0x64, +0x6C, +0x70, +0x74 | a reaction starts, or changes; the others not seen | nothing |
| +0x68 | a share a reaction's speed is multiplied by | `0x0058AB68`: 1 |
| +0x78 | it dies | `0x004FD434` |

Its reactions (`reactions.h`, made by `0x002B2590`) are one of the game's state machines, with 33 states that every kind has: the state's number
and frames, its functions and its name (`ALBW_REACTIONS`), then 0x2A0 bytes of the states' own. A state's end is
told the number of the next one, and some look at it. As it is made it goes into the state None, which tells the enemy (slot +0x60) while its
kind's constructor has not run yet: the class's own slot, which does nothing, is the one called. Its two blows are the last one given (+0xA8) and that one as it was when the state began (+0xEC), which the states read.

Its fields are in `enemy.h`, each with its offset and what is known of it. The main ones:

| Offset | What |
|---|---|
| +0x40C, +0x410, +0x418 | its model, what moves its joints, what changes its materials |
| +0x420, +0x428 | the targets others touch, which it hurts them with; their shapes at +0x424, +0x42C |
| +0x430, +0x434 | the shapes it looks for what hits it with |
| +0x438, +0x43C | what its sight touched; what hit it |
| +0x3DC, +0x4FC | how fast it moves; how fast it turns |
| +0x4DC | how it dies |
| +0x508, +0x50A, +0x50C | life now, at most, as the frame began |
| +0x510 | its reactions |
| +0x514 to +0x563 | who is told: of what touches it, of Link found, of a weapon, of another, of the ground |
| +0x59C, +0x5A0, +0x5A4 | flags |
| +0x5A8 | all its models, shadows and targets, to show, color and shake together |
| +0x658 to +0x747 | counters: now, limit, step |
| +0x780 | what it may leave |
| +0x7B4 to +0x7FB | the last hit |
| +0x8BC | where the kind's own part begins, usually with its state machine |

A kind's frame calls the base in this order (read in Keese, `0x00128788`; not checked in every kind):

1. `0x004F70A8`: life, what touched it, whether it may act.
2. `0x004F8998`: if it was hit, which reaction starts.
3. its own state's frame.
4. its sounds.
5. `0x004F48F0`: moved by its speed.
6. `0x004F5588`: the floor and the walls.
7. `0x004F5BD8`: its model.

### How one moves

Two calls in a kind's frame, `0x004F48F0` and `0x004F5588`. Where it was (+0x368) is written before them, not by them.

**Moved by its speed** (`0x004F48F0`): its speed (+0x3DC) and what its ground or the like adds (+0x7A8) are put to its place. While a state of its
reactions runs (their +0x04 isn't 0), the reactions' own speed (their +0x3C) is taken in place of its own, and it doesn't turn.

**The ground and the walls** (`0x004F5588`), in this order:

1. What it knows of the ground is forgotten, all but the frame before's flags, kept at +0x5A4.
2. The ball of its walls (+0x4B8, +0x4C8), which rests on the ground, grows or shrinks to what is wanted (`0x004F7D3C`): 0.08 of the
   wanted size each frame. One that is made small (+0x656) starts again from 0.2.
3. With bit 5 of +0x59C it is pushed out of others it stands in, by one or both of the shapes it looks with, level only, times +0x4CC.
4. With bit 4 it goes against ground and walls. The way from where it was to where it is is gone by a ball (docs/collision.md), up to three times:
   - When it is higher than it was: a ball at least 0.55 wide, for what is over it.
   - One for each of its two points that is set (+0x748, +0x768), which moves it level only.
   - The ball of its walls. It alone may lift it. One that was going down isn't left higher than it was, when what it met says so (bit 18 of +0x5A0).
5. How many frames it has stood on the Sand Rod's sand (+0x76C, no more than 0x80), and how far it is sunk in (+0x57C): to 0.25 down, a tenth of the rest a frame.
6. Below -75 it is taken away (`0x004F499C`).

Who is told of each face is `0x004F4A68` (the next section); who is told of others is `0x004F7BB8`, a stop.

**What a kind does otherwise.** Nothing here: none of the nine functions is in a class table or anywhere else in the program as an address, so no kind has
its own in place of one. A kind can only not call one, or have someone else told (+0x3EC, +0x448). The only calls through a table in them are the splash in
water and in lava, of the actor's effects (their +0x38 and +0x3C).

`0x0014EEC8` and `0x0014F5A8` are the same code twice, and so are `0x0014FFEC` and `0x001503F4`: the first two forget the ground before, the others add to
what is known. Which one of a pair is called makes no difference; as an enemy rises, the two calls differ in the faces they ask for.

The tests: `enemy_move_alone`, `enemy_move_ground`, `enemy_move_balls`, `enemy_move_stops` and `enemy_move_files_0` to `_3`, the last with its own listener
on the player's rooms.

### What the ground says

`0x004F4A68` (`src/game/enemies/enemy_hit.cpp`) is told of each face a ball of its meets: a type (the low five bits), a surface (the six over them) and the way
out of it. It answers whether the face counts, and notes what the face is in +0x5A0. In this order:

| When | What |
|---|---|
| it is moved out of what is over it (bit 24), and the face doesn't look down more than 0.95 | doesn't count; one that does sets bit 23 |
| type 4, surface 0x13, it is of the mode 2 and in a room of the kinds +0x8B6 says | doesn't count: it flies over |
| type 6 with the surface 0xF or 0x18 (an edge) | always counts |
| level (0.99) as the ball of its walls goes, 0.15 or more over where it was; it stood on ground the frame before, the ball of its walls has a radius over 0.5, and it is not of the mode 2, and +0x848 is 0 | doesn't count: **a wide one doesn't step up** |
| the sand of the Sand Rod (the kind 0x19) as one of its two points is moved, but in the mode 5 | doesn't count |
| on a belt (`MojBeltConveyor`) | the belt's speed (`0x005445F8`) is kept at +0x7A8, and it is moved by that too |
| ground to stand on: a piece of that sand | bit 8, and where the piece stands at +0x770 |
| ground to stand on: a floor that breaks (`MojFloorBreak...`) | bit 10 |
| surface 6 of the type 7 (swamp), up more than 0.995 | counts, bit 2; else it doesn't |
| surface 0xB (lava) | counts; up more than 0.995 bit 5 |
| surface 0xC (water), up more than 0.995 | counts, bit 14 for a pool (type 7) and 15 for shallow water; else it doesn't |
| +0x657 is set, and type 6 or surface 0x12 (where Link leaps off) | doesn't count, and +0x89E is 1 |
| type 6, up more than 0.8; any other of the type 7; a type +0x58C doesn't name | doesn't count |
| any other | counts; bit 18 for a slope (up from 0.001 to 0.6), bit 22 for ground to stand on |

Not while one of its two points is moved, which sets bits 8 and 10 for that: who it stands on is not asked then. The first wall it meets in a frame (types 3 to 6) leaves which way it
looks at +0x590.

What counts as ground (`LineAnswer::isGround`, `0x005895C4`): the types 0 to 2 always, 5 and 6 never, 7 only with the surfaces 6, 0xB, 0xC and 0x10, and any other that is level.

What every placed actor notes of a face (`Actor006F64F4::noteGround`, `0x0014D9D8`): the types met (+0x398, +0x39C, with ground as type 1 and a wall as type 3), the
surface of the ground, its color, and the surface of a wall (+0x392, +0x394, +0x393), a hole (+0x38C: types 0xA and 0xB, surface 0x10), water (+0x38D), lava (+0x38E) and an edge
(+0x390). An actor that isn't an enemy goes by that alone (`0x001507A8`): the types 0 to 4 and 6 count for it.

Numbers that don't compare are above all others here, but for how level a pool is, where one is turned to the other sign first and then is below.

The tests: `enemy_ground_faces`, `enemy_ground_flags` and `enemy_ground_noted` on made-up faces, and `enemy_ground_river`, `_lava` and `_swamp` in three of the player's rooms.

### What may hit it

Two listeners, both in `src/game/enemies/enemy_hit.cpp`. `mayBeHit` (`0x004F8254`) is asked first of each thing that touches one of its shapes, and `noteHit`
(`0x004F7E8C`) is told of the one that counts.

**Asked, it says no** in this order:

| When | To what |
|---|---|
| +0x670 runs | all but the kind 0x1F |
| +0x718, +0x6F4, +0x700 runs | the net, the hammer, the hook of the Hookshot |
| +0x67C, +0x688, +0x694, +0x6A0 runs | the sword's blows 2 and 4, 0, 1, and 3 (the top four bits of which part of the weapon it was) |
| +0x724 runs, or bit 23 of +0x59C | the Sand Rod's magic (the element 2) |
| the first of these that fits, when its count runs: +0x6B8, +0x6C4, +0x6D0, +0x6AC, +0x6E8, +0x70C | fire (the pillar, or the element 1), ice (the pillar, or the element 3), a whirlwind, the sword's beam, a shock wave, the boomerang |
| +0x852 | another of its own kind |
| +0x8A0, +0x8A4 is its number | that shock wave, that whirlwind, again |
| its reaction (+0x4B0) takes that weapon as 0 | that weapon |

Only one count is asked of the last six, so a sword that burns is asked by +0x6B8 and not by the beam's. A boomerang that comes past its own kind and its count
starts +0x70C at 0 of 10, before the reaction is asked.

**The record** (`HitRecord::take`, `0x0034C8F0`) keeps a bit for each kind of hit of the frame, and of two the one with the lower number, the later of two alike. A weapon the
reaction takes as 1 is noted with no damage. A weapon past the table's 18, or with no reaction, is always taken.

**Told**, it takes the record for its own and keeps whose the hit was at +0x7A4. Then, by who hit:

- an icicle breaks (`0x0051228C`);
- a ball of fire, with bit 25 of +0x59C, stops there (`0x0018B718`): over water it only goes out, nearer than 2 to where it was thrown it is only marked (+0x539), and else it leaves a pillar of fire
  (kind 0x2E, `0x0018BC14`), unless its +0x53A says none;
- a hook catches (`0x0018E508`): waiting, in its first two frames of flight, or on its way back, which it then does at 0.4 a frame or 0.7. Its number is kept at +0x79C and +0x7A0.

A shape more that an enemy may be hit at (`HitPart`, made by `0x004FA95C`, not ported) has a record and a reaction of its own and does the same for an icicle and a hook
(`0x004F7784`); with no reaction nothing is noted and any touch counts.

The tests: `enemy_hits_may`, `enemy_hits_noted` and `enemy_hits_fire`.

### Where it is drawn

`src/game/enemies/enemy_draw.cpp`. A kind's frame puts the model in its place last of all (`0x004F5BD8`), and what the game calls after the frame
(`0x004F68AC`) can do it again.

`0x004F5BD8`, in this order. A kind may have a function of its own for a part, called in place of the class's:

| What | When | The kind's own |
|---|---|---|
| its other models lit as its first is | it has a model | |
| its models' second color, or not | it is shown, or the caller says always; not while a reaction tints it | |
| its models go to another color and back | the same | |
| its model's place, turn and size | bit 10 of +0x59C | +0x808: the place, only while no reaction runs |
| its animations a step on | bits 8 (its joints) and 9 (its materials) of +0x59C, unless a reaction holds them | |
| | | +0x820: something more, before the joints |
| the joints | it is shown | |
| the shapes others touch | each has a target that is on | +0x814, +0x818 |
| the shapes it finds a hit with | it has them | +0x80C, +0x810 |
| its shadow | it is shown | |

Bit 6 of +0x59C leaves all four shapes where they were.

**Its size** is the product of five: what its entry says (+0x14), what the kind makes of it (+0x4E4), its height by the camera (+0x4F4), its
reaction's stretch (+0x48 of the reactions), and a number of its kind's own, which the profile's +0x14 points at. 137 of the 640 kinds have one
of their own, 49 of them other than 1 (0.55 to 1.8); 0 counts as 1. The numbers are read from the player's code.bin (`GameTables::actorModelSizes`).

**Its height by the camera.** The game's camera looks down, so an enemy is stretched upward the more the camera leans: 1 + (+0x4F0 - 1) times the
pitch at +0x20 of `0x0070ADB0`'s object. It is worked out after each frame; when that changed it, the model is put in its place again.

**Stretched by a reaction** (+0x64 of the reactions with a size at +0x58 other than 1 in any of the three), it is stretched along the room's axes and
tipped by a fifth of the angle at +0x54. **Shaken** (the counter at +0x268), it is turned a little about the way at +0x278.

**The colors.** While nothing can hit it (bit 26 of +0x5A0) its second color shows one frame in six; with bit 27 always. A flash (+0x859: 1 or 2)
goes to the color at +0x878 and back over the frames of +0x87C or +0x87F: the first number up, the second down, the third until the next may
begin. A dead enemy starts none.

**After its frame** (`0x004F68AC`, by how the frame went). What its sight saw is forgotten. When it moved (2), Link is offered it to look at, if he is
nearer than the distance at +0x84C. When it was held (0), and an event runs, it is put on the ground (+0x800, or the class's `0x004F5588`) and in its place again
(+0x804), its animations held. Then the models that go with it (`ExtraModel`, the list at +0x884) are put in theirs (`0x0026171C`): each held by a joint of the
enemy's model, or somewhere of its own.

**Where Link looks** (`0x001DDDF0`): at the nearest thing offered him, not further than 95 degrees to a side. +0x850 says when: 1 only when he has stood still
for 16 frames, 2 when he stands or walks, 3 whatever he does but in his states 2 and 7. Standing still and low on hearts he looks at nothing offered by 1 or 2.

### Which reaction a hit gives

`src/game/enemies/enemy_react.cpp`. A hit names its weapon, an element (fire, sand, ice or none) and a damage, which can be 0. `0x004FB4FC` makes one
of the 33 reactions (below, "What they share") of that and of how the enemy is at the time:

| Hit by | What it does to the enemy |
|---|---|
| The sword | Knocks it back, or only a little when it does no damage. The hit has the number of the swing (the bits 28 up of its +0x38): 1 is one size less, 2 and 4 are one size more |
| A sword whose number isn't 0 (the bits 26 and 27 there), in the swing 0 | The special death, if it did damage, the enemy was at full life (+0x50C at least +0x50A), is now at 4 below none or less, and its kind has one (bit 27 of +0x59C, which the class sets) |
| The hammer | A big knock back. One that kills flattens the enemy, or breaks it if its kind breaks (+0x894), but not in the mode 5 or with +0x848 set. Without damage a plain knock back |
| A bomb | A big knock back |
| A Bomber | The reaction named DrinkPurple |
| The lamp | A small knock back |
| The net | A small knock back, a plain one from 8 damage up |
| The hookshot, the boomerang | Holds it in place. A small knock back instead: with no life left; where it was touched is of the surface 5, 7 or 9; or it was hurt and its kind can't be held (bit 29 of +0x59C). Without damage on one that is held already it comes back with a sound |
| The tornado, the hammer's shock | Stops it. The shock does nothing in the modes 2 and 3 (+0x7FC) |
| A pillar of fire, magic of fire | Throws it up in the modes 0 and 4 (+0x7FC) if it kills it, in the mode 5 always; else a plain knock back |
| A pillar of ice, a thing of ice | Knocks it back frozen; it stays where it is if its kind is so (+0x895 is 2) or its mode is 5. Without damage a small knock back |
| Magic of sand | Makes it faint, if a ball as wide as what it wants for walls can be seen (`0x0051E6D0`); else nothing at all |
| The weapon 18 | The reaction named DalianFaint |
| The sword's beam, an arrow, a thing thrown, and any other number | Knocks it back, or only a little without damage |
| Link's shield, his body | Nothing |

Then, in this order:

1. **It is frozen** (bit 21 of +0x5A0). A hit without damage does nothing if it was the tornado, the shock, sand or the weapon 18, and the hookshot and
   the boomerang come back with a sound. When it has no life left it breaks as ice, whatever hit it, but for one more blow of ice.
2. **Its kind can't be stunned** (bit 18 of +0x59C): held, stopped by the shock or the tornado, or fainting becomes a small knock back.
3. **Its kind can't be lifted** (bit 17): thrown up, or stopped by the shock or the tornado, becomes a small knock back.

What the kinds' own code gives the class, by reading it (it can change as the enemy lives, and a kind may answer a hit itself before it comes here):

| Kinds | |
|---|---|
| Fall Master, WirtBody, HagureBoss, MediumGanon, BigIceGimos, Tainon | can't be stunned or lifted |
| Bari, Biri, Gigabari and the two Kata ones, Kyameron, Bee | can't be held when hurt |
| Amos and the three of its maker, Bubble, IceBubble, Stalfos, Stal | break under the hammer (+0x894 is 1 or 2) |
| BigIceGimos | is neither flattened nor broken by it (+0x894 is 4) |
| ShadowLink | has the mode 5 |

No kind was found that sets +0x895 to 2.

**Which way** (`0x004FA174`), always level and one long: away from where it was hit, but for these.

| Reaction | Way |
|---|---|
| Stopped by the shock, thrown up, sinking, frozen in place, falling | none |
| Held by the hookshot or the boomerang, fainting, DrinkPurple | away from Link |
| The small to the big knock back and the special death | the way Link looks and twice the way from Link to it. The sword's swing 3: the same with where it was hit for Link. The hookshot and the boomerang: away from Link. A bomb: away from where it was hit. Of the lists 3 and 12, what enemies and Link send out: away from where it was hit and two and a half times the way the thing flew; without such a way as the others, but of the list 3 away from where it was hit |
| Knocked back frozen | the way Link looks and one and a quarter times the way from Link to it |

**How long it isn't hit by the same again** (`0x004FBA3C`), in frames, by the element first: fire 22, ice 50, sand 45. Without one by the weapon: the sword 60, and three more
counts of 32 and of two numbers of the kind's own (+0x786 and +0x788, 22 when below 0); its beam 30; the hammer, the net and the shock 50; the hookshot 24;
the tornado 70; the lamp 22; the boomerang, an arrow, a bomb and the rest nothing here.

**A hit taken without a reaction started** (`0x004FC244`): the reaction and the way are worked out all the same, the effects of the one running are stopped, and the blow is
handed to the reactions (`0x002AFA70`) with the sound of being hurt, SE_EN_DAMAGE or SE_EN_DAMAGE_FIRE, if it hurt. `0x004FBF58` does so with its own hit for 12 frames, and it hurts no one from then on.

## 2. What they share

<!-- actor_map: shared -->
| Story | What | Functions | Bytes | Matched upstream | Ported | Makers whose own code calls it |
|---|---|---:|---:|---:|---:|---:|
| B1 | An enemy is made and set up | 12 | 5,356 | 488 | 5,356 | 97 |
| B2 | Its sounds, asked for by name | 3 | 1,772 | 760 | 1,772 | 66 |
| B3 | It moves, stands on ground and against walls | 3 | 1,964 | 172 | 1,964 | 95 |
| B4 | It is drawn, and its frame ends | 3 | 4,308 | 392 | 4,308 | 97 |
| B5 | What may hit it, and what is noted of a hit | 4 | 3,580 | 0 | 3,580 | 54 |
| B6 | It sees Link | 7 | 1,548 | 1,204 | 0 | 21 |
| B7 | Its frame begins: hit, held or dead | 14 | 5,924 | 440 | 140 | 94 |
| B8 | Which reaction a hit gives, and which way | 6 | 4,204 | 0 | 4,204 | 22 |
| B9 | It dies and leaves something | 7 | 1,340 | 156 | 1,340 | 4 |
| B10 | The object of the reactions is made | 5 | 4,768 | 444 | 4,428 | 92 |
| B11 | Knocked back | 33 | 5,992 | 1,780 | 0 | 78 |
| B12 | Frozen, stunned, flattened and broken | 36 | 7,728 | 1,604 | 0 | 37 |
| B13 | Falling and sinking | 7 | 4,128 | 112 | 0 | 0 |
| B14 | Thrown up and coming back | 11 | 7,328 | 180 | 0 | 0 |
| B15 | What the kinds ask of the base | 102 | 8,036 | 5,076 | 984 | 97 |
| B16 | What the reactions share | 55 | 6,200 | 1,800 | 6,200 | 78 |
|  | **Together** | 308 | 74,176 | 14,608 | 34,276 | 97 |
<!-- end -->

The bytes hold what each part needs from outside the class and isn't ported; a function is counted in the first story that
needs it. "Makers whose own code calls it" leaves out those that only come to it through the base: a 0 means the base alone does.

- **States.** A machine of named states, each with a function that starts it, one for its frames and one that ends it
  (`0x0010BEC4` names one). It is ported (src/game/common/state_mgr.h).
- **Seeing Link.** A shape in front of it touches him (`0x004F7A60`), then a line asks for a wall between. Only 21 makers call
  it; most kinds ask where he is (`0x00520FC0`) instead, or as well.
- **Walking.** `0x004A9F98`, ported, is called from 21 functions. The enemies' base comes to it through four of the placed
  actor's (`0x0014EEC8`, `0x0014F5A8`, `0x0014FFEC`, `0x001503F4`), and few kinds call it themselves.
- **Dying.** `0x004F9728` chooses the effect and the sound; what is left is drawn from a table of 26 (`0x0055C01C`). The things
  left are actors of their own (part 4), so B9 ends at their makers.

What a hit does to an enemy is a second machine, the same for all, with 33 states. The falls are one set of three with
other settings.

<!-- actor_map: reactions -->
| State | Bytes of its own three | Starts, runs, ends |
|---|---:|---|
| None | 140 | `002ABD44`, `002AB3DC`, `002AB92C` |
| SandPillarLiftUp | 1,020 | `002AF688`, `002AEB10`, `002AF644` |
| Comeback | 960 | `002ACF44`, `002AB61C`, `002ACE74` |
| AttackBack | 72 | `002ADF60`, `002AC3FC`, `002ADF54` |
| Boyoyon | 72 | `002ACBAC`, `002AB2B4`, `002B05E4` |
| HammerShockFreeze | 1,144 | `002AF894`, `002AEEB4`, `002AF84C` |
| TornadoFreeze | 2,276 | `002AF168`, `002AD8FC`, `002AEDC0` |
| BoomerangHookshotFreeze | 172 | `002B1710`, `002B0514`, `002B1704` |
| SandRodFaint | 220 | `002AEA9C`, `002AD088`, `002AE9EC` |
| ShadowLinkFaint | 104 | `002AF624`, `002AE550`, `002AF618` |
| DalianFaint | 216 | `002AE1BC`, `002AC924`, `002AE0B0` |
| Launch | 1,960 | `002AC514`, `002AAD94`, `002AC420` |
| LaunchLava | 1,960 | `002AC514`, `002AAD94`, `002AC420` |
| SinkingSand | 516 | `002AE460`, `002ACBC4`, `002AE14C` |
| ZeroKnockBack | 232 | `002AF4DC`, `002ADDA0`, `002AEE8C` |
| SmallKnockBack | 248 | `002AF59C`, `002ADF78`, `002AF570` |
| KnockBack | 240 | `002AD8A0`, `002AC268`, `002AD730` |
| BigKnockBack | 240 | `002AE9F8`, `002ACE08`, `002AE9B8` |
| IceKnockBack | 120 | `002AEA54`, `002ACF20`, `002AE9E0` |
| IceFreeze | 1,092 | `002AD758`, `002ABFDC`, `002AD6C0` |
| HammerFlatDie | 172 | `002AF108`, `002B074C`, `002AED7C` |
| Fall | 2,480 | `002AB978`, `002B20B0`, `002AB828` |
| FallNoStruggle | 2,480 | `002AB978`, `002B20B0`, `002AB828` |
| FallToWater | 2,480 | `002AB978`, `002B20B0`, `002AB828` |
| FallToWaterNoStruggle | 2,480 | `002AB978`, `002B20B0`, `002AB828` |
| FallToLava | 2,480 | `002AB978`, `002B20B0`, `002AB828` |
| FallToLavaNoStruggle | 2,480 | `002AB978`, `002B20B0`, `002AB828` |
| FallToSinkingSand | 2,480 | `002AB978`, `002B20B0`, `002AB828` |
| FallToSinkingSandNoStruggle | 2,480 | `002AB978`, `002B20B0`, `002AB828` |
| DrinkPurple | 248 | `002AE214`, `002AC998`, `002AE0BC` |
| SpecialDieKnockBack | 116 | `002B0584`, `002AF63C`, `002B1638` |
| IceBreak | 232 | `004FB274`, `002AB948`, `002ACEE4` |
| HammerBreak | 1,016 | `002AE274`, `002ACA04`, `002AE0E8` |
<!-- end -->

### What the states share

`src/game/enemies/reactions_shared.cpp`.

- **A start** (`0x002ABDE8`). None ends what runs. A state from the falls on takes no
  other, and AttackBack is not taken over a state past it, unless the call asks for it now (its last argument). The hit is then made into the blow
  (`0x004F5390`), at Link's height for seven of the weapons (5, 8, 9, 12, 13, 14 and 31) and the enemy's own for the rest
  (`0x0058A77C`).
- **What the states' starts share** (`0x002AE780`): the blow taken over, the counters and the bits of the last state
  cleared, the life and Link's place noted.
- **A frame with no state** is the stun's (`0x002AB3E0`): while it lasts, the enemy turns once a second and leans, rising
  over the first 15% and dying away over the last 30%; a flag makes it fall meanwhile. When it is over it ends, and
  until then `SE_EN_FAINT` is asked for.
- **A fall** is looked for (`0x002B1470`) every fourth frame, and at once while frozen, by three of the enemy's bytes, a
  flag, or in its mode 5; never with another flag.
- **A blow that shows** flashes a light where it met (`0x002ACC88`), by its weapon; a sword that did not cut flashes
  otherwise (`0x0014FF58`).

What they ask of the other states' code and of the kinds goes through `gReactionParts` (`reactions.h`), which stops at
what is not ported.

Beyond the base, some makers share a second layer (makers are joined when five or fewer share 2,000 bytes or more):

<!-- actor_map: families -->
| Family | Makers | Functions shared | Bytes shared | Matched upstream | Ported | Bytes with their own |
|---|---:|---:|---:|---:|---:|---:|
| IronSoldier and 1 more, IronSoldierSilver | 2 | 52 | 16,764 | 3,284 | 20 | 17,244 |
| ObjJavelin, ShooterArrow and 3 more, SoldierGreen and 9 more | 3 | 49 | 12,116 | 2,620 | 248 | 43,060 |
| Bari, Biri, Gigabari, Katabari, Katabiri | 5 | 38 | 11,720 | 4,560 | 44 | 12,640 |
| ForestPoe, Ghini, GraveyardPoe, Hyu, LightGhini | 5 | 38 | 11,584 | 1,944 | 24 | 12,484 |
| Hinox, IceHinox | 2 | 34 | 9,432 | 2,844 | 52 | 9,792 |
| MediumGanon, ObjMediumGanonBall | 2 | 32 | 8,800 | 1,376 | 124 | 91,868 |
| Stalfos, StalfosBone | 2 | 33 | 6,892 | 2,480 | 20 | 13,888 |
| Ku, Zora | 2 | 30 | 6,836 | 2,128 | 76 | 7,188 |
| BubbleRope, Rope | 2 | 24 | 5,540 | 1,564 | 56 | 5,892 |
| WizrobeFire, WizrobeIce | 2 | 25 | 4,732 | 2,044 | 80 | 5,084 |
| HockBock, HockBockBullet | 2 | 35 | 4,684 | 2,680 | 32 | 17,492 |
| Geeze, Gooze | 2 | 15 | 4,512 | 1,628 | 16 | 4,872 |
| Goo, Peace | 2 | 15 | 3,984 | 1,692 | 48 | 4,336 |
| LikeLike, RupeeLike | 2 | 20 | 2,192 | 1,316 | 28 | 18,884 |
<!-- end -->

What is left over is shared by looser groups. The largest is the bosses': dying in blasts and flashing, about 6 KB at
`0x0036B668` to `0x0036CC94` and `0x001206B8` to `0x00120E50`, for 11 makers.

### Dying, and what is left

`src/game/enemies/enemy_die.cpp` and `src/game/actor/left_things.cpp`.

`0x004F8660` is how an enemy dies: its effect and sound (unless it has died already), then, when asked, its last frame
(`0x004F499C`): what it leaves, its entry marked so the stage doesn't make it again (only for one whose entry's first
number is 1), and the actor gone. The way it dies is the byte +0x4DC: nothing seen, broken apart, broken ice, or broken
stone or bone (by the byte +0x894).

While an enemy is tinted its models' materials carry two colors of the game's code (`0x004FD268`); `0x004FD0B4` gives the
models their own back. Only the red, green and blue change; how solid each was stays.

**What is left** is drawn from a row of thirteen chances in a thousand (`0x0055C01C`, the table at `0x00694068`, 26
rows), by the byte +0x780, or else by the number "D_Release" of the enemy's reaction:

| Thing | What | Maker |
|---:|---|---|
| 0 | a heart (`ObjHeart`) | `0x004E87D4` |
| 1 to 6 | a rupee of six kinds (`ObjRupee`; 5 silver, 6 gold) | `0x001D6FD0` |
| 7 | a fairy (`ObjFairy`) | `0x004E74E8` |
| 8 | a magic jar (`ObjMagicBottle`) | `0x00288224` |
| 9 | a bee (`EnemyBee`) | `0x004CBB0C` |
| 10 to 12 | monster parts, three kinds (`ObjDemonPurple`, `Blue`, `Yellow`) | `0x001CD204` |

What a row's thirteen chances don't use of the thousand gives nothing. So does a monster part drawn before its flag of the
save is set (0x136 for thing 10, 0x1FE for 11 and 12): nothing else is drawn in its place. A row whose first number is
1000 or more draws nothing by chance: a heart when Link is hurt, a rupee when his life is full.

In the places whose room kind is 7 or 37 the row is not looked at (`0x004F059C`): a heart two times in ten and a fairy
one in ten; from lawn grass (the actor kind 319) a heart one in ten, a fairy one in twenty and a bee eight in a hundred.

The signed byte can name a row the table hasn't: the original reads the bytes around it, and so does ours.

The things are actors of their own; their classes and makers are not ported. A rupee made at once (`0x001D6FD0`, ways
other than 1, 3 and 5) has fields of its class written, held by `ActorRupee`.

## 3. Every enemy

"Else it calls" is what its own and its family's code calls directly that is neither ported, nor in the base, nor
another kind's: the first ring only. A very high number means a part of the game nobody has begun. No number of states
means its machine is not made in its constructor. "Rooms" counts the stage files that place it; none means
another actor or an event makes it. A kind on the base that isn't called Enemy has its whole name.

<!-- actor_map: kinds -->
| Kinds (Enemy...) | Maker | Object | States | Functions | Bytes | Matched | Ported | Shared in its family | Else it calls, not ported | Rooms | Story |
|---|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| Amos, Gimos, IceGimos, FireGimos | `0060AF90` | 0x960 |  | 44 | 10,868 | 2,800 | 172 |  | 292 | 17 | K10 |
| Bari | `0060AFB8` | 0x940 | 11 | 3 | 184 | 184 | 0 | 11,720 | 244 | 3 |  |
| Bee | `0060A67C` | 0x9D4 | 14 | 58 | 16,792 | 3,932 | 136 |  | 712 |  |  |
| BigIceGimos | `006074D8` | 0x948 |  | 41 | 7,524 | 3,296 | 88 |  | 116 | 5 |  |
| Biri | `0060AFF8` | 0x940 | 11 | 3 | 184 | 184 | 0 | 11,720 | 244 |  |  |
| BlackShueyes | `00608214` | 0xCA0 | 21 | 122 | 34,092 | 6,756 | 164 |  | 3,676 | 1 |  |
| BombZako | `00604760` | 0x928 | 5 | 20 | 5,684 | 2,312 | 0 |  | 388 | 4 |  |
| Bubble | `00603028` | 0x934 | 8 | 35 | 7,008 | 3,068 | 40 |  | 48 | 2 |  |
| BubbleRope | `00606810` | 0xA30 | 8 | 3 | 176 | 176 | 0 | 5,540 | 2,488 | 7 | K1 |
| BuzzBlob | `0060478C` | 0x914 | 9 | 30 | 8,368 | 3,676 | 0 |  | 664 | 26 | K4 |
| Clione | `00603054` | 0x930 | 9 | 27 | 6,112 | 1,740 | 36 |  | 712 | 1 |  |
| Coppi | `00602770` | 0x90C |  | 15 | 4,656 | 1,552 | 60 |  | 200 | 3 |  |
| Creepee, IceCreepee | `006038C4` | 0x908 | 9 | 28 | 7,056 | 1,760 | 20 |  | 820 | 11 |  |
| Crowly, Kyune | `0060307C` | 0x924 | 6 | 20 | 6,440 | 1,648 | 16 |  | 156 | 21 | K5 |
| DeadRock | `006047B8` | 0x9A4 | 12 | 37 | 7,728 | 3,844 | 0 |  | 64 | 3 |  |
| DegTail, DegTail2 | `006038F0` | 0x1240 | 7 | 41 | 17,620 | 2,208 | 96 |  | 2,788 | 4 |  |
| DeguRock | `006047E4` | 0xDB4 | 46 | 200 | 45,784 | 10,472 | 128 |  | 4,764 | 1 |  |
| Deviland | `00604810` | 0x998 | 14 | 55 | 8,660 | 3,632 | 48 |  | 3,240 | 3 |  |
| Eyegore, BlueEyegore, RedEyegore | `00603918` | 0x9CC | 7 | 31 | 6,868 | 3,024 | 24 |  | 972 | 7 |  |
| FallMaster | `00606848` | 0x98C | 11 | 47 | 11,272 | 2,888 | 184 |  | 808 | 3 |  |
| ForestPoe | `00605888` | 0x9C4 | 13 | 3 | 180 | 180 | 0 | 11,584 | 504 | 1 | K3 |
| Funguin | `00603944` | 0x900 | 10 | 34 | 5,616 | 2,928 | 40 |  | 588 | 3 |  |
| Gapura | `006030A8` | 0xA4C | 11 | 32 | 7,720 | 2,640 | 16 |  | 2,192 | 9 |  |
| Geeze | `0060279C` | 0xA0C |  | 3 | 180 | 180 | 0 | 4,512 | 2,248 | 3 | K2 |
| Ghini | `006027D8` | 0x9C4 | 13 | 3 | 180 | 180 | 0 | 11,584 | 504 | 3 | K3 |
| Gibdo | `00602814` | 0x95C | 10 | 34 | 7,396 | 2,472 | 124 |  | 596 | 6 |  |
| Gigabari | `0060483C` | 0x940 | 11 | 3 | 184 | 184 | 0 | 11,720 | 244 | 3 |  |
| Giibo | `00602840` | 0x914 |  | 24 | 6,632 | 2,656 | 4 |  | 408 | 2 |  |
| Goo | `0060A6A8` | 0x910 |  | 3 | 176 | 176 | 0 | 3,984 | 20 | 5 |  |
| Gooze | `0060286C` | 0xA0C |  | 3 | 180 | 180 | 0 | 4,512 | 2,248 | 4 | K2 |
| GraveyardPoe | `0060823C` | 0x9C4 | 13 | 3 | 180 | 180 | 0 | 11,584 | 504 | 3 | K3 |
| GueldMan | `0060487C` | 0x9C4 | 10 | 37 | 8,180 | 3,884 | 68 |  | 2,468 | 1 |  |
| HagureBoss | `00606874` | 0xC08 | 19 | 77 | 28,848 | 5,240 | 4 |  | 3,468 | 1 |  |
| HagureHead | `006068A0` | 0x910 |  | 12 | 3,936 | 944 | 0 |  | 276 |  |  |
| HagureShield | `00608278` | 0x940 |  | 8 | 1,984 | 572 | 0 |  | 92 |  |  |
| Hinox | `006028A8` | 0xA5C | 12 | 3 | 180 | 180 | 0 | 9,432 | 3,592 | 4 |  |
| HinoxCharge | `00607504` | 0xA80 | 10 | 30 | 6,208 | 2,088 | 76 |  | 2,064 | 1 |  |
| HipLoop | `0060396C` | 0x954 | 6 | 31 | 7,552 | 2,536 | 36 |  | 1,420 | 4 |  |
| HockBock | `006048A8` | 0xB50 | 13 | 39 | 10,444 | 2,384 | 52 | 4,684 | 2,708 | 1 |  |
| HockBockBullet | `006090B4` | 0x92C | 3 | 7 | 2,364 | 824 | 0 | 4,684 | 2,708 |  |  |
| Hover | `006028E4` | 0x8F0 |  | 8 | 2,828 | 1,060 | 0 |  | 0 | 1 |  |
| Hyu | `0060A6E0` | 0x9C4 | 13 | 3 | 180 | 180 | 0 | 11,584 | 504 | 4 | K3 |
| IceBubble | `006058C4` | 0x940 | 7 | 32 | 7,180 | 3,168 | 16 |  | 36 | 1 |  |
| IceHinox | `006048D0` | 0xA5C | 12 | 3 | 180 | 180 | 0 | 9,432 | 3,592 | 3 |  |
| IronBall | `0060490C` | 0x908 |  | 16 | 4,084 | 2,320 | 52 |  | 2,616 | 3 | K13 |
| IronSoldier, IronSoldierFire | `0060752C` | 0xB5C | 11 | 3 | 240 | 240 | 0 | 16,764 | 960 | 4 |  |
| IronSoldierSilver | `00609F38` | 0xB5C | 11 | 3 | 240 | 240 | 0 | 16,764 | 960 | 1 |  |
| JellyGiibo | `006068C8` | 0x920 |  | 24 | 6,000 | 2,848 | 36 |  | 272 |  |  |
| JewelRock | `006058EC` | 0xC9C | 21 | 114 | 27,796 | 8,204 | 64 |  | 5,852 | 1 |  |
| Katabari | `00604938` | 0x940 | 11 | 3 | 184 | 184 | 0 | 11,720 | 244 | 5 |  |
| Katabiri | `00604978` | 0x940 | 11 | 3 | 184 | 184 | 0 | 11,720 | 244 |  |  |
| Keese, Chasupa | `0060290C` | 0x92C | 9 | 31 | 7,652 | 2,020 | 16 |  | 388 | 14 | K16 |
| KnuckleMaster | `00608A98` | 0xBAC | 11 | 50 | 22,288 | 2,412 | 328 |  | 3,500 | 1 |  |
| Kodongo | `00603998` | 0x970 | 9 | 39 | 9,124 | 2,968 | 20 |  | 952 | 4 |  |
| Ku | `0060A470` | 0xAA0 | 10 | 3 | 176 | 176 | 0 | 6,836 | 260 | 6 | K9 |
| KuChase | `006039C0` | 0x948 | 9 | 31 | 7,224 | 3,508 | 72 |  | 20 | 1 |  |
| KuLand | `006030D4` | 0x940 | 6 | 22 | 5,232 | 1,684 | 16 |  | 20 | 1 |  |
| Kyameron | `006049B8` | 0x900 |  | 19 | 4,180 | 1,760 | 20 |  | 0 |  |  |
| Leever | `006030FC` | 0x9A8 | 8 | 32 | 5,756 | 2,808 | 128 |  | 2,516 | 2 |  |
| LightGhini | `006068F0` | 0x9C4 | 13 | 3 | 180 | 180 | 0 | 11,584 | 504 | 4 | K3 |
| LikeLike | `006049E0` | 0x918 | 12 | 42 | 7,428 | 4,892 | 108 | 2,192 | 464 | 2 |  |
| Lynel | `00602938` | 0x980 | 8 | 32 | 9,284 | 1,708 | 16 |  | 764 | 4 |  |
| Medium | `00603128` | 0xFC8 |  | 145 | 39,252 | 7,504 | 340 |  | 86,564 | 2 | K15 |
| MediumGanon | `00607568` | 0x1270 | 35 | 200 | 79,280 | 12,008 | 436 | 8,800 | 87,828 | 1 |  |
| Moldworm, FireMoldworm | `00604A0C` | 0x1380 | 6 | 31 | 11,284 | 3,804 | 32 |  | 284 | 2 |  |
| Nuranuru | `00604A34` | 0x930 | 5 | 21 | 4,296 | 1,388 | 44 |  | 152 | 2 |  |
| Octorok, Slarok | `006039EC` | 0x968 | 10 | 34 | 6,532 | 2,724 | 48 |  | 660 | 11 | K8 |
| Omugai | `00603154` | 0x924 | 13 | 49 | 8,120 | 4,044 | 168 |  | 1,340 | 2 |  |
| Pamet | `00602960` | 0x914 | 7 | 26 | 4,676 | 1,752 | 84 |  | 524 | 2 |  |
| Pawn | `0060B038` | 0x8F4 |  | 18 | 4,356 | 1,244 | 100 |  | 160 | 4 |  |
| Peace | `0060298C` | 0x910 |  | 3 | 176 | 176 | 0 | 3,984 | 20 | 6 |  |
| Popo, RedPopo | `0060B064` | 0x914 | 7 | 26 | 4,996 | 2,976 | 144 |  | 404 | 9 | K12 |
| Ropa | `0060B090` | 0x934 |  | 13 | 4,504 | 524 | 16 |  | 648 | 7 |  |
| Rope | `0060B0BC` | 0xA30 | 8 | 3 | 176 | 176 | 0 | 5,540 | 2,488 | 7 | K1 |
| RupeeLike | `00605918` | 0x930 | 13 | 47 | 9,264 | 4,912 | 164 | 2,192 | 464 | 7 |  |
| Salamander | `0060692C` | 0x98C | 11 | 44 | 10,468 | 3,564 | 4 |  | 384 | 1 |  |
| SandBoss | `00604A5C` | 0xB04 |  | 86 | 16,376 | 5,156 | 132 |  | 3,404 | 1 |  |
| SandBossChild | `00608AC4` | 0x96C |  | 20 | 5,020 | 1,120 | 32 |  | 424 |  |  |
| ShadowLink | `00606958` | 0x14EC |  | 793 | 162,124 | 54,388 | 2,880 |  | 9,956 | 5 |  |
| ShooterArrow, ShooterSpear, MoriblinShooterSpear, ShooterGreat | `00603A18` | 0x9E4 |  | 57 | 14,784 | 3,964 | 256 | 12,116 | 5,440 | 23 | K6 |
| SoldierBomb | `00607594` | 0xA30 | 6 | 21 | 5,708 | 1,468 | 164 |  | 2,604 | 3 | K7 |
| SoldierGreen, SoldierBlue, SoldierDagger, SoldierGreenSpear, SoldierRedSpear, MoriblinSword, MoriblinSpear, TarosBlue, TarosRed, SoldierGreat | `00603A44` | 0xA38 |  | 40 | 13,636 | 3,300 | 0 | 12,116 | 5,440 | 42 | K6 |
| Stal | `0060B0F4` | 0x8F4 | 5 | 21 | 3,060 | 1,580 | 64 |  | 340 | 8 |  |
| Stalfos | `00603A70` | 0x94C | 13 | 11 | 4,284 | 744 | 72 | 6,892 | 524 | 6 | K14 |
| StalfosBone | `006075BC` | 0x914 | 3 | 10 | 2,712 | 1,220 | 16 | 6,892 | 524 |  | K14 |
| Tail, UraTail | `0060B120` | 0xA8C |  | 23 | 5,380 | 1,780 | 60 |  | 136 | 6 |  |
| Tainon | `00603180` | 0x914 | 5 | 24 | 5,496 | 2,364 | 112 |  | 168 | 2 |  |
| Tektight | `00604A88` | 0x93C | 5 | 22 | 6,004 | 1,896 | 20 |  | 200 | 9 | K11 |
| Tendol | `006031BC` | 0x914 | 7 | 23 | 5,440 | 1,360 | 20 |  | 224 | 2 |  |
| Togegoma | `00604AB4` | 0x758 | 18 | 84 | 24,612 | 6,904 | 140 |  | 3,192 | 1 |  |
| WirtBody, UraWirtBody | `00604AE0` | 0xD0C | 21 | 69 | 19,432 | 3,996 | 32 |  | 3,644 | 2 |  |
| WirtShield, UraWirtShield | `00606984` | 0x960 | 12 | 41 | 9,756 | 2,184 | 80 |  | 1,044 |  |  |
| WizrobeFire | `006075E8` | 0x910 | 7 | 3 | 176 | 176 | 0 | 4,732 | 416 | 3 |  |
| WizrobeIce | `006069AC` | 0x910 | 7 | 3 | 176 | 176 | 0 | 4,732 | 416 | 3 |  |
| Zazakku, ZazakkuRed | `00603A9C` | 0xA20 | 11 | 41 | 10,376 | 2,804 | 104 |  | 896 | 3 |  |
| Zora | `0060B14C` | 0xAA0 | 10 | 3 | 176 | 176 | 0 | 6,836 | 260 | 6 | K9 |
| MiniGameRSCrowly | `00607790` | 0x8F8 |  | 13 | 3,564 | 1,460 | 0 |  | 140 |  |  |
| MiniGameRSPeace | `00606B18` | 0x8F8 |  | 16 | 3,412 | 1,728 | 4 |  | 276 |  |  |
<!-- end -->

## 4. The other actors

By group; a kind is in the first group its class or its name fits (`GROUPS` in the tool), so a few may sit in the wrong one.

<!-- actor_map: others -->
| Group | Kinds | Makers | Own functions | Own bytes | Matched upstream | Ported | Shared only inside the group | Makers in no stage file |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Link | 1 | 1 | 345 | 78,472 | 27,284 | 59,312 | 0 | 1 |
| People | 108 | 106 | 1,925 | 378,852 | 236,348 | 2,024 | 114,188 | 5 |
| Doors | 19 | 19 | 125 | 33,380 | 10,660 | 24 | 19,228 | 0 |
| Pots, grass, rocks and trees laid out by the block | 39 | 23 | 201 | 66,320 | 13,956 | 700 | 22,772 | 5 |
| Things Link picks up (rupees, hearts, fairies, parts) | 16 | 14 | 213 | 44,400 | 14,484 | 432 | 18,932 | 2 |
| Things Link lifts or pushes | 28 | 19 | 298 | 68,608 | 25,016 | 428 | 46,776 | 8 |
| Pictures on walls | 12 | 6 | 109 | 26,024 | 6,612 | 412 | 0 | 0 |
| Shots, blasts and Link's tools | 45 | 42 | 640 | 190,612 | 40,232 | 1,284 | 10,144 | 36 |
| Switches and candles | 24 | 24 | 222 | 50,348 | 19,140 | 220 | 7,464 | 1 |
| Floors and walls that move or break | 44 | 42 | 343 | 81,388 | 29,148 | 252 | 21,816 | 4 |
| Fields, houses and dungeons themselves | 9 | 9 | 56 | 14,000 | 4,220 | 80 | 6,868 | 0 |
| Places that ask or tell (exits, talks, checks) | 37 | 35 | 296 | 43,824 | 21,936 | 1,760 | 9,548 | 2 |
| Marks no one sees (cameras, events, sounds) | 33 | 33 | 275 | 48,532 | 18,744 | 492 | 3,328 | 2 |
| Minigames | 2 | 2 | 36 | 9,868 | 1,880 | 16 | 200 | 1 |
| Other things that stand in a room | 57 | 50 | 479 | 117,520 | 43,956 | 1,032 | 29,640 | 2 |
| Other things | 39 | 28 | 521 | 121,136 | 40,704 | 588 | 8,544 | 5 |
| Enemies | 126 | 97 | 3,765 | 923,488 | 272,520 | 8,152 | 110,996 | 13 |
<!-- end -->

An enemy needs a few of them: a shooter its shots, B9 the things Link picks up, and all of them Link's weapons to be hit by.

## 5. What the first rooms need

The way from Link's house to the end of the Eastern Palace. "On a flag" means the entry names a flag of the save, so
whether it is there depends on the story; which flag, and when it is set, is not checked.

<!-- actor_map: rooms -->
| Where | Stage file | Enemies placed | Kinds | Makers first met here | Own bytes of those not ported |
|---|---|---|---:|---:|---:|
| Link's house | IndoorLight1 | none | 12 | 11 | 52,212 |
| before his house | FieldLight27 | SoldierGreen 2 (all on a flag), SoldierBlue 2 (all on a flag), SoldierDagger 2 (all on a flag) | 28 | 19 | 86,160 |
| before the smithy | FieldLight21 | none | 17 | 5 | 42,500 |
| the smithy | IndoorLight19 | none | 11 | 6 | 9,396 |
| round the castle | FieldLight18 | BuzzBlob 5 (all on a flag), Crowly 2 (all on a flag), SoldierGreen 3 (all on a flag), SoldierBlue 4 (all on a flag), SoldierDagger 2 (all on a flag), SoldierGreenSpear 2 (all on a flag), ShooterArrow 2 (all on a flag), ShooterSpear 3 (all on a flag), SoldierBomb 3 (all on a flag) | 43 | 17 | 65,308 |
| before the Sanctuary | FieldLight11 | BuzzBlob 8 (all on a flag), SoldierBlue 1 (all on a flag), SoldierGreenSpear 2 (all on a flag) | 22 | 4 | 21,660 |
| the Sanctuary | IndoorLight11 | none | 13 | 3 | 3,832 |
| under the Sanctuary | CaveLight18 | Rope 7, Gooze 6, GraveyardPoe 3 | 21 | 16 | 37,252 |
| Kakariko | FieldLight16 | none | 38 | 15 | 36,132 |
| the bridge east of his house | FieldLight28 | BuzzBlob 3 (all on a flag), SoldierGreen 2 (all on a flag), SoldierBlue 2 (all on a flag), SoldierDagger 1 (all on a flag), Zora 1 (all on a flag), Octorok 4 (all on a flag) | 19 | 3 | 8,704 |
| before the Eastern Palace | FieldLight20 | Amos 15, Tektight 5 (2 on a flag), Octorok 4 (all on a flag) | 34 | 8 | 29,140 |
| Eastern Palace, first floor | DungeonEast1 | Amos 8, IronBall 5, Popo 10 | 29 | 12 | 32,104 |
| second floor | DungeonEast2 | Amos 6, IronBall 19, Stalfos 3, Popo 4 | 30 | 5 | 12,036 |
| its boss | DungeonEast3 | Medium 1 | 22 | 5 | 58,700 |
<!-- end -->

No enemy stands in the first rooms unless a flag says so. The first that always do are the snakes, slimes and ghosts under the Sanctuary.

What the rooms before that need, each kind once (kinds of one maker show the same bytes):

<!-- actor_map: firstkinds -->
| Where | Kinds first met there, with their makers' own bytes |
|---|---|
| Link's house | ObjRentalItem 40, MojRentalHouse 2,124, MojRupeePaint 2,948, MassPotLight 5,908, AreaChangeScene 3,056, AreaSwitchCube 404, AreaEventTalk 40, NpcShopManRental 17,848, NpcWoodGirl 8,528, NpcBirdLift 10,680, NpcAttention1 636, NpcAttention2 636 |
| before his house | ObjLittleBird 7,204, ObjKinSta 13,648, ObjScarecrow 5,952, MojDoorHouse 828, MojSignboard 7,204, MojTelephone 6,036, MassGrass 2,848, MassLawnLight 808, MassHammerStopLight 3,296, MapField 44, AreaLoad 992, AreaEventTalkTutorial 2,704, AreaFixedAngleCamera 456, AreaFirstSave 3,220, NpcShadowLink 7,808, NpcSahasrahla 9,560, NpcBlacksmithWife 584, EnemySoldierGreen 13,636, EnemySoldierBlue 13,636, EnemySoldierDagger 13,636, TagDummy 324 |
| before the smithy | MojTileTornado 5,128, MassRockL 10,316, MassTreeStump 6,564, NpcMaple 11,284, NpcHintGhost 9,208 |
| the smithy | ObjGtEvSwordA 728, TagItemEvent 1,440, MapFixed 228, NpcBlacksmith 580, NpcCommander 6,036, NpcDwarf 384 |
| round the castle | TagDisableWallIn 188, MojHeartPiece 2,784, MojDoorHyrule 1,032, MojDoorHyruleSmall 1,860, MojDoorHyruleGate 692, MojTreasureBoxS 604, MojBarrier 4,560, MojSoliderPaint 3,396, AreaDropKinStaTree 796, AreaSimpleTalk 816, AreaBellReject 332, NpcSoldier 6,992, NpcInpa 5,956, EnemyBuzzBlob 8,368, EnemyCrowly 6,440, EnemyShooterArrow 14,784, EnemyShooterSpear 14,784, EnemySoldierBomb 5,708 |
| before the Sanctuary | MojDoorChurch 836, MassShrubLight 8,100, NpcDanpei 6,796, NpcPriestGirl 5,928 |
| the Sanctuary | MojDoorChurchS 708, MojHyruleSoliderPaint 2,704, NpcPriest 420 |
| under the Sanctuary | TagCameraFocus 4,100, TagLightFocus 448, MojDoorKey 2,760, MojDoorHolocaust 8,564, MojDoorSwitch 556, MojSwitchCandle 4,568, MojSignboardStone 1,924, MojSwitchPull 4,252, MassRupee 6,012, MapDungeon 3,448, AreaChangeClip 1,236, EnemyRope 176, EnemyGooze 180, EnemyGraveyardPoe 180, TagHolocaustChecker 44, TagActivateChecker 40 |
<!-- end -->

## 6. The order

B stories are the base, K stories the kinds, in the order a player meets them. Bytes are what is not ported yet; a K
story's are its own and its family's, without "else it calls" (part 3). Files are in `src/game/enemies/`, those that
begin with actor/ in `src/game/`.

<!-- actor_map: stories -->
| Story | What | Bytes left | Functions | Matched upstream | Its files | Tests | Waits for | For |
|---|---|---:|---:|---:|---|---|---|---|
| B1 | An enemy is made and set up | 0 | 0 | 0 | enemy.h, enemy.cpp | made and set up: every byte of the 0x8BC |  | Opus |
| B2 | Its sounds, asked for by name | 0 | 0 | 0 | actor/placed_sound.cpp | which sound, where and how loud, on a sound system that notes it |  | Sonnet |
| B3 | It moves, stands on ground and against walls | 0 | 0 | 0 | enemy_move.cpp, actor/placed_move.cpp | steps over real collision files | B1 | Opus |
| B4 | It is drawn, and its frame ends | 0 | 0 | 0 | enemy_draw.cpp | colors, shaking and sizes of the model, frame by frame | B1 | Opus |
| B5 | What may hit it, and what is noted of a hit | 0 | 0 | 0 | enemy_hit.cpp | every weapon against every resistance | B1, B2 | Opus |
| B6 | It sees Link | 1,548 | 7 | 1,204 | enemy_sight.cpp | Link in and out of its sight, with and without a wall | B1 | Opus |
| B7 | Its frame begins: hit, held or dead | 5,784 | 13 | 440 | enemy_frame.cpp | life, timers and flags after each kind of hit | B5 | Opus |
| B8 | Which reaction a hit gives, and which way | 0 | 0 | 0 | enemy_react.cpp | every weapon and way of being hit | B1 | Opus |
| B9 | It dies and leaves something | 0 | 0 | 0 | enemy_die.cpp | what it leaves for each table and each random number | B2 | Sonnet |
| B10 | The object of the reactions is made | 340 | 2 | 340 | reactions.h, reactions.cpp | its bytes and its 33 states' names and functions | B1 | Opus |
| B11 | Knocked back | 5,992 | 33 | 1,780 | reactions_blow.cpp | each function against the original's on made-up enemies | B10 | Opus |
| B12 | Frozen, stunned, flattened and broken | 7,728 | 36 | 1,604 | reactions_held.cpp | each function against the original's on made-up enemies | B10 | Sonnet |
| B13 | Falling and sinking | 4,128 | 7 | 112 | reactions_fall.cpp | holes, water, lava and sand from real rooms | B10 | Opus |
| B14 | Thrown up and coming back | 7,328 | 11 | 180 | reactions_thrown.cpp | each function against the original's on made-up enemies | B10 | Opus |
| B15 | What the kinds ask of the base | 7,052 | 70 | 4,268 | enemy_ask.cpp | each function against the original's on made-up enemies | B1 | Sonnet |
| B16 | What the reactions share | 0 | 0 | 0 | reactions_shared.cpp | each function against the original's on made-up enemies | B10 | Sonnet |
| K1 | The snakes under the Sanctuary | 5,836 | 27 | 1,860 | rope | its states one by one, then a whole life in a room | B1, B3, B4, B7 | Opus |
| K2 | The slimes under the Sanctuary | 4,856 | 20 | 1,972 | gooze | its states one by one, then a whole life in a room | as K1 | Opus |
| K3 | The ghosts under the Sanctuary, with the other four (two stories) | 12,460 | 50 | 2,820 | poe | its states one by one, then a whole life in a room | as K1 | Opus |
| K4 | Buzz Blob | 8,368 | 30 | 3,676 | buzz_blob | its states one by one, then a whole life in a room | as K1, B8 | Opus |
| K5 | Crows | 6,424 | 19 | 1,632 | crow | its states one by one, then a whole life in a room | as K1 | Sonnet |
| K6 | Soldiers, their shooters and the javelin (six stories) | 42,544 | 140 | 9,864 | soldier, soldier_*, shooter, javelin | its states one by one, then a whole life in a room | as K1, B6 | Opus |
| K7 | Soldiers with bombs | 5,544 | 18 | 1,304 | soldier_bomb | its states one by one, then a whole life in a room | as K1, B6 | Opus |
| K8 | Octoroks | 6,484 | 30 | 2,676 | octorok | its states one by one, then a whole life in a room | as K1 | Sonnet |
| K9 | Zoras and Ku | 7,112 | 33 | 2,404 | zora | its states one by one, then a whole life in a room | as K1 | Opus |
| K10 | Armos statues (two stories) | 10,696 | 37 | 2,628 | armos | its states one by one, then a whole life in a room | as K1 | Opus |
| K11 | Tektites | 5,984 | 20 | 1,876 | tektite | its states one by one, then a whole life in a room | as K1 | Sonnet |
| K12 | Popos | 4,852 | 21 | 2,832 | popo | its states one by one, then a whole life in a room | as K1 | Sonnet |
| K13 | Iron balls | 4,032 | 12 | 2,268 | iron_ball | its states one by one, then a whole life in a room | B1, B3, B4 | Sonnet |
| K14 | Stalfos and its bone (two stories) | 13,780 | 48 | 4,336 | stalfos | its states one by one, then a whole life in a room | as K1 | Opus |
| K15 | The first dungeon's boss (six stories) | 38,912 | 127 | 7,164 | medium | its states one by one, then a whole life in a room | all of B | Opus |
| K16 | Keese | 7,636 | 30 | 2,004 | keese | its states one by one, then a whole life in a room | as K1 | Sonnet |
<!-- end -->

- **Side by side.** B1 goes first, alone: it writes the class. B2 can run beside it. After B1, the others touch no file in
  common: B3, B4, B6, B8, B10 and B15 at once; B5 when B2 is in, then B7; B9 when B2 is in; B11 to B14 and B16 when B10 is in.
- **Kinds need not wait for all of it.** A base function not there yet is a stop, so a kind's states can be ported and compared
  from B1 on. "Waits for" is what it takes to see it move in a room.
- **What every kind touches.** Its line in `kMakers` of `src/game/actor/actor_profile.cpp` and in `PORTED_MAKERS` of
  `tests/objects/life_run.py`. Both are a line per kind by its number, so two people adding different kinds clash only when the two are
  neighbors. Its size and what of it a test compares go in the kind's own test module, by its table (`SIZES` and `OWN_PARTS` of life_run.py).
- **For Sonnet** are the stories of many small functions or of one plain machine with much matched upstream. Opus has those
  where the order of effects or the arithmetic decides.
- **Keese** comes late on the way but is the plain example of a kind: nine states and little else. It is a good first test of the base.
- **After these**, 72 makers with 843 KB are left. EnemyShadowLink is 162 KB of it: nearly a third of it carries the label of
  Link's code in the inventory (how much is a copy was not checked), so it is best done when Link is finished.

## Not checked

- What each base function not yet ported is for comes from reading; none of those has been compared with the original's.
- Which reactions each kind can really get, and which flags the first rooms' enemies wait on.
- Actors made by other actors or events in the first rooms: the tables hold only what the stage files place.
- How long an enemy takes to port. The sizes say how much there is, not how fast it goes.
