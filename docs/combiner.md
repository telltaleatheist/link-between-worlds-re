# The texture combiner, as integer math

`src/platform/gfx/combiner/combiner.*` is a CPU reference of the PICA200's texture combiner (the "TEV"): `combine(config,
inputs)` takes one pixel's inputs and a six-stage configuration and gives the 8-bit RGBA the stages produce. It is plain
integer arithmetic on 8-bit channels, with no GPU code, and the game does not call it yet. Its job is to be the answer any
shader we generate is checked against (a shader run on a test pixel must give these bytes, or the difference is a finding).

The config structs mirror the registers' fields, so the same struct can later drive shader generation:
`TevStage::from_words` takes a stage's five register words, `CombinerConfig::from_registers` takes six stages' words, the
word at 0xE0 and the one at 0xFD. `tests/gfx/combiner_tests.cpp` is the test program; `tests/differential/test_combiner.py`
registers each of its tests with the ledger (`combiner_*`).

## The registers

Six stages, five words each: stages 0 to 3 at 0xC0, 0xC8, 0xD0, 0xD8 and stages 4 and 5 at 0xF0, 0xF8 (the three words
between each pair are unused). The words are: sources, operands, operations, constant color, scales.

| Word | Bits |
|---|---|
| +0 sources | color 0-3, 4-7, 8-11; alpha 16-19, 20-23, 24-27 |
| +1 operands | color 0-3, 4-7, 8-11; alpha 12-14, 16-18, 20-22 |
| +2 operations | color 0-3; alpha 16-19 |
| +3 constant | red 0-7, green 8-15, blue 16-23, alpha 24-31 |
| +4 scales | color 0-1; alpha 16-17 (the multiplier is 1 << code) |

0xE0 (shared with fog: bits 0-7 and 16-31 belong to fog) holds the buffer update masks, bits 8-11 for color and 12-15 for
alpha, one bit per stage 0 to 3. 0xFD is the buffer's initial color (red in the low byte). Evidence for the numbers: the
enum values are libctru's `gpu/enums.h` (GPU_TEVSRC, GPU_TEVOP_RGB, GPU_TEVOP_A, GPU_COMBINEFUNC, GPU_TEVSCALE); the bit
positions agree between albw-native's `native/assets/bch.c` (`mat_reg`, the stage bases, 0xE0 and 0xFD) and the Azahar
register header (`TevStageConfig`). 3dbrew's register page could not be fetched (it answered 403 to a script), so it was not
consulted.

## The rules and where each comes from

All rules are per channel unless it says otherwise. `/` is integer division that drops the fraction.

| Rule | Value | Source |
|---|---|---|
| Sources 0 to 6 | vertex color, fragment primary, fragment secondary, textures 0 to 3 | libctru enums; albw-native `render.c` (FS_TEV) |
| Source 13 / 14 / 15 | buffer / this stage's constant / previous stage's output (zero at stage 0) | the same |
| Sources 7 to 12 | not defined; read as zero here | our choice; the game never uses them (see the check) |
| Color operands | rgb, 1-rgb, alpha, 1-alpha, red, 1-red, green, 1-green, blue, 1-blue (codes 0 to 5, 8, 9, 12, 13) | libctru; Azahar `GetColorModifier` |
| Alpha operands | alpha, 1-alpha, red, 1-red, green, 1-green, blue, 1-blue (0 to 7) | libctru; Azahar `GetAlphaModifier` |
| "1 minus x" | 255 - x | Azahar |
| Replace | a | all |
| Modulate | a * b / 255 | Azahar `ColorCombine` |
| Add | min(a + b, 255) | Azahar |
| Add signed | clamp(a + b - 128, 0, 255) | Azahar (albw-native: a + b - 0.5, floats) |
| Interpolate | (a * c + b * (255 - c)) / 255 | Azahar |
| Subtract | max(a - b, 0) | Azahar |
| Multiply add | min((a * b + 255 * c) / 255, 255) | Azahar |
| Add multiply | min(a + b, 255) * c / 255 | Azahar |
| Dot3 | per channel ((2a - 255) * (2b - 255) + 128) / 256, the three summed, clamped 0 to 255, written to all three channels | Azahar; see question 2 |
| Dot3 with alpha | the same scalar goes to alpha too, before the color scale; the alpha scale then applies | Azahar (the alpha path is ignored) |
| Alpha operations | replace, modulate, add, add signed, interpolate, subtract, multiply add, add multiply; dot3 acts as replace | Azahar `AlphaCombine` |
| Scale | the result times 1, 2 or 4, clamped to 255, after the combine; code 3 acts as 1 | Azahar; see question 5 |
| Stage chain | stage i's "previous" is stage i-1's output; the output of stage 5 is the result | all |
| Buffer | stages 0 to 3 may write their rgb and alpha (separate bits) into the buffer. A stage reads the buffer as it stood before the previous stage's update, so an update is first seen two stages later | albw-native (render.c lines 702-714) and Azahar (`combiner_buffer`, `next_combiner_buffer`) agree |

Why the integer forms: Azahar's code comments say its Dot3 is "not fully accurate" but that hardware results show a
per-component limit of 1/256; its other rules are the plain integer forms of the equations, and none of them was checked
against hardware here ("not checked"). albw-native's combiner is float GLSL, so it cannot say what the hardware rounds to.
Both programs were read. No code was copied: albw-native's FS_TEV is floats, so only its numbering and its buffer behavior
were used (GPL-2.0-or-later, credit spacestate1); Azahar's integer rules were read and written again.

## Where the sources disagree (hardware questions)

Nobody here has a 3DS that can run a probe, so each of these stays a question; the reference follows the row marked "ours".

1. **Rounding of modulate and interpolate.** Azahar truncates (`a * b / 255`). A float shader quantized afterwards, as
   albw-native's is, rounds to nearest in the framebuffer, so 200 * 200 gives 157 there and 156 here. Ours: truncate.
   A shader generated from this config needs the same truncation, or it will differ by 1 on about half of the values.
2. **Dot3 scaling.** Azahar: `((2a-255)(2b-255) + 128) / 256` per channel. albw-native's float form is
   4 * dot(a - 0.5, b - 0.5), a different rounding of the same product; they can differ by a few units (Azahar's own
   note says "+/-3"). Ours: Azahar's. The game does not use Dot3 (see the check), so this has no effect on play yet.
3. **Alpha of Dot3_RGBA.** Azahar: the unscaled color result times the alpha scale. albw-native: the color result after the
   color scale. Ours: Azahar's. Not used by the game.
4. **The buffer at stage 0.** albw-native starts the buffer as register 0xFD for stage 0. Azahar's stage 0 reads zero and
   stage 1 reads 0xFD. Ours: 0xFD at stage 0 (albw-native). The game never reads the buffer at stage 0 (see the check), so
   the two cannot differ on its materials.
5. **Scale code 3.** albw-native's loader gives 8 (1 << 3); Azahar's multiplier gives 1 for a code over 2. Ours: 1. The
   game uses codes 0, 1 and 2 only.
6. **Stage 0 reading "previous".** Azahar substitutes the third color source when the first or second color source is
   "previous" at stage 0. Ours: stage 0's previous is zero and nothing is substituted, as the only evidence for the
   substitution is that one emulator's code; in the game's materials stage 0 never reads previous in a color slot, but in an alpha slot it does
   684 times (an alpha slot is not covered by Azahar's substitution), where we read zero.

## The local check (counts only, not committed)

A scratch program (kept outside the repo) read every material of every BCH in the reference dump, by way of albw-native's
loader for the material command words (registers 0xC0 to 0xF8, 0xE0, 0xFD; the layout is in `docs/texture-files.md`), and
counted what the combiner stages hold. On 2026-12-16: **3,164 BCH files read** (the 7 of versions 6 and 8 are not read),
**16,561 materials**, every one of them writing all six stages (99,366 stages), so a pass-through stage counts too. Counts are
of the sources and operands a stage's operation actually reads (the second source of a replace is not counted):

- Color operations: modulate 43,517; multiply add 30,315; add signed 13,142; replace 6,545; interpolate 4,237; add 982;
  subtract 402; add multiply 226. **Dot3: 0.** No undefined operation codes.
- Alpha operations: replace 66,300; modulate 30,484; add 797; subtract 704; add signed 601; add multiply 278; multiply add
  109; interpolate 93. Dot3 as an alpha operation: 0.
- Color sources: previous 71,509; buffer 40,919; constant 36,895; fragment secondary 29,744; fragment primary 16,790;
  texture 0 15,960; vertex color 13,846; texture 1 1,169; texture 2 133. **Texture 3 and sources 7 to 12: 0.**
- Alpha sources: previous 67,069; texture 0 29,388; vertex color 17,984; constant 16,010; texture 1 1,070; texture 2 587;
  buffer 351; fragment secondary 275; fragment primary 178.
- Color operands: rgb 191,292; alpha 33,925; 1-alpha 1,117; 1-rgb 288; green 222; red 62; blue 55; 1-red 2; 1-green 2. Alpha
  operands: alpha 115,769; red 16,021; 1-alpha 499; green 249; 1-red 189; blue 179; 1-green 6. (1-blue: 0.)
- Scales: color x1 83,284, x2 15,622, x4 460; alpha x1 97,367, x2 1,394, x4 605.
- Buffer: 15,276 materials write the buffer's rgb and 284 its alpha. Every material has a nonzero buffer color at 0xFD;
  16,217 of them 0xFF000000 (alpha 255, black). Stage 0 reads the buffer in no material; stage 1 reads it in 64.
- Stage 0 reading "previous": in no color slot, in 684 alpha slots.

The practical result: the game needs modulate, multiply add, add signed, interpolate, add, subtract, add multiply and replace,
the buffer with its two-stage delay, and scales up to 4. Dot3, texture 3 and the undefined codes are never reached, so
questions 2, 3 and 5 cannot show in play today; questions 1 and 6 can.
