# Upstream's functions running in our program

Upstream (albw-decomp-ai) has byte-exact sources for most of the game's functions. The ones that run in our program as they
are, unchanged, are those whose meaning does not depend on the size of a pointer: this page says which
they are, how each is checked against the original, and what was left out and why. The first batch came in with ALBW-88,
the second, with game globals used by name, with ALBW-103. Both were chosen while #834 held porting to such code; since
the owner chose native objects (#847, 2026-12-16) the rest of upstream's code is the reference for functions rewritten by hand to
native classes (docs/native-objects.md), and these batches are the part that needs no rewriting.

## Which functions

`tools/pointer_layout.py` compiles every upstream source for a 32-bit and a 64-bit target and sorts it (docs/64bit.md): **free**
(the same memory accesses on both, no pointer word in memory, no cast between pointers and integers), **casts** or **layout**.
The class is the inventory's `pointer_class` column (docs/port-inventory.tsv, from `shared/pointer_classes.tsv`).

`tools/upstream_batch.py` picks from the free class the functions whose source

- uses only game globals that #846 allows (below, "Globals"), each of whose start-up initializers is ported in our tree; has
  no inline assembly, makes no call through a pointer and declares no virtual function (objects of such a class hold a
  vtable pointer; the measure's -O1 IR can lose its stores: `004942CC`, a destructor, is classed free and writes one at -O2);
- exports exactly one function, this address's (a source several identical functions share serves each of them);
- takes integers of 32 bits or fewer, pointers and floats (at most four of the first two and eight floats) and returns nothing,
  such an integer, a 64-bit integer or a float: what reaches the original in r0-r3 and s0-s7 and what the test can call;
- calls only functions that qualify themselves, declared with the callee's own signature (a caller that passes a `u32` where
  the callee takes a pointer is not free, though each source on its own is). Callers of anything else wait;
- has none of the arithmetic that clang builds differently from armcc and no flag covers, in its source and in the
  original's machine code both (`shared/arith_patterns.tsv`, the `hand` column; docs/arm-arithmetic.md, "What armcc
  emitted"): a shift by a register, a float cut to 8 or 16 bits, a division armcc made a reciprocal multiply, a sum armcc
  split. Those are ported by hand in our tree with `src/crt/arm_arith.h`; upstream's source is never edited.

`tools/upstream_trial.py` then tries each one as its test will (below) and leaves out, in `shared/upstream_excluded.tsv`, those
that cannot pass, with the reason and the inputs that show it; `tools/upstream_batch.py --exclude` makes the batch without them
and their callers: `shared/upstream_linked.tsv`. The trial chooses; it records no pass. The passes are the ledger's.

    python3 tools/pointer_layout.py BUILD --jobs 12 --json pl.json --tsv shared/pointer_classes.tsv
    ALBW_CODE_BIN=... <test python> tools/game_globals.py pl.json BUILD --json-out gg.json   # shared/game_globals.tsv, global_users.tsv
    python3 tools/upstream_batch.py pl.json --globals gg.json
    ALBW_CODE_BIN=... <test python> tools/upstream_trial.py
    python3 tools/upstream_batch.py pl.json --globals gg.json --exclude shared/upstream_excluded.tsv
    <test python> tools/upstream_trial.py --ported --story ALBW-<n>   # their docs/ported.tsv rows, and the groups moved
    python3 tools/port_progress.py --fill

Free-class functions that turn out to depend on the pointer size after all get a note in the inventory's class column
(`shared/pointer_class_notes.tsv`): `free*: wraps` (below) and `free*: an integer passed as a pointer` (a caller whose declaration of its callee has an
integer where the callee has a pointer, or the reverse). Other declarations that differ from the callee's (upstream only had
to match registers: `void` against a `bool` result, a missing parameter) leave the caller out of the batch without a note.

## Replaced by ours

