# The map page

What the menu's map page shows besides the game's own layout (`Gm_FieldMap`, docs/touch-screen.md): the world map, the Maiamai's and heart pieces' marks, zoom, the
Hyrule and Lorule switch and Irene's bell. The model is `src/platform/ui/map_view.{h,cpp}` (no file read there), the reading is
`src/apps/viewer/map_load.{h,cpp}`, the drawing is `Viewer::draw_map`, and the settings are the `[map]` table of `shared/menu.toml`. Every position and
picture is read from the player's copy when the page is first shown; nothing from the game is in the repo or in this file, which has counts only.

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
entry is comes from the game's own table (`src/game/common/entry_actor.h`; docs/stages.md, "How an entry becomes an actor"). For each stage of the world's course, the loader reads the stage,
takes its Maiamai and heart pieces, and puts each at origin + position (x and z). The markers are numbered as the data numbers them. Counts, from the player's copy
(2026-12-16):

| World | In the course's table (KST) | Placed on the map | Not placed |
|---|---|---|---|
| Hyrule | 50 | 47 | 3: one each in `FieldLight45` (a field stage the course does not list), `CaveLight28` and `IndoorLight2` |
| Lorule | 50 | 50 | 0 |

The three Hyrule ones are **left out, not traced** (ALBW-105). What was searched, 2026-12-16, on the player's copy:

- The Hyrule course's `SET` lists `FieldLight1` to `FieldLight40` and nothing else: none of the three names is in it. Its `ICN` (43 map icons, each a position, a
  small argument list and sometimes a location-name message) holds no stage name either; what its argument numbers mean is not traced, so no icon is tied to a stage.
- `Mapdata.byaml`'s `scene` rows (the list the room music reads, docs/sound.md) name the three but give no position: `FieldLight45` is a field-kind scene
  numbered 44 in its kind that the data describes as a special room (a shop), `IndoorLight2` is the magic shop's interior (the course's `ICN` has an icon with
  the magic shop's location name, but nothing links that icon to the stage), and `CaveLight28` is a cave passage. Its `numeric` list does not hold their names.
- The marker code (`0x00454CB8`, above) takes the position of the object it follows; it holds no per-stage offset, and no caller that chooses a stage's
  offset was found among the ones looked at (`0x00455170`, `0x00279C14`). Not every caller was read.

An origin for an interior stage would be a choice of ours (for example the icon of the building above it), which is fitting by eye, so nothing is placed.
The page says "47 of 50 Maiamai" for Hyrule.

**Heart pieces.** The stage files place 21. The map marks **7 in Hyrule and 6 in Lorule**; the other 8 lie in cave stages, which neither field's course lists, so like the three Maiamai they
have no place on it. Where the game's other heart pieces come from is not traced (docs/stages.md), so they are not marked. Nothing says which ones are already taken. A heart piece's
mark is a heart, a Maiamai's a small diamond: the shapes tell them apart, not the colors. How many heart pieces are marked stands in the map's bottom right corner, beside a heart. At the whole-world
view the map's words cover the marks under them (in each world, one heart piece under the world's name); zooming in moves those marks clear.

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

- Rescued state (the save link), the three unplaced Hyrule Maiamai (searched, not traced: above), following the focus, and the small texture as a zoom step.
- Kingdom maps, the weathervane map, the pins and the player's own marker on the map.
