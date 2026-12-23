# The map page

What the menu's map page shows besides the game's own layout (`Gm_FieldMap`, docs/touch-screen.md): the world map, the Maiamai's and heart pieces' marks, zoom, the
Hyrule and Lorule switch and Irene's bell. The model is `src/platform/ui/map_view.{h,cpp}` (no file read there), the reading is
`src/apps/viewer/map_load.{h,cpp}`, the drawing is `Viewer::draw_map`, and the settings are the `[map]` table of `shared/menu.toml`. Every position and
picture is read from the player's copy when the page is first shown; nothing from the game is in the repo or in this file, which has counts only.
The original's own code for the map, its pins and the bell is mapped in docs/game-menus.md.

## The art

The map is a texture in `World/Layout/MapTexture/Lyt_FieldLight.bch` (Hyrule) and `Lyt_FieldDark.bch` (Lorule), read by `bch_read` and decoded as the
BCH says (ETC1, format 12): **`FieldLLight` and `FieldLDark`, 512 x 512**, and `FieldSLight` and `FieldSDark`, 256 x 256. The code names the two files
at `0x004471F0` and `0x00447218`; the layout has a pane for each size, `P_SampleMapL_00` (512 x 512, under `N_AreaMap_00`) and `P_SampleMapS_00`
(256 x 256, under `N_FieldMap_00`). We draw the large texture at every zoom level. Whether the game uses the small one as its far view is **not checked**.

A 3DS texture is stored from its bottom row up, so the loader turns the rows over (checked by looking: with the turn, the markers sit on land and the
castle is at the middle of Hyrule; no arithmetic depends on it).

## How a world position becomes a place on the map (traced)

