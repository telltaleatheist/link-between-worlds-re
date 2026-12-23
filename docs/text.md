# Text

How the game puts text on screen: the layouts' text boxes, the font code that lays a text out, and the message files'
tags. The code is `src/game/layout/text_box.cpp` and `drawer_text.cpp`, `src/game/graphics/text_writer.cpp`,
`font_drawer.cpp`, `font_text_draw.cpp` and `res_font.cpp`; the tests are `tests/differential/test_text_box.py`
(startup_text_box) and `test_layout_text_draw.py` (startup_layout_text_draw).

## Text boxes

A layout's `txt1` block becomes a text box when the layout is built. NintendoWare's box (0x104 bytes, 0x00405AE0) is
made by the base factory; the game's factory makes its own (0x14C bytes, 0x0012F4D4) over it. From the block (or a
part's property override): its two colors, font (by index into the file's `fnl1` names,
found through the resource accessor 0x003FF20C, loaded from the archive by 0x003FE108 when not registered yet), size,
character and line spacing, text position (horizontal in bits 0-1, vertical 2-3), line alignment, italic ratio,
shadow, material and its buffer length.

Its text is the build's text searcher's, when the build has one and it finds one (slot +8, given the block's text ID),
else the block's own. The game always passes its own searcher (0x0016753C; below). A searcher's answer is a text, its length (0: up to its first 0), a buffer length (0: the length) and a cap (the
block's buffer length when its +0x5E bit 1 is set).

Each box keeps three buffers from the font allocator: the text (one character more than its room, cleared), a display
buffer (0x0041E728's size: a 0x44 header, 32 bytes a character, a bit a character) and, unless the box is told not to,
a command list (0x0041E710's size: 78 words a character, rounded).

### Where a box's words come from

The game's searcher (`0x00167E48`, `src/game/layout/app_text_searcher.cpp`; "AppTextSearcher" in a text of its own) looks a
box's words up in the message files (docs/messages.md, "A message found"), in this order:

1. **A box filled later**, its user data starting with "@": an empty text, with room for three characters for each that
   fits the box by the font's default advance and its line height, and 16 more, from 32 to 256.
2. No text ID, one starting with "@", no message manager, or no message file of the layout's name: nothing is given, and
   the box keeps the block's own text.
3. **A message**: the file is named as the layout (as the whole layout, for a box inside a part), the label is the box's
   text ID. A label the file does not have, an empty one too, gives a text saying so, in Japanese. The text's room is its characters up to the first 0,
   16 more for each tag, rounded up to 16, 32, 64, 128 or 256; and a text with a tag sets the pane's user data to "!"
   (`0x003FF924`), so it is not laid out as it is built. A tag's group is often 0, so the count of the characters can end at the first tag.

Of the 108 text boxes in the five layout archives, 50 are filled later, 32 find a message, 22 have no message file and
4 have no text ID. Test: `startup_text_search`, every one of those layouts and made-up texts, labels and sizes.

Once the layout is loaded, `0x001673D0` goes through its panes and reads each game box's user data (`0x0012F1DC`: the
`usd1` block right after the box's, a list of named values) for three names. "RubyMode" and "RubyColor" do nothing;
"AutoScale" sets the box's +0x148. A box with that byte set, a text ID and a user name that does not start with "@" then
has its message found again, from the file named as the layout, and its font narrowed to fit (`0x0012F0E0`; the text itself is
not set again):

- The message's width is its widest line's, each character by its advance in the box's font (`0x00583678`), or in the
  game's first font for a box without one. Tags take no width; a line feed adds its own character's advance to the line after it.
- When that is wider than the box (its width by its pane's scale), the font's width becomes the one the box was made with, by
  the box's width over the message's, but not under 0.8 of it, rounded down to a hundredth. A longer message runs over.
- Else the font has the width it was made with. The height never changes.

Of the layouts of
Lyt_Common, Lyt_Dungeon, Lyt_Field, Lyt_Game and Lyt_Menu, three have a box with "AutoScale" and no "@": Mn_FileMenuBtn
(which gets there in the test), Mn_FileSelectT and Mn_KeyBoardGuideT.

## Laid out at build time

The game's box lays its text out once, as it is built, into the second drawer of the UI singleton at 0x0070B800
(+0x77C): the characters placed into the display buffer by the font's width tables, then the GPU commands for them
built. It then gives its command list back and takes one exactly as long as the commands were, unwritten, and marks the
commands as not built: the first draw builds them again, into that list. It does not lay out when the byte at
0x0070B878 is set, the pane's user data starts with `!`, or the block's +0x5E bit 1 is set.

For our own HUD:

- A text is laid out when it is set, not each frame. Changing a text means setting it again: the box's set (slot
  +0x60, 0x00405A44) marks it changed (+0xF4 bit 2). The next draw's matrix pass (0x00405618) turns that into "commands
  not built", and the draw lays the text out again. The game's own set (0x0012F464) first narrows the
  font to fit when the box's "AutoScale" is on, and marks the display buffer to be written again.
- Widths come from the font's width tables (each character's left, glyph and advance widths), scaled by the box's font
  size over the font's own, plus the character spacing; a line feed is the font's line feed scaled, plus the line
  spacing. With the width limit (the box's +0xF4 bit 6, from its block) a line breaks before the character that would
  end past the pane's width.

## Tags

The message files' texts hold tags: 0x0E, a group, a type, the parameters' size in bytes, then the parameters (16-bit
words). The game's tag processor (0x002CB3B0, its tag 0x002CB1A4) takes 0x09 (tab) and 0x0A (new line) as the default
processor does, and of the tags:

| Group, type | What it does |
|---|---|
| 0, 2 (size) | The text's scale from here: ×0.9 for a parameter below 100, ×1.3 above 100, ×1.0 at 100, of the scale before the first size tag. Only while the processor takes size tags (+0x1F). |
| 0, 3 (color) | A parameter below 12: both colors from the message project's color table, entry by that index (0x00582388: its RGBA, black when the index is past the table), the color before the first change kept. 12 or more (the files use 0xFFFF): the kept color back. |
| 1, 8 | Given to the text's owner (0x0017A4F8): its ID set to the parameter when it has none and its count has reached its limit; the count one more. |
| 1, 0x0C | The color kept and color 9 (11 when +0x20 is set), when the processor takes color tags (+0x1E). |
| 1, 0x0D | The kept color back, when the processor takes color tags. |
| 1, 0x11 | The pen moved to the two parameters (signed) as x and y. |

Group 1 acts only when the processor has an owner (+0x14, an object that shows a text line by line); a layout's boxes
have none. With an owner a new line also counts a line on it (0x00178D58), and when it has shown as many as it may, it
moves its place back to the last new line before it.

0x0F ends a tag: the processor reads the group and type after it and takes its "parameter" from the
second character after them (it reads at +8; the text goes on at +6).
No US English message uses it (checked over every US_English message file of the dump).

When laying a line out, the width pass (0x002CB4D8) skips the tags without acting on them.

## Text drawn

A layout's draw comes to each text box after its matrices are made (0x004372F4) and draws it at once (0x00400C80), after
any rectangles still waiting, so that what lies under a text is under it. A box with no characters, font, material or
display buffer draws nothing.

The text is placed in the box by its position bits (0x00569264: left, middle, right; the same up and down), and its
matrix is the box's moved there, with y down (0x005694A0). The font code (0x0041F970) then writes the state a text
needs, the matrix, and for each pass its row of settings (slant, scale, offset), its four corner colors and the
combiner's two colors, followed by the commands built when the text was laid out:

- **the shadow**, when the buffer has one: its own slant, scale, offset and colors;
- **the text**: a glyph's color is between the material's black and white colors, the white one's alpha multiplied by
  the box's, and by the text's top and bottom colors.

A material's font shadow gives the shadow pass other black and white colors. A box with +0xF4 bit 5 is drawn twice,
first all in the black color; bit 4 (and the second of those two) picks another combiner setting.

Three functions no layout of the game reaches, all for a text whose commands are called where they lie (the display
buffer's +7 bit 1) rather than copied: 0x0041F83C, 0x003CC1E4 and 0x003CC230. What sets that bit was not found: the
buffer's constructor (0x00420500) writes 0 there, and none of the program's 55 ARM `strb` at offset 7 was found to set
it. Not covered by that search: addresses worked out at run time, wider stores, Thumb code. The same for a caller's own
list of pieces (the drawer's +0x618): of the 9 functions that store at that offset only the drawer's constructor
(0x00420110) is known to be a drawer's; the other 8 were not read. Both are tested with made-up settings.

Texts the game sets while it runs (messages, counts, names) were not followed: only the texts in the layout files are
drawn by the tests. The menus that set them are to be checked when they are ported.

Two of the words a text is drawn from keep bits of whatever lay in the heap before them: a material's capacity word
(0x00406660, from bit 17) and a texture map's setting word (0x00404FBC, from bit 18). The original never sets those
bits, and ours never reads them; the binary was not searched for other readers. In the run over every layout below,
four layouts differed in them, and in nothing else.

## How it is tested

`startup_text_box` builds layouts on both sides and compares every byte they write: real layouts of the dump, real
messages read from the player's copy at run time, and made-up cases where no real data reaches a path, each named as
made up in the test:

- an owner for the game boxes' tag processor, given after the build (`rlay ... o<fields>` in
  `tests/objects/render_ops.cpp` and `startup_render.py`), which group 1's tags and the owner's newline need;
- a plain NintendoWare layout (`rlay ... p`), whose boxes use the default tag processor;
- a kerning table given to the message font (`rkern`): neither of the game's two fonts has one (checked: no KRNG
  block in either .bffnt of RegionBoot.szs);
- box settings no layout of the game has (italic: none of the 170 text boxes; the shadow's flags; spacing below 0);
- a text writer of the test's own (`rwrite`), with settings no box gives one: a fixed character width, other tab widths,
  scales below 0, a width limit with every alignment; and its characters changed before the commands are built, so that
  the batches end on each of their limits and characters of different textures follow each other;
- other width tables and character maps in a font (`rtabl`): the four kinds of map, tables that miss a character;
- a build that starts with vertices left in the batch, or writes its commands from an odd word on: the callers never do,
  the builder (0x0041E948) takes both;
- the box's own calls after the build (`rlay ... a, b, l, n, q, t`): its room asked for again, some of its allocations
  refused, characters set;
- an archive with fonts of its own (`rfarc`), got, got again, and destroyed: no layout archive of the game has one.

The original's default tag processor (0x00725968) is made by a static initializer (0x005EFB5C) before main; the test
runs it before a build when it has not run yet.

The message manager is made (`rmsg`, from the game's own files) for the cases with a message's color; without it the
original faults, and so do we. Some layouts are built through the ring of loaded archives (`rlay ... g`), as the game
builds them: a font is asked of each archive's accessor in turn (0x003593D4). Every archive is given the game's two
fonts when it is loaded, so the first asked always has them; a made-up name goes through them all.

`startup_layout_text_draw` draws three layouts of the dump and made-up changes of one, and the text alone ('rtdraw'),
where it lies in the box ('rplace') and the padding between pieces ('rpad') by themselves. On 2026-12-22 every layout
of the dump with a text box, 82 of 147, was built and drawn once on both sides: the draws were identical. For that run
the original's free memory was cleared before each build and draw, since bytes nothing writes otherwise hold what an
earlier block left there.

What stays uncovered is what no input can make the original do, listed in the test (`DEAD`) with its proof. A case that
does run something listed there fails the test.
