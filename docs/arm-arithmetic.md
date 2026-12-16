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
