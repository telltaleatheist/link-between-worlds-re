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
decides after rounding. So an add, subtract, multiply, divide or square root whose exact result lies just under the
smallest normal number (`FLT_MIN` for single, `DBL_MIN` for double) and rounds up to it gives 0 on the 3DS and the smallest
normal number on x86-64. `tests/differential/plain_casts.py` shows it with `FLT_MIN * (1 - 2^-24)` (the exact product is
halfway between the largest denormal and `FLT_MIN`, which rounds up): the VFP gives `0x00000000` and x86-64 gives
`0x00800000`; the same for `DBL_MIN * (1 - 2^-53)` (`0` against `0x0010000000000000`). ARM64 agrees with the VFP in both.

It is not fixed: a fix needs a helper around every float operation, and the case needs a result within one rounding step
of the smallest normal number, which a game reaches once in billions of operations. If it ever shows in play, it is a decision for the maintainer. The width conversions (`albw_f32_from_f64`) do handle it, because a narrowing is one operation we already wrap.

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
  with that constant.
- Not checked: whether a run-time NaN can be stored into a save, sent to a peer, or compared through memory (`memcmp` of a
  structure holding floats). Nothing found statically uses a NaN-specific bit test on stored data, but moves of a float
  to a core register (`vmov r, s`) are everywhere, so the path exists if a NaN is ever made.
- How often it happens: in the cross product run on NaN-heavy inputs, 3,041 of 3,487 NaN results had a different bit
  pattern from the VFP's on x86-64, and none on ARM64 (`tests/differential/plain_casts.py`).
- The helper where it matters: `albw_f32_canon` and `albw_f64_canon` map any NaN to the VFP's default. The differential
  test `nan_default` shows the cross product with `albw_f32_canon` matches the VFP's results bit for bit, NaNs included,
  and that every NaN the VFP makes there is `0x7FC00000`. Use them where a float's bits can be seen: a bit cast to an
  integer, a float written to a save or sent over the network, a float hashed or compared with `memcmp`.

## Rules for porting and for review

Every ported function's arithmetic follows these; a reviewer checks a diff against them.

1. **Every thread that runs game arithmetic calls `albw_float_mode_set()` before its first float operation** (the main
   thread, and each thread our thread start creates). A new thread or a thread pool without it is a bug.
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

## The calling convention

The game's code passes floats in `s0`–`s15` and returns them in `s0` (the VFP variant of the ARM calling convention),
for example `0x00429F94` takes its argument in `s0` (`vmul.f32 s0, s0, s3`). Integer arguments go in `r0`–`r3`, then
the stack. The harness follows that.

## How the VFP rounds, and what the compiler did with it

- VFPv2 has no fused multiply-add. `VMLA`/`VMLS` round the product, then add or subtract, so two roundings. The cross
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
