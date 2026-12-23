# How the game sets up its lights

For ALBW-59, with the renderer design (ALBW-32, option A in `docs/platform-replacements.md`) in mind. Research only:
addresses, names and counts. Addresses are the USA build's (code base 0x100000). "Read" means a disassembly of
`code.bin` was read for this note; "from albw-native" means its `native/sdk/light.c` header and code said so and the
address was matched against our binary but the function body was not read here (note #829). "Ported" means decompiled by hand
and compared with the original by a test (`docs/ported.tsv`). The registers and their
meanings are in `docs/lighting.md`.

## What was found, in short

1. **No material writes a lighting register** (ALBW-58: 0 of 16,561 materials). Every lighting register is written by
   game code, in two groups: the **environment** (enable, ambient, light count, the two config words, the light slot
   map, and every light's colors, position, spot direction, flags and attenuation) and the **tables** (the six
   per-material tables and the sixteen per-light ones).
2. **The table data is not computed in code.** It is ready-made command words stored in the BCH files' LUT sections
   (118 files, 121 sets); the game copies them into the command list. Only the table *select* writes (`0x1C5`) and
   the zeroing of the first seven tables at start-up come from code.
3. **The lights come from BCH light sections** in `World/Environment/LightSet/*.bch` (204 of 207 files read, 230
   lights). They go into light-set objects the game keeps in memory; the register words are built from those objects
   each time a lit material is bound.
4. **A material's "light set 0, 1 or 2" is an index** into an array of those light-set objects (stride 0x278 bytes).
5. **Fog is separate code** (a different writer for registers 0xE0, 0xE1 and the 0xE6/0xE8 density table).

## The writers (each read unless marked)

| Address | Evidence | What it writes | Called from |
|---|---|---|---|
| 0x5626C0 | ported | Environment: `0x8F` (1 if any light enabled), `0x1C0` global ambient (3 bytes at object +0..2), `0x1C2` light count - 1, `0x1C3` config 0, `0x1C4` config 1, `0x1C6` (1 when no light is enabled), `0x1D9` slot map (4 bits per enabled light, the light's number). Optional leading 4-word block with header `0x00200080` when the third argument is nonzero | 0x5655D0, 0x565B8C (and the same writer's output is cached by 0x564C14) |
| 0x562930 | ported | Loops the 8 light objects, calls 0x562978 for each enabled one | 0x5655D0, 0x565B8C |
| 0x562978 | ported | One light: 12 words at `0x140 + 0x10 * id`: specular 0, specular 1, diffuse, ambient (RGB bytes packed 10/10/10-bit style), position x/y, z, spot direction x/y, z, a zero word, flags (directional, two-sided, geometric factor 0 and 1), distance bias, distance scale (the last two are 20-bit floats stored in the light object) | 0x562930 |
| 0x562A88 | ported | One light's four color words only (`0x140`–`0x143`) | 0x565D80 (twice) |
| 0x3CBC1C | read; also matched in upstream's `src/work8` | Lighting off: `0x8F` = 0, `0x1C6` = 1 (optional leading `0x00200080` block) | 0x3CBF44, 0x3F9B70, 0x564C14, 0x5655D0, 0x565B8C |
| 0x565A10 | ported | The three table-input words of a material: abs (`0x1D0`), inputs (`0x1D1`), scales (`0x1D2`), copied from the material's 0x18-byte block (material parameters +0xA8) with the spot table's input and scale taken from the light set (+0x19C, +0x19E) and the absolute flags rebuilt from the six sampler objects (and +0x19D for the spot table); then for each of the material's six samplers: a `0x1C5` select write (values 0x000, 0x100, 0x300, 0x600, 0x500, 0x400 from a table at 0x6A851C: tables D0, D1, FR, RR, RG, RB) followed by the sampler's data words copied into the command list by 0x3CC090 | 0x564C14, 0x5655D0, 0x565B8C |
| 0x565904 | ported | For each of the 8 lights of the light set: select `0x1C5` = `0x800 + 0x100 * n` (spot table n) then its data, and `0x1000 + 0x100 * n` (distance table n) then its data, each only when the light set holds a sampler for it (set +0x238 + 4n spot, +0x258 + 4n distance) | 0x1708A0 |
| 0x564DA0, 0x565D80 | ported | The material's color times each light's color (diffuse, ambient, both speculars), stored in the light objects before 0x562978 reads them | 0x5655D0, 0x565B8C (0x564DA0); 0x565204 (0x565D80) |
| 0x5655D0, 0x564C14, 0x565B8C | ported | The three "bind a material with lighting" paths: unlit (0x3CBC1C), or lit (0x565A10, then the environment from the cache or rebuilt, then the lights); 0x5655D0 rebuilds when its cache flag (state bit 0x80) is clear, 0x565B8C always rebuilds, 0x564C14 never does. Each ends by copying the material's own command blobs | 0x1708A0 (all three), 0x518694 (0x5655D0 and 0x564C14) |
| 0x3FC2F8 | read in upstream's `src/work8` | Calls the per-eye light-position block of the material's light set (the 3DS draws two eyes) | 0x1708A0 |
| 0x56497C | ported | The depth offset (`0x4E`) of a material, written next to the environment | 0x5655D0, 0x564C14, 0x565B8C |
| 0x592430 | read | The GPU's start-up state, a long fixed command list. For lighting it writes the seven first tables' zeroing (a select write `0x100 * k` for k = 0 to 6, then 256 zero words in eight-word writes) and one `0x140` write | 0x592354 |

0x1708A0 (2,092 bytes) is the draw driver all three bind paths come from; it is itself called from 0x170328,
0x171510, 0x3308E0 and 0x330B40 (callers from `analysis-output/edges.txt`).

### The light objects: who fills them

| Address | What | Called from |
|---|---|---|
| 0x567904 | A light resource into light set slot: enabled, spot (sampler, input, scale, absolute), distance attenuation (scale = 1 / (end - start), bias = -start * scale, stored as 20-bit floats), two-sided flag, the four colors | 0x270A78, 0x270D04, 0x2FEB78 |
| 0x567734 | The light's position or direction and spot direction into the view space, as 16-bit floats and 1.11 fixed words, into the light object | 0x270A78 |
| 0x567AFC | The same for both eyes, plus the light set's per-eye position table | 0x270D04, 0x2FEB78 |
| 0x270A78 (244 bytes) | Loops a light-set resource's lights, calling 0x567904 then 0x567734 for slot (base + i); has an option to override the light position | 0x16C058 |
| 0x270D04 | The two-eye version | 0x16AAAC, 0x16B990 |
| 0x2FEB78 | Another two-eye caller | 0x26FB60 |

These sit in the code around 0x16B2E4–0x16CEA0, which also holds the loading of `World/Environment/LightSet`
(string at 0x16B40C and 0x16CDD0 used from the functions at 0x16B2E4 and 0x16C9B0), a `LightHeap` and
`cmn_eflight.bch` (0x16CDAC, 0x16CDB8; both used from 0x16C9B0). What each of the callers 0x16C058, 0x16AAAC,
0x16B990 and 0x26FB60 is (scene, effect or actor): **not checked**.

## A material's lights, step by step

How a mesh's material gives its lights to the GPU, as ported in `src/game/graphics/mesh_lights.cpp`. The state here is the material's own
(0x154 bytes, docs/bch.md); the row is the one of the lights' buffers it names (+0x20).

**Whether it is lit** is bit 0 of the state's flags. Without it, lighting is turned off (0x3CBC1C) and the depth offset written, straight
into the list being made. With it, the tables come first (0x565A10), then one of two things:

- **The list still holds** (bit 7 of the flags, or always from 0x564C14): it is called again. A light may have moved since it was made, so
  for each light that is on its place (registers +4 and +5 of the light) and its direction (+6 to +8) follow, straight into the list.
- **It is made anew** (0x5655D0 with bit 7 clear): the colors (below), the material's switches into the row, then a list of the lighting
  state, each light and the depth offset, in one of the state's two work arrays (+0x14, chosen by +0x1C), and that list is called. Bit 7 is
  set, bit 8 cleared.

Last come the lists the file has for the material: its parameters' (+0xC8), its own (+0x10) and one for each of its three textures.

**The colors** (0x564DA0). A light has four in the row (from +0x1B4, 16 bytes a light) and the material's state five (+0x3C to +0x4C): the
first is what the material gives off by itself, the others go with the light's four. Each is a byte times a byte with the low eight bits
dropped, so white times white is 254, not 255. With bit 4 of the parameters' +0x06 the light's fourth color is taken as it is. The color with
no light on it is the material's own plus the row's (+0x234) times the state's second, held at 255.

**The switches** the material gives the row: bits 0 to 4 of the parameters' +0x06 to the lighting state's +0x18D to +0x191, bits 5 and 6 to
each light that is on (its bytes 2 and 3), +0xA4 (its low four bits) to +0x184, +0xA5 to +0x185, +0xA6 to +0x187 and +0xA7 to +0x188.

**The depth offset** (0x56497C) is the parameters' +0xC4, given with bit 5 of the state's flags; without it, 0 is written. The format word
(+0x50 of the lights' buffers) has the depth's bits in bits 24 to 30. An offset of 0 writes the word's low 24 bits, or 0 with bit 31 set. Any
other is divided by the farthest depth those bits hold; with bit 31 clear it is also times 128 and the distance between +0x58 and +0x5C, and
taken from +0x58. A NaN isn't 0, so it goes through the sum.

**The room for a list** is 76 words. A list is 18 words, 14 for each light, 2 for the depth, then padding and an end, so three lights fit (64
words) and four don't (80). A longer one runs on over the list after it: the state's second, or the next material's first. That one's words are
then lost until it is made again, and the last list of a model runs on past the block. `docs/fixes.md` says what ours does there. Whether a
material in the game ever has four lights on at once: not checked.

## The environment's two config words (from the read of 0x5626C0)

All of this is built from bytes in the light-set object; where each byte is set (the material's flags, the scene) is
in 0x5655D0, 0x565B8C and 0x564DA0.

- **Config 0 (`0x1C3`):** bit 0 set when any of +0x189, +0x18A, +0x18B is nonzero; the Fresnel selector (+0x185) in
  bits 2–3; the table configuration number (+0x184) in bits 4–7; bits 16, 17, 18, 19 from +0x189, +0x18A, +0x18C,
  +0x18B being nonzero; the bump texture (+0x188) from bit 22; the shadow texture selector (+0x186) from bit 24;
  clamp highlights (+0x18E) bit 27; bump mode (+0x187) from bit 28; bit 30 ("bump renormalization off") set only when
  the bump mode is nonzero and +0x18D is zero; bits 31 and 10 always set.
- **Config 1 (`0x1C4`):** starts from the constant `0xFF04FFFF` (bits 0–15, bit 18 and bits 24–31 set), with bit 16 set
  when +0x18F is zero, bit 17 when +0x190 is zero, bit 19 when the Fresnel selector (+0x185) is zero, and bits 20–22
  when +0x191 is zero. For each of the 8 light objects whose enable byte is set, bit *i* (shadow) is cleared when
  +0x17C + *i* is set, bit *i* + 8 (spot) when +0x16C + *i* is set, and bit *i* + 24 (distance attenuation) when
  +0x174 + *i* is set, *i* being the light object's number.
- **Slot map (`0x1D9`)** and **light count (`0x1C2`)** are built from the eight enable bytes (+0x164..+0x16B): the
  enabled lights are packed in order, so light *n* of the hardware is the *n*th enabled light of the set.

The bit positions above are the ones `docs/lighting.md` lists for `0x1C3`, `0x1C4`, `0x1D0` and `0x1D9`; the code's
shifts were compared with that table field by field.

## Where the table data comes from

- **The BCH LUT section** (content section 4 of the BCH header): each entry is a named *set* of samplers. The data of a
  sampler is a block of 260 words (a length of 0x104 in the LUT entry): 256 table words under one write to the table
  data port `0x1C8` (header `0x0FFF01C8`: all four bytes, extra count 0xFF), then a short tail of two words, the
  second a header for register `0x23D` (what that write does: not checked). The blocks are already in command-word form, 12 bits of value and 11 of step plus a sign as
  `docs/lighting.md` describes, so the game copies them (0x3CC090) and the platform layer would decode them.
- **Count in the dump (3,164 BCH files read; 7 are of versions 6 and 8, not read):** 118 files have a LUT section,
  121 sets in all, 23 distinct set names: the largest by use are `Lut_Field_WaterFall` (29), `Lut_Water_dgn` (12),
  `Lut_dgn_Lava` (12), `Biri.MaterialLutset` (11), `Lut_Water_dgn_Ford` (9), `Stal.MaterialLutset` (8),
  `Peace.MaterialLutset` (7), `Lut_Water_dgn_Flow` (6). The rest (15 names) have 1 to 4 sets each (the `*.MaterialLutset`
  names of creatures and objects, `Lut_Cave_Zora`, `Lut_Jack`, `Lut_Jack_Step`, `Lut_Sages_Place`, `IceBlock`).
  What each set encodes is not named by the files: the table's role comes from the slot a material puts it in
  (ALBW-58: five named slots in 15,449 materials).
- **Light sets have almost no tables of their own:** of 230 lights in the LightSet files, one has a spot sampler and one a
  distance sampler. 137 lights have the distance-attenuation flag set and **no** distance sampler (see the questions).
- **Computed in code:** the first seven tables are zeroed at start (0x592430), and the fog density table (below) is
  computed from floats at 0x3CC288. The lighting tables themselves are not.

## What "light set 0, 1 or 2" selects

A material carries a light-set number (ALBW-58: 0 in 13,289 materials, 1 in 535, 2 in 2,737). The material's state
holds it as a 16-bit value at +0x20, and every function above uses it the same way:
`environment array[0] + number * 0x278` (verified in the arithmetic of 0x565904: `15 n + 64 n`, times 8). Each such
object holds the light environment (+4: ambient, up to 8 light objects of 0x2C bytes, the flag bytes listed above,
the table configuration bytes), the colors (+0x1B4), the per-eye bookkeeping and the spot and distance sampler
pointers (+0x238, +0x258). albw-native's header says the array holds 51 such objects: **not checked here**. So 0, 1 and 2
are three of those slots; which scene content fills which slot (0x270A78 takes the slot number as an argument) is
**not checked**; the three counts above are the only evidence of how often each is chosen.

## The light data in the dump

`World/Environment/LightSet`: 207 files, of which 204 were read (three are BCH versions 6 and 8, which the reader
does not take; `SceneEnv.byaml` names 175 of the 207, see `docs/assets.md`). Each read file has one light section:

- **Lights per file:** 199 files hold 1 light, `bg_dgn_Dark` holds 2, `darkness_field_dark`, `cmn_darkness` and
  `darkness_DarkBoss` hold 5 each, `cmn_eflight` holds 14. 230 lights in all, all enabled, none disabled.
- **Types** (byte at +0x28; the code treats 9 as directional, 11 as spot and everything else as positional):
  type 9: 91, type 10: 138, type 2: 1, type 11 (spot): 0.
- **Flags** (+0x2A): 137 lights have the distance-attenuation bit; none has the two-sided bit; none has other bits.
- Only the `cmn_eflight` set holds more than the hardware's 8 lights. How the game uses the extra six: **not checked**
  (the loop at 0x270A78 takes a base slot, so the 14 may be spread over several light-set objects).

Outside the LightSet folder there are no light sections (2,953 other BCH files read, 0 with lights) and 20 files with
a fog section, one fog each.

## Fog (not the same code)

- **0x565130** writes the fog mode and color: `0xE0` (value 5 when the fog's first flag byte is set, with bit 16 from
  the second flag byte) and `0xE1` (a 24-bit color from the fog entry), then, when the entry's first byte is set,
  copies a 0x210-byte block (the density table commands) from the entry. Fog entries are 0x218 bytes each (material
  fog index times that) and the function is called only from 0x1708A0.
- **0x564B90** writes a fog entry from a fog's record in its file: a byte for the shape (+0x28), the second flag (+0x29 bit 0),
  the color (+0x2C) and three floats: where the fog starts and ends (+0x30, +0x34) and its density (+0x38). It turns the entry on.
- **0x504804**, before that, can keep a fog at two heights of the world instead of two distances from the camera. The first time it
  notes how high the camera's middle line is where the fog starts and ends. From then on, wherever that line comes down (or up) to each
  height is the fog's new start or end; one it doesn't come to is left as it was, and a line that lies at the height gives 0. It works
  only on an entry whose +0x10 is not the lowest float there is. The entry is made with that float, and none of the functions that
  name the fogs' holder (0x0070B9E8) sets another, so the game's own fogs are never kept this way.
- **0x3FBEE8** makes the curve: how much of a model's own color is left at 128 depths, the first at 0 and each 1/128 nearer
  to -1. The distance of each comes from the inverse of the camera's projection. Up to the start it is 1. Then, with `d` how
  far along it is from start to end:

  | Shape | Left | Past the end |
  |---|---|---|
  | 0 | `1 - d` | 0 |
  | 1 | `exp(-d * density)` | 0 |
  | 2 | `exp(-(d * density)^2)` | 0 |
  | 3 | as 1 | goes on |
  | 4 | as 2 | goes on |

  The player's 20 files have shape 0, but for `cave_LiftDark`, which has shape 1, and all have a density of 1.
  A start and end that are the same give 1 up to there and 0 past it, in every shape with a density above 0.
- **0x3CC288** turns the curve into words: write index `0xE6` = 0 and data `0xE8` (the first word, then 127 more under the header
  `0x07FF00E8`). Each has 11 bits of the value, held under 1, and 13 bits with a sign of the step to the next, in 2048ths, held from
  -2 to just under 2. A NaN or an infinite number is 0 in both.
- **0x3CBF44** (called from 0x2C2610) and the hits at 0x26EB74, 0x2E39E8, 0x401160, 0x401E44, 0x402110, 0x41F970,
  0x518694 and 0x563918 also write `0xE0`; they are other state writers, not read here.
- **Material fog index:** 0 in 16,436 materials, 1 in 125 (ALBW-58). Entry 0 and 1 are
  the place's two fogs (below).
- Ours: fog.cpp, and `giveFog` in mesh_material.cpp. startup_fog compares the entries with the original's, on every fog of the
  player's and on made-up ones, and what is told to our renderer with the words.

## A place's light

Ported in `src/game/graphics/place_light.cpp` (ALBW-391). A room gets its light from `World/Byaml/SceneEnv.byaml`: which light
files, background lights, fogs, colors and filter it uses. Its entries go by the names of the rooms in `Mapdata.byaml`, and each says what it is for with one key:

| key | the entry is for | example |
|---|---|---|
| `cmn` | everywhere: the file's "Common" | |
| `crs` | a kind of place: the room's name without the number at its end | `CaveDark` |
| `stg` | one stage: the room's name | `CaveDark5` |
| `obj` | an area inside a stage, by the numbers in its "areaId" | `CaveDark10` |

Names with "_SW" at their end are changes that come and go with the game's flags: the same keys, and in "sw" the flags that turn them on.

**Once a scene** (`0x00271494`, all of it in `0x0016AF1C`): two light files that every place shares are read, `gt_common.bch` and `cross_info_f.bch`, and given to the color sets
48 and 50. The title reads `title_triforce.bch` in place of the first, and the credits `staffroll_picture.bch`: the engine's +0x25 says which it is.

**For a new kind** (`0x002722F8`): the lights are turned off, everything read for the last kind is forgotten, and the kind's own entry is read, then its "_SW" ones. The title's
first room gets no "_SW" ones. The filters' heap is emptied (`0x00270114`). With a cutscene in kinds 8 and 0x26, or with the byte `+0x5D` set by the last kind's end
and the byte at +0xC0 of Link's part, the filters change (`0x00270954`, `0x002707A4`); what that looks like in the game is not checked.

**For a new stage** (`0x0027170C`), in this order:

1. The last stage's "_SW" entries go, the kind's stay; then the stage's own entry and its "_SW" ones are read.
2. The lights are cleared (`0x0016B1B8`): 48 color sets and their rows of the GPU's lights as they were at the start, and the areas' entries given back. Of the two
   "LightHeap"s the other one is emptied for the new stage, so what the last stage had is still in memory while the new one is made.
3. Each area gets an environment (`0x002714A4`): one for each `obj` entry, and one for each different "sw" among the "_SW" ones. Two "_SW" entries of the same kind, with
   the same first two numbers in "sw" and the same areas in any order, share one (`0x00272128`), and the later one's values stay.
4. An entry in the lights is made for the stage as a whole (its number -1) and for each of those areas (`0x0016A91C`, up to 8), and `0x00270E38` gives each its
   lights ("An area's lights", below).
5. The two fogs: the stage's own if its file is there, else the kind's, else the common one (`0x0050419C`). A fog is kept by its name and which of the two it is.

**When a stage is dropped** (`0x002738C0`, `0x0016C710`): the lights fade out and everything step 2 clears is cleared but for the GPU's rows and the heaps. Asked to keep
them, it copies the six color sets shown to +0xDAC first and holds on to the lists of lights they use. **When a kind is dropped** (`0x00271360`) the counts go to 0
and the filters' heap is emptied.

**A dark place** has "isdark" in its entry; then "dlgt" names the light file of what glows there, `cmn_darkness.bch` when it names none, and with "darkbgsp" the
fourth of its color sets is left out while the place is at its darkest.
Only the stage's, the areas' and the "_SW" ones read these; a kind's own entry can't make a place dark.

The test (startup_place_light) takes every room of the player's Mapdata that has an entry of its own, and one room for each kind that has one, through all of this, one place after
another. "DungeonGanon5" and "EnemyAttack" are in the file but no room's name leads to them; who reads them is not checked.

## An area's lights

In `src/game/graphics/area_lights.cpp` (ALBW-406). `0x00270E38` gives an area of a place, or the place as a whole (-1), what it is lit by: six color sets, each with
the lights of one file, and one ambient color for all of them.

| set | the entry's key | |
|---|---|---|
| 0 to 2 | `ch0`, `ch1`, `ch2` | characters |
| 3 to 5 | `bg0`, `bg1`, `bg2` | backgrounds |

- **For each set** the area's own file is taken; with no name there, or no file of that name, the stage's, then the kind's, then the common one. With none of them the
  area has no such set. **The ambient color** goes the same way: the first of the four whose entry has an "amb". With none it is black.
- **A change of the stage's or the kind's own** (an "_SW" entry that is no area's) stands in the place of the one it changes while its own lights are given, and only then.
- **A file is read once** for all the areas that use it (`0x0016C588`): the lights keep up to 32 lists, found by the file's name.
- **Lights that shine from a place** (kind 10 in the file; the other kind the player's files have there, 9, shines from a direction) need to know where: such a set goes on the
  list of the entry's object at +0x24 (docs/render-task.md, "Where an area's lights shine from"). Sets 0 to 2 take the environment's "isfixed_ch" there, set 3 its "isfixed", and sets 4 and
  5 the place that follows Link. In the fifth room of kind 3 (`IndoorDark5`) set 4 takes "isfixed" as well.

The test (startup_area_lights) makes rooms of the player's ready whole: a field, the title's room, caves with and without areas, IndoorDark5, and dark ones of each sort.

## A dark place

A dark area's sets 0, 2 and 3 are not lit by those files but by one light of its own, black all around (`0x001B7070`). Its file has five lights, and the object at +0x20 of the
area's entry lets one of them shine, by how much light there is:

| level | light | the one that shines | how far off it is | how fast it follows |
|---|---|---|---|---|
| 0 | L0_K0 | no light counted, no item 0xC | 2.0 | at once |
| 1 | L0_K1 | with item 0xC | 0.6 | at once |
| 2 | L1_K0 | one light counted | 0.6 | at once |
| 3 | L1_K1 | one counted, and item 0xC | 0.6 | at once |
| 4 | L2 | two or more | 5.0 | a tenth of the way each frame |

- **The lights counted** are those added to the object's +0x164 since the last frame, by `0x0016BAF8` (not ported; what calls it is not checked). **Item 0xC** is looked for in
  three places of the Player (+0x694, `0x0052E5E4`). It is probably the lamp ("K" for kandelaar, its name in Japanese); not checked.
- **A change of level takes 120 frames** (`0x0039A96C`), and one frame when the area is new. In that time the light that shines moves toward the level's own light, and the
  ambient color of the area's sets toward the level's color in the environment's list "damb" (`damb0`, `damb0k`, `damb1`, `damb1k`, `damb2`). Each frame's step starts from where
  the last one got to, by the share of the whole time that has passed, so most of the change is over well before the 120 frames are.
- While Link has item 0xC, the light doesn't wait for him on stairs or after a landing (+0xFA9 and +0xFAA of the lights are cleared each frame).
- A dark area whose "dlgt" isn't among the files is tried again as the stage's; if that isn't dark either, it is lit like any other.

## What it means for option A (ALBW-32)

Option A replaces the builders and the command-list copies and never reads register words. For lighting that gives:

- **Calls the platform layer replaces** (each records a structured operation instead of words): 0x5626C0 (environment),
  0x562930 / 0x562978 / 0x562A88 (lights), 0x3CBC1C (lighting off), 0x565A10 (the three input words and the six
  table binds), 0x565904 (spot and distance tables), 0x3FC2F8 (per-eye positions, dropped on one screen),
  0x56497C (depth offset), and the three bind paths 0x5655D0 / 0x564C14 / 0x565B8C at their register writes; for fog
  0x565130 and 0x3CC288. These are exactly the functions albw-native replaced; every one of those addresses was found
  here in our binary, 0x5626C0, 0x562978, 0x562A88, 0x565A10, 0x565904 and 0x3CBC1C by reading them.
- **What stays game code:** the light resources into the light-set objects (0x567904, 0x567734, 0x567AFC, 0x270A78,
  0x270D04, 0x2FEB78), the color products (0x564DA0, 0x565D80), the choice of set and the bind decision (state bits,
  the cache flag), all float packing into hardware formats (the platform layer needs the floats; albw-native keeps a
  side table of the unpacked values, because the packed words lose precision: the position as 16-bit floats, the spot
  direction as 1.11 fixed, the distance bias and scale as 20-bit floats).
- **The cut can be made at the objects instead:** all inputs of the environment writer are fields of one light-set
  object (about 0x278 bytes) and its light objects. A renderer that reads those fields (with the unpacked floats
  recorded when they are filled) needs no register words at all and no change to the filling code.
- **The table data** is read from the BCH LUT sections by the loader (ALBW-45's reader), as 256-entry value and
  step arrays; the game's copy of the command words (0x3CC090) is replaced by a bind of the decoded table.
- **Counts that size the renderer:** at most 8 lights per environment (230 lights in the files, 14 in one), seven table
  slots plus 8 spot and 8 distance tables per environment, at most six material tables per bind, 23 distinct table
  set names in the dump.

## What cannot be settled without running the game

1. How often the environment writers run (per material bind per frame, by the cache flag): needs a run with a counter.
2. Which scenes fill light sets 0, 1 and 2, and how many of the (not checked) 51 slots a scene uses.
3. What the 137 lights with the distance bit but no distance table do on the hardware: the select write for table
   `16 + n` is skipped, so the table keeps its last upload or its power-on contents. The zeroing at start-up covers
   only tables 0 to 6, not the spot (8+) or distance (16+) tables.
4. How the 14 lights of `cmn_eflight` are spread over the 8 hardware slots.
5. Whether the two-eye callers (0x270D04, 0x2FEB78) matter to a one-screen renderer beyond the left eye: the second
   eye's positions are used only by the other eye's draw.
6. What the two-word tail after each table block (the second word's register number is 0x23D) does: not checked.
7. The hardware questions in `docs/lighting.md`.