When our own code takes over a function, upstream's copy goes: `shared/replaced_by_ours.tsv` lists each one, with what replaces
it and the story. It is generated from `docs/ported.tsv` (a `full` or `replacement` row whose place is in our tree) by
`tools/replaced_by_ours.py`, which `tools/inventory.py` runs, so a story that regenerates the inventory has nothing more to
do. Three things follow from it:

- CMake leaves the copy's source out of `albw_game`, unless its file also has a function that is still upstream's
  (`left_out` says no);
- the function leaves its upstream test (it stays in `shared/upstream_linked.tsv`, and another function's test that calls it
  still builds it). The tests' groups are cut before it is dropped, so only its own group changes. A function that goes back
  to upstream's copy needs its group's run forced (`--force`, with a reason) when the group's functions, or their callees,
  already use its source file (`hid_empty.cpp` serves many): the group's files, and so its fingerprint, don't change;
- `tools/merge_check.py` fails when the list is not what `docs/ported.tsv` gives, or when such a row names only an upstream
  test.

`shared/hand_ported.tsv` stays the list of the functions ported by hand for their arithmetic, and is not repeated there.

## How each is checked

`tests/differential/test_upstream_linked.py` registers one ledger test per group of up to 60 functions of a subsystem
(`upstream_<subsystem>_<n>`); each test's sources are its functions' upstream sources and their callees', so a change to one
reruns only its group. `tests/upstream/upstream_run.py` does the work:

- **The build.** Each source is compiled as the native build compiles `albw_game` (the flags of `shared/game_flags.txt`, which
  CMake reads too, `-O2` among them, and the same include folders, through `tools/native_cc.py`), plus `-fPIC`. Its function is renamed `albw_up_<address>` and its calls to other functions
  `albw_up_<their address>`, every other symbol is made local (llvm-objcopy; upstream's names collide: `f` in many sources),
  and the objects are linked into one library with undefined symbols refused, so every call resolves to a function of the
  batch. `tests/upstream/upstream_cli.cpp` loads it and calls functions by name with the 3DS's float mode set.
- **The cases.** Drawn from the signature: integers with their edges, floats with the special values, buffers behind pointers
  (64 KiB of a repeated 1 KiB pattern: zeros, floats, small words, or the function's own constants as words and bytes). The
  function's immediates and literal-pool words, and their neighbours, are drawn too, because compares against them are what
  random inputs miss. Each case runs on the original in Unicorn first.
- **What counts.** A memory hook records every byte the original touches. A case that touches anything outside its own
  buffers, the stack and the original's read-only code and data (an integer used as an address, a null pointer) is dropped, a
  write to the code stops it, and so does a bool result other than 0 or 1 (a byte drawn into a bool field, which the game
  never holds). Each buffer is then cut to the bytes the original touched before ours gets it, so ours can reach only what the
  original did.
- **Coverage.** Drawing goes on until the cases have run every instruction of the original function and taken both ways of
  every conditional instruction, 16 more after that, or 400 cases. A function short of that fails its test.
- **The comparison.** The result as the function's type has it (a narrow integer extended as its type says, a 64-bit one in
  r0 and r1, a float in s0 where any NaN matches any NaN) and every buffer byte for byte.

These sources are built with exactly `albw_game`'s flags, from the one list in `shared/game_flags.txt` (docs/build-native.md).

## Globals

Decision #846 (ALBW-102) allows a game global read or written by name, holding no pointer, whose address is never stored: code
reaches it the same way however objects are laid out, so it means the same under plan A (#847). Each is defined once in
`src/game/globals` (`albw::g_<address>`), starting at the original's load-time bytes, and set by its ported start-up initializer.

`tools/game_globals.py` decides, for every free-class source that uses data (`shared/game_globals.tsv`, one row per global;
`shared/global_users.tsv`, one per function):

- **From the IR** (x86-64, -O1, as the measure compiles it): every use of the global is a load, a store or a constant-size copy
  of the global or of a constant offset into it, of an integer or float type, and its declared type holds no pointer. Its
  address passed, returned, stored, compared, cast or indexed by a variable leaves it out, and so does a source that defines
  the global itself (one definition only) or declares it constant (read-only data is the game's, read from the player's copy).
  The loads and stores give the bytes reached; a global's span is the most any source reaches.
- **From the name**: the eight hex digits in the symbol (`data_00714858`, `g_00714858`, `G_0071612C`) are its 3DS address, in
  the original's data or BSS. A symbol with no address (`__dso_handle`, `g`, a vtable) leaves its function out.
- **From the machine code**: in each function that uses it, a register loaded from a literal pool with an address inside the
  global is only ever the base of a load or store with an immediate offset (or of an add of a constant used the same way):
  never stored, passed in the r0-r3 a callee takes (its declaration in the source says how many), handed to a tail call,
  returned, moved or compared. A forward data flow over the function's blocks decides it. On the 183 functions whose IR passes
  or returns a global's address, it flags 171; the other 12 escape in another function of the same source, or copy the global
  with an `ldm` that the IR wrote as `memcpy`.
- **From the start-up**: the original's static constructors (1,230 self-relative words at `0x006FD2C0`, called in order before
  the game starts) all run in Unicorn, and the bytes each writes are recorded. A global's initializers are those that write its
  span. Three stop in Unicorn (`005A39C8`, `005B9704`, `005F30B8`: they call out of what is mapped); one that refers to a
  global leaves it out. Its words, as loaded and after start-up, must not look like addresses into the game's memory
  (`0x00715918` holds two). Two globals whose spans overlap are left out: two names of one storage would need one definition.

`tools/upstream_batch.py --globals` takes a function only when all of its globals qualify, its machine code passes, and every
initializer of its globals is in `shared/hand_ported.tsv`. Initializers have no exported function (static members' constructors,
or unmatched upstream), so they are decompiled by hand into `src/game/globals` and tested in `tests/differential/test_globals.py`:
the original's memory from the first global an initializer writes to past the last is seeded with drawn bytes on both sides and
compared after the call.

In the tests, each upstream symbol of a global is renamed to our definition (llvm-objcopy) and `src/game/globals` is linked into
the library. Every case draws the bytes of each global the function and its callees use: half the time the value the original's
constructors leave (all of them run once in the shared Unicorn), otherwise drawn bytes. They are written at the 3DS address on
the original's side and into our definition on ours, a touch inside a global's span counts as the function's own, and the
globals are compared byte for byte after the call. A NaN in a global's words counts as a NaN input.

## What was left out

The trial's reasons:

- **wraps**: ours stopped on a memory fault where the original ran. An unsigned or out-of-range index wrapped a 32-bit address in
  the original (`p->values[0xFFFFFFFF]` is `p - 1` there); on a 64-bit host it reaches 4 GiB away. Under plan C, where game
  addresses stay 32-bit inside the window, it would wrap as the original does. These depend on the pointer size, so they wait
  for the plan, unchanged.
- **differs**: ours gave another result than the original. Reported to the lead with the inputs; upstream's source is not
  edited.
- **differs on NaN only**: every case where ours differed had a NaN among its inputs (a float argument, or a word of a buffer
  the original read). armcc's fast mode answers a float compare on a NaN its own way (docs/arm-arithmetic.md, pattern 1).
  Left out until the owner's decision #693. If NaN inputs to compares are accepted as a difference, they come in through a batch
  run that keeps them and a test that counts their NaN-only cases instead of failing them (`test_function`'s `nan_ok`).
- **no case**: every drawn case touched memory outside its buffers on the original: an integer argument or field used as an
  address.
- **not covered**: 400 cases did not reach every instruction and both ways of every condition.

## The first batch (ALBW-88)

Measured on main 848cdd09's sources: 7,860 functions in the free class; 2,496 qualify from their sources; the trial left out
106, and with their callers and the virtual and struct-in-memory rules the batch is **2,312 functions, 38.0 KB, from 1,131
sources** (14 of them were already ported by earlier stories and keep their rows; the 2,298 others are ALBW-88's in
`docs/ported.tsv`, 37.3 KB). By subsystem, from `tools/upstream_batch.py`:

| Subsystem | Functions | Sources | KB |
|---|---:|---:|---:|
| unknown | 1119 | 634 | 21.45 |
| enemies | 441 | 264 | 7.14 |
| player | 417 | 108 | 4.25 |
| engine | 45 | 32 | 1.68 |
| game-ui | 174 | 39 | 1.23 |
| sound-lib | 44 | 38 | 0.95 |
| sdk/system | 36 | 26 | 0.77 |
| graphics-code | 16 | 7 | 0.22 |
| objects | 15 | 7 | 0.20 |
| world | 4 | 4 | 0.09 |
| crt/runtime | 1 | 1 | 0.01 |

The largest reasons free-class functions wait: a game global (1,723), a callee that does not qualify (1,517), a class with
virtual functions (741), a pointer result (406). `tools/upstream_batch.py --md` prints the whole list.

The trial's reasons, in `shared/upstream_excluded.tsv` with the inputs (the reason there is what the trial saw; the batch tool
gives the cause when the source shows one: `001A3260` and `00354558` fault because they pass a `u32` to a callee that takes a
pointer, `00568AA4` because it returns a struct through memory):

- **wraps** (20 with that cause): an index of `0x80000000`, `0x7FFFFFFF`, `0xFFFFFFFF` or a small negative number, which the
  original's 32-bit address arithmetic wraps back into the object. They wait for the native object model (docs/native-objects.md), with the note `free*: wraps`.
- **not covered** (59): 400 cases fell short of some instruction or condition (byte fields compared with several values,
  chains of conditions on one input). More cases or smarter drawing may bring them in.
- **no case** (2 left after the static rules): every case touched memory outside its buffers on the original.
- **does not build** (1): `003D2C58` casts a global's address to `int` in a dead store that the measure's `-O1` dropped.
- **differs** (10 after the static rules), each reported, none fixed in upstream's source:

| Function | Inputs where it differs | Why (as far as checked) |
|---|---|---|
| `0028F1FC` `v > 0.065f` | v = signaling NaN `7F800001`: original 1, ours 0 | armcc's compare is true on an unordered result (a NaN); C's `>` is false |
| `005211A0` `p->pos.y < -75.f` | buffer floats: original 1, ours 0 | the same NaN compare, presumably (the buffer value was not printed: not checked) |
| `005895C4` | buffer floats, flag 1: original 1, ours 0 | float compares with a constant; the NaN compare presumably (not checked) |
| `003CBDDC`, `003CBE20` | a denormal (`807FFFFF`, `00000400`) | integer code on the float's bits, which clang turns into a float compare with zero; with flush-to-zero on (the 3DS's mode) a denormal compares equal to zero, so ours takes the other branch. The original never touches the VFP there |
| `0048ACAC` | shift counts of 32 or more (`0x35`, `-7`) | ARM's register shift gives 0 from 32 up; the host shifts by the count modulo 32 (C leaves it undefined) |
| `00523A1C`, `00523BD0` | large frame counts | `(f32)v / 60.0f` truncated: one unit in the last place apart; armcc's fast float mode presumably multiplied by the reciprocal (not checked) |
| `00523894` | `(s16)(t * 100.0f)` of a large value | a float out of the range of `s16`: the original's conversion and ours give different integers |
| `004F8184` | a loop of float sums | two units in the last place apart; the order of operations presumably differs under armcc's fast float mode (not checked) |