The function at **`0x00454CB8`** (924 bytes; its address is in a vtable) is the controller's per-step update of a marker that follows a world position
(its place is kept at +0x80/+0x84, and when the position falls outside the map's window it turns an arrow to point at it, which we do not use). The
position it follows is a copy, made at `0x00455230`-`0x00455240` (function `0x00455170`), of three floats at `[[0x0070FB60] + 0x1C]`, x at +0, y at +4 and z
at +8, into +0xBC and +0xC4 (x and z) of the marker object. The arithmetic at `0x00454CC0`-`0x00454D18`:

```
scale = float at [[this + 0x90] + 0x34]       // the pane's scale
x_map = pane_x + 1.90625 * (x * scale) + (-15)    // vldr s2 = 0x3FF40000 (1.90625), s4 = 0xC1700000 (-15)
y_map = 16 - ( 1.90625 * (z * scale) - pane_y )   // s3 = 0x41800000 (16)
```

`pane_x` and `pane_y` are the float pair at `[[this + 0x90] + 0x1C / 0x20]`: the pane's position, which the controller moves to scroll the map. So, with
the map not scrolled, a world position sits **1.90625 texture pixels per world unit from the map's center, x to the right and z down the screen** (the
layout's y runs up, hence the 16 - ...), times the pane's scale. `N_AreaMap_00` in `Gm_FieldMap` has the scale 0.359 (the box `B_AreaMap_00` is 184 pixels
across and the texture 512: 184 / 512 = 0.359375), which is the whole-world view we call zoom 100%. The object at `[this + 0x90]` being that pane is
**inferred** from the scale and the offsets (+0x1C, +0x20, +0x34 are the pane's translate and scale in the layout object); not checked in the code that
builds the object.

The constant `-15, 16` is `N_Root_00`'s translate in `Gm_FieldMap`; the box on the touch screen is centered at (145, 104) in the page's pixels.
`src/platform/ui/map_view.h` has the numbers (`kMapPxPerUnit` 1.90625, `kMapTextureSize` 512, `kMapBoxSize` 184).

### From a stage to the world

Stage files hold positions inside their stage. The function that spawns a stage's actors, **`0x00279C14`**, adds a vector it is given (stack argument at
`[sp + 0x170]`) to each actor's translation with `Vec3::setAdd` at `0x00279D34`. The course file lists every stage with an origin, `SET` (`NME`, `POS`);
the game's own reader, `0x001BAD4C`, reads it (docs/stages.md). `0x004ABA98` looks the stage's origin up in `SET` by the stage's name (`0x0052A0A0`, called at
`0x004ABCF8`) into +0x5B44 of the object at `0x0070C8E0`, and the stage loader `0x002761A0`, which it calls next, hands that place on: to the rails at `0x002762A0`, and through `0x0027AE98` to the spawner (docs/stages.md, "The game's stage
loader"). The data agrees: the origins are multiples of 16 units and cover the same 8 x 8 grid of 32-unit cells over
-128 to 128 that the game's area lookup at `0x004AD7A0` uses, and every Maiamai's world position, origin plus its place in the stage, falls inside it
(in the drawn frames the markers sit on land, none on water or off the picture).

## The markers

A Maiamai is the actor 127, `ObjKinSta`, numbered 1 to 50 by its first argument, and a heart piece lying in a room is the actor 173, `MojHeartPiece`; which actor an
entry is comes from the game's own table (`src/game/common/entry_actor.h`; docs/stages.md, "How an entry becomes an actor"). For each stage of the world's course that is on the map (below), the
loader reads the stage, takes its Maiamai and heart pieces, and puts each at origin + position (x and z). What lies in a cave, a house or another room off the map is marked at the door of the
field that leads there. The markers are numbered as the data numbers them. Counts, from the player's copy (2026-12-22; `viewer_map_marks` checks them):

| World | Maiamai in the course's table (KST) | Marked in the open | Marked at a door | Heart pieces in the open | At a door |
|---|---|---|---|---|---|
| Hyrule | 50 | 47 | 3 | 7 | 7 |
| Lorule | 50 | 49 | 1 | 6 | 1 |

So all 100 Maiamai have a mark, and all 21 heart pieces the stage files place. Where the game's other heart pieces come from is not traced (docs/stages.md), so they are not marked. Nothing
says which ones are already taken.

A heart piece's mark is a heart, a Maiamai's a small diamond: the shapes tell them apart, not the colors. **What lies behind a door stands in a dark doorway with a light frame**
(`MapMarker::behind_door`), so it is told by shape too. How many heart pieces are marked stands in the map's bottom right corner, beside a heart. At the whole-world view the map's words cover the
marks under them; zooming in moves those marks clear.

### What the original does with the Maiamai (read from the code)

**It marks no single Maiamai.** Its Maiamai view counts them by region. The map page's four states for it are set up in `0x0044BB94` under the names `cState_PrepareKinsta`, `cState_StartKinsta`,
`cState_Kinsta` and `cState_EndKinsta` (`0x0044AAE8` and `0x00449A00`; `0x0044A238` and `0x00448DA8`; `0x00448880` and `0x00446B60`; `0x004494C0` and `0x00448244`). It shows the layout `Gm_KMapLight`
(`0x0046E814`: 9 regions) or `Gm_KMapDark` (`0x00461310`: 7), whichever goes with the field Link is in (`0x00519D74`), and `0x004610A0` fills its text boxes `T_KMapLight_%02d` or `T_KMapDark_%02d`: one
number for each region, asked of `0x00582130`, which reads the counters the course's reader made from `KST` (`0x001BB788`). `0x001BAD00` takes one off when a Maiamai is rescued, and at 0 the
box plays its `Full` animation. So the three Hyrule Maiamai that lie behind doors have no place of their own on the original's map either: No. 17 counts in region 2, No. 29 in region 3 and No. 47 in
region 7, each the region of the field stage its door is in, by the other Maiamai of those stages.

Single marks are ours, then, and so is the place of one behind a door. Which rooms are off the map is the game's own rule for Link's mark:

### What lies in a cave or a house

**Which rooms are off the map.** The step of Link's mark, `0x00455170`, takes his place only in a room of kind 0 (Hyrule's field) other than 0x21, 0x25, 0x26 and 0x28 to 0x2C, or of kind 1 (Lorule's) other than 0x26
(`0x0045518C` to `0x0045520C`; ours is `albw::mapLeavesOut`). In every other room the mark stays where Link last was in the field, which is the door he went in by. Four stages the
courses do list are among the nine rooms (`FieldLight34`, `38` and `39`, and `FieldDark39`), so a stage's place in the course is not enough to put it on the map.

**Where a door leads.** A door, a cave's mouth and a field's edge are all the actor 359, `AreaChangeScene`. `0x0052138C` (`albw::exitRoom`) reads where it leads from its entry: the kind of room (`ARG` 10), the
number in the kind (`ARG` 11) and the entrance to come in by (`ARG` 0, -1 for none). The kind and the number are a row of Mapdata.byaml's `scene` list, which names the stage; the entrance is the
`System` entry with `ID` 7 of that number. The files alone settle it: no save flag or other table is read there.

**Several doors.** A cave may be reached by more than one door, and nothing in the files says which one reaches a thing inside. The mark goes to the door whose entrance is nearest to the thing in a
straight line, among those that come in no lower than it, for Link can drop from a ledge but not climb one; with none so high, among all. This rule is ours. The doors of one cave lie at
most about 17 world units apart in the player's copy, half a field stage, so a wrong pick is a near miss. **Not checked**: that the door picked is the one a player must use.

**Caves behind caves.** Only doors of the field are followed. In the player's copy every room with a Maiamai or a heart piece has one, so nothing is lost; a thing that could only be reached through a second room
would get no mark, and the count under the world's name would say so.

**Rupee Rush.** No. 29 of each world lies in the copy of the field that the Rupee Rush game is played in (`FieldLight45` and `FieldDark39`, copies of `FieldLight23` and `FieldDark23`), and no door leads there: the man who
runs it (`NpcGameGiriGiri` 476, `NpcGameGiriGiriUra` 477) sends Link himself (`0x0037282C` to `0x0037289C`, `albw::rupeeRushRoom`). Both are marked at the man. Lorule's course does give `FieldDark39` a place, but
it is one of the nine rooms the map leaves out, so the original's map never uses that place, and ours doesn't either.

**Every marker shows as not rescued** (white). The save link, which flag or bit holds a rescued Maiamai, is not found yet (docs/stages.md); the marker's
`rescued` field is there for when the collection code is ported, and shows gold. The positions are read at run time and not kept anywhere.

## Zoom, pan, the world switch and the bell

- **Zoom:** the whole world (100%), then the levels of `zoom_percent` in `menu.toml` (200% and 400% by default); the numbers are ours. The buttons are
  ZR in and ZL out (`zoom_in_button`, `zoom_out_button`) and the **Zoom** button under the map, which steps in and, past the last level, back to the whole
  world. The numbers show beside the world's name once zoomed.
- **Pan:** while zoomed in, the right stick moves the view (`pan_speed` map texture pixels a step at full push, a dead zone of a quarter of travel); the
  view never leaves the texture (`MapView::pan_limit`). Zoomed out, the right stick turns the menu's pages as on every page. The view does not follow the
  focus.
- **Marks:** Y (`maiamai_button`) or the **Marks** button shows or hides the Maiamai's and heart pieces' marks; the Maiamai's numbers appear once zoomed in.
- **World:** X (`world_button`) or the **World** button switches Hyrule and Lorule.
- **Irene's bell:** the **Irene's bell** button shows its name and does nothing else; the warp code does not exist yet (`bell_button` is empty).
- The four buttons are navigation targets of the page, reached with the d-pad like the layout's own, and A presses the one with the highlight.
  They are drawn by the viewer under the map (the layout has no such buttons); their words are in `strings.csv`.

## What is not done

- Rescued state (the save link), following the focus, and the small texture as a zoom step.
- The original's own Maiamai view (a count for each region: above), the weathervane map, the pins and the player's own marker on the map.
