# The 3DS's floating-point arithmetic

What the original code does with floats, as far as the evidence goes, and how the differential tests set it up
(`tests/differential/arm_original.py`). Everything here was looked at in the USA `code.bin` (SHA-1 `e6ab7d66…`);
what was not checked says so.

## The FPSCR the game's threads run with

The VFP's status and control register (FPSCR) decides rounding, whether denormals are flushed, whether a NaN result is
always the default NaN, and which traps are on.

**Result: every thread of the game, the main thread included, runs in FPSCR `0x03000000`**: flush-to-zero (bit 24) and
default NaN (bit 25) on, round to nearest, no trap enabled, no sticky flags. This comes from `code.bin` alone; no
emulator and no documentation is relied on.

- `code.bin` writes FPSCR in exactly one place: `0x00106318`, `vmsr fpscr, r0`, after `mov r0, #0x3000000`
  (`0x00106314`, a 3-instruction piece that follows the 2-call function at `0x00106300`; a scan of the whole text
  segment for every `VMSR` form found no other FPSCR or FPEXC write). Nothing in `code.bin` ever reads FPSCR into a
  register either (no `VMRS` to a core register; the 8,576 `VMRS` are all `APSR_nzcv`, the compare-flag copy).
- **Main thread.** The entry point `0x00100000` runs, in order and unconditionally, `bl 0x00100024` (zero the BSS),
  `bl 0x00100BC4` (heap set-up), `bl 0x00100D84`, `bl 0x00100E60`, then the static initializers, `0x00100B90`,
  `0x00100C18`, `0x00100C90` (a nop into `0x00100C94`), and `b 0x00100B88` (`svc 0x03`, ExitProcess). The third call, `0x00100D84`, is one nop
  that falls into `0x00100D88`, which makes four calls (`0x00101354`, `0x001013F8`, `0x001013E4`, `0x001013D0`) and
  ends with `b 0x00106300`. `0x00106300` saves registers, calls `0x00104198` and `0x001041E4` (thread-local storage
  set-up), restores them, and falls through a nop (`0x00106310`) into `0x00106314`, which writes FPSCR and returns to
  `0x0010000C`. So the main thread sets `0x03000000` as the third step of start-up. Every function run before
  that write on the main thread (12 functions, followed through their calls) contains no VFP instruction at all, so
  the kernel's starting value of FPSCR on the main thread is never used by any float operation.
- **Every other thread.** The game's code has one `svc 0x08` (CreateThread), in `0x00103C80`, which has one caller:
  `0x00104248` (the SDK's thread-creation function, `0x00104244` is a one-word stub before it). It passes the thread
  entry `0x0010994C` (read from the literal at `0x00104334`) as the kernel thread's entry, with the game's own function
  and argument in a parameter block. `0x0010994C` calls `0x00104198`, `0x001041E4`, then `0x00106314` (the FPSCR
  write), then the game's function, then ends the thread (`svc 0x09`, ExitThread, `0x0010998C`). Neither it nor the
  calls before the write contain a VFP instruction. So every thread made through `0x00104248` runs at
  `0x03000000` from its first float instruction.
- **The threads the game creates**: `0x00104248` has seven callers, each building a parameter block with the game
  function to run (the `r2` argument), all through `0x0010994C`:

  | Created in | Game function it runs | Notes (not a full identification) |
  |---|---|---|
  | `0x00101538` | `0x001023E4` | `bx r0`: runs the function passed as its argument (`0x00716184`) |
  | `0x00102C40` | `0x00104F90` | 856 bytes |
  | `0x003DCEAC` | `0x003DD17C` | calls `0x003DCE04` and returns |
  | `0x003DD318` | `0x003DE1B0` | loop that runs while a byte at `[state+0xF]` is set |
  | `0x003E376C` | `0x003E395C` | 344 bytes |
  | `0x0040E968` | `0x0040E860` | loop that runs until a byte at `[state+0x14]` is set |
  | `0x0049BD4C` | `0x0049BBCC` | one pass, then returns |

- **Which thread runs the per-frame game logic is not determined here, and the answer does not change the result**:
  the main thread and all seven creation paths run at the same FPSCR, and no other thread is created by `code.bin`
  (the one `svc 0x08` is the only way). Threads of the 3DS's system modules are not part of the game's arithmetic.
- What the kernel starts a thread with before that write is not checked (3dbrew was not reachable). An emulator's
  source (Azahar) uses `0x03C00010`, round toward zero. That value is never used here, because no float instruction
  runs before the write. `ALBW_FPSCR=0x03C00000` still starts the original in round toward zero to show the difference:
  with it 1,418 of the cross product test's 2,400 comparisons and 28 of the float-to-int test's 4,034 differ from a
  host that rounds to nearest.

**Conclusion.** Our native game runs every thread that does float work in round to nearest with flush-to-zero and
default NaN on, as the host's mode set once at thread start (`tests/native/harness.cpp` shows the two ways, FPCR on
ARM64 and MXCSR on x86-64). The differential tests' default, `0x03000000`, is the right one.

### Our program's threads

`src/platform/system/float_mode.h` is the one place the program sets its float modes:

- **A thread that runs the game's code** calls `albw::enter_game_float_mode()` before anything else. It sets the 3DS's mode
  (`albw_float_mode_set()`: FPCR FZ and DN on ARM64; MXCSR FTZ and DAZ on x86-64; round to nearest, no traps), then reads it
  back by doing the operation it changes (a denormal operand times 3 must give 0). If the host did not take it, the
  program stops with a plain message. Today that thread is the main thread: `src/app/main.cpp` after `SDL_Init`, and the
  viewer's game loop (`run_viewer`'s window loop and `run_headless`, `src/apps/viewer/viewer_app.cpp`). The game loop runs
  the sound sequencer (the game's own code, which ran on game threads in the 3DS's mode) and the mixer on the same thread,
  so both run in the 3DS's mode. The mixer replaces the DSP, which is not the ARM's VFP; flushed denormals there are below
  anything audible.
- **A thread that runs none of the game's code** takes the host's default (`albw::enter_platform_float_mode()`: no
  flushing, round to nearest, every exception masked). Today that is SDL's audio device thread, which only copies finished
  16-bit frames out of the queue (`AudioOutput::fill_from_device`). It sets the default explicitly on every callback,
  because whether a new thread inherits its creator's mode depends on the system: measured with the same program, a
  thread started by a thread in the 3DS's mode starts in the default mode on macOS (ARM64), and inherits the creator's mode
  (MXCSR `0x9FC2`) on Linux x86-64 (WSL). The Raspberry Pi (Linux ARM64) was not checked.
- Any thread the program starts later for the game's code calls `enter_game_float_mode()` first (rule 1).

On x86-64 the mode differs from the VFP in one case, the result that rounds up to the smallest normal number ("A known
x86-64 divergence" below): SSE flushes after rounding, the VFP before. It is accepted ("Flush to zero after rounding" has the reasons).

Tests: `tests/differential/test_float_mode.py` (`tests/system/float_mode_tests.cpp`): a denormal operand and a denormal
result flush on a game thread, not on a platform thread, and the audio device's callback, on SDL's dummy driver with the
device opened from a game thread, runs in the default mode. The viewer's headless test checks that its game loop ended in
the 3DS's mode.

### What FZ and DN mean for a port

- **Flush-to-zero**: a denormal operand is read as a zero of the same sign, and a denormal result is written as a zero.
  `albw_float_mode_set()` (`src/crt/arm_float.h`) turns the host's flush mode on for the calling thread (FPCR bits 24 and 25
  on ARM64; MXCSR FTZ and DAZ on x86-64) and sets round to nearest with every exception masked. Every thread that runs
  game arithmetic calls it first: the main thread, and each thread our thread start creates (the game's own sequence is
  the one above: the mode is set before the first float instruction). Without it, 369 of the cross product test's 2,400
  comparisons differ (denormal inputs).
