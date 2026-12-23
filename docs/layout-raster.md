# Drawing the touch screen's layouts on the CPU

`src/platform/ui/layout_raster` draws a layout (a BFLYT page, posed by `layout_anim` if wanted) into an RGBA image: no GPU, no
window. It is the 2D half of the renderer in a form any GPU design can be checked against. `tests/ui/layout_raster_tests.cpp` is the
test program (hand-worked pixels, no game bytes); `tests/differential/test_layout_raster.py` registers each test with the ledger
(`lraster_*`). The reader's extra detail (pictures' corner colors and coordinates, windows, text boxes, whole materials) is in
`src/platform/assets/layout.{h,cpp}`.

Sources: the material pipeline (stage templates, draw-begin stages, blend and alpha-test tables) is read from the game's own
code through albw-native's `native/sdk/lyt.c` (GPL-2.0-or-later, credit spacestate1; USA addresses 00401160, 00401E44, 00402110,
004032F0, 004016FC, 00401A98, 004018A8, 00404CF0 are named there; each is a function start in our code.bin, see "Checked against the game's code"). The arithmetic is
ours, run through the combiner reference (`docs/combiner.md`). The file format was worked out from the player's dump: every one of
its materials has exactly the size the flags give (checked on the 44 pages' layouts and their parts). Everything below marked "choice" is our reading, not a source's.

## The material (mat1) record

40 bytes (name 28, black color, white color, flags) then, in this order: texture maps (4 bytes: u16 texture, u8 wrap S | min
filter << 2, u8 wrap T | mag filter << 2; wrap 0 clamp, 1 repeat, 2 mirror), transforms (20: translate xy, rotate, scale xy),
coordinate generators (8: type, source), TEV entries (4: color mode, alpha mode), alpha compare (8: function, reference), blend
(4: operation, source, destination, logic), blend for alpha (4), indirect (12), projection generators (20), font shadow (8).
Flags: bits 0-1 maps, 2-3 transforms, 4-5 generators, 6-8 TEV entries, 9 alpha compare, 10 blend, 11 texture only, 12 blend for
alpha, 14 indirect, 15-16 projection generators, 17 font shadow. The TEV entries' place before the alpha compare is the usual order,
not separately confirmed; the sizes agree either way.

## What a material does

| Rule | Source |
|---|---|
| Stage 0 (and 1, 2) from the texture count: none: constant white; one: its color and alpha (an A8 or A4 image gives the white color instead of its color); two: the first TEV entry's mode (1 modulate, 2 add, 3 and 5 subtract and multiply through a third stage, else interpolate by the second image's alpha); three: stage 2 by the second entry. Alpha of stage 1 (and 2) is multiplied when the entry's second byte is 1, else added | lyt.c |
| Draw-begin: stage 3 the material's white color, stage 4 interpolates black to stage 3 by the combiner buffer (the texture stages' result), stage 5 multiplies by the vertex color | lyt.c |
| So a pixel is vertex color x (black + (white - black) x texture result), for color and alpha alike | derived |
| Alpha test only when the material has the compare: file function maps {0,4,5,2,3,7,6,1} to the hardware's, the reference is (u8)(0.5 + ref x 255) | lyt.c |
| Blend: default source alpha, one minus source alpha; a blend entry maps operation {0,0,1,2,3,4}[op % 6], source {0,1,4,5,6,7,8,9}[s & 7], destination {0,1,2,3,6,7,8,9}[d & 7] to the hardware's numbers; operation 0 with no logic means blending off; a logic operation is not drawn | lyt.c |
| Projected texture coordinates (sources 3 and 4, 0x003FF2A8): the picture at its own size times the generator's scale, or the layout's size when flag bit 0 is set; its middle at the layout's (3) or at the pane's own place (4), moved by the generator's translate in pixels, y up | from code |
| Texture coordinates: a picture's set 0 (corners top left, top right, bottom left, bottom right; t from the top), through the transform (rotate and scale about 0.5, then translate) | choice |
| Sampling: clamp, repeat or mirror; nearest or bilinear by the magnification filter; coordinates 0 to 1 span the shown part of the image | choice |
| Pane alpha (times its parents' where inherited) multiplies the vertex alpha | layout.h |

## Geometry

A pane's matrix is its parent's times translate, rotate z and scale; its rectangle sits at its anchor by the origin bits; parts expand as
`place_layout` does (a test draws a part and compares the box with `place_layout`'s rectangle). Each rectangle is two triangles cut along the
top-left to bottom-right diagonal, colors and coordinates linear in each, pixels whose centers are inside (a center on a left or a bottom edge
counts, on the others not, as on the 3DS). Hidden panes, panes of alpha 0 and their children are skipped and counted.

**In depth.** The game draws its interface in perspective, from an eye 1,505.21 pixels in front of the screen, and some panes stand a little behind
it or in front. `RasterOptions::distance` is that eye: a pane's z then makes it larger or smaller about the screen's middle. A message window at z
-3 comes out 0.2% smaller than its file says. Left at 0, z does nothing.

## Windows

| Rule | Source |
|---|---|
| flags bit 0: one frame material for all (count 1); bit 1: the frames take the window's corner colors (bilinear at each piece's corners), else white; bits 2-3: kind 0 around, 1 horizontal, 2 horizontal without content; bit 4: content not drawn | Switch-Toolbox's convention; checked on the dump: kind 2 windows would otherwise draw a white plate, bit 4 windows would cover a page |
| Around (kind 0): the frames first, then the content (0x00402F68) over them. One frame (0x00402470) is four strips, each turned by a fixed flag word: top 0x813 (W - right wide, top high, at the top left), right 0x923 + turn 0x20000 (right wide, H - bottom high, at the top right), bottom 0xB17 + 0x60000 (W - left wide, bottom high, from x = left), left 0xA2B + 0x40000 (left wide, H - top high, from y = top). Four frames (0x0040279C) are the same four strips in the order top, right, left, bottom, each frame entry's flip code (0x006F8198) added; eight (0x00402B98) are the four corners (0x003, 0x103, 0x203, 0x303) then the left, right, top and bottom sides (0x42B, 0x523, 0x613, 0x717); the sizes are the frame sizes. Two, three and five to seven frames draw no frames (no window in the dump has the eight; the code's flag words are read from the disassembly) | from code; the strips' texture coordinates are checked against the game's rect shader (below) |
| Horizontal: kind 1 (0x00403534) draws one or two (or four) frames as caps at the left (0x403) and right (0x503 + the turn 0x20000) and the content between the frame sizes; kind 2 (0x004009BC) has no content, its left piece runs to the right piece (0xC13, W - right wide) and the right piece is the right size, turned over. The first frame is the left, the second the right piece. Kind 1 and 2 force the top and bottom sizes to 0 | from code (counts 2 and 4 of kinds 1 and 2: disassembly only) |
| A frame's flip codes 0-5 add {0, 0x20000, 0x40000, 0x30000, 0x60000, 0x50000} to a piece's flag word (table 0x006F8198); the flag bits are read by the rect shader (below) | from code; checked by the shader |
| A second texture with the pane-base generator (source 4) is laid from the middle of the window, so the pieces share one mapping | from code |
| The rect shader (`nwfont2_RectDrawerShader`, in the RegionBoot archive, 228 words, main at word 109) gets each piece's flag word as a byte in a record (0x00401434: bit 1 to 0x80, 2 to 0x08, 3 to 0x04, 4 to 0x20, 5 to 0x10, 0x10000 to 0x40, 0x20000 to 0x02, 0x40000 to 0x01) and fits the texture to the piece: the piece's width and height over the texture's (swapped for the transposing bit), anchors at the right or bottom, flips, and the transpose. `window_fit_uv` is that arithmetic; `lraster_window_shader_fit` compares it with the shader run through the interpreter for all 128 flag combinations, and `lraster_window_shader_pieces` compares whole made-up windows (one, four and eight frames, kinds 1 and 2) pixel for pixel. Those tests read the shader from the player's dump (ALBW_DUMP) and fail without it | from code and the interpreter |

