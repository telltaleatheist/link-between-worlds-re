# BCH animations

Reader: `src/platform/assets/bch_anim.{h,cpp}`, on `bch_view`. Tests: `tests/assets/anim_tests.cpp` (built-from-nothing files, values worked by hand).
Model bones come from `bch_model` (ALBW-61). Nothing here holds game data; the numbers below are counts from the dump.

## Where the game does it (USA code.bin, addresses checked in our binary)

The animation curve code is **separate** from the layout curves (ALBW-54, 0x003FF720). It lives at 0x005670A0-0x0067E8xx and 0x00690ADC-0x00690C88.

| Address | What |
|---|---|
| 0x005670A0 | curve evaluator entry: repeat handler, subtract start, jump through the table at 0x00714BB0 (interpolation x 0x20 + quantization x 4) |
| 0x005670D8 | cached variant (tables 0x00714C10, a search, and 0x00714C34, the next span; "The keys" below), the one the transform evaluator calls |
| 0x00566F70 | repeat handler (hold, wrap, mirror) |
| 0x00690ADC | evaluates a whole transform element; 0x00690C88 the nine independent slots |
| 0x003E1A24 | Hermite blend |
| 0x003E1F40 | euler angles to matrix, through the sine table at 0x006A6D54 (reproduced bit for bit, below) |
| 0x003E1DC8 | quaternion to 3x4 matrix, normalizing inside |
| 0x005680A0 | a baked transform element (primitive 7) |
| 0x0068FD18, 0x0068FC18 | baked vector and quaternion curves |
| 0x00567F40 | visibility elements |
| 0x00690240, 0x006911F4, 0x00691234 | material and camera elements: one slot, three slots |
| 0x00122688 | the camera animation player |
| 0x006905DC | the skeletal element loop (primitives 4, 7 and the rest) |
| 0x0067A5F0, 0x0067A510 | step, 64-bit and 32-bit keys |
| 0x0067AAB8, 0x0067A940 | linear, 64-bit and 32-bit keys |
| 0x0067B770, B678, B558, B458, B35C, B1D8 | Hermite, quantizations 0 to 5 |

## Container

Sections 8, 9, 10, 12 of the BCH content table hold skeletal, material, visibility and camera animations. Each animation: +0 name, +4 u16 flags,
+8 float frame count, +0xC element table, +0x10 element count. The loop flag is header flags bit 0: checked for camera animations (0x00122688 wraps or clamps on it, below); for skeletal ones it is read the same way, not checked in the skeletal player.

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

Every element is `name, type word (low half the target, high half the primitive), flags`, then the primitive's own words. The primitive says
what the rest is.

- **4, a nine-slot transform** (skeletal, 0x30 bytes; camera position): slots scale xyz, rotation xyz (radians), translation xyz at +0xC to +0x2C.
  Slot constant bits 6, 7, 8 (scale), 9, 10, 11 (rotation), 13, 14, 15 (translation). A group is absent **as a whole** when any of its bits is set
  (0x70000 scale, 0x380000 rotation, 0x1c00000 translation): 0x00690ADC tests the group, not the slot.
- **7, a baked transform** (skeletal, 0x18 bytes, 137 in the dump): words at +0xC scale, +0x10 rotation, +0x14 translation, each a pointer. Flags:
  scale absent 0x20 and constant 4; rotation absent 0x10 and constant 2; translation absent 8 and constant 1. A constant's pointer leads to 3 floats
  (scale, translation) or 4 (a quaternion x y z w). Otherwise it leads to a baked curve record `start, end, pre, post, values offset` (0x10 bytes):
  one value (3 or 4 floats) for each whole frame. At a whole frame the value is that frame's; at a fraction it is `a + frac * (b - a)` of
  the two around it, componentwise (a quaternion is not renormalized there; the matrix routine normalizes); where the range's end equals the
  frame it is the next value (0x0068FD18). The rotation matrix is the quaternion routine 0x003E1DC8.
- **8, visibility** (0x1C bytes, 113 in the dump): +8 start, +0xC end, +0x10 repeat modes, +0x14 a bit array, +0x18 the number of bits (frames).
  One bit means a constant (bit 0). Else the frame (repeat modes applied) minus the start picks the bit, the last bit when the range's end equals
  it; the bit says shown. Target 0x2f is a mesh of the model (the game keeps a mask of them); other targets set a flag byte (0x00567F40).
- **0 and 6, 3, 2, 5: slots** in material and camera animations: one slot (0 and 6), two (2), three (3), four (5). Bit i of the flags says slot i is a
  constant, bit 8 + i that it is absent (0x00690240, 0x006911F4, 0x00691234); otherwise the word is a curve. ALBW-62 had these two bits swapped.