- **Default NaN**: every NaN result is `0x7FC00000`, never the payload of an operand. ARM64 has the same switch (FPCR.DN).
  SSE does not, so on x86-64 a NaN made by an invalid operation (0/0, inf-inf, 0*inf) has its sign set (`0xFFC00000`) and a
  NaN operand's payload is passed on. `albw_f32_canon` and `albw_f64_canon` give the VFP's pattern. See the NaN section.
- **No traps**: an invalid operation or divide by zero gives the default result and sets a flag nothing reads (nothing
  in `code.bin` reads FPSCR).

## The conversions the game uses

Counted over the instructions the game's control flow reaches (all 26,009 functions; `tools/inline_data.py`'s flow
follower; literal pools and inline data left out):

| Instruction | Count | Functions | Our side |
|---|---:|---:|---|
| `vcvt.s32.f32` (float to signed int, toward zero) | 667 | 408 | `albw_f32_to_s32` |
| `vcvt.u32.f32` (float to unsigned int) | 318 | 184 | `albw_f32_to_u32` |
| `vcvt.s32.f64` | 10 | 5 | `albw_f64_to_s32` |
| `vcvt.u32.f64` | 1 | 1 | `albw_f64_to_u32` |
| `vcvt.f32.s32` (int to float) | 1,339 | 566 | plain C cast |
| `vcvt.f32.u32` | 2,073 | 1,120 | plain C cast |
| `vcvt.f64.s32` | 12 | 5 | plain C cast |
| `vcvt.f64.f32` (single to double) | 12 | 4 | `albw_f64_from_f32` |
| `vcvt.f32.f64` (double to single) | 1 | 1 | `albw_f32_from_f64` |

No other form occurs: no `vcvtr` (the form that rounds as FPSCR says, so every float-to-int conversion is
round-toward-zero), no `vcvtb`/`vcvtt` (half precision), no fixed-point form, no unsigned int to double. The compiler
converts to a 32-bit integer and narrows with an integer instruction afterwards (`vcvt.s32.f32` then `sxth` in
`0x001725AC`), so a cast to a 16- or 8-bit type is the 32-bit helper and then the integer truncation. A conversion to a
64-bit integer has no VFP form here (not checked how the compiler does it, probably a runtime call).

What the helpers do, each checked bit for bit against the VFP instruction itself in Unicorn (`tests/differential/
test_convert.py`; the instruction words are the game's, each found in `code.bin` first):

- float to int: round toward zero, saturate at the type's limits, NaN gives 0, and (unsigned) anything below 1 gives 0.
  C leaves out-of-range and NaN casts undefined: ARM64's `fcvtzs` matches the VFP; x86-64's `cvttss2si` gives
  `0x80000000` for them all, and an unsigned cast goes through a signed one. Without the helper, a plain cast gets
  617 of 2,534 inputs wrong for the signed form and 627 for the unsigned form on x86-64
  (`tests/differential/plain_casts.py`), and none wrong on ARM64.
- single to double and back: a denormal input or result becomes a zero of the same sign, a NaN becomes the default NaN. The
  flush of a narrowed result acts on the exact value, before rounding: a double just under the single's smallest normal
  number gives zero, although rounding would have given that number (the Mac did this without help; x86-64 did not).
- int to float: nothing to fix, the C cast rounds to nearest even in the mode we set, as the VFP does.

### A known x86-64 divergence: results that round up to the smallest normal number

The VFP and ARM64 decide that a result is too small (a denormal) before rounding, and flush it to zero. SSE's flush-to-zero
decides after rounding to 24 bits, as if the exponent had no floor. So a result whose exact size falls short of the smallest
normal number (`FLT_MIN`, 2^-126) by 2^-151 or less, half the last place there, gives 0 on the 3DS and `FLT_MIN` on x86-64.
Any smaller result gives 0 on both. Doubles follow the same rule at `DBL_MIN`, with 2^-1075. `tests/differential/plain_casts.py` prints one product of each kind.

Only a multiply, or a double cut to a single, can land in that gap: "Flush to zero after rounding" below has the proofs, the
census of our code and what is done about it. `albw_f32_mul_fz` and `albw_f32_from_f64` decide as the VFP does.

`FLT_MIN * (1 - 2^-24)` is not in the gap: it needs no rounding to 24 bits, so SSE flushes it too. An earlier version of this page said
otherwise, because the test harness measured it with no flushing: g++ had put the multiply after the instruction that restores the
ordinary mode ("The float mode is set for good", below).

## NaN: where the game can see the difference

x86-64 has no default-NaN mode, so a computed NaN's bit pattern can differ from the VFP's. Whether that is ever visible:

- A NaN is seen only if a program looks at its bits or its sign. Comparing it, adding to it or testing it for NaN gives the
  same answers on both. Casting it to an integer gives 0 through the helpers.
- The code does test floats by their bits: 8 `vcmp` of a register with itself (the NaN test), at `0x00149E18`,
  `0x00149E28`, `0x00149E34`, `0x001DDE0C` and others, answer the same for any NaN. The C library's float routines read
  the exponent and mantissa directly (`0x0059090C`, `0x00590D4C`, `0x00590DEC` and the functions up to `0x005911E8`,
  with the `0x7F800000` and `0x007FFFFF` masks as literals): they treat any NaN alike.
- One routine makes a NaN on purpose: `0x00692084` (44 bytes) returns the constant `0x7FC00000` (the literal at
  `0x006920AC`) on one path. A port that uses a host library function for it would get the host's NaN; port the routine
  with that constant. Where its NaN goes is in "Where the game's own NaNs go" below.
- Not checked: whether a run-time NaN can be stored into a save, sent to a peer, or compared through memory (`memcmp` of a
  structure holding floats). Nothing found statically uses a NaN-specific bit test on stored data, but moves of a float
  to a core register (`vmov r, s`) are everywhere, so the path exists if a NaN is ever made.
- How often it happens: in the cross product run on NaN-heavy inputs, 3,041 of 3,487 NaN results had a different bit
  pattern from the VFP's on x86-64, and none on ARM64 (`tests/differential/plain_casts.py`).
- The helper where it matters: `albw_f32_canon` and `albw_f64_canon` map any NaN to the VFP's default. The differential
  test `nan_default` shows the cross product with `albw_f32_canon` matches the VFP's results bit for bit, NaNs included,
  and that every NaN the VFP makes there is `0x7FC00000`. Use them where a float's bits can be seen: a bit cast to an
  integer, a float written to a save or sent over the network, a float hashed or compared with `memcmp`.

### A bit compare after arithmetic (ALBW-239)

The game's code does compare floats as integers. nw::snd's 3D update (`0x002569FC`) moves each value toward its new one
by a step, choosing the direction by the difference's bits (`vmov r1, s0; cmp r1, r0` against the step's pattern as a
signed word, then as an unsigned one, at `0x00256F40` to `0x00256F5C`), and holds its send at 1 by its bits (signed,
above `0x3F800000`). There a NaN's sign is read: a NaN with the sign bit clear is above every positive pattern, so the
send becomes 1 and the value steps up; one with it set is below every positive pattern as a signed word and above every
pattern as an unsigned one, so the send stays a NaN and the value steps down.

The rule: the game's threads run with DN set (above), so every NaN the VFP's arithmetic makes, an add, a multiply, a
divide, a square root, is the default `0x7FC00000`, sign clear, whatever NaN went in. A negate (`vneg`) and a move are not
arithmetic: they flip or keep the sign of the NaN they are given, and the next arithmetic makes it the default again. The
host's arithmetic keeps the incoming NaN's sign and payload instead (ARM64 with DN clear, x86-64 always), and its `-x` of
a NaN flips the sign as the VFP's does. A NaN place in the 3D update (`-off / facing` in the line-plane test, `0x0068B074`)
gave `0xFFC00000` on the Mac and the original's `0x7FC00000`, and the send and the step went the other way
(test_sound_3d_update showed it on four cases of 4,000).

