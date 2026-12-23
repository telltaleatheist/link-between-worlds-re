# The materials in the model files

For ALBW-60. `src/platform/assets/bch_material` reads every material of a BCH file (ALBW-43's container reader, `bch_view`, gives it
the header, the sections and the relocated words). Nothing draws; the renderer design takes its inputs from here. Read-only and
hostile-safe: every offset, count and length is checked against the file, and a file that breaks a check is refused whole with
the status that says what kind of thing broke (`BadContents`, `BadModel`, `BadMaterial`).

## Where the layout comes from

- The record, parameter block and sampler block layouts: albw-native's `native/assets/bch.c` (GPL-2.0-or-later, credit spacestate1),
  read and re-derived field by field against the dump (the counts below), not copied.
- The game's own code settles four fields: `0x565A10` takes the table input words from the parameter block at +0xA8 (a 0x18-byte
  block of three {value, header} pairs for registers `0x1D0`, `0x1D1`, `0x1D2`) and six table sampler pointers from +0x8C; `0x5655D0`
  and `0x565B8C` take the light flags and bytes (from albw-native's `env_from_material`: not read in our binary here).
- No public BCH reference was reachable (3dbrew answers 403 to scripts), so none was consulted.

## The layout

A BCH's content section 0 is the list of models. Pointers are stored as offsets inside their section plus a relocation entry;
`BchView::word` returns them as the game's loader would leave them.

| Where | What |
|---|---|
| model +0x34, +0x38 | the material table and its count |
| model +0x84 | the model's name |
| material record (0x2C bytes in a 0x21 file, 0x58 in a 0x20 one) | +0 the parameter block, +0x10 and +0x14 the texture command list and its word count |
| 0x21: +0x18 pointer to the sampler block, +0x1C three texture names, +0x28 the name | 0x20: the sampler block inline at +0x18, three texture names at +0x48, the name at +0x54 |
| sampler block (0x30 bytes) | per unit, 16 bytes: byte 0 flags (not worked out), byte 1 wrap S, byte 2 wrap T, byte 3 magnify filter, word at +4 minify filter, float at +8 LOD bias, word at +12 border color |
| parameter block (0x10C bytes) | +6 light flags; +0x0C three texture coordinates of 24 bytes (flags, transform type, mapping, reference camera, scale x, y, rotation, translation x, y); +0x54 light set (u16); +0x56 fog index (u16); +0x58 twelve color words; +0x88 color scale (float); +0x8C six sampler pointers (resolved at load, zero in the file); +0xA4 four light bytes; +0xA8, +0xB0, +0xB8 the three table words; +0xC4 depth offset (float); +0xC8, +0xCC the fragment command list and its word count; +0xD4 twelve slot names (slots 6 to 11 name the six lookup tables D0, D1, Fresnel and reflect R, G, B, by the light code at 0x00565A10; slots 0 to 5 hold the lutset name); +0x104 the shader variant name |

The twelve colors, in order: emission, ambient, diffuse, specular 0, specular 1, constants 0 to 5, blend. All are words as stored
(sample: ambient and diffuse as `00ffffff` and `ffffffff`: alpha in the top byte, red in the low byte, as the combiner's constants
are). If the parameter-block pointer is zero the material has no parameter block: `has_params` is false and everything from it
keeps its default (none of the 16,561 do: see the counts).

### The command lists

One reader, `src/platform/assets/bch_lists.h`, reads every list a BCH file has, for this and for the game's own loader (docs/draw-record.md, "The
lists in the model files").

Two lists per material (the texture list first, then the fragment list). A list is pairs of {first word, header}: header bits 0-15
the register, 16-19 the byte enables, 20-27 the count of extra words that follow, bit 31 "consecutive" (the extra words go to the
next registers; otherwise to the same register again). Each command is padded to an even word count. The reader keeps every write
in order (`writes`), folds them into one value per register (`final_registers`: a write changes only the bytes its enables name; a
write with no byte enabled changes nothing), and takes the fields from the folded values:

| Registers | Field |
|---|---|
| 0x40 | cull mode (bits 0-1: 0 none, 1 culls counter-clockwise fronts, 2 culls backs, the reset value) |
| 0x80 | texture units on (bits 0-2), bit 13 unit 2 uses coordinate 1 |
| 0x81, 0x83, 0x91, 0x93, 0x99, 0x9B | borders and parameter words of the three units; the sampler comes from them when a 0x21 record has no sampler block |
| 0x82, 0x84, 0x85, 0x8E (unit 1: 0x92, 0x94, 0x95, 0x96; unit 2: 0x9A, 0x9C, 0x9D, 0x9E) | size, LOD, address and format words |
| 0x8F | fragment lighting on (bit 0) |
| 0xC0-0xC4, 0xC8-0xCC, 0xD0-0xD4, 0xD8-0xDC, 0xF0-0xF4, 0xF8-0xFC, 0xE0, 0xFD | the six combiner stages, the buffer masks and color: `CombinerConfig::from_registers` (ALBW-57) |
| 0x100-0x107 | blend on, blend equations and factors, logic op, blend color, alpha test, stencil test, stencil operations, depth test and write, color write mask |
| 0x110-0x115 | framebuffer flush and invalidate, and the access words (`framebuffer_access`: color read, color write, depth/stencil read, depth/stencil write) |
| 0x23D | written once at the end of each list with the value 1 (not decoded) |
| 0x2C0-0x2C8 | vertex shader constants: kept in `writes`; the game's loader has them read as rows (`bch_lists.h`) |
| anything else | kept in `writes`, folded, and listed in `unmapped` |

## What the dump holds (counts only; 3,164 BCH files read, 7 of versions 6 and 8 not read; 16,561 materials)

- Every register any material writes is mapped: `unmapped` is empty for all 16,561. Every material writes with partial byte
  enables (0x80 with none, 0xE0 with byte 1, 0x100 and 0x104 with bytes 0-1, 0x112-0x115 with byte 0).
- Blend on in 16,551 (off in 10). Color factor pairs (source, destination, as the register stores them): (1, 0) 14,354;
  (6, 7) 2,091; (6, 1) 98; three others in 8 materials. The color equation is add in all but 8 and the alpha equation add in all
  but 14. Logic op 0 in 14,354, 6 in 2,207.
- Alpha test: off 15,352; function 6 in 1,199, function 1 in 8, function 3 in 2.
- Depth: test on, function 4, write on 15,397; test on, function 4, write off 1,016; test off 96; function 1 in 30; function 5 in 23.
  The color write mask is 15 in all. Stencil on in 71. Cull: back 16,534, none 18, front 9.
- Texture units: unit 0 in 16,224, unit 1 in 10,004, unit 2 in 566; the enable word is 1, 3 or 7 for exactly those (337 have none).
- Wrap (S, T): (2, 2) 20,052 [repeat], (3, 3) 4,501 [mirror], (0, 0) 1,286, (3, 2) 651, (2, 3) 145, (2, 0) 85, (3, 0) 37, four
  more pairs under 30 each. Magnify linear in all but 147 units; minify 4 in 24,714, 3 in 1,849, 5 in 47, 1 in 24, 260 in 16 (not a
  small number; as stored), 0 in 144. LOD bias is nonzero in 11,453 units and the border word in every one of the 26,794 used units.
- Texture coordinates (per used unit): mapping 0 (UV) transform 0 in 26,430, mapping 0 transform 2 in 52, mapping 2 transform 0 in
  311, mapping 3 transform 2 in 1.
- Light set 0 13,289; 1 535; 2 2,737. Fog 0 16,436; 1 125. Depth offset nonzero 2,032.
- Shader variants (the suffix of the shader name): `-nl` 9,914; `-rs-nl` 5,650; `-s2-nl` 979; `-ss-nl` 18.
- The combiner uses the lighting primary as a source in 16,438 materials and the lighting secondary in 15,378. Fragment lighting
  (0x8F) is never written (0 of 16,561: ALBW-58); the light environment is the game's (`docs/lighting-setup.md`).
- Each of a material's six stage constants equals one of its six constant colors in all 16,561 (so the constants are chosen from
  the color words; which color each stage takes: not worked out).
- All 16,561 materials' combiner configs built and ran on one fixed input (they were not compared).

## What this does not settle

- What the sampler block's flag byte, the wrap and filter numbers beyond the PICA's (wrap 0 clamp, 1 clamp to border, 2 repeat,
  3 mirror) and minify values 3 and 4 mean in the h3d format: not checked.
- The table slot names' mapping to the six tables (ALBW-59 counted five named slots in 15,449 materials): not worked out.
- The light bytes at +0xA4 and the light flags at +6, apart from bit 0 as the environment writer uses it: not worked out.
- What the vertex shader constant writes (0x2C0-0x2C8) hold: not decoded.
- Versions 6 and 8 (seven files): no layout.
