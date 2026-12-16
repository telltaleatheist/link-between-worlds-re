# The CPU renderer

`src/platform/gfx/cpu_render/` draws one model on the CPU, headless, through the references we already have: the vertex shader
interpreter, the PICA200 combiner, fragment lighting and the texture decoder. It is the picture a GPU renderer must match. Nothing
here is called by the game yet and no game byte lives in the code: the player's own files are read at run time by the caller.

| File | What |
|---|---|
| `raster.h`, `raster.cpp` | Clipping, viewport, fill rule, depth, perspective-correct varyings: one triangle in, covered pixels out |
| `cpu_render.h`, `cpu_render.cpp` | The sampler, the output merger, the fragment stage, the camera, the vertex stage (uniforms and outputs) and `draw_mesh` |
| `tests/gfx/cpu_raster_tests.cpp` | Made-up triangles (ledger tests `craster_*`) |
| `tests/gfx/cpu_render_tests.cpp` | Sampler, merger, camera, uniforms, fragment stage, and a made-up skinned, textured, lit quad through the game's vertex shader (`crender_*`) |

Sources: the rules below were written from the Azahar (Citra) software rasterizer, read and not copied (GPL, `sw_rasterizer.cpp`,
`sw_texturing.cpp`, `sw_clipper.cpp`), and albw-native's `h3d.c` and its notes (read, not taken; EU build, so its addresses are not ours).
3dbrew was not read for this story: **not checked**. Where a rule comes from neither a source nor a measurement it says "choice".

## The pipeline

1. **Vertex stage.** For each sub-mesh, `fill_uniforms` builds the shader's constants, bools and integers; each index is read once (`bch_model`),
   its attributes go to the inputs `v0`..`v8` by semantic, the mesh's own vertex shader program runs in the interpreter (`shader::run`, 24-bit
   float rounding), and `vertex_from_outputs` turns the output registers into a clip-space vertex plus 18 varyings by the entry's output table
   (type 0 position, 1 normal quaternion, 8 view vector, 2 color, 3 and 4 texture coordinate 0 and its w, 5 and 6 sets 1 and 2).
2. **Rasterizer** (`rasterize_triangle`), per triangle, then fan-triangulated polygon:

| Rule | What we do | Source |
|---|---|---|
| Clip planes | x and y against -w and +w, z against -w and 0 (the PICA's depth range), and w >= 1e-5; Sutherland-Hodgman, every varying clipped along | Azahar's clipper (same planes), the w plane is ours (choice) |
| Screen position | ((x / w + 1) * half width, (y / w + 1) * half height) plus the viewport corner; the 3DS's own quarter turn of the screen is not in our projection | Azahar |
| Fixed point | each coordinate rounded to 12.4 (1/16 pixel), saturated to 0 and 4095.9375; coverage uses those integers only | Azahar |
| Pixel centers | x + 1/2, y + 1/2 (the sample at 16x + 8) | Azahar |
| Fill rule | inside all three edges; on an edge, covered unless it is a right edge or a flat edge with the third vertex below (biased by one unit of area): two triangles that share an edge never both own a pixel | Azahar |
| Interpolation | varyings as value / w and 1 / w linear in screen space, then divided; depth z / w linear | Azahar |
| Depth | z / w times the viewport depth scale plus the offset, clamped to 0 to 1, stored as 24 bits (`depth * 0xFFFFFF`) | Azahar |
| Culling | `Cull::KeepClockwise` and `KeepCounterClockwise` judge the winding on the fixed-point positions (y up); register 0x40 bits 0-1, 3 acts as 0 | Azahar's register meanings |

3. **Fragment stage** (`shade_fragment`): texture unit n samples with set n's coordinates (unit 2 uses set 1's when the material says so),
   fragment lighting runs on the interpolated quaternion (normalized first), view vector and the sampled texels, then the combiner.