## Textures

Every image in the dump is stored turned a quarter (stored width and height swapped): flag bit 2 of the imag block (every format
but ETC1) shows pixel (x, y) as stored (stored width - 1 - y, x); flag bit 3 (every ETC1 and ETC1A4 image) as stored (y, x), a
transpose. The first was settled on the dungeon map pieces, which only tile that way; the second on a character picture whose smoke
can only trail below, and on the game's numerals, which read mirrored with the earlier (y, stored height - 1 - x), which the first
window renders showed. The transpose also matches the shader's own texture turns. `raster_texture_from_bflim` does it.

## Text

The font's glyphs at font size / font cell size, placed as the game places them (0x0067F944, 0x0068010C, 0x0041E368;
src/game/graphics/text_writer.cpp):

- A glyph advances by its width; the box's character spacing goes between two glyphs. Lines are the line feed plus the line spacing apart.
- The text's height is a line feed, or with more lines up to the bottom of the last one's glyphs, whichever is more.
- The box's position byte says what of the text is held to what of the box (horizontal bits 0-1: 0 center, 1 left, 2 right; vertical bits 2-3: 0
  center, 1 top, 2 bottom). Half a width or height is rounded up to a whole pixel first.
- Each line's side is the line alignment byte's (1 left, 2 center, 3 right; 0: as the position byte's horizontal part).
- A glyph is drawn with half a texel of its sheet more on every side. Its place is then cut to quarters of a pixel and its size to sixteenths, both
  toward 0.

A box with a width limit, whose lines the game breaks itself, is drawn unbroken. Vertex colors run top to bottom from the top color to the bottom
color; alpha is the sheet's. The shadow (flag bit 0) is drawn first, offset by the stored offset (y down) and scaled about the block's corner, in
its own colors. The message comes from the box's name looked up in the message files, else the box's own default text. **Choices, not from the
code:** the shadow's exact origin of scaling, the color the material's shadow bytes give, and kerning (none here).

## Checked against the game's code

Each rule is "from code" (read in our code.bin at the address given) or "choice" (our reading, shown to look right on the dump's pages).

| Rule | Status |
|---|---|
| **Rotation sign.** The pane's matrix is built at 0x003FF964; with only a z rotation (0x003FFC30) the rows are (sx cos, -sy sin, tx) and (sx sin, sy cos, ty), sine and cosine from the table routine 0x003E183C (index = degrees x 256 / 360, linear between rows). With y up a positive angle turns counterclockwise, as drawn here. The general x, y, z case (0x003FFB48) was not read. `layout_raster` calls the table routine's reproduction (`game_sine.h`, ALBW-63) for pane and texture rotation (0x00568BD8 uses the same routine), so a rotation is the game's, not the exact sine | from code |
| **Animation tags.** Pane tags are walked at 0x003FE3A8: FLPA writes floats at pane +0x1C + 4 x target, FLVI a bit of byte +0x44, FLVC (value + 0.5, clamped 0 to 255, truncated) goes with its target to the pane's own virtual setter (not read, so the corner order of targets 0-15 is the usual top left, top right, bottom left, bottom right, red to alpha; 16 is the pane alpha). Material tags at 0x003FE8C8: FLMC bytes of the black (targets 0-3) and white (4-7) colors, FLTS floats of a texture transform (target 0-4: translate x y, rotate, scale x y), FLTP a step value picking one of the animation's own textures for a map, FLAC the alpha reference clamped 0 to 1, FLFS the font shadow bytes | from code, except the FLVC corner order |
| **Text colors.** 0x0041F970 packs two colors into each glyph's draw record (0x0041FB98 to 0x0041FBA8): the first through 0x00420CB8 (alpha kept), the second through 0x00420DE8 with flag 0 (alpha dropped). albw-native reads the font combiner as the second color plus (first minus second) x the sheet value. This renderer draws one color (material white x vertex color), so antialiased glyph edges differ a little. Where the two colors come from was not traced | packing from code; the two-color mix not drawn |
| **Text and line placement, the half texel around a glyph, the cuts to quarters and sixteenths** ("Text" above) | from code; checked against the game's own drawing (docs/renderer.md, "How close") |
| **Projected coordinates** (0x003FF2A8) | from code; checked the same way, for source 4 and no flags |
| **Text shadow origin, kerning, two-tone sheets** (0x0041E948) | choice |
| **Window constructor** 0x00405138 (ported by hand: src/game/layout/pane.cpp, `Window`): kind (file byte 0x65 bits 2-3; kind 3 is read as kind 0), frame count (byte 0x64), inflation (four halfwords, the last read signed), frame sizes left, right, top, bottom (four u16). Its flags byte (+0xCE): 1 for file bit 1, 2 for bit 0, 4 for bit 4, 8 when any inflation is nonzero. Kinds 1 and 2 keep only two frame sizes (kind 2's first is the pane's width, converted to an unsigned integer, less the second), take the pane's height from the file's third, and set the pane's flag 0x10. The content (four vertex colors, up to three sets of texture coordinates and a material) comes before the frames (a texture flip byte and a material each); with no room for the frames there are none. Bit 1 clear adds 0x40000000 to each piece's draw flags (in the drawing) | from code; the build checked against the original (startup_layout_build) |
| **Window drawing.** 0x004008C8 (a block inside 0x00400748, reached by its beq at 0x00400800; docs/function-starts.md) sends kind 0 to 0x00403154, kind 1 to 0x00403534, kind 2 to 0x004009BC. Kind 0 draws frames by count (1: 0x00402470, 4: 0x0040279C, 8: 0x00402B98, other counts none), then the content (0x00402F68), the pane inset by the frame sizes and grown by the inflation (a horizontal window insets only left and right). Kind 2 has no content | from code |
| **Window pieces** now follow the code (above); not checked: the frame color model for content with bit 0 set, the shared-material branch (+0xCE bit 1), the 2 x 4 matrix form of a rotated frame texture, a flip code above 5 (the game reads past its table: drawn as 0) | open |
| **Flip codes** 0-5 map to flag words {0, 0x20000, 0x40000, 0x30000, 0x60000, 0x50000} (table 0x006F8198); the quarter-turn codes' direction is in the shader | codes from code; turns choice |
| **Texture coordinates, sampling** | choice; the message windows come out as the game's own drawing does (docs/renderer.md, "How close") |
| **albw-native's addresses** 00401160, 00401E44, 00402110, 004032F0, 004016FC, 00401A98, 004018A8, 00404CF0 each start a function in our code.bin (sizes 724, 716, 864, 112, 428, 512, 496, 564); only 00401160 and 004018A8 were seen in use, in the window draw path; their bodies were not compared with lyt.c | existence checked |

## Open questions (hardware or format)

1. **The diagonal** of a quad's two triangles: resolved, top left to bottom right. The frame of the heart that fills has one corner of another color,
   and the game's own drawing of it comes out only so (`picture_hearts`, docs/renderer.md).
2. **Window frames:** resolved by ALBW-75 (above); the 2-, 3- and 8-frame and kind 1 and 2 count 2 and 4 flag words are from the disassembly, not seen on any dump window.
3. **Projection generators:** resolved (above); sources 3 and 4 appear 35 and 23 times in the pages' materials. A flag other than bit 0 is
   not looked at.
4. **Animation applied:** FLMC, FLTS, FLTP, FLAC, FLFS (as bytes) and FLVC (corners and alpha) pose the layout (`apply_anim`); FLIM
   (indirect) is not applied; the font shadow bytes are posed but not drawn. A part's inner layout is not reached by its parent's animation.
5. **The state of a page**: pages hold every state's panes at once (all message variants, all cursors); the local check poses
   only the open animations, so some panes that the game hides by other animations show.
6. **Indirect, logic-operation blends** and the font shadow's material bytes are not drawn (none was met in the 44 pages).
7. **Sampling details** (the hardware's rounding of coordinates and the filter's arithmetic) are the plain ones.

## A local check (not committed; counts only)

The 44 bottom pages (standalone 320-wide layouts that are not parts), posed at the last frame of their open animations, drawn at
2 x with a text pass from the US English messages: 493 panes drawn (380 pictures, 71 windows, 42 text boxes), 102 hidden panes
skipped (hidden or alpha 0, with their children); 0 skipped for a missing texture, font or an unsupported material; 33 text boxes
whose message and default text are empty (the game fills them as it plays); 361 glyphs, 0 missing from the font. The pictures
come from the game's files and are never committed. With the animation tags applied, two of the 44 pages have a material
tag in an open animation (one: four texture transforms; the other: four material colors); no pixel of any of the 44 pages changed by
more than 8 levels against the render without them. Vertex-color, texture-pattern and alpha-reference tags occur in no open animation
of these pages. Over the dump's animation files the tags are in: FLMC 152 files (3,422 curves), FLVC 506 (1,855), FLTS 139 (432),
FLTP 227 (360), FLFS 34 (206), FLAC 16 (16).
