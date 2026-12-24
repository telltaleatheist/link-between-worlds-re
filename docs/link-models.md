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
| 0 | 0, by the name `Link_model` | Link; `Link_model_sl`, a second model in the same file, is at +0x90 ("His body") |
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

+0x110 holds 176 motions by number, their names in a table at `0x0070FC30` (24 bytes each: the name, whether it repeats, and three numbers for playing it, its speed, the frame it starts at and its last frame; filled before main by
`0x005C7318`, whose rows name a text each: `link_motion_names_0x005C7318.inc`). Each is a skeletal animation, found by its name (`0x00533304`) and bound to
`Link_model` and then to `Link_model_sl` (`0x00133790`), so its tracks' targets end as the second model's.

`0x0028E064` (`LinkModels::motionName`) gives a number's name, and `???` for any number the table doesn't have, one below 0 too. The holder's maker and the stage's reading ask
it, and so does Link's own animation code (`0x0028DA30` and `0x0028DB08`, in `LinkModel::Motion::step`), with a signed halfword it keeps.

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
| a stage made ready (`0x001DCD9C`, W4) | the items (`0x00345F20`), whose answer goes to the player's +0x6BE; then the flat Link (`0x00341290`, "The painting" below); then the stage's motions (`0x003459C8`), given to both of his animators when there are any (`0x0028D7DC`) |
| `0x001DD34C` | the stage's motions again |

Both heaps are the resource root's, made anew when a scene opens (`0x001E1750`). Until then neither can be read. The last caller above is not ported.

## His body

What is drawn as Link is made with him, by `0x0028C954` (`src/game/player/player_model.*`): 0x144 bytes, kept at the player's +0x600. It has

- **two instances**: one of `Link_model` (+0x10; 31 joints and 8 meshes), which is him, and one of `Link_model_sl` (+0x14; one mesh), in the layer 0xA0, with no pose of its own: it shares the first one's joints. Which places it is drawn in: docs/link.md, "What is shown of him". What it looks like there is not checked;
- **six animations that choose what he wears** (+0x18 to +0x2C), below;
- **two that move him** (+0x3C and +0x5C, `0x0028DD64`), each with all 176 motions. The upper body's leaves out the joints under `waist_jnt`, `skl_root` and `center`; the lower body's those under `stomach_jnt`.
  So his arms can do one thing while his legs do another. Both begin with motion 0;
- **a picture of him drawn beforehand** (+0x30, `0x0030022C`): 128 by 128 pixels, seen from one unit away and looking at a place 0.89 above his feet. It is taken only while he is flat (docs/link.md, "What is shown of him"), and is what he is painted with on a wall: "The painting", below;
- the numbers of ten of his joints and of two meshes, the sheath's and the bracelet's, found by their names;
- the ways his head, his left hand and his left shoulder stood when they were last placed. His model asks for these joints as it places them (`0x003790A0`, docs/poses.md). The same code turns them by hand during some motions, and the chest (docs/link.md, "How Link moves").

**One model, and six animations that never play.** All that he can wear is in the one model. A version is a frame of a material animation: it stands still at frame 0 until something puts it at another, and
then it is written into his materials once. What puts it there is `src/game/player/link_shown.cpp`:

| Animation | Last frame | What picks the frame |
|---|---|---|
| `Link_Change` | 2 | the level of item 0x1F: 3 is frame 1, 4 is frame 2, any other 0 (`0x0028C4CC`) |
| `Link_SheathChange` | 1 | the level of item 0: 1 from level 3 on (`0x0028C45C`, which also hides or shows the sheath's mesh) |
| `Link_BraceletChange` | 1 | the save's flag 0xFA (`0x00537C3C`); the mesh is shown when the level of item 0x17 is not 0, but for some places (`0x004CE9C4`) |
| `Link_GloveChange` | 2 | the level of item 0x1E: 2 is frame 1, 3 is frame 2 (`0x0028C40C`) |
| `Link_BootsChange` | 1 | whether item 0x20 has a level (`0x00169A40`) |
| `Link_FaceChange` | 9 | his face, by what he is doing: 49 places in the code of his states ask for one (`0x0028C8EC`) |

All but the face are picked by `0x001DC9C8`, each time what is shown of him is decided (docs/link.md, "What is shown of him"). That his +0x40C part's numbers are those items' is read from their places in it.

What it uses of the animated models' code (docs/animations.md, "Making one play") has nothing of Link's in it.

## The painting

Link on a wall is a picture of him on a model that is only paint. `0x002D34B4` makes what it needs with how he stands and moves (`src/game/player/flat_link.*`, 0x104 bytes at that
object's +0x28), so it is all there before he first goes into a wall:

- **the painting** (+0x08), an instance of type 2 (docs/bch.md) of `World/Actor/FrescoBase.bch`, in the layer 0xEF. Its texture's size is written as 128 by 128 into the file itself, which has that size already. The
  animation "nrmMap" (+0x0C) stands at its first frame;
- **his bow on the wall** (+0x10), `World/PlayerItem/FlatLightBow.bch`, hidden, with the animations "FlatLightBow_ArrowShoot" and "FlatLightBow_linevibrate" (+0x14, +0x18) and the number of its arrow's mesh (+0x1C). The light's state number
  (`0x00522DDC`) picks its materials' state;
- **room for four bodies** (+0x28), each an instance with three animators and the numbers of some meshes and joints. They are empty until a stage is made ready, below. The painting and those there are shown or hidden together (`0x002D16D8`).

**How the picture gets onto it.** When his items' models were read again, `0x00341290` (`PlayerPart604::readFlat`) empties the picture that his model has (the 128 by 128 one of "His body") of what it was taken of and gives it
to the flat Link (+0x20). Then `0x002D175C` (`FlatLink::readBody`) reads the bodies for the clothes he wears, into the heap of his items' models:

- the file is `World/PlayerItem/FlatLinkLv1.bch` to `FlatLinkLv4.bch` (`0x00796078`), by +0x430 of his models: item 0x1F's level less 2, at least 0;
- `0x002D1C78` (`makeBodies`) takes two models out of it, `FlatLinkSide` and `FlatLinkFront`. Each gets three animators: how it moves (from the side "walk", "ArrowShoot" and "ArrowWalk", from the front only "walk"), its outline
  shivering ("linevibrate"), and its eyes ("eyeclose", "eyesurprise"), which stand still. It notes the places of four meshes, the hint glasses, two rings and the lamp, and the joints "kandelaar" and "armR". The two rings are noted the other way
  round for the front;
- the picture is cleared to the color 0.87, 0.85, 0.847 with an alpha of 0 (+0x88), is taken of the body he has (+0x24) and of the bow, and follows the body;
- the address of the picture's memory is written into the painting's texture's commands, in the file (docs/bch.md).

So what is drawn into the picture is that flat body and the bow, not the model of him that walks about.

**The stage's own bodies** (`0x002D3040`, `readStageBody`) come with every stage: the last two of the four are let go of, and in rooms of the kinds 0xE and 0x14 the two of the next better clothes are read, into the stage's memory, when he
wears the first or the second. `0x002D2A74` turns to them once he has those clothes, so he can change there without another reading.

The picture itself is not drawn yet: the view's draw (`0x002FF5D0`) is not ported. The triangles of the painting are written by the game (docs/discoveries.md, "FrescoBase").

What `Link_model_sl` is for is not answered by this: nothing here uses it.

**Test**: `link_move` (docs/link.md, "How he stands and moves").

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
above and those next to it; an animation found and bound) and `link_kind`. The player and what hangs on him are the test's own.

`tests/differential/test_link_arrives.py`, with `tests/objects/link_arrives_read.py`: `link_arrives`, on a Link made whole: stages come to one after another with clothes of every level, his items read again and not, compared with every byte
of him, of the four bodies and their animators, of both his motions and of the picture; then each function by itself, and what is not there.

`tests/differential/test_link_body.py`, with `tests/objects/link_body_read.py`: `link_body` makes his body from the player's files and compares the object, both instances with every joint, bit and
material's state, the eight animators and the picture; then each part at five frames, what the model asks as its joints are placed, no room, and what is not there.