4. **Output merger** (`merge_fragment`): alpha test, stencil test, depth test and write, blend, write mask, in that order (Azahar's order).
   Compare functions 0 to 7: never, always, equal, not equal, less, less or equal, greater, greater or equal; the stencil compares
   `(ref & mask)` with `(stored & mask)`; stencil operations 0 to 7: keep, zero, replace, increment saturating, decrement saturating,
   invert, increment wrapping, decrement wrapping; blend factors 0 to 14 as the register lists them and equations 0 to 4 (add, subtract,
   reverse subtract, min, max), each channel `(src * sf + dst * df) / 255` with integer division, clamped.

## The sampler

`sample_texture`: wrap modes 0 to 7 as the sampler register numbers them (0 clamp to edge, 1 clamp to border, 2 repeat, 3 mirrored repeat,
4 repeat for a negative coordinate and clamp past the end, 5 border only past the end and repeat before the start, 6 and 7 repeat); nearest
reads texel `floor(u * width)`; linear takes the four texels around `u * width - 1/2`, each tap wrapped on its own, weighted, rounded half up.
**v = 0 is the last stored row** (the decoder's row 0 is the first row in memory, the picture's top): checked by the face of the rendered
model being upright, not on hardware. Only level 0 is read: minification, mip levels and the LOD bias are not modeled. Azahar's software
renderer does not filter at all (it has a TODO), so the linear mode is ours (choice) and not bit-exact with the hardware.

## The vertex shader's inputs

The program is the material's own (`2@DefaultShader-s2-nl` for the player's model; the leading number is the program's entry: 3 minus the
number of texture coordinate outputs). It reads (names from its DVLE symbol table; register numbers are `c` indexes):

| Uniform | Register | What we fill | Where from |
|---|---|---|---|
| `WrldMtx` | c0-c2 | identity | the program never reads it (albw-native says the same; our disassembly shows no use) |
| `NormMtx` | c3-c5 | the view matrix's rotation rows | **stand-in**: the program normalizes what it gets; the game's value not traced |
| `PosOffs` | c6 | the mesh's position offset | mesh command list (ALBW-61) |
| `IrScale` | c7, c8 | 1 where the mesh has the attribute, 0 for an absent normal, tangent or color (the program tests c7.y and c7.z against 0); the attribute scales are applied when the vertices are read | **stand-in** for the scale constants' values; the mesh's scales are in `Attribute::scale` and `read_vertex_attribute` applies them (one f24 rounding apart from the shader doing it) |
| `TexcMap` | c10 | the material's three texture coordinate mapping numbers | material (ALBW-60); the numbering's meaning for values past 2 not worked out |
| `TexMtx0..2` | c11-c18 | rows `(sx cos, -sx sin, tx, 0)` and `(sy sin, sy cos, ty, 0)` of the material's scale, rotation and translation | **stand-in** (the shader reads the translation from the third component; the game writes it at 0x003FA8AC per albw-native, not traced here). The materials printed in the local check had scale 1 and no rotation or translation on unit 0, so the form of the rotation is unchecked |
| `TexTran` | c19 | 0 | stand-in |
| `MatAmbi`, `MatDiff` | c20, c21 | the material's ambient and diffuse colors (alpha in the top byte, red in the low byte); MatAmbi.w the material's color scale (1 when 0) | material; the slot layout is from the shader's use |
| `HslGCol`, `HslSCol`, `HslSDir` | c22-c24 | 0 (hemisphere lighting off, b5 false) | stand-in |
| `UnivReg` | c25-c84 | three rows a bone, the sub-mesh's palette entries: the skin matrix (world times inverse bind) of the bone the palette names, pre-multiplied by the model's own transform when it is set; the identity for an unused entry | pose (ALBW-62/63), palette (ALBW-61); the shader's use (`a0 = 3 * bone index`) |
| `ProjMtx`, `ViewMtx` | c86-c92 | the caller's camera | `make_game_camera` (the game's builders, below) or the old stand-in `make_camera` |
| program constants | c93-c95, b0 | loaded from the entry | the program |
| `LightCt` | i0 | 0 (no per-vertex lights; the program variant is `-nl`) | stand-in |
| `IsSmoSk`, `IsRgdSk` | b1, b2 | from the sub-mesh's skinning mode | mesh |
| `IsQuate` | b3 | true when the material uses fragment lighting | **stand-in**: the program computes the quaternion only for fragment lighting |
| `UvMap0..2` | b9-b11 | true when the unit's UV set exists (`uv_set_of_unit`: the material's mapping number, else the unit's own, else set 0) | stand-in for how the game feeds sets to units; every material checked mapped all units to set 0 |
| `IsHemiL`, `IsHemiO`, `IsVertA`, `IsBoneW`, `IsVertL`, `IsTex1`, `IsTex2` | b5-b8, b12-b14 | false | stand-in |

