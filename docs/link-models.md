# Link's models and motions

What holds the models and motions Link is drawn with, when each is read, and what a new kind of place asks of it. The code is in
`src/game/player/link_models.*`; the names there are ours, as the binary has none.

The object at `0x00711010` (0x18 bytes, made with the world by `0x005183CC`) keeps two things: at +0x10 **the holder** of the models and
motions (0x434 bytes, `0x00346538`), and at +0x14 the player, once Link is made.
The holder lives as long as the world does. Nothing in it is an instance to draw: it keeps each file's model (docs/bch.md, "The models' objects") and each
motion's object, and whoever draws Link makes instances of them (`0x002C2D00`).

## The models

The files are Link's actor kind's (0x20), read with the actors' before the world is made (`0x0019B064`; `Actor/<name>.bch` from
ActorCommon.szs). +0x10 holds 32 places. The file is the number of the file in that kind's list; the place is what the rest of the
game asks for.

| Place | File | What it is |
|---|---|---|
| 0 | 0, by the name `Link_model` | Link; `Link_model_sl`, a second model in the same file, is at +0x90 (what draws it is not checked) |
| 1 | | empty |
| 2 | 8 | `SlitImage` |
| 3 to 6 | 2 to 5 | the four swords |
| 7, 8, 9 | | the fire, sand and ice rods, below |
| 10, 11, 12 | | the bow, the arrow and the hammer, below |
| 13, 14 | 6, 7 | the two shields |
| 15 to 19 | | the tornado rod, the hookshot, the boomerang, the lamp and the net, below |
| 20 | 9 | the bottle |
| 21, 22 | 10, 11 | the bell, the hint glasses |
| 23, 24 | 12, 13 | the two fruits |
| 25, 26 | 14, by the names `FinR` and `FinL` | the flippers |
| 27 | 15 | the package |
| 28, 29 | 16, 17 | the red and the green apple |
| 30, 31 | 18, 20 | the paper, the branch |

File 1 is the motions' and file 19 has only textures, which the items' models share. A place whose file has no model is null. The list at
+0x90 has 32 places too, and only the first is ever filled by what is ported.

**The items' models** are read as Link has them, by `0x00345F20` (the holder's vtable, +0x08). For each of the eleven it asks the player's
part at +0x40C for the item's level and picks one of up to three files, `PlayerItem/<name><R, A or B>.bch`:

- eleven names of four files each (`0x006A3288`): most have R for level 1, A for 2, B for 3 and A again for 4; the lamp and the net A, A, B, B;
- level 0, an item he doesn't have, is read as level 2, so all eleven are always there;
- the arrow goes by the bow's level;
- the hookshot's file has three models, and the one named `Shooter` is taken; for the others the file's first.