- **Camera animations** (127: 85 with a position transform at target 0x25, 2 with a three-slot target 0x26, 50 with a three-slot target 0x29,
  37 with a single slot at target 0x2c): header bytes +0x18 to +0x23 hold the mode (byte +0x18) and the element index of each channel
  at +0x1a to +0x21 (0xff none). In the aim mode (mode 0, 3 animations) the game takes the position from the transform's translation, the point looked at
  from the channel at +0x1b, the roll from +0x1c and the field of view from +0x21 (0x00122688), and a slot left absent leaves its previous value. Mode 2
  (124 animations) feeds the +0x1e channel; what modes 1 and 2 do with their channels is **not checked**. Loop flag: wrapped (negative frames are brought
  up by whole lengths, then modulo the length; the modulo is the library routine at 0x00590DEC, read as fmodf) or held between 0 and the frame count.
- Where they are (names from the dump's own paths): camera animations in the Demo1 to Demo10 files, Demo6.szs, StaffRollCamera and TitleCamera;
  visibility animations in the Demo1, 3, 4, 5, 6, 7, 8, 9 and 10 files.

## Pose

Local = scale on the columns of the rotation, with the translation in the last column; world = parent world * local; skin = world * inverse bind
(3x4 affine). The game keeps scale apart from the rotation matrix (the bone record has the scale at +4 to +0xC and the matrix at +0x10): how a parent's
scale reaches its children is the skeleton's kind (docs/poses.md).

**The rotation is the game's own.** Euler angles go through 0x003E1F40: radians times 0x4222F983 (40.743664, 256 / 2 pi) give table units, 256 to a
turn. Each angle is made positive, reduced below 65536 by subtraction, split into a whole part (low 8 bits, the row) and a fraction. The table at
0x006A6D54 has 256 rows of four floats: sin, cos, the next row's sin minus this one's, the same for cos. Sine is `sin + frac * dsin`, cosine
`cos + frac * dcos`, with the sign of the angle put back on the sine. R = Rz * Ry * Rx. Multiplies and adds round separately (the VFP's chained
multiply-add). The table is **computable**, bit for bit: sin and cos of i / 256 turn in double, rounded to float, the slopes the difference of the
doubles rounded once, with exact 0 and 1 at the quarter turns. `src/crt/game_sine.h` generates it, so nothing is read from the game; the
differential test compares all 1,024 words with the game's. A committed hash (SHA-256 of the 4,096 table bytes, tested in `game_sine_hash`) keeps it independent of the host's libm: it printed the same on the Mac (Apple libm), WSL (glibc 2.39) and Windows (MSVC and clang-cl, UCRT). Every target builds with `-ffp-contract=off -fno-fast-math` (CMakeLists.txt). The routine, the table and the quaternion routine are tested bit for bit against the
original in Unicorn (tests/differential/test_game_sine.py). Angles the reduction loop cannot finish are guarded (docs/fixes.md).

A part the animation leaves absent keeps what the pose held, not 0 or 1: 0x00690ADC and 0x005680A0 do not write it. **The pose does start as the bind
pose**: when a model's instance is made, 0x00566750 (from 0x002C2D00) fills each joint's pose with its bone's own scale, rotation and translation. After that
nothing puts it back: a part one animation moved and the next leaves absent stays where the first left it ("How the game plays one", below), which
the viewer's evaluator, always starting from the bind pose, does not show. The dump fits: of 52,660 matched bones with an absent translation group 50,542 have a bind translation that is not zero, and of 4,819 with an absent rotation group 897
do not have a bind rotation of zero. A bone no element names keeps its bind transform. The frame is wrapped by the loop flag (modulo the frame count) or
held at 0 and the frame count.

## How a camera's animation is read

`src/game/sdk/h3d_element.cpp` has the curves and elements as the game's camera reads them (`0x005670A0`, `0x006911F4`, `0x00691234`,
`0x00690C88`), `src/game/common/file_select_camera.cpp` the player (`0x00122688`).

- **A curve** (`0x005670A0`): the frame is brought into the curve's own (`0x00566F70`), its keys searched from a guess as if they were
  evenly apart, and the value worked out between two keys. The original has a function for each of the 22 pairs of way (step, line,
  cubic) and packing; ours is one. A frame that is no number is taken as the first key's or the last's, by how each compares.
- **An element**: flags at +0x08 say for each number whether it is a constant, a curve or not there; one not there is left as the caller had it.
- **The camera's record**: +0x18 the way it is told, then which element tells each part (0xFF: none): +0x1A the place, +0x1B what is looked
  at, +0x1C the roll, +0x1E the turn, +0x21 the field of view in radians. What no element tells is the still camera's of the same number.