So, when ported code looks at a float's bits after arithmetic (a cast to an integer, `albw_f32_bits`, a store the tests
compare bit for bit), pass the arithmetic's result through `albw_f32_canon` first, and do not pass a value the code only
loaded or moved: a NaN read from memory keeps its pattern on the 3DS too. sound_3d.cpp's `vfp()` is that rule in one
place.

### Where the game's own NaNs go

`0x00692084` is not called on its own: it is the inf-and-NaN branch of the float remainder routine at `0x00691F88`
(`beq` at `0x00691F94`, taken when either operand's exponent is all ones), and it calls `0x00114D80`, the runtime's
NaN-operand check. `0x00691F88` has one caller, `0x00590DEC` (`fmodf`: a call at `0x00590E50`), which makes a NaN of its
own too: for an infinite x or a zero y it sets the error number (`blx 0x00100986`) and returns `0.0 / 0.0`
(`vdiv.f32 s0, s18, s18` at `0x00590EB4`, s18 the literal 0 at `0x00590EC4`). So the game makes a NaN on purpose only
through `fmodf`, when x is infinite, y is zero, or either is already a NaN.

`fmodf` has three callers (every `bl` to `0x00590DEC` in code.bin). Each divides by a length read from an object, so a
length of zero gives a NaN. The float compares that then see it, which must give the original's answer whatever is decided
for NaN in general (#693):

| Caller | fmodf's arguments | The compares that see the result |
|---|---|---|
| `0x00122688` (call at `0x001226EC`) | field `+0x8C` of the object in r4, and `[r5 + 8]`; a negative value is wrapped first (`vcmpe` at `0x001226C0`, `ble`, which an unordered value takes) | `0x001227D8` (`vcmpe s0, s19`, `vmovlo`) and `0x001227E8` (`vcmpe s19, s16`, `vmovlo`, s16 = 0) |
| `0x0013346C` (call at `0x001334C4`) | its float argument and `[r1 + 8]`; wrapped first when below 0 (`vcmpe` at `0x00133498`, `bhs`, which an unordered value takes) | none here: the result is passed on to `0x00568068` (a tail call), and from there to `0x00690E0C` (`h3dPlayTrack`, `src/game/sdk/h3d_play.cpp`) |
| `0x003F42A4` (call at `0x003F42D4`) | s0, and the time of the last key (`[r0]`), when the looping flag `[r5 + 0xC]` is set | `0x003F42E0` (`bls`), `0x003F42F4` (`blt`), `0x003F430C` (`bls`), the key search at `0x003F4334` (`bgt`), and `0x003F4374` (`vcmp`, `bne`) before the division |

Whether a length of zero ever reaches these in play: not checked.

## What armcc emitted

ALBW-88 found 10 of upstream's matched functions that give other results when clang builds them for the host, though their
sources compile to the original's bytes under armcc. There are five causes, all from armcc's fast float mode
(`--fpmode=fast`) and ARM's own integer rules. `tools/arith_patterns.py` counts them in every upstream source
(`shared/arith_patterns.tsv`), and with `--original` over every function of code.bin (reachable instructions only, literal
pools left out). The counts below are from that tool.

**1. Float compares on a NaN.** After `vcmpe`, armcc reads whichever condition gives C's answer on ordered values, with
no regard to what it gives on an unordered one (a NaN sets NZCV to `0011`, so `lt`, `le`, `hi`, `hs`, `ne` and `vs` are
true on it, and `gt`, `ge`, `lo`, `ls`, `mi`, `pl` and `eq` false); the counts below show both kinds in wide use. Some
compares with a constant are not float compares at all: the float's bits are compared as integers.

- `0x0028F1FC` (`v > 0.065f`): `vmov r0, s0`, `ldr r1, =0x3D851EB8`, `cmp r0, r1`, `movgt r0, #1` (a signed compare of the
  bits; a NaN with the sign clear is above every positive float's bits).
- `0x005211A0` (`p->pos.y < -75.f`): `ldr r0, [r0, #0x3D4]`, `ldr r1, =0xC2960000`, `cmp`, `movhi`/`movls` (an unsigned
  compare: for negative floats, a larger word is a more negative number).
- Counts after `vcmpe`, over all reachable code: `gt` 637, `le` 645, `lt` 594, `ls` 835, `lo` 524, `hi` 386, `hs` 398,
  `ge` 209, `eq` 68, `ne` 34, `mi` 1, `pl` 2; after `vcmp` (the quiet compare, used for `==` and `!=`): `eq` 712, `ne` 490.
- In upstream's sources: 4,843 compares with a constant in 749 functions, 3,692 between two values in 598, and at least
  887 constant compares (in 132 functions) that armcc made integer compares.
- `0x0028F1FC`, `0x005211A0` and `0x005895C4` give the original's results on every case without a NaN among the inputs.

Helpers: `albw_fcmp_<cond>(a, b)` is `vcmpe a, b` then that condition, for all 14; `albw_f32_bits_s` and `albw_f32_bits`
give the words an integer compare reads. Whether a function's compares on a NaN must match the original is #693 (the owner's
decision); until then the trial of upstream's functions reports "differs on NaN only" apart from "differs", and those
functions are not linked.

**2. Integer tests of a float's bits.** Upstream's sources test some floats through their bits, as armcc's code does
(`0x003CBDDC`: `bics r1, r0, #0x80000000`, "is it a zero of either sign"). clang turns `(bits & 0x7FFFFFFF) == 0` into a
float compare with zero, and with flush-to-zero on (the game's mode, and ours) a denormal compares equal to zero, so a
denormal took the other branch (`0x003CBDDC` and `0x003CBE20` in ALBW-88). The flag `-fdenormal-fp-math=preserve-sign`
tells clang that denormals are flushed, so it keeps the integer test: with it clang emits `tst w8, #0x7fffffff`, and both
functions match on every case. It is in `shared/game_flags.txt`, which the native build and the tests both read
(docs/build-native.md). Upstream's sources have 52 such bit tests in 43 functions.

The flag promises the compiler that the code runs with denormals flushed. The test programs keep that promise: each sets
`albw_float_mode_set()` around every call (`tests/upstream/upstream_cli.cpp`, `tests/assets/leaf_cli.cpp`), and the program
keeps it on every thread that runs the game's code ("Our program's threads", below).

**3. Shifts by a register.** ARM's `lsl`, `lsr`, `asr` by a register use the amount's low byte; from 32 up a logical shift
gives 0 and an arithmetic one the sign. C leaves a shift of 32 or more undefined, and the hosts shift by the amount
modulo 32 (x86-64 and ARM64 alike). `0x0048ACAC` shifts 1 by its argument (`lsl r1, r2, r1` at `0x0048ACB0`) to make a
mask, so an argument of 32 or more counts every bit. Over all reachable code: 131 `lsl`, 43 `lsr`, 3 `asr` by a register,
and 210 instructions with an operand shifted by a register (`orr r1, r2, r3, lsl r1`). Helpers: `albw_lsl`, `albw_lsr`,
`albw_asr`.

**4. A float to an 8- or 16-bit integer.** armcc converts to 32 bits (`vcvt.s32.f32` or `vcvt.u32.f32`: toward zero,
saturating, NaN to 0), then keeps the low bits (`sxth`, `uxth`, `strh`, `strb`, `and #0xFF`). `0x00523894`:
`vcvt.s32.f32 s0, s0`, `vmov r0, s0`, `sxth r0, r0`, then `% 100` by a multiply. In C the cast of an out-of-range float to
`s16` is undefined, and clang's conversion gave another number. Over all reachable code: 116 such sequences
(`vcvt.s32.f32` then `strb` 17, `strh` 28, `sxth` 13; `vcvt.u32.f32` then `strb` 37, `strh` 6, `uxth` 15). Helpers:
`albw_f32_to_s16`, `albw_f32_to_u16`, `albw_f32_to_s8`, `albw_f32_to_u8`.

**5. Fast-mode division and sums.**

- A division by a constant can be a multiply by its reciprocal, rounded to a float: `0x00523A1C` and `0x00523BD0` compute
  `(f32)v / 60.0f` as `vmul.f32 s0, s0, s1` with s1 the literal `0x3C888889` (at `0x00523A5C` and `0x00523C00`), which
  differs from the division by a unit in the last place for some values, on the other side of a whole number before
  `vcvt.u32.f32`. armcc does not always do it: `0x0044B264` divides by its constant with `vdiv`, so which applies is read
  from each function's machine code. Of upstream's 9 divisions by a constant that is not a power of two, 6 are reciprocal
  multiplies in the original. Helper: `albw_f32_mul_recip(x, c)`.
- A sum carried around a loop can be split: `0x004F8184` sums its steps two at a time into two registers (s3 and s5, the
  loop at `0x004F81AC` to `0x004F81C0`), the odd step first, then adds the two (`vadd.f32 s3, s3, s5` at `0x004F81C4`),
  so its rounding differs from one running sum. Of the 4 functions with a sum around a loop in upstream's sources, only
  this one is split in the original (`0x0051D034` keeps one accumulator). There is no helper: the port writes the sum in
  the original's order.

### How each is handled

- Pattern 2 by the flag, for every source at once.
- Patterns 3, 4 and 5: a function whose original's machine code shows one of them (the `hand` column of
  `shared/arith_patterns.tsv`: in the source and in the machine code both) is not linked from upstream's source. It is
  ported by hand in our tree, beside its subsystem, from upstream's source and the machine code, with the helpers.
  Upstream's files are never edited (#837). 53 functions have the column filled, 33 of them in the pointer-free class.
  The first five are `0x0048ACAC` (`src/game/common/bit_count.cpp`), `0x00523894`, `0x00523A1C`, `0x00523BD0`
  (`src/game/player/frame_times.cpp`) and `0x004F8184` (`src/game/engine/step_motion.cpp`), each tested against the
  original in `tests/differential/test_arith_ports.py`.
- The next sixteen (ALBW-98), tested in `tests/differential/test_hand_ports.py` with cases at each pattern's edge (shift
  amounts of 32 and up and of 256 and up, 16-bit seconds that wrap, frame counts whose minutes the reciprocal changes):
  - `src/game/player/frame_times.cpp`, the same record object as the first three: `0x00171888`, `0x0017247C`,
    `0x00523774`, `0x00523ABC` (its flags), `0x005237A8`, `0x00523934`, `0x00523910`, `0x00523860` (whole seconds cut to
    16 bits) and `0x005239DC` (minutes, by the reciprocal);
  - `src/game/common/bit_flags.cpp`: `0x00259CC4`, `0x0052A05C`, `0x0052A1B4`, `0x00584A80`, `0x0054D758`;
  - `src/game/input/button_repeat.cpp`: `0x0048F4A4`, whose loop past 32 buttons matches none and past 256 writes beyond
    its tables, as the original does;
  - `src/game/enemies/point_slots.cpp`: `0x004F8864`.

  `0x0041376C`, ported with the sound code (ALBW-66), now cuts its phase with `albw_f32_to_u16`. No caller had to be
  switched: no pointer-free function without globals calls any of them (checked in `tools/pointer_layout.py`'s output).
- Every function ported this way is listed in `shared/hand_ported.tsv`, and CMake leaves its upstream source out of
  `albw_game`. `tools/pointer_layout.py` and `tools/arith_patterns.py` still measure those sources (`game_entries`).
- The other eleven pointer-free `hand` functions could not run in our program at first. The `blocked_by` column of
  `shared/arith_patterns.tsv` names what each waits for (`tools/arith_patterns.py --blocked PL_JSON` refills it). ALBW-102
  decompiled the blocker `0x00394E74` by hand from the machine code (upstream never matched it;
  `src/game/engine/fading_wave.cpp`, tested in `tests/differential/test_fading_wave.py`), so `0x00351CB0` came in beside it.
  `0x00394E74` reads the global `0x00709A38`, allowed by the ALBW-102 ruling (a global reached by name, holding no pointer,
  whose address is never stored): it is declared in `src/game/globals`, and its initializer `0x005F3414` is ported there
  too (upstream's source for it defines the globals itself, so it is left out of `albw_game`). ALBW-103 ported `0x003CD95C`,
  which clears a flag of the global `0x0071612C` by name (`src/game/common/bit_flags.cpp`). The other two unmatched blockers
  stop, and `blocked_by` carries what each waits for (`shared/blocker_notes.tsv`: "0014D9D8 (#693)"):

  | Function | Waits for |
  |---|---|
  | `0x001507A8` | its callee `0x0014D9D8` (not matched upstream), which waits for #693: its only call is `0x005895C4` |
  | `0x001CE648`, `0x004AFEB8`, `0x004C2E98` | `0x001507A8` |
  | `0x002FAF84` | `0x004F7A60` (not matched upstream), which waits for the native object model (ALBW-104, docs/native-objects.md): it calls `0x004D80A4` (casts), `0x005568E8` and `0x005569D4` (layout), `0x003248BC` (hack) and `0x00115DC8` (not matched) |
  | `0x003D56F0` | `0x003D56B8` (casts class) |
  | `0x003D5710` | `0x0010478C` (casts class) |
  | `0x0048F4E4` | `0x004905E0`, the angle table lookup (casts class) |
  | `0x003DDE34` | the global `g_007A06F0` and `0x003DEC28` (layout class) |

  The 20 in the casts and layout classes wait for the native object model (ALBW-104): each is rewritten to native classes by hand.
- Pattern 1: waits for #693.

Each helper in `src/crt/arm_arith.h` is tested against the instructions themselves in Unicorn
(`tests/differential/test_arith_helpers.py`): the shift by register, `vcvt` then `sxth`/`uxth`/`and`, `vcmpe` with
`vmrs` then each condition (through `albw_fcmp_<cond>` and through C++'s `albw::arm_fcmp` flags), the integer compare of
two floats' bits, the multiply by the reciprocal of 60 (checked to equal the original's literal), and `vmla`, `vmls` and
`vnmls` (`albw_vfp_mla`, `albw_vfp_mls`, `albw_vfp_nmls`, with products drawn near the accumulator, where a fused form
would round differently), over the special values, edges and random inputs. It is the one header of these helpers:
`arm_ops.h`, which had the same shifts and compares for C++ ports, was merged into it (ALBW-97).

## Rules for porting and for review

Every ported function's arithmetic follows these; a reviewer checks a diff against them.

1. **Every thread that runs game arithmetic calls `albw::enter_game_float_mode()` before its first float operation** (the
   main thread, and each thread our thread start creates; "Our program's threads"). A new thread or a thread pool without
   it is a bug. A platform thread that runs none of the game's code calls `albw::enter_platform_float_mode()`.
2. **Every cast of a float or double to an integer type goes through the helpers.** That is any `(int)f`, `(s32)f`,
   `(u32)f`, `(s16)f`, `(u8)f`, `static_cast<int>(f)`, a C-style cast of any float expression to an integer type, and the
   implicit ones (`int i = f * 2.0f;`, a float argument to an integer parameter, a float used as an array index, a
   float in a `switch`). The helper converts to 32 bits (`albw_f32_to_s32`, `albw_f32_to_u32`, `albw_f64_to_s32`,
   `albw_f64_to_u32`); a narrower type is the integer cast of that result, written `(s16)albw_f32_to_s32(f)`. To spot
   them in a diff: search the added lines for `(int)`, `(s32)`, `(u32)`, `(s16)`, `(u16)`, `(u8)`, `(s8)`, `static_cast<`,
   `lrintf`, `floorf(`/`ceilf(` feeding an integer, and build the ported files with `-Wfloat-conversion -Werror` so every
   implicit one stops the build. A `(float)int` or `(double)int` cast needs nothing.
3. **Single and double widths**: `(double)f` and `(float)d` on values the game could have made denormal or NaN go through
   `albw_f64_from_f32` and `albw_f32_from_f64`.
4. **Arithmetic stays in IEEE single or double, no fusing**: build with `-ffp-contract=off` (no fused multiply-add: the VFP
   rounds the product and the sum separately), never `-ffast-math`, no `long double`, no x87. `+ - * /` and `sqrtf` are
   correctly rounded on every host and need nothing more, except for the one known divergence below.
5. **NaN bits**: where a float's bit pattern can be seen (rule list in the NaN section), pass it through
   `albw_f32_canon`/`albw_f64_canon` first.
6. **The C library's other float functions** (`sinf`, `powf`, `fmodf`, ...) are the game's own code in `code.bin`
   (`0x0059090C` and the functions near it). A host's library function may not give the same last bit: port the game's
   routine, and check it against the original with a differential test. Which of these the game calls is not checked yet.
7. **A shift by a variable amount** goes through `albw_lsl`, `albw_lsr` or `albw_asr` wherever the original shifts by a
   register (`lsl r1, r2, r1`, or an operand `r3, lsl r1`), unless the amount is masked below 32 first. A plain `<<` or
   `>>` by a variable is a finding in review unless the machine code shows the mask.
8. **A float to an 8- or 16-bit integer** goes through `albw_f32_to_s16`, `albw_f32_to_u16`, `albw_f32_to_s8` or
   `albw_f32_to_u8` (rule 2 for the narrow types: convert to 32 bits, then keep the low bits).
9. **A division by a constant is written as the original computes it**: read the function's machine code. A `vmul` by a
   literal that is the constant's reciprocal is `albw_f32_mul_recip(x, c)`; a `vdiv` stays a division. A reviewer checks
   each division by a constant against the literal pool.
10. **A float sum around a loop is written in the original's order**: when armcc split it across registers (two or more
    accumulators in the loop, added after it), the port keeps the same accumulators and the same final adds.
11. **A float compare keeps the original's condition where a NaN can reach it**: use `albw_fcmp_<cond>` with the
    condition the machine code reads after `vcmpe`, or the integer compare of the bits where the original compares them
    as integers. The sites known to see the game's own NaN are listed under "Where the game's own NaNs go". Elsewhere it
    waits for #693.
12. **Upstream's sources are never edited to apply these** (#837): a function that needs rule 7, 8, 9 or 10 is ported
    by hand in our tree beside its subsystem and is not linked from upstream (`shared/arith_patterns.tsv`, the `hand`
    column). Rule 2's integer tests of float bits need nothing: the build's flag `-fdenormal-fp-math=preserve-sign`
    keeps them integer tests.

## The calling convention

The game's code passes floats in `s0`–`s15` and returns them in `s0` (the VFP variant of the ARM calling convention),
for example `0x00429F94` takes its argument in `s0` (`vmul.f32 s0, s0, s3`). Integer arguments go in `r0`–`r3`, then
the stack. The harness follows that.

## How the VFP rounds, and what the compiler did with it

- VFPv2 has no fused multiply-add. `VMLA`/`VMLS` round the product, then add or subtract, so two roundings
  (`albw_vfp_mla` and its kin in `src/crt/arm_arith.h`). The cross
  product `0x003E2298` is `VMUL` then `VMLS` ×3. The example sources are built for the host with contraction off
  (`-ffp-contract=off`) to get the same two roundings; a host build that fuses would differ in the last bit.
- `VCVT.S32.F32` and `VCVT.U32.F32` round toward zero and **saturate** (a float above 2³¹−1 gives `0x7FFFFFFF`, below
  −2³¹ gives `0x80000000`, a NaN gives 0). C leaves that case undefined; AArch64's `fcvtzs` does the same as the VFP, so
  an ARM64 host matches, while x86-64's `cvttss2si` gives `0x80000000` for all out-of-range inputs and NaN. A port that
  runs on x86-64 needs a helper with the VFP's sense for float-to-int conversions that can see such inputs (the
  example `0x00429F94`, `round60`, is the first test that does).
- **The host compiler must keep a compare and select as a compare and select.** The differential tests build our sources with
  `-ffp-model=strict` (as well as `-ffp-contract=off`): without it, the compiler turned a float compare-and-select into the
  host's `fminnm`/`fmaxnm`, which gave a different result from the original's compare and conditional move on a signed zero
  and on a signaling NaN (seen in the ALBW-71 leaf tests). A port that compares and selects floats is tested with signed zeros
  and NaNs among its inputs for this reason.
- `VCVT.F32.U32` rounds to nearest even in round-to-nearest mode, as a C cast does.
- Integer overflow wraps (`-fwrapv`).

## The emulator's CPU

Unicorn's `UC_CPU_ARM_11MPCORE` is the 3DS's core family (ARMv6K, VFPv2). Unicorn also has `UC_CPU_ARM_1176`
(ARM1176JZF-S, ARMv6 with VFPv2); `ALBW_CPU=1176` selects it, and the three example tests pass on both. The harness
turns the VFP on the way a program must (CPACR access for coprocessors 10 and 11, then FPEXC.EN).

## Memory layout the harness maps

From the exheader's code set info (printed by `tools/dump_check.py`): text at `0x00100000` (5,841,180 bytes), read-only
data at `0x00693000` (439,800 bytes), data at `0x006FF000` (166,384 bytes), then a zeroed BSS of 555,588 bytes after it.
`code.bin` is the three segments one after another, each padded to whole 4 KB pages. A stack (1 MB) and a 4 MB scratch
region are added, and a function's return address is a mapped sentinel the emulation stops on.

## x86-64 (ALBW-114, 2026-12-17)

What the whole ledger gives on an x86-64 PC, and what to do about each difference. Linux: Ubuntu 24.04 under WSL2, clang 19.1.7, Python 3.12,
Unicorn 2.1.4, SDL3 3.4.8 built from source; Windows 11 x64: clang 23.1.4 with the Visual Studio headers, Python 3.11, SDL3 built with MSVC. Each host has
its own ledger file; each ran the whole ledger once on the commit under test.

| Host | Tests | Pass | Fail |
|---|---:|---:|---:|
| Linux x86-64 | 553 | 532 | 21, all `upstream_*` (below) |
| Windows x64 | 553 | 507 | 46: 45 `upstream_*` and `startup_chain`, one cause (below) |
| Mac (ARM64) | 553 | see the story's check-in | |

Every test of our own code passes on Linux x86-64, the ones that need the reference dump (`ALBW_DUMP`) included.

### Which differences, from the 21 Linux failures (each read from the failing lines)

Upstream's sources are compiled as they are, so the host's arithmetic shows. Three causes, none in our own code:

1. **A NaN's bits only** (the original's `0x7FC00000` or a payload passed on, x86's `0xFFC00000` or another payload; no other word differs). 19 functions:
   `0x00524898, 0x0052B2BC, 0x00551D70, 0x003E1980, 0x002D3B08, 0x002D3B54, 0x001215C0, 0x0037C320, 0x003EE36C, 0x00413F7C, 0x0041F5E4, 0x004F86FC,
   0x0068A3EC, 0x0068A458, 0x0068A560, 0x0014D994, 0x00280948, 0x002B8AFC, 0x0031A110` (groups `upstream_enemies_5/7/8`, `engine_1`, `sound_lib_1`,
   `unknown_1/2/6/7/10/11/12/13/17/19`). These are the cases #693 and #857 are about.
2. **A float cut to an integer outside the integer's range, or a NaN.** C leaves it undefined; the VFP gives 0 for a NaN and the nearest limit for an overflow,
   `cvttss2si` gives `0x80000000` for both. Seen in `0x00224FB8` (`(s32)v`: `7fc00000` gives `0` against `0x80000000`, `4f000000` gives `0x7fffffff` against
   `0x80000000`), `0x00429F94` (the rounding helper, `-FLT_MAX`), `0x0040D914`, `0x002AB1CC`, `0x002F14EC` (`(unsigned)(long long)` of a float),
   `0x0041D698` (`acc - (float)(s32)acc` with a NaN), `0x0051D2CC`, `0x00489A8C` (`(unsigned)(d / b)`) and the two that stop on a memory fault because the
   cast is an array index, `0x00689F5C` (`(int)(x * (n - 1))`; a NaN gives index `-2^31`). `0x0056B678` also faults and has no float in it (a drawn offset from a
   buffer): **cause not determined**, most likely the address space around the test's buffers.
   Our helpers (`albw_f32_to_s32` and its kin, `src/crt/arm_float.h`, tested by `conv_*`) give the VFP's answer on x86; they cannot reach upstream's as-is code.
3. **An integer divide by zero.** `0x0011F198` (`hash % mod`, the string hash) stops with SIGFPE on x86 (`idiv` traps); the original's library routine does not
   trap. What the emulated original answers for a zero divisor (the dividend) is taken from code the harness cannot run completely (the library's divide-by-zero
   hook is not set up in the emulator), so it is not evidence of what the 3DS does. Our own code must test a divisor first; nothing in `src/game` divides by a
   drawn integer today (not searched beyond the `src/game` sources compiled for the census below).

### The decision for upstream's code compiled as it is

(Carried out by ALBW-128: the functions it lists are hand ports now, "The hand ports" below. The causes marked "not determined" above are answered there.)

Between (a) a flag or a wrapper that gives the VFP's results on x86 and (b) listing the differences: **(b)**, for these reasons (read, not guessed):

- SSE and AVX have no default-NaN mode and no saturating float-to-integer conversion, so no compiler flag can give the VFP's NaN bits or its conversion
  (`-fno-strict-float-cast-overflow` only says the result is the instruction's, which is the x86 one).
- A wrapper has to sit around every float operation of every upstream source (a replacement type for `float`, or a compiler pass that canonicalizes each result): not
  a flag, and it changes the code the tests exist to check as it is.
- Under #857 the 3DS's NaN is matched bit for bit on every host, and our own code does it with `albw_f32_canon`; the 19 functions of cause 1 and the 11 of causes 2
  and 3 are therefore **not to be linked as they are on x86**: each is a small function (the 30 total are 2,440 bytes by the inventory's sizes: 1,452 and 988), to be ported by hand with the helpers, as #847 plans for all
  of upstream's code. Until then they pass on Linux and Mac only on the inputs the tests draw; on an x86 PC they can differ for a NaN or an out-of-range cast.

### The hand ports (ALBW-128)

The 30 functions above, the two the Windows run added (`0x001E5B90`, a NaN's bits only; `0x0040D0F0`, whose loop is undefined in upstream's source) and `0x005142F8`
(a caller of `0x0051D2CC`, which waited for it) are decompiled by hand with the helpers (`src/game/engine/vec_leaves.cpp`, `src/game/common/float_leaves.cpp`,
`src/game/common/record_leaves.cpp`) and no longer built from upstream's source: they are in `shared/hand_ported.tsv`, which `tools/upstream_batch.py` now reads, and
out of `shared/upstream_linked.tsv` (2,333 functions, 36.3 KB). Tests: `tests/differential/test_hand_x86.py`, one per function (three addresses share
`copy_position_raised`, two share `lower_value_by_300/150`), each against the original in Unicorn with every instruction and both outcomes of every condition reached.
Run on a Mac (ARM64, whose hardware already gives the VFP's results) and on Linux x86-64 (WSL, clang 19.1.7): all 31 pass on both. Broken on purpose, all of them failed
on the Mac with one change per function; on x86-64, taking `albw_f32_canon` out fails the 19 NaN tests, plain C casts instead of `albw_f32_to_s32` and `albw_f32_to_u32`
fail the cast tests, and `hash % mod` without the zero test stops `string_hash_mod` with SIGFPE.

What was read from the machine code, not from upstream's source:

- **`0x0011F198` with a zero divisor.** The hash ends in the runtime's unsigned divide (`0x00110710`). Its zero test (`0x00110534`: `rsbs r3, r1, #0`, `bhs 0x00110700`)
  sends a zero divisor to `0x00110700`, which saves the dividend, calls `0x00110384` (the divide-by-zero hook: `mov r0, r0; bx lr`, it does nothing) and returns quotient 0 with the
  dividend as the remainder. `hash % 0` is therefore the hash itself. Run in Unicorn from `0x00110710` with a zero divisor it gives exactly that, so the hook is a real no-op in
  the binary and not something the harness left unset (the earlier text, "not evidence of what the 3DS does", was wrong).
- **`0x002F14EC`'s cut to 64 bits** is the runtime's `0x00114608`, ported as `float_bits_to_s64` (`src/game/crt/float_to_s64.cpp`) with the out-of-range routine its call to
  `0x00114D80` reaches: a descriptor word after the call (`0x806DB6DB`) sends every class but a NaN to `0x00114684`, which gives `0x7FFFFFFFFFFFFFFF` or
  `0x8000000000000000`, and a NaN gives 0. (The finite case reads the sign of `r1`, a register the caller leaves as it was; both signs lead to the same code.)
- **`0x0040D0F0`**: the loop stores zero words at `+0x44 + 4i`, `+0x54 + 4i`, `+0x64 + 8i`, `+0x68 + 8i`, `+0x84 + 4i` and re-reads the count byte at `+0x10D` each turn. At
  `i = 21` the third store is at `+0x10C` and zeroes the count (and the byte at `+0x10E`, and two neighbors), so the loop ends after 22 turns whatever the count was. Ported as
  that effect, with no reliance on how stores and loads of different types are ordered (docs/discoveries.md).
- **`0x0056B678`'s fault** has this cause, by the harness's own rules and not by a run: a case is kept only when the original touched nothing outside its own buffers, so a
  kept offset at `+4` puts the entry inside one of the buffers; the emulator's buffers sit next to each other, and the host's are separate allocations, so an offset that lands in
  the *other* buffer in the emulator is a wild address on the host. The port reads the entry through the one object, as the original does, and its tests keep the offset inside it.
- **`0x00224FB8`'s ramp** at `d` of exactly 50 gives the same answer as the constant (`10 * 0xFE93E93F / 10` does not wrap), so a test that changes only the `d < 50` bound to
  51 cannot fail; the break uses 49.

### Flush to zero after rounding

SSE flushes a result after rounding, the VFP before it ("A known x86-64 divergence"). The gap between them is a result whose
exact size is in [2^-126 - 2^-151, 2^-126): `FLT_MIN` on x86-64, 0 on the 3DS.

**What can land in the gap.** A float is a 24-bit significand (2^23 to 2^24 - 1) times a power of two.

- **Add and subtract cannot**: the exact sum of two floats is a multiple of the smallest denormal (2^-149), so a sum below `FLT_MIN` is exactly representable and
  nothing rounds. **Square root cannot**: with denormals read as zero, the smallest input is `FLT_MIN` and its root is about 1e-19. Integer to float cannot (the smallest
  nonzero result is 1).
- **Divide cannot.** A quotient just under a power of two has significands `ma < mb`, so it is at most (mb - 1) / mb of that power, short of it by more than 2^-24 of it. The
  gap is only the last 2^-25.
- **A square cannot.** `m * m` would have to be within 2^23 under 2^48 (2^-126 is an even power, so a square cannot approach it through 2^47), and the largest is
  (2^24 - 1)^2 = 2^48 - 2^25 + 1.
- **A multiply can**, and so can the multiply inside a multiply-accumulate (`vmla`, `vmls`, `vnmls`: the VFP rounds the product, then the sum): when `m1 * m2` is within 2^22
  under 2^47. That is 2,907,534 pairs of significands, one in 24 million, and only when the two exponents also add up to exactly the right value.
- **A multiply by a constant** of size 1 or more cannot (the other operand would have to be a denormal, which is read as 0). Under 1 it depends on the constant's
  significand: most have no partner that lands in the gap (0.1, 0.5 and 0.3 do not, 1/60 has one, `0x00EFFFFF`).
- **A double cut to a single** can. `albw_f32_from_f64` handles it.

**What was run.** `flush_edge_host` (`tests/arith/flush_edge_cli.cpp`) tries, against integer arithmetic, every significand's products nearest to `FLT_MIN` on both sides
(41,943,287), every divisor's quotients nearest under it (25,165,818), the squares of every float within a few powers of two of it, and 40 constants with every significand.
On x86-64 hardware (an Intel Core processor, g++ 13.3 under WSL): the plain multiply differs from the VFP's rule on exactly the 2,907,534 products in the gap and on no other,
`albw_f32_mul_fz` on none, the divides and squares on none. On ARM64 (the Mac) none differ. `flush_edge_vfp` compares the helper and the divide with the VFP itself, in Unicorn; its
8,254 pairs were run on that x86-64 machine too: the helper and the divide gave the VFP's answer on all, the plain multiply differed on 351. An AMD processor was not tried.

**Census** (`tools/flush_edge_census.py`, 2026-12-21, the 167 sources of `src/game`, `src/crt`, `src/app` and the sequencer in `src/platform/audio`; a site is one operator in the
source, or one call of `albw_vfp_mla`, `_mls` or `_nmls`; the count of 468 in 15 files made on 2026-12-17 was of compiled instructions, and the code has grown since):

| | Sites |
|---|---:|
| All multiplies, divides and narrowings | 1,415 in 61 files |
| Divides: cannot | 155 |
| Squares: cannot | 125 |
| Multiplies by a constant with no partner: cannot | 210 |
| Operands that cannot be small enough (integers, constants, sums and tables of them): cannot | 89 |
| Inside the helpers: decided as the VFP does | 5 |
| Open: the tool cannot rule them out | 831 |

Ten of the open sites are narrowings that build fixed tables (`src/crt/game_sine.h`'s sines, `src/platform/audio/seq_math.cpp`'s pitch, amplitude and pan tables). Their values are 0 or
above 10^-5, so they cannot either. The other 821 are multiplies of two values that come from memory or a caller, or by one of the constants with a partner; nothing in the code
itself keeps them out of the gap. One of those is the start-up's own check of the float mode (`float_mode.h`), not game code. The tests' inputs do not aim at each of them.

**What landing there needs, and what it does.** One operand has to be under 2^-63 (about 1e-19) without being 0. Positions, angles, colors, matrices and volumes do not get there by
adding and subtracting ordinary numbers; a value multiplied down frame after frame does, passes the edge once, and hits the gap in about one pass of some millions. (That is
reasoning, not a measurement: the values the game's code really holds in play were not recorded.) Then x86-64 has 1.18e-38 where the 3DS has 0, and:

- **Added to anything of size 2^-101 (4e-31) or more, it is gone**: the sum is the same float. Multiplied by anything under 1 it is flushed on both; cut to an integer it is 0 on both. Stored
  or drawn as it is, it is a length, an angle or a color of 1e-38. None of this can be seen. This is 702 of the 831, as
  far as `--decisions` follows them: a store ends its search, so a value kept in memory and compared later is not counted below.
- **It can change a decision** only where the result reaches a compare with something that small, a divisor, or a read of the float's bits, with everything added to it on the way
  that small too. `--decisions` follows each open result through sums, calls and returns: 129 sites reach one, on 106 lines. By kind:

  | Where | What it decides | What it would take |
  |---|---|---|
  | `mtx_math` (12) | the determinant is 0, so the inverse is the identity | every term of the determinant tiny: a matrix scaled to about 1e-13 on every axis |
  | `camera_math`, `action_stage`, `action_wait`, `state_machine`, `h3d_model`, `sound_3d` (dot products, 28) | in front or behind, inside or outside, before or past an end | every term of the dot product under 4e-31, so a point exactly on the plane but for one coordinate of 1e-19 |
  | `camera_math` 22 to 27, `effect_emit` 220 to 222, `geometry_leaves` (18) | the length a direction is divided by | the value is squared first, and its square is 0 on both, so the length is the same; only a camera looking exactly along its up vector (length 0, a division by 0 on both) then gives an infinity for a NaN |
  | `projection_math` (4) | the size of the view, a divisor | a near plane or field of view of 1e-19 |
  | the other 67: the effects' emission counts and angles, Link's speeds and rates, the pan and sound distances, volumes, the stick, light values | a rate, speed, volume or distance above 0, or the bits stored | a factor under 1e-19 that is not 0 |

**Accepted** on that basis, not proven: the 820 stay plain products. The one full proof would be every open multiply through `albw_f32_mul_fz`, in 42 files; on x86-64 the helper costs 58 ns against
9 ns for a 3x4 matrix product (24 ns with the exact check made only when the plain product is `FLT_MIN`; the same machine, `-O2`), which a frame would not notice. New code that compares a
product with 0, or divides by one, and can meet values that small uses the helper.

**The float mode is set for good.** No game code switches it around a region: each thread enters it once, before it calls any of the game's code (`src/app/main.cpp`, `src/platform/ctr/ctr_host.cpp`,
`src/apps/viewer/viewer_app.cpp`), so no operation of the game's can be moved out of it.
A test that sets the mode around operations in the same function can lose them: the compiler does not know what the mode changes. `tests/native/harness.cpp` did, for its two
products on x86-64 (g++ 13.3 `-O2`: `ldmxcsr` twice, then `mulss`). Everything it works out in the 3DS's mode now goes through `in_arm_mode`, which calls a function the compiler can't
see into between the two switches; `harness_products` checks it.

### The harness on Windows

- `-fPIC` is dropped for the Windows target in `tests/differential/native.py`, `tests/upstream/upstream_run.py` and `tests/arith/arith_run.py`; `tests/native/harness.cpp` and
  `tests/arith/arith_lib.cpp` mark their entry points `__declspec(dllexport)` (a Windows DLL exports only what is marked).
- **Unicorn's calling convention on Windows is not an issue**: the emulated code never calls the host, and the host functions are called through `ctypes.CDLL`, which uses the one
  Win64 convention the DLL was built for (there is no `ms_abi` against `sysv` choice on x64 Windows). Evidence: `cross_003E2298`, `conv_*`, `round60_*`, `strlen_*`,
  `nan_default` and the six `arith_*` tests pass on Windows.
- **`startup_chain` found a real order dependence in a test program**: `tests/objects/startup_cli.cpp` made two heap calls in one `a + "," + b` expression, and clang for the
  Windows target evaluates the operands right to left, which swapped two addresses. Now one statement for each call. (The game's own code was not at fault in this case; `grep`
  for the same shape in `src/game` was not done.)
- **The upstream tests on Windows (ALBW-130, 2026-12-17).** They did not run at first because `llvm-objcopy` refuses `--redefine-sym` and `--keep-global-symbol` for COFF, and nothing is installed on the PC. They run now with
  no tool beyond Python and clang. What it took, in the order the failures came:
  1. **The renaming is done by `tests/upstream/coff_rename.py`**, which edits a COFF object's symbol table (a name goes to the string table, an external definition not kept becomes static). Its own test, `coff_rename`, builds a small
     COFF object on any host and reads the table back; broken twice on purpose (localizing off, renaming off), it fails each time.
  2. **Names.** clang for Windows names C++ functions the MSVC way (`?f_100E50@@YAXE@Z`); the tables hold the Itanium names (`_Z8f_100E50h`) that every other host produces. Upstream's sources and our globals are built
     with `--target=x86_64-pc-windows-itanium`, which gives the Itanium names with the same object format and x64 code. That target has no C++ library and does not read the Visual Studio `INCLUDE` folders, so
     `src/game/globals` includes the C headers (`stdint.h`, `string.h`) and is built with `-fms-compatibility` and the folders named.
  3. **The DLL** exports the calls' symbols and the globals' from a generated `.def` file; the test program loads it with `LoadLibrary`.
  4. **The calls.** Windows x64 gives each parameter the register of its *position* (RCX, RDX, R8, R9 or XMM0 to XMM3, then the stack) where the other hosts give integers and floats their own register runs, so
     `upstream_cli.cpp` calls each function through a pointer type chosen by which of its first four parameters are floats, from the declared order the line now carries (`order`).
  5. **Two things the Windows run found in our own files.** `setvbuf(stdout, nullptr, _IOLBF, 0)` is refused by that C runtime (a fast-fail on the first call), so the stream has a buffer and each answer line is flushed. And
     `IDisposer::~IDisposer` set its `destructed_` flag as the last store of the destructor, which the tests (and the game) read afterwards: clang for Windows dropped the store as dead (lifetime DSE), so
     `startup_chain` saw a destroyed random generator as alive. The store is volatile now. `tools/native_cc.py` also wrote the source path into a `#line` directive with backslashes (read as escapes) and spelled the allocation
     operators' size type with a predefined macro that does not expand in preprocessed text on that target; both fixed.
  **Result (one ledger of its own on the PC):** `startup_chain` and `coff_rename` pass, and so do 24 of the 45 `upstream_*` groups; the **same 21 groups fail as on Linux**, and the 30 functions listed above fail on Windows in the
  same way. Two more functions fail inside groups that already fail: `0x001E5B90` (a NaN's bits only: `7fc00000` against `ffc0f94f`, the compiler's operand order) and `0x0040D0F0` (upstream's loop writes
  `u32`s through a byte pointer over its own loop counter, `cnt`, which the original's code re-reads and so stops after 21 iterations; clang 23 assumes the stores cannot reach it and runs 216, past the buffer: undefined behavior in
  the source, so the heap aborts). Both go to the hand-port list of ALBW-128.

## The float library: sinf, cosf, tanf, powf (ALBW-140), expf (ALBW-452)

armcc's mathlib, as linked into the game, in `src/crt/arm_mathf.h` (`albw_crt::sinf`, `cosf`, `tanf`, `powf`):

| Function | Address | Callers in the game |
|---|---|---|
| sinf | 0x0059163C | 33 |
| cosf | 0x005909A0 | 24 |
| tanf | 0x00591804 | 8 |
| the reduction of large arguments (Payne-Hanek, 2/pi's bits at 0x006C3A04) | 0x005919C4 | sinf, cosf and tanf only |
| powf | 0x00590EC8 | 7 |
| expf | 0x00590B1C | the fog's curve (0x003FBEE8) |
| powf's tail: two steps of scaling for an exponent of 126 or more, or an overflow or underflow | 0x00591550 | powf only (one branch, 0x005914B4) |

0x00591550 is not a function of its own: powf's 1,672 bytes end exactly there, and the tail pops d8 to d10, which only
powf pushed. Its row in `docs/ported.tsv` says it is part of 0x00590EC8.

**How they compute.**
- sinf, cosf and tanf share one reduction: below 2^-12 the argument is the answer (sinf, tanf) or 1 (cosf).
  - Below 12867.57 the argument is reduced by k = x * 2/pi, rounded by adding and taking away 2^23, with pi/2 taken away
    in four parts.
  - Above, the large reduction multiplies the mantissa by 96 bits of 2/pi.
  - Then a short polynomial, and for tanf in an odd quadrant -1/tan.
- powf works in log2:
  - it takes log2(x) * 16 as a high part (12 low bits clear) and a low part, from a 16-entry table at 0x006C388C, or a
    short series for x within 2^-12 of 1;
  - it multiplies by y, splitting the same way;
  - then 2^(n/16) comes from three 16-entry tables (0x006C390C, 0x006C394C, 0x006C398C), with the power of two put in
    by building its bits.
- expf takes n = x * 4 / ln 2, rounded, and a polynomial for what is left. 2^((n & 3) / 4) comes from three tables of four at
  0x006C385C, 0x006C386C and 0x006C387C. They are every fourth word of powf's three, so ours reads those (mathf_expf compares
  them).
  - The rest of n goes into the exponent, in two steps for |x| over 84.
  - Under 2^-24 it answers 1. Past 104 either way, infinity or 0, with ERANGE.

**The float library's tables.** None of the five is copied from the game: `src/crt/arm_mathf_tables.h` computes them
once, on first use, with exact integer arithmetic (320-bit fixed point, truncated), and rounds each value once to a
float, to nearest with ties to even. The mathf_tables test compares all 88 words with the player's code.bin.
- 0x006C3A04, 2/pi's bits: a zero word, then 2/pi's binary digits 32 at a time, pi from Machin's formula.
- 0x006C398C, 2^(i/16) rounded to a float; 0x006C390C, that float with its 12 low bits cleared; 0x006C394C, the exact
  value less that high part, rounded. 2^(1/16) comes from four square roots of 2.
- 0x006C388C, 16 log2(1 + i/16) in two parts: the rule that reproduces the table is a high part of the nearest
  multiple of 1/256 (ties up) and a low part of the exact value less that, rounded. It was found by testing against the
  table, not taken from how the original tool made it; log2 is worked out a bit at a time by squaring.

**Exactly as the VFP does it.**
- Every multiply-add is a product rounded, then a sum rounded (VFPv2 has no fused multiply-add): `-ffp-contract=off`,
  and the code writes each one out. With fused multiply-adds all five tests fail.
- Every product goes through `albw_f32_mul_fz` ("Flush to zero after rounding"). These functions cannot actually
  reach that edge, which was found by trying:
  - The only products that can fall below the smallest normal are powf's scalings by a power of two. Such a product
    is exact with an unbounded exponent, so it never rounds up to the smallest normal.
  - On x86-64 (WSL, g++), plain products in place of the helper pass all five tests.
  - 774 million powf calls aimed at results of 2^-126 found no difference between the helper and a plain product. That
    includes 9,805 that brought a fraction of 0x3F7FFFFF (just under 1) to the tail at 2^-126.
  - The polynomials' products stay far above the smallest normal.
- A NaN result is `albw_f32_canon`'s 0x7FC00000. Comparisons that decide a path read the bits, as the code does,
  except `vcmpe`s whose NaN case is written out.

**errno.**
- On a domain error (EDOM, 1) or a range error (ERANGE, 2) the original stores to the C library's errno at 0x007A9140,
  through 0x00100986 (Thumb, which asks 0x003010C4 for the address).
- Ours stores to `albw_crt::game_errno()`, one game-side global (one core, decision #870), and the tests compare it
  after every call.
- **Nothing in the game reads errno back.** 0x007A9140 appears as a word once, in 0x003010C4. That function is called
  from three Thumb sites: 0x0010098A (the setter 0x00100986) and 0x0010081E store to it, and 0x0010097E is a getter
  (0x0010097C) that nothing calls and no word points to (0 calls from ARM or Thumb, 0 words). The setter's 13 callers
  are all in the math library (0x005905BC to 0x005918F8).

**The FPSCR's flags (FIX (A)).** On an underflow the original calls 0x005919B4, which squares a tiny constant only to
set the FPSCR's sticky underflow flag. Ours does not model the sticky flags. Nothing reads them: code.bin has 8,576
`vmrs APSR_nzcv, fpscr` (compares) and 1 `vmsr`, and no `vmrs` into a general register, in ARM or Thumb. The 63
Thumb-shaped matches are all halves of ARM compare reads.

**Tests** (`tests/differential/test_mathf.py`: `mathf_sinf`, `mathf_cosf`, `mathf_tanf`, `mathf_reduce`,
`mathf_powf`).
- Each runs the original in Unicorn and ours on the same inputs. The result's bits and errno are compared, NaNs
  included.
- About 20,000 inputs for each one-argument function, and about 21,000 pairs for powf. They are drawn at the edges:
  - zeros, denormals and the reduction's three boundaries;
  - the floats nearest k * pi/2 for k up to 2^127, and the known hardest arguments;
  - every exponent, infinities and NaNs;
  - powf's special cases against each other, negative x with whole and fractional y, x beside 1, tiny and huge y, and
    results at the edges of overflow and underflow.
- Every instruction of the six pieces runs, and every condition both holds and fails. The exceptions are three
  literal-pool words the literal finder does not count, and one branch flush-to-zero makes unreachable, each waived in
  the test with its reason.
