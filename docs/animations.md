# BCH animations

Reader: `src/platform/assets/bch_anim.{h,cpp}`, on `bch_view`. Tests: `tests/assets/anim_tests.cpp` (built-from-nothing files, values worked by hand).
Model bones come from `bch_model` (ALBW-61). Nothing here holds game data; the numbers below are counts from the dump.

## Where the game does it (USA code.bin, addresses checked in our binary)

The animation curve code is **separate** from the layout curves (ALBW-54, 0x003FF720). It lives at 0x005670A0-0x0067E8xx and 0x00690ADC-0x00690C88.

| Address | What |
|---|---|
| 0x005670A0 | curve evaluator entry: repeat handler, subtract start, jump through the table at 0x00714BB0 (interpolation x 0x20 + quantization x 4) |
| 0x005670D8 | cached variant (tables 0x00714C10 / 0x00714C34), the one the transform evaluator calls |
| 0x00566F70 | repeat handler (hold, wrap, mirror) |
| 0x00690ADC | evaluates a whole transform element; 0x00690C88 the nine independent slots |
| 0x003E1A24 | Hermite blend |
| 0x003E1F40 | euler angles to matrix (the game interpolates a sine table at 0x006A6D54; we use sinf/cosf) |
| 0x0067A5F0, 0x0067A510 | step, 64-bit and 32-bit keys |
| 0x0067AAB8, 0x0067A940 | linear, 64-bit and 32-bit keys |
| 0x0067B770, B678, B558, B458, B35C, B1D8 | Hermite, quantizations 0 to 5 |

## Container

Sections 8, 9, 10, 12 of the BCH content table hold skeletal, material, visibility and camera animations. Each animation: +0 name, +4 u16 flags,
+8 float frame count, +0xC element table, +0x10 element count. The loop flag is read as flags bit 0; **not checked in the game's code**.

## Curves

Curve record, 0x24 bytes: start, end, pre-repeat u8, post-repeat u8, index u16, interpolation u8 (0 step, 1 linear, 2 Hermite),
quantization u8, key count u16, value scale, value offset, frame scale, 1/length, keys pointer. A second stored form (27 animations of the dump)
is a 0x14-byte head whose word at +0x10 is 1 and whose pointer leads to a 0x20-byte record with the same fields in another order; both read the same.

| Interp, quant | Key | Layout |
|---|---|---|
| Hermite 0 | 16 | f32 frame, value, in-slope, out-slope |
| Hermite 1 | 8 | u32 frame(12) / value(20); s16 in and out slope, over 256 |
| Hermite 2 | 6 | u8 frame, u16 value, 12-bit in and out slopes over 32 |
| Hermite 3 | 12 | f32 frame, value, one slope |
| Hermite 4 | 6 | u16 frame over 32, u16 value, s16 slope over 256 |
| Hermite 5 | 4 | u8 frame, 12-bit value, 12-bit slope over 32 |
| Step / linear 6 | 8 | f32 frame, value |
| Step / linear 7 | 4 | u32 frame(12) / value(20) |

Quantized values are `offset + q * scale`; quantized frames are `index * frame_scale`. Frames are relative to the curve's start. The key is the last
one at or before the frame; before the first key the first pair extrapolates (as the game does); at or past the last key its value. Hermite is the
game's blend: `v0 + (v1 - v0)(3 - 2t)t^2 + dt(t-1)^2 m0 + dt(t-1)t m1`, slopes per frame. Repeat modes: 0 hold, 1 wrap, 2 mirror; any other leaves the frame as is.
Not preserved: the game compares integer key indexes for the 12-bit and 8-bit keys; a float search gives the same pair for sorted keys.

## Elements

Skeletal element (type word 0x00040000, 0x30 bytes): name, type, flags, then nine slots (scale xyz, rotation xyz in radians, translation xyz). Flags: bits
6-8, 9-11, 13-15 = slot is a float constant; bits 16-24 = slot absent (scale 1, rotation 0, translation 0). A null pointer with neither bit is absent.
Material element: type low half = target, high half = primitive (0 and 6: 1 slot, 2: 2, 5: 4); slot i is absent at flag bit i, constant at bit 8+i
(**inferred from the flag histograms, not checked in the game's code**).

## Pose

Local = T * R * S with R = Rz * Ry * Rx, column vectors; world = parent world * local; skin = world * inverse bind (3x4 affine). A bone no element names
keeps its bind transform; a frame is clamped to [0, frames], or wrapped when the loop flag is set. Parent scale compensation: not checked.

## Not decoded (flagged, never guessed)

- Visibility (section 10): headers and names only, no elements (42 animations).
- Skeletal elements with type word 0x00070000 (137): kept, flagged unsupported.
- Camera (section 12): headers only (127).
- Version 6 and 8 files (7): refused, as for models.

## Dump counts (local check, never committed)

Animations read: 9,911 skeletal, 2,420 material, 42 visibility, 127 camera; 7 files not read (version). Curves by interpolation and quantization: step 6 x1,016,
step 7 x754, linear 6 x83, linear 7 x1,006, Hermite 0 x1,965, 1 x519, 2 x1,493, 3 x276,906, 4 x595, 5 x3,830; no invalid curve. Repeat modes (pre, post):
0/0 x282,572, 0/1 x32, 1/0 x864, 1/1 x5,304. Loop flag set on 5,818, clear on 6,682. Skeletal tracks: 162,610, of which 129,394 name a bone of the archive's
best-matching model; 83 animations have no model with a matching name. 19,656 poses (every skeletal animation with a model, at frame 0 and at its last frame):
0 non-finite matrices.
