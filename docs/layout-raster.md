# Drawing the touch screen's layouts on the CPU

`src/platform/ui/layout_raster` draws a layout (a BFLYT page, posed by `layout_anim` if wanted) into an RGBA image: no GPU, no
window. It is the 2D half of the renderer in a form any GPU design can be checked against. `tests/ui/layout_raster_tests.cpp` is the
test program (hand-worked pixels, no game bytes); `tests/differential/test_layout_raster.py` registers each test with the ledger
(`lraster_*`). The reader's extra detail (pictures' corner colors and coordinates, windows, text boxes, whole materials) is in
`src/platform/assets/layout.{h,cpp}`.

Sources: the material pipeline (stage templates, draw-begin stages, blend and alpha-test tables) is read from the game's own
code through albw-native's `native/sdk/lyt.c` (GPL-2.0-or-later, credit spacestate1; USA addresses 00401160, 00401E44, 00402110,
004032F0, 004016FC, 00401A98, 004018A8, 00404CF0 are named there; **not re-checked in our code.bin**, note #829). The arithmetic is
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
| Texture coordinates: a picture's set 0 (corners top left, top right, bottom left, bottom right; t from the top), through the transform (rotate and scale about 0.5, then translate) | choice |
| Sampling: clamp, repeat or mirror; nearest or bilinear by the magnification filter; coordinates 0 to 1 span the shown part of the image | choice |
| Pane alpha (times its parents' where inherited) multiplies the vertex alpha | layout.h |

## Geometry

A pane's matrix is its parent's times translate, rotate z and scale; its rectangle sits at its anchor by the origin bits; parts
expand as `place_layout` does (a test draws a part and compares the box with `place_layout`'s rectangle). Each rectangle is two
triangles cut along the bottom-left to top-right diagonal, colors and coordinates linear in each, pixels whose centers are inside
(top-left rule). Hidden panes, panes of alpha 0 and their children are skipped and counted.

## Windows

| Rule | Source |
|---|---|
| flags bit 0: one frame material for all (count 1); bit 1: the frames take the window's corner colors (bilinear at each piece's corners), else white; bits 2-3: kind 0 around, 1 horizontal, 2 horizontal without content; bit 4: content not drawn | Switch-Toolbox's convention; checked on the dump: kind 2 windows would otherwise draw a white plate, bit 4 windows would cover a page |
| Around: corner pieces of the frame sizes; one frame gives all four (top right turned over horizontally, bottom left vertically, bottom right both), four frames each their own (top left, top right, bottom left, bottom right, each with its own flip); the content fills the whole pane (reaching under the corners) unless there are eight frames; eight frames add the four sides (no window in the dump has them) | choice, shown to look right on the dump's pages |
| Horizontal: a cap at each end, full height (the second frame at the right, or the first turned over); without content the left cap's last column is stretched across the middle; with content the middle is the content | choice |
| A frame's flip: 1 horizontal, 2 vertical, 3 turned a quarter, 4 both (180 degrees), 5 turned the other way | choice; only 0 to 2 and 4 are tested |
| A second texture with the pane-base generator (source 4) spans the whole window, so the pieces share one mapping | choice |

## Textures

Every image in the dump is stored turned a quarter (stored width and height swapped): flag bit 2 of the imag block (every format
but ETC1) shows pixel (x, y) as stored (stored width - 1 - y, x); flag bit 3 (every ETC1 and ETC1A4 image) as stored (y, stored
height - 1 - x). The first was settled on the dungeon map pieces, which only tile that way; the second on a character picture
whose smoke can only trail below. `raster_texture_from_bflim` does it.

## Text

The font's glyphs at font size / font cell size; each advances by its width plus the box's character spacing; lines by the line
feed plus line spacing; the block aligned by the box's position byte (horizontal bits 0-1: 0 center, 1 left, 2 right; vertical
bits 2-3: 0 center, 1 top, 2 bottom) and each line by the line alignment byte (0 left, 1 center, 2 right). Vertex colors run top to bottom
from the top color to the bottom color; alpha is the sheet's. The shadow (flag bit 0) is drawn first, offset by the stored offset
(y down) and scaled about the block's corner, in its own colors. The message comes from the box's name looked up in the message files,
else the box's own default text. **Not read from the game's text pass** (00420DE8, 0041E948, 0041F970 are only partly read): the
shadow's exact origin of scaling, the color the material's shadow bytes give, and kerning (none here).

## Open questions (hardware or format)

1. **The diagonal** of a quad's two triangles: not known; it only shows where corner colors are not a plane.
2. **The rotation's sign**: positive z is counterclockwise with y up here (the usual layout convention); not checked against the
   game's code.
3. **Window rules above** marked choice, and the flip codes 3 and 5.
4. **Projection generators** are the pane (source 4) or the layout (source 3) spanned 0 to 1, then scale and translate; sources
   3 and 4 appear 35 and 23 times in the pages' materials.
5. **Material and texture animation** (FLMC, FLTS, FLTP, FLVC color targets) is read by `layout_anim` and not applied: pages are
   drawn in their default colors and textures.
6. **The state of a page**: pages hold every state's panes at once (all message variants, all cursors); the local check poses
   only the open animations, so some panes that the game hides by other animations show.
7. **Indirect, logic-operation blends** and the font shadow's material bytes are not drawn (none was met in the 44 pages).
8. **Sampling details** (the hardware's rounding of coordinates and the filter's arithmetic) are the plain ones.

## A local check (not committed; counts only)

The 44 bottom pages (standalone 320-wide layouts that are not parts), posed at the last frame of their open animations, drawn at
2 x with a text pass from the US English messages: 493 panes drawn (380 pictures, 71 windows, 42 text boxes), 102 hidden panes
skipped (hidden or alpha 0, with their children); 0 skipped for a missing texture, font or an unsupported material; 33 text boxes
whose message and default text are empty (the game fills them as it plays); 361 glyphs, 0 missing from the font. The pictures
come from the game's files and are never committed.
