# The first hand-ported batch (ALBW-70)

Since the owner chose native objects (#847, 2026-12-16), the hold this batch worked under (#834) is lifted: any function may be ported,
under the rules of `docs/native-objects.md`. The page is kept as the record of the batch.

What it is: the game's own small functions with nothing behind a pointer that a 64-bit plan could change, written by hand in
`src/game/` and run against the original's machine code in Unicorn on the same bytes, with every branch of the original hit once
(`tests/differential/test_leaves.py`, `test_leaf_ptr.py`; the harness is `tests/leaf/leaf_run.py`, which records which conditional
instructions held and failed). `tools/leaf_candidates.py` selects the candidates; `docs/leaf-functions.md` lists them and the
ported ones, by category.

Two categories (Dispatch decision #834): a **pure leaf** touches only registers, the stack and read-only data; a **scalar-pointer**
function reads and writes through pointer arguments, but only fixed-size scalars (floats, ints, vectors, matrices, quaternions,
arrays of them). Nothing here loads a pointer from memory, touches a struct holding a pointer or writes a global.

Where it lives: `src/game/crt` (runtime leaves), `engine` (interpolation, vector, matrix, camera and quaternion math, the table
exp and log), `common` (fixed-point and date numerics, the LZ unpacker, word fill), `sound` (wave sizes), and the audio helpers in
`src/platform/audio/seq_math.cpp`. Each function starts with its address. The in-place cases (output the same as an input) are run
where the original allows them. Departures are in `docs/fixes.md`.

Not checked: the 64-bit layout of anything beyond scalars (outside this batch by design); the error path of `0x6920B0` (it calls
out of the runtime), so that function stays partial; the partials `0x414730`, `0x41CE60`, `0x560A68`, `0x560AB8` are not
completed here (they need the voice object, the channel update or the game's text object, which are pointer-bearing). Branches
the original cannot reach by any input (a sign-parity proof for the negative-zero determinant; two equal-compare branches in the
matrix-to-quaternion code) are waived in the tests with the reason written beside each.

## The second batch (ALBW-71)

13 more functions, 2.18 KB, written by hand from the disassembly: the five Euler-angle matrices (`src/game/engine/euler_angles.cpp`), a segment side test, a box from a
center and size, two rotations about z built from a direction (`geometry_leaves.cpp`), two color packers (`src/game/graphics/color_pack.cpp`) and the game's memory
clear and copy (`src/game/common/mem_copy.cpp`). Each is run against the original in Unicorn on edge and random inputs, with overlapping pointers where the code reads after it
has begun to write, with every instruction and both outcomes of every condition reached, and has a break its test fails.

What the batch found: the leaf tests must build with `-ffp-model=strict` (docs/arm-arithmetic.md). The selector's list overstates what #834 allows: most of the 262
functions are methods of game objects (a pointer to an object, whose first word is a vtable), not helpers on a vector or matrix, so they wait for the 64-bit plan. They stay
on the list in `docs/leaf-functions.md` with what each calls; a function is moved off it only by being ported. This batch unlocked no new candidates: the callers of what it
ported all contain a loop, a table read from the game's data or a call to something not ported.