**What was traced from the game's own code** (our `code.bin`, read from the disassembly): the uniforms are found by name. The function at
**0x0050525C** builds a 0x48-byte record of eight slots and fills each by calling the by-name lookup 0x005616A0 with `WrldMtx`, `NormMtx`,
`UnivReg`, `HslGCol`, `HslSCol`, `HslSDir`, `MatAmbi`, `MatDiff` (the strings at 0x005053E0 to 0x00505418); the function at **0x003FC8DC** does
the same for `TexMtx0`, `TexMtx1`, `TexMtx2`, `TexTran`, `TexcMap`, `MatAmbi`, `MatDiff` (strings at 0x003FCCC0 to 0x003FCCF0). **Not traced:**
the code that writes values into those slots, and the other names (`PosOffs`, `IrScale`, `ProjMtx`, `ViewMtx`, `LightCt`, the `Is...`
booleans, `UvMap...`): none of them is a string in `code.bin` (searched: 0 hits each), so the game sets them some other way (fixed register
numbers or hashes); finding that is left for the story that ports the draw code.

## Fragment lighting

The light set, its tables and the configuration are set by the game's code at run time (`docs/lighting-setup.md`), so a caller passes a
`LightingConfig` and `LightingLuts`. The material turns fragment lighting on by what its combiner reads: a material whose combiner uses the
fragment primary or secondary color as a source is lit (no material writes register 0x8F itself, `docs/lighting.md`). The local check's
stand-ins: one directional light, configuration 3, the first two tables from the material's named slots (D0 from the slot-6 name, D1 from slot 7: a
**hypothesis** for the slot-to-table mapping), table inputs from the material's own table words, no distance or spot attenuation, light colors
chosen by eye.

## Hardware questions (not answered)