Two the trial reported as differing are left out by the static rules instead: `005575E4` and `002B55C8` pass a pointer where
their callee takes an integer.

## The arithmetic route (ALBW-93)

ALBW-93 traced the 10 differences above to five arithmetic patterns (docs/arm-arithmetic.md, "What armcc emitted") and
re-ran the batch with the result. Measured on main 9d7447dc's sources, with `shared/game_flags.txt`:

- The flag `-fdenormal-fp-math=preserve-sign` brings `003CBDDC` and `003CBE20` in: both pass the trial.
- `0048ACAC`, `00523894`, `00523A1C`, `00523BD0` and `004F8184` are ported by hand (`src/game/common/bit_count.cpp`,
  `src/game/player/frame_times.cpp`, `src/game/engine/step_motion.cpp`, tests in `tests/differential/test_arith_ports.py`).
- `0028F1FC`, `005211A0` and `005895C4` differ on NaN inputs only (1, 3 and 18 cases): out until #693.
- The `hand` rule takes out 11 functions that ALBW-88 had linked, because their machine code shows a shift by a register
  or a float cut to 16 bits, which their drawn cases passed but which no case is made to reach:
  `00171888`, `0017247C`, `0048F4A4`, `00523774`, `00523ABC`, `0054D758` (shift), `005237A8`, `00523860`, `00523910`,
  `00523934` (narrow), `005239DC` (reciprocal). Their ported rows go; they wait for hand ports with the other functions
  of the `hand` column.