- **Way 0**: a place and what is looked at from there, with a roll. The original doesn't make the way it looks one long before it rolls about it,
  so with a roll its "up" comes out stretched; `0x00122C78` makes it one long again.
- **Way 1**: a view of 20 degrees from 40 away, straight on; nothing else is read. No file of the title's uses it.
- **Way 2**: a place and three angles, about x, then y, then z. What is looked at is 2 ahead.

## How the game plays one

A model's animator (docs/bch.md, "The animator"; `src/game/graphics/model_animator`) plays up to as many animations at once as it was made for. Each game step it does two
things: it moves the animations on (0x00169A80), then writes what they say into the model (0x00168E9C, over `src/game/sdk/h3d_play` and `h3d_curve`).

**Asking for one.** A request names up to three animations, each with the frame it starts at, its rate (frames for each step; below 0 it runs backward, and from
frame 0 then starts at its last), its last frame, its share, and whether it goes round. A last frame below 0 and a loop below 0 mean what the
animation's own record says. The request also has the frames of a fade, and whether what played before goes on while it fades out.

- The same animations as play already: in a step they start again where they are, with no fade. 0x001696F8, which asks at once, does nothing then.
- Others: what plays moves to the second array, to fade out, and the new ones start. If half or more of an earlier fade is still to be seen, that one keeps
  fading, and what had been fading in is dropped at once.
- With no fade asked for (0 frames or fewer) the fade is over in one step.

**A step.** One just started stays on its first frame. After that the rate is added. Past the last frame, one that goes round has the last frame taken off, once, and its rounds
counted; another stays on the last frame. Before frame 0 it is the same the other way. Those fading out move only when asked to, and only skeletal ones: no other
kind fades, what played before simply stops.

**Writing.** Without a fade, each animation that moved is written, and once more after it stops, so its last frame is seen; one standing still is left out. Several at
once are written one over the other: the last wins. In a fade every joint gets a weighted sum: the old ones by what is left of the fade, the new
ones by the rest, each times its own share. The part left goes down by the same amount each step, and below 0.01 the fade is over. Sizes, turns and places are summed
apart, so a part only one animation has counts wholly as that one's, and a part none has stays as it was. Turns are summed as quaternions, turned to the same side first, and made
a matrix again at the end. A sum of nothing leaves that joint unturned, and the joints after it are not divided by their weights at all: a slip of the
original's, kept, which needs shares near 0 to show.

**A joint's pose** has flags: 0x2 moved, to be worked out again; 0x2800000 its size is 1; 0xC000000 its turn and place change nothing. An animation that writes the joint clears the second, and the first when it has a size.
A clip of whole matrices (primitive 9; the game's files have none) writes the model's joint matrix instead, and in a fade is written whole, never summed.

**Curves.** The span of two keys read last is kept in a slot, one for each curve, as a cubic. While the frame stays in it, the keys aren't looked at again: the value is
`(p0 + p1 t) + ((p2 + p3 t) t) t`, t the frames since the span's first key (0x005670D8). "The keys" says what happens when it leaves.

**Materials.** A color track writes its parts one by one, 0 to 1 made 0 to 255; a texture's size, turn and place go to its coordinator; a pattern index picks one of the animation's
textures, and a bit in the state's +0x02 says whether its format is 0xC. **Visibility:** one bit for each frame; target 0x2F is one mesh, any other the whole model.

**Making one play.** What most actors do with an animator, one call each (`src/game/graphics/model_animator`, `model_instance`):

| Address | What it does |
|---|---|
| 0x00169608, 0x00169688 | finds a file's material or skeletal animation by its name and puts it in the animator's table; none of that name leaves the place empty |
| 0x00133870 | binds an animation of the table to an instance, so its tracks find its materials or joints |
| 0x00584D1C | leaves a joint and all below it out of what the animator moves |
| 0x002C11E8 | a request for one animation, from its start at rate 1 |
| 0x001692F8 | keeps a request for the next step |
| 0x0016898C | starts a request at once; the same animations as play already start again, with no fade, and whatever waited for the next step is forgotten |
| 0x003B59C8 | asks for nothing to play, and puts every joint back as the model's file has it |
| 0x00564A78, 0x00584C14 | a joint's number, or a mesh's place, by its name in the model's file |

A model whose file names no meshes makes 0x00584C14 read through null: it is asked only of models that have the names.

`startup_model_play` compares these with the original's on a bee, a door switch, a church's door and a scene's model.

Tested by `startup_model_anim` (tests/differential/test_model_anim.py) against the original on the game's own models. Its longest clips (over 60 frames) are played to their end in steps of more than one frame.

## The keys

`src/game/sdk/h3d_keys`. A curve's keys are packed in one of eight ways (the table under "Curves"; the byte at the curve's +0x0D), and the original has two functions for each way, in two tables, and
two more under each function of the second: 32 in all. They are the same steps with a different key, so ours are two functions and one table of what differs.