It does nothing when no level has changed since the last time and item 0x1F's hasn't either (+0x430 keeps that one's level less 2, at least
0; the flat Link's reading is given it, `0x00341290`). Else the heap "Res:PlayerItem" is emptied and **all eleven** are read again, so every pointer to an item's model
goes stale: its answer, 1, tells the caller to make its instances again. While they are read, a texture a file lacks is looked for in file 19 (`0x0070BC24`).

## The motions

+0x110 holds 176 motions by number, their names in a table at `0x0070FC30` (24 bytes each: the name, whether it repeats, and three numbers for playing it, the first of them its speed; only the names are kept so far; filled before main by
`0x005C7318`, whose rows name a text each: `link_motion_names_0x005C7318.inc`). Each is a skeletal animation, found by its name (`0x00533304`) and bound to
`Link_model` and then to `Link_model_sl` (`0x00133790`), so its tracks' targets end as the second model's.

`0x0028E064` (`LinkModels::motionName`) gives a number's name, and `???` for any number the table doesn't have, one below 0 too. The holder's maker and the stage's reading ask
it, and so does Link's own animation code (`0x0028DA30`, `0x0028DB08`, not ported), with a signed halfword it keeps.

- **0 to 0x96 are always there**: 151 numbers for the 146 skeletal animations of `Link_anm.bch`, every one of them. Five names have two numbers with other speeds
  (`CutTurnB`, `DamF`, `DamB`, `GrabP`, `ItemGetA`), which share one object.
- **0x97 to 0xAF belong to a stage.** `0x003459C8` empties the heap "Res:LinkAnm2", then goes through the 25: one the stage uses is read from
  `LinkAnm2/<name>.bch`, any other's place is made null. `0x00345C54` has the rule, by the room's kind and number:

| Numbers | Motions | Kind and number |
|---|---|---|
| 0x97 to 0x9A | swinging a bat | FieldDark 0x25 |
| 0x9B, 0x9C | drawing the Master Sword | FieldLight 0x21 |
| 0x9D | knocked down | FieldLight 6 and 0x1A |
| 0x9E to 0xA2 | in bed, waking, getting up | IndoorLight 0, IndoorDark 3 |
| 0xA3, 0xA4, 0xAF | touching a picture, waiting for the Triforce | CaveDark 9 |
| 0xA5, 0xA6 | an encounter | DungeonEast 2, FieldLight 0x13, FieldDark 0xF |
| 0xA7 | surprised | IndoorLight 0x12, FieldLight 0xA |
| 0xA8, 0xA9 | down, standing up | IndoorLight 0 |
| 0xAA | putting the Master Sword back | FieldLight 0x28 and 0x2B |
| 0xAB | taking in the Master Sword's power | CaveLight 0xE |
| 0xAC | knocked down, rolling | FieldLight 0x1A |
| 0xAD, 0xAE | smiling | IndoorLight 0xB |

A motion asked for outside its stage is null: whoever plays one must be in the right place. (What each motion shows is read from its name; the names' own
meaning is not checked by watching them.)

## How a got thing is shown

`World/Byaml/GetItem.byaml` is read once with the holder into 0x61 rows of 0xEC bytes at +0x3D4 (`0x003A56A8`): a thing's name, its model's file and up to three animations' names,
its size and place in Link's hand, and what plays with it. `0x00363888` takes a row by its number. A file with another count of rows leaves all of them empty. +0x3D0 keeps the
address of the file's bytes, which are given back right after: nobody was found reading it.

## When each is read

| When | What |
|---|---|
| the start-up, with the actors' files | Link's own files |
| the world made (`0x004EE6C8` calls `0x005183CC`) | the holder: places 0 to 6, 13, 14 and 20 to 31, the first 151 motions, GetItem.byaml |
| a stage made ready (`0x001DCD9C`, W4) | the items (`0x00345F20`), whose answer goes to the player's +0x6BE; then the flat Link (`0x00341290`, W16); then the stage's motions (`0x003459C8`) |
| `0x001DD34C` | the stage's motions again |

Both heaps are the resource root's, made anew when a scene opens (`0x001E1750`). Until then neither can be read. The callers above are not ported.

## A new kind of place

`0x004EECD4` (docs/world-frame.md, "A kind made ready") calls `0x005183A4`, which reads no file at all: it gets the player ready. With the shadows' mode (`0x0070BB68`) at 1 meanwhile and -1 after, `0x001DBD7C`:

1. clears the byte +0xC0 of the player's part at +0x614 in the kinds 8 and 0x26 (`0x0028F7C8`);
2. sets the part at +0x40C (`0x002557A0`): two bytes it keeps for each kind, as they were when the kind was left (`0x00255070`), 0 for a kind past 0x3F. In the kinds 7 and 0x25 (the
   StreetPass battle and its test) also what it put away when it last left one: five words and item 0x11's level, and which of the player's three places at +0x694 holds 0x11, or -1;
3. asks Link's actor kind for its first two reactions (`0x003619F4`, the part at +0x608);
4. gives the kind to the part at +0x344, when there is one (`0x003521A8`).

The same kind asked for again changes nothing. No model is made here by what is ported; why the shadows' mode is set meanwhile is not traced.

## Tests

`tests/differential/test_link_models.py`, with `tests/objects/link_models_read.py` for the original's side: `link_models` (the holder from the player's files, every table and every
motion's object whole, and the heaps; rows made up; each file missing; no room), `link_items` (each level of each item, read again and not), `link_stage_motions` (every stage in the table
above and those next to it; an animation found and bound) and `link_kind`. The player and what hangs on him are the test's own, as the code that makes him is not ported.