- The trial now finds no function that plainly differs. The batch is **2,303 functions, 37.7 KB, from 1,122 sources**;
  the trial left out 84 (`does not build` 1, `wraps` 20, `not covered` 58, `no case` 2, `differs on NaN only` 3).

## The second batch (ALBW-103)

Measured with the measure's JSON of ALBW-98 (main c193248b's sources): of the 1,723 free-class functions that use data, 95
qualify under the rules above (57 of 1,473 globals named by an address). The largest reasons they do not: a static constructor's
`__dso_handle` (1,164), a global's address passed to a call (106) or returned (80), an unnamed `data_hi`/`data_lo` pair (58), a
global indexed by a variable (38), a pointer loaded from a global (37), a global the source defines itself (36). With the batch's
other rules, **62 functions using 18 globals come in, and one more caller they unblock (`003D5638`)**: the batch is now 2,366
functions, 38.9 KB, from 1,185 sources. The trial left none of the 63 out. Not in: `0048F338`, whose global `0x0072599C` is also
written by the 1,440-byte unmatched initializer `005A8AD0` (not ported here); `003CD95C`, whose shift by a register made it a
hand port (`src/game/common/bit_flags.cpp`, test `hand_flag_of_16`); 31 others for the first batch's reasons (more than one
exported function, a callee that does not qualify, the signature). The initializers ported by hand: `005EE298` and `005E32F8`
(unmatched upstream, decompiled from the machine code). By subsystem, the 63:

| Subsystem | Functions | KB |
|---|---:|---:|
| unknown | 32 | 0.68 |
| sdk/system | 29 | 0.49 |
| player | 2 | 0.07 |

`docs/ported.tsv` has their rows (ALBW-103). Adding functions moves the ones after them into later test groups (groups are
cut in address order); `tools/upstream_trial.py --ported` corrects the group named in each row.

## The x86 hand ports (ALBW-128)

33 functions leave the batch for `src/game` (`shared/hand_ported.tsv`; docs/arm-arithmetic.md, "The hand ports"): the 30 whose arithmetic differs on x86-64, the
two the Windows run found (`001E5B90`, `0040D0F0`), and `005142F8`, whose callee `0051D2CC` is one of them. `tools/upstream_batch.py` takes out every address in
`shared/hand_ported.tsv`, so a regenerated list agrees with `shared/upstream_linked.tsv`, which was cut by hand to the same rule: **2,333 functions, 36.3 KB**. The
test groups after the first removed function in each subsystem move up; `tools/upstream_trial.py --ported` corrected 177 rows of `docs/ported.tsv`.

## What this proves and what it does not

- Each function of the batch ran on drawn inputs that reached every instruction and both ways of every condition of the
  original, with the same results and the same bytes written. Inputs the game cannot hold (wild pointers, bool bytes other
  than 0 or 1) are dropped, so a difference only such inputs show would not be seen.
- Built with `-O2` on an ARM64 Mac. x86-64 (the PC, WSL) not run; the CLI's calling trick does not hold on Windows x64.
- Callers are tested with their real callees from the batch linked in, never with stand-ins.