**First the next span** (0x00714C34), when the slot has one and the frame is at its end or past it. The slot remembers the key its span ended at. The span from that key to the next is tried, and only that one: when the
frame isn't in it, the search below runs. At the last key the rounds go up by one, and the curve's end says what follows: hold (the last key's value for good), round again (from the first key),
or there and back (from the last key backward, every second round). This is the way a clip played forward goes, one span after another.

**Else a search** (0x00714C10), also when the frame is before the slot's span, as when a clip starts again or runs backward. The frame is first brought into the curve's range: before the first frame and past the last key the ends' bytes say hold,
round again or there and back, and the round is counted from the frame times 1 / length. Then it walks key by key to the last one at or before the frame. It starts at the
key the slot remembers, or, with none, where the key would be if they were spread evenly.

**What differs from kind to kind:**

- Kinds 0, 3 and 6 have float frames, compared as floats. The others have whole numbers: the frame is divided by the frame scale and cut to a whole number (kind 4 counts in 32nds, signed), and whole numbers are compared.
- A span's ends are summed in another order: float keys `(key + start) + rounds`, whole ones `(key * scale + rounds) + start`; backward both are `(start - key) + rounds`.
- Slopes are floats (0, 3), 16 bits over 256 (1, 4), 12 bits over 32 (2, 5), or none, read as 0 (6, 7; backward as -0).
- Kinds 0, 1 and 2 have a slope before the key and one after it. Backward, the original still takes the first key's slope after it and the second's before it, each with its sign turned, though the way back needs the
  other two. It would show only at a key whose two slopes differ.

**Kept from the original:** the search has no check for either end of the keys. A key before the frame that isn't there is looked for in whatever the file has next to them, and ours reads the same bytes (a pointer there reads as the
address the loader made of it), up to the end of that part of the file, where ours stops. Among 12-bit or 8-bit keys, a frame less than one unit from the end of a backward round is looked for below 0, which
no key is, so the original runs down through memory until it faults. **None of this happens with the game's own files** (every curve of the models' animations in the dump was looked at): each curve's first key is at its first frame and its last at its last, all have at
least two, and none goes there and back.

Tested by `startup_curve_keys` (tests/differential/test_curve_keys.py): made-up curves of all eight kinds, value and slot compared after every frame; `startup_curve_keys_end` has the searches that
leave the keys and don't come back. The kinds the game's files have are also played in whole clips by
`startup_model_anim`: all eight, with every interpolation the files use for them.

## Not decoded or not checked

- Scale compensation.
- What an action ties to its animation's frames (0x0010DBB4, asked when the animator's +0xA4 is set).
- Version 6 and 8 files (7): refused, as for models.

## Dump counts (local check, never committed)

Animations read: 9,911 skeletal, 2,420 material, 42 visibility, 127 camera; 7 files not read (version). Curves by interpolation and quantization: step 6 x1,016,
step 7 x754, linear 6 x83, linear 7 x1,006, Hermite 0 x1,965, 1 x519, 2 x1,493, 3 x276,906, 4 x595, 5 x3,830; no invalid curve. Repeat modes (pre, post):
0/0 x282,572, 0/1 x32, 1/0 x864, 1/1 x5,304. Loop flag set on 5,818, clear on 6,682. Skeletal tracks: 162,610, of which 129,394 name a bone of the archive's
best-matching model; 83 animations have no model with a matching name.

Decoded in full: 113 visibility elements (103 constants, 10 with bits; all valid, all target 0x2f), 137 baked transforms (rotation: 100 curves, 7 constants,
30 absent; translation: 31 curves, 2 constants, 104 absent; scale: 9 constants, 128 absent), 127 camera animations with 174 elements. None unsupported; all
evaluate at their first and last frame.

Poses with the game's sine: 19,656 (every skeletal animation with a model, at frame 0 and at its last frame): 0 non-finite matrices. Against the same poses with
`sinf` and `cosf`: of 298,548 bone matrices (world and skinning) 269,431 differ by more than 1e-6 and 3,990 by more than 1e-3; of the poses 18,132 have one over
1e-6 and 540 over 1e-3.