- The hardware's wrap of window positions at 1024 pixels and the triangles it drops: not modeled.
- Whether the hardware's clipper keeps a w plane, and the exact epsilon: ours is 1e-5.
- Exact rounding of interpolated attributes and of the 24-bit depth: ours interpolates in double and truncates the depth.
- Bilinear filtering's fixed-point weights, mip level selection, the LOD bias and the 2-texel border rules.
- Whether v = 0 is the first or the last stored row for every format (settled for the model checked by the face's orientation only).
- Blend and stencil rounding: Azahar's integer form, not checked on hardware.
- The depth scale and offset the game programs: with the game's projection (clip z 0 at near, -w at far) the depth is z / w times -1, offset 0, so near is
  0 and far 1 and the materials' own "less" test works as it is. That is inferred from the matrix and the PICA's depth map; the registers 0x4D and 0x4E themselves
  were not found in the code (**not checked**).

## The local check (never committed)

A scratch program outside the repo drew the player's model of the hero in its idle animation's first frame, from a three-quarter view, and one
dungeon room model, at 800 x 480, through this renderer. Results (counts and findings only; the pictures are never public):

- The hero's model: eight meshes, 1,048 triangles, 521 drawn, none clipped; the picture is recognizably the model, posed, textured and lit.
- The room model: 25 meshes; several of its materials name textures that are not in the model's own file but in the dungeon's shared texture
  file; without them those meshes drew black (not a renderer fault). A flat mesh with a room-shaped hole draws black over the view (it
  looks like the game's own mask; not checked against the game). A very large background quad was left out of the framing.
- Stand-ins in the picture: the camera and projection, the light and its configuration, the table-slot mapping above, the texture
  coordinate transform, and the depth range.

## The game's camera (ALBW-77)

| Piece | What the game does | Where |
|---|---|---|
| Projection object | vtable, dirty flag, base matrix at +8, finished matrix at +0x48, pivot byte +0x88, z flip +0x8c (starts -1) and a second term +0x90 (starts 0); a perspective one adds near +0x94, far +0x98, field of view +0x9c, tangent of half of it +0xa8, aspect +0xac and a lens shift +0xb0, +0xb4 | `src/game/engine/projection_math.h` |
| Perspective matrix | `0x0057F6C0`: a frustum of height 2 * near * tan and width height * aspect, shifted by the lens shift | `projection_perspective_matrix` |
| Frustum, ortho | `0x0057EFC0`, `0x0057EAFC` | `projection_frustum_matrix`, `projection_ortho_matrix` |
| The screen's quarter turn | `0x0057D3E0` copies the base matrix, then by the pivot (the game's global at 0x00715164 is 1) swaps the first two rows with one negated (pivot 1: x' = y, y' = -x), scales the third row by the z flip (clip z becomes 0 at near and -w at far) and adds the second term | `projection_finish_matrix` |
| View | the look-at at `0x003E1B2C` (ported by ALBW-70) | `mtx34_look_at` |
| Uniform registers | ProjMtx c86 and ViewMtx c90, set up at 0x00132DF0 to 0x00132E30 and written by 0x00130C1C and 0x00131244 | the shader's uniform table |
| In-play lens | near 0.2, far 40, field of view 0.436332 (25 degrees) from the static init at 0x005A3F14; the aspect comes from a screen rectangle, taken as 400 / 240 (**not verified**) | `GameCameraParams` |

All four builders run as the original's machine code in Unicorn and as ours on random and edge objects, bit for bit, every instruction reached
(`projection_math`). `make_game_camera` and the turn back to landscape (`rotate_pivot_to_landscape`; the picture is drawn 240 x 400 and turned) are
checked by hand-worked values (`gcamera_*`).

**Fate of each stand-in (ALBW-79).**
- *Replaced:* the projection and its quarter turn, the depth range (inferred, above), the aspect and lens (the game's own numbers) (ALBW-77); the **viewport registers**
  (0x41 to 0x44 and 0x68, builder 0x00563A5C, ported as `viewport_commands`, exact against the original in Unicorn: half size and the reciprocals in the PICA's
  24- and 31-bit float forms, the corner from x | y << 16); the **texture matrices** (TexMtx0 to 2, the routine 0x003FA8AC: three transform types from scale, rotation
  (radians times 256 / 2 pi into the game's sine table) and translation, rows of four with the translation in the fourth float, the whole routine byte for byte
  against the original in Unicorn; the earlier stand-in put the translation in the third float, where the shader's r6.z = 0 dropped it); the **lookup-table slots**
  (the light code walks the six samplers D0, D1, Fresnel, reflect R, G, B through the select table 0x006A851C; the material's name slots 6 to 11 feed them in that
  order, parsed as twelve names; that the names are slots 6 to 11 is from albw-native's test code, not read in our binary).
- *Not ported, named:* the texture matrix's camera-dependent mappings (1, 3, 4 and 5 read the view; the routine refuses them); the camera's eye, pitch and distance
  (the stage table `CameraParamStage` has twelve values per stage, for the castle stages 82.5, 89, 90, 30, 30, 10.5 or 15.5, 25 or 30, 0.45, 20 and three flags; what
  each field means was not traced: no consumer of the record reader 0x002E1BC4 was followed to the eye); the light set (writers 0x005626C0, 0x00567904 and 0x00567734
  read, colors and configuration not carried into the picture; one directional light and configuration 3 remain); NormMtx, TexTran, the UV sets and the hemisphere terms
  (binder 0x003FC8DC not traced further); Fresnel and bump for the dominant material.
