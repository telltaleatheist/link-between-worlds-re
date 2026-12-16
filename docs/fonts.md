# The game's fonts

Read by `src/platform/assets/font.{h,cpp}` (header, sheets, widths, maps) and `font_layout.{h,cpp}` (a UTF-8 string to glyph
quads). Tests: `tests/assets/font_tests.cpp` (made-up fonts only), run through the ledger as `fonts_*`.

## What the dump has

Two fonts, both little-endian FFNT (the BFFNT kind), both entries of `/US/RegionBoot.szs` stored under hash-only names.
No CFNT/BCFNT file and no loose font file anywhere in the dump. The game's own strings name `MessageFont.bffnt` and
`HyliaFont.bffnt` (code.bin 0x13B3D4, 0x13B3E8), but the name hashes do not match either entry, so which file is which
**is settled** (ALBW-85): the SARC hash (key 0x65) of `US/Font/MessageFont.bffnt` is 7aa81e23, the large font's, and of `US/Font/HyliaFont.bffnt` 71705849, the small one's (the path format `%s/Font` is at code.bin 0x0013B40C, the names at 0x0013B3D4 and 0x0013B3E8). The large font is the message font.

| | small (hash 71705849) | large (hash 7aa81e23) |
|---|---|---|
| file size | 24,888 bytes | 274,400 bytes |
| line feed, height, width, ascent | 24, 24, 18, 17 | 24, 24, 18, 18 |
| sheet | 1 of 1024x32, A4 | 1 of 512x1024, A4 |
| cell | 18x23, 53 x 1 | 18x24, 26 x 40 |
| baseline | 16 | 18 |
| glyphs | 49 | 686 |
| character maps | table 0020-005F | direct 00AE-0107, tables 0020-00AC, 010A-0192, 037E-0451, 3000-30FC, scan 0000-FFFF |
| characters mapped | 49 (Basic Latin only: capitals, digits, punctuation, no lowercase) | 686 |

The large font maps Basic Latin (93), Latin-1 (94), Latin Extended-A (85) and -B (7), Greek (73), Cyrillic (66),
punctuation (19 + 13), Hiragana (83), Katakana (86), arrows, math, shapes and symbols (a few each). Every accented letter of
French, German, Spanish, Italian and Portuguese, plus the curly quotes, ellipsis, dashes, euro and pound signs, is present
(checked: 32/32, 7/7, 12/12, 6/6, 4/4, 9/9). The small font has none of them. Neither font carries a kerning block.

## Layout of the file

Rules come from the two files (checked by arithmetic: A4 sheet bytes = width x height / 2, every offset lands on a block
body) and from the game's loader at 00420F0C (accepts CFNT, CFNU, FFNT, FFNU; checks the header with 003E6600, version
0x04000000 for FFNT; walks blocks from the header size, each next block at the previous one's size; the FFNT converter at
004210B4 turns block offsets into pointers; it also looks for a KRNG block). Public format references: **not checked**
(the one page tried refused the request).

- Header 0x14: `FFNT`, BOM 0xFEFF, header size, version (top byte 4, next byte 0), file size, block count.
- FINF (0x20): type, height, width, ascent, line feed (u16), replacement glyph index (u16), default widths
  (left s8, glyph u8, advance u8), encoding (1 = UTF-16), then the offsets of TGLP, CWDH and CMAP bodies (block start + 8).
- TGLP: cell width and height, sheet count, max advance, sheet size, baseline, format code (0xB = A4; same numbering as
  `albw_gfx::TexFormat`), columns, rows, sheet width and height, offset of the sheet data.
- CWDH: first and last glyph index, next offset, then one (left, glyph width, advance) per glyph. Chained.
- CMAP: first and last code, method, next offset, data. 0 direct (u16 index offset: index = code - first + offset), 1 table
  (u16 per code, 0xFFFF = none), 2 scan (u16 count, then ascending (code, index) pairs). The maps are tried in file order;
  a hole in a table falls through to the next map.
- Glyph cells: pitch is cell size + 1, one empty pixel on the left and top: x = col x (cellW + 1) + 1,
  y = row x (cellH + 1) + 1. Checked on both fonts: column 0 of every cell has no ink, and no glyph's ink passes its
  stated glyph width.
- Glyph index to sheet: index / (columns x rows); within a sheet, row-major.

## Choices made

- The reader refuses what does not fit (counts, offsets, loops, indices past the sheets) and never reads outside the file.
  CFNT is reported as not read (none in the dump).
- A character the font lacks, or any code over 0xFFFF, gives the replacement glyph (FINF's index; 0 in both fonts).
- Layout: the quad's x is the pen plus the glyph's left offset, the pen moves by the advance, `\n` returns to x 0 and moves
  down one line feed, `\r` is skipped, a glyph of width 0 moves the pen and makes no quad. Bad UTF-8 is U+FFFD.
  How the game itself resolves the replacement glyph at run time (past the loader): not checked.

## Recommendation for the HUD and menus

- Use the **large font** for everything readable: menu text, item names, prompts. It is the only one with the accented
  letters, lowercase, Cyrillic and kana, so translations and the setup screens work. 24 px lines at 1x; draw at whole
  multiples (2x for a 1440p-class screen) and filter nearest or linear as ALBW-14 decides. It is A4, so it takes any tint.
- Use the **small font** only for counters and labels that are numbers and capitals (rupees, keys, hearts' numbers, timers):
  49 glyphs, digits and capitals, same 24 px line.
- Our own text (setup, options) in a language the game's fonts lack is outside these fonts; that stays an open question for
  ALBW-14.
