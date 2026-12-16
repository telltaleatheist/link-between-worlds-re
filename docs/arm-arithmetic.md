# The 3DS's floating-point arithmetic

What the original code does with floats, as far as the evidence goes, and how the differential tests set it up
(`tests/differential/arm_original.py`). Everything here was looked at in the USA `code.bin` (SHA-1 `e6ab7d66…`);
what was not checked says so.

## The FPSCR the game's threads run with

The VFP's status and control register (FPSCR) decides rounding, whether denormals are flushed, whether a NaN result is
always the default NaN, and which traps are on.

- `code.bin` writes FPSCR in exactly one place: `0x00106318`, `vmsr fpscr, r0`, after `mov r0, #0x3000000`
  (`0x00106314`, a 3-instruction function). A scan of the text segment for every `VMSR` form found nothing else
  (no other FPSCR or FPEXC write), so nothing else in the game's own code changes the mode.
- The value `0x03000000` is bit 24 (**FZ**, flush-to-zero) and bit 25 (**DN**, default NaN) set, rounding mode
  bits 23:22 clear (**round to nearest**), all trap-enable bits clear (no floating-point exception ever traps), and
  no sticky flags.
- `0x00106314` is called once, at `0x0010995C`, inside `0x0010994C`. That function runs three set-up calls
  (`0x00104198`, `0x001041E4`, `0x00106314`), then calls two function pointers from the block `r0` points to (the
  second with an argument from the block), then a cleanup call (`0x00106320`) when a last field is set: it is a thread
  entry wrapper. Its address appears once in the whole of `code.bin`, in the literal pool at `0x00104334`, used by
  `0x00104244`, which passes it on to `0x00103C80`. So a thread made through that path starts with this FPSCR
  (round to nearest, FZ and DN on); `0x00106314` has no other caller (the callers of `0x00104244` were not traced).
- Not checked: the FPSCR a thread has before that write, and the one the main thread runs with (nothing in
  `code.bin` sets it, so it is whatever the 3DS's kernel starts a thread with). An emulator's source gives that start
  value as `0x03C00010` (the same bits plus round toward zero and a sticky inexact flag); that is the emulator's
  assumption, not evidence from the game. Which thread runs which game logic is not checked either. The tests use
  `0x03000000`; `ALBW_FPSCR=0x03C00000` starts the original in round-toward-zero, to see the difference: with it, 1,418
  of the cross product test's 2,400 comparisons and 28 of the float-to-int test's 4,034 differ from the build for the
  host (round to nearest), so the question matters for play and is open.

### What FZ and DN mean for a port

- **Flush-to-zero**: a denormal operand is read as a zero of the same sign, and a denormal result is written as a zero.
  Our native code is built for a host that does neither by default: the harness (`tests/native/harness.cpp`) turns on
  the host's flush mode around each call (FPCR bits 24 and 25 on ARM64; MXCSR FTZ and DAZ on x86-64). Without it, 369 of
  the cross product test's 2,400 comparisons differ (denormal inputs).
- **Default NaN**: every NaN result is `0x7FC00000`, never the payload of an operand. ARM64 has the same switch (FPCR.DN).
  SSE does not, so on x86-64 the tests treat all NaNs as equal (`check.same_float`).
- **No traps**: an invalid operation or divide by zero gives the default result and sets a flag nothing reads.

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
