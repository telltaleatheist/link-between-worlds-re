# The first hand-ported batch (ALBW-70)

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
