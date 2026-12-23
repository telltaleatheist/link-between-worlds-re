# A room behind the HUD and the menu

The viewer's `--scene <stage> [room]` mode draws a real room, from your own game copy, under our HUD (`docs/hud.md`) and our menu
(`docs/menu.md`), with Link standing in it. It is a presentation aid: the first time the one-screen design is seen with a room behind it.
No game logic runs, and nothing here claims to be what the game does where it says "ours".

```
viewer --dump game.3ds --scene DungeonCastle1          # the room's first placed model, with the HUD
viewer --dump game.3ds --menu --scene FieldLight1 2    # the third placed model, with the menu (Select opens it)
```

`room` counts the placed models of the stage from 0; the camera and Link are put on that model. A number past the last is held to the last.
The stage names are the archives' names: `Archive/<Stage>.szs` (`DungeonCastle1`, `FieldLight1`, `IndoorLight1`, ...).

## How a room is put together

1. **The stage's actors** come from `World/Byaml/<Stage>_stage.byaml` (`docs/stages.md`, "What the program reads"). Each carries a name (`NME`)
   and a scale, rotation and translation (`SRT`).
2. **Which actors are room models** (found by looking, not traced to the game's code): the stage's archive `Archive/<Stage>.szs` (Yaz0, then
   SARC) holds a model as `World/MapActor/<NME>.bch`, whose entry is found by the archive's name hash (key 0x65; most entries have no stored
   name). The game's code has the format `MapActor/%s.bch` (not read further here). An actor whose name resolves that way is a **room model**
   and is placed with its own `SRT`. The reader takes every model of the file (a castle floor is `dgn_Castle1F00`, `01`, `02`, three
   pieces of one file, each already in place).
3. **Textures.** A model's materials name their textures; the file often does not hold them. They are looked for, in this order, in Link's
   file, the stage's own archive, the course's shared files `World/Course/*_Common.bch` (the castle's walls are in `dgn_CastleCommon`), and
   the shared actor archive. A texture found nowhere is noted, and what uses it draws without it.
4. **Link.** The model `Link_model` of `World/Actor/link.bch` in `Archive/ActorCommon.szs` (found by hashing the name), in its bind pose
   (arms out): no animation is played. He stands **in the middle of the room's model, on the floor** (the lowest upward-facing surface under
   that point). The stage data gives no start position that is read here: not traced. The report says so.
5. **The camera** is the game's: `make_game_camera` (the perspective and quarter turn, `docs/cpu-render.md`), turned back to landscape,
   at 400 by 240. The **eye is ours** (a stand-in): 20 units away at 0.95 rad above the floor, looking at Link's middle. The game's own
   camera parameters (`CameraParamStage.byaml`, twelve numbers per stage) are not traced.
6. **Shading** is the CPU renderer's with stand-ins (`docs/cpu-render.md`, "Fragment lighting"): one directional light, light configuration
   3, a table that rises evenly with light . normal and a constant second table (the game's tables are not traced), a normal map when
   a material's second texture is named `*_nrm`, and a material is lit when its combiner reads the fragment-lighting colors. Where this is
   wrong it shows: the castle's big carpet shades through a black cross where the game's is red, and the house's front wall hides the lower
   part of the room because the camera does not know about walls.

## What is skipped

Only **static room models and Link** are drawn. Left out, and counted in the report (`SceneReport`), with the terminal's notes saying what
fell back:

| Left out | Why |
|---|---|
| Actors with no name, or the name `Invalid` | the stage file does not say what model they use (the game's code derives it from the actor's kind, not traced). In the three stages checked below: 34 of 37 in `DungeonCastle1`, 105 of 109 in `FieldLight1`, 29 of 45 in `IndoorLight1`. |
| Named actors with no `MapActor` model | the names are event, message and hint names, not models (`NpcRentalShopOpen`, `Entry_Kanban_Mayoinomori`, `HintGhost_FieldLight_00_000`): 0 in the castle, 3 in the field, 16 in the house. |
| Every actor's own model (enemies, NPCs, treasure chests, doors, signs, plants and the like) | other actors' models are a later story. |
| Animation of Link, his sword, shield and other gear, his shadow | the first picture is a still; a drawn-every-frame Link is not wanted. |
| Collision (`.kcl`: docs/collision.md), water, sky, shadows, particles, fog | not read here. |

**A stage whose actors name no room model.** An indoor stage's room is placed by an actor with no name (in `IndoorLight1`, id 179 at the
origin); what model it uses is not traced. The stand-in: the largest `MapActor` model of the archive whose model name starts `idr_`, `dgn_`,
`fld_` or `cave_`, placed at the origin with no turn, and the terminal says so. In `IndoorLight1` that picks `idr_Link` (the archive also holds
`idr_Rental`, the shop's counter, smaller).

## Drawn once

The picture is drawn when the scene opens and kept (`SceneCache`, keyed by stage, room and the picture's size). Frames, key presses, the
menu opening and the HUD changing never draw it again. A new window size does not either: the picture is 400 by 240 and the window scales
it like the rest of the viewer; a different picture size would be a different key. Link is not animated because that would mean drawing every
frame.

## When something is missing

A room that cannot be drawn (no stage file, no archive, no room model, no shader program, a model that does not read, nothing drawn) falls
back to the solid stand-in view of `--hud`, with a note on the terminal naming the reason, for example `scene: DungeonCastle1 could not be
drawn; the stand-in view is shown instead.` A texture that is missing, or Link's model, only leaves that piece out, with a note.

## Where it lives

| What | Where |
|---|---|
| Choosing the models, the box, the floor, the drawing and the cache | `src/platform/gfx/cpu_render/scene.{h,cpp}` (library `albw_scene`) |
| Reading the player's files into a room (stage, archive, textures, shaders, Link) | `src/apps/viewer/scene_load.{h,cpp}` |
| `--scene`, the picture under the HUD and the menu | `src/apps/viewer/viewer.cpp`, `viewer_app.cpp` |
| Tests, on a made-up stage and model | `tests/viewer/viewer_tests.cpp` (`vw_scene_*`), `model_maker.cpp`, `byaml_maker.cpp` |

## Looked at

Frames of the three rooms, each with the HUD and with the menu open, were made headless on 2026-12-16 and looked at: the castle's room
(`dgn_Castle1F`: three placed models, 92 meshes, the walls, stairs, banner and pink side carpet right, the center carpet wrong as above),
a field area (`fld_o_00`: the hollow logs, trees and grass, 26 meshes) and the house (`idr_Link`: bed, shelves, oven, table, rug; 28 meshes).
