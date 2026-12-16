# albw-native: what it holds and what we can take

A survey of `spacestate1/albw-native` (GPL-2.0-or-later, European release) for ALBW-24. Read-only: nothing of theirs is
copied into this repository by this document. Every statement names the file and line it comes from, in their master at
`9d00a063` (2026-12-15, a one-commit snapshot), unless it names an issue or a pull request. "Not checked" marks what I
did not read.

Part 1 is the 64-bit material, written first because the ALBW-22 decision starts from it. The rest of the survey
(render, audio, sdk, platform and the others, the bug catalog, and A Link Between Screens) follows in later parts.

## Part 1: how albw-native and its forks deal with 64-bit

### What is actually shipped

- The PC builds are 32-bit. `README.md:41-45`: "It needs the system's 32-bit C library and OpenGL driver", and
  `README.md:255-259` tells NVIDIA laptop users to install the 32-bit GL library (`lib32-nvidia-utils`, `libnvidia-gl-<version>:i386`).
  `README.md:89-93`: on ARM the game "is built as a 32-bit ARM program (ARMv8 in AArch32)" because "the game code keeps
  the 3DS's 32-bit memory layout". Android's default is a 32-bit app (`README.md:113`).
- `native/64BIT.md:3` says "The finished game is 64-bit (README)". The README does not say that; it is a goal. The x86-64
  build exists and "boots as far as the title-screen logic" (the Android fork's README says the same, `wylew/albw-native-android`
  `README.md:148-150`; and `native/BOOT_LOG64.md:22`, "TITLE SCREEN LOGIC REACHED (64-bit)", with a graphics crash still open at
  `BOOT_LOG64.md:25`).

### The design: "low-4GB mode" (`native/64BIT.md`)

The invariant (`64BIT.md:7-9`): "An x86-64 binary in which every address the game can see fits in 31 bits. The decompiled
code keeps its 32-bit memory layout (game data, objects, vtables, file formats with 4-byte pointer slots) and runs as
native x86-64 code." The table at `64BIT.md:20-29` says how each kind of memory is kept low:

| What | How |
|---|---|
| code, game data, native `.data`/`.bss` | `-no-pie`, base 0x400000; game data pointer words stay `.long` = `R_X86_64_32` |
| heaps and device memory | reserved with `MAP_32BIT` (`native/sdk/memory.c`) |
| VRAM and GPU buffers | the 3DS address if free, else `MAP_32BIT` (`native/sdk/gfx.c`) |
| game thread stacks, with their glibc static TLS | `pthread_attr_setstack` on a `MAP_32BIT` stack (`native/runtime/lowmem.c:42-55`) |
| main thread stack | the game main runs on a 16 MiB low stack through `swapcontext` (`lowmem.c:90-110`) |
| the thread-local block `albw_tls()` | one low page per thread (`native/runtime/intrinsics.c:97-103`) |
| anything else | `albw_check_low()`: fatal if an address handed to the game is 2 GiB or more (`lowmem.c:31-38`) |

Why below 2 GiB, not 4 (`64BIT.md:31-32`): "so that Ghidra's `int` and `uint` casts both give the address back".

**Pointer words in game memory** use `T *ALBW_GP` (`native/include/gptr.h:8-17`): clang's `__ptr32 __uptr`, "a real
pointer type of 4 bytes", reads zero-extend and writes truncate. It is empty on 32-bit targets. A `GPtr<T>` wrapper and a
`gptr_t` word type exist for C++ and plain words (`gptr.h:36-67`). Compiler problems found, from `64BIT.md:39-44`: a call
through a `__ptr32` function pointer "crashes instruction selection"; a symbol's address stored in a `__ptr32` slot is a
constant `addrspacecast` it cannot emit, so `ALBW_LAUNDER(&sym)` hides it (`gptr.h:45-52`); vectorised `__ptr32` casts
crash, so native objects use `-fno-vectorize -fno-slp-vectorize`.

How big the conversion is (counted by me): `ALBW_GP` appears 92 times in 23 files under `native/`.
Their tool `tools/ptr32.py` (193 lines) rewrites Ghidra's C so inner pointers become 4-byte words: `T **` becomes
`T * ALBW_GP *`, pointer-typed game globals become `ALBW_GP`, and calls through such words are converted
(`64BIT.md:48-53`, `ptr32.py:10-14`).

**The measured cost of this design** (`64BIT.md:63-77`, 2026-11-14, 26,268 functions with source): of the matched
(compilable) upstream sources, 5,225 are "layout-critical" and are replaced by their Ghidra versions in the 64-bit
build: 4,452 pointer loads or stores (including C++ virtual calls), 3,487 offsets that differ from i686, 487 structs with
pointer members (the groups overlap). Matched sources used fall from 7,568 (32-bit) to 3,692 (64-bit); Ghidra sources used
rise from 18,700 to 22,576. A later count: 4,335 layout-critical addresses (PR 90's description, below), 4,778 in
`64BIT.md:97`. The reason the matched sources cannot be used as they are: they declare pointer members at the host's
size, so offsets shift and C++ vtables become 8-byte.

Their own plan to stop being low-4GB (`64BIT.md:114-143`) has six milestones; the last (milestone 6) ends the invariant
only "when no game word holds an address". Milestones 2 to 5 are: matched sources back with `ALBW_GP` members and
explicit 4-byte vtable calls, typed game objects, game data generated as native C structs with 8-byte pointers
(`.dc.a` instead of `.long`, about 6,800 relocated pointer words in `gamedata.s`), and loaders that "relocate 32-bit
offsets inside loaded files (BCH/h3d ResFile setup, BFLYT/BFLAN layouts, BCSAR/BFSAR, MSBT, byaml, sarc)" instead
converting each file to native structs on load (`64BIT.md:130-138`). That list is the same file loaders our evidence
document (`docs/64bit-evidence.md`, section 4) read from the binary; theirs says the relocation is in place, which
matches our reading of the BCH loader (the others there keep offsets).

### Bugs the 64-bit build hit that are not about pointer width (`native/BOOT_LOG64.md`)

These are classes of defect that appear when 32-bit code runs with 64-bit values, so each is a review checklist item for
any 64-bit conversion:

1. **Negating an unsigned 32-bit value** (`BOOT_LOG64.md:15`, stops 5 and 6): `pbVar5 + -uVar13` computes 2^32 minus n on
   ARM and i386 and lands 4 GiB high on x86-64. Fixed by negating as a 64-bit signed value, in four sources (Yaz0
   decoders among them, `004929F0`, `00115E38`).
2. **Ghidra printing a small negative offset as a 64-bit literal** (`BOOT_LOG64.md:19`, stop 9): `pbVar6[-0xffffffff000000NN]`
   truncates on i386 and adds about 4 Gi on x86-64.
3. **Alignment the ABI assumes**: the x86-64 ABI lets the compiler assume a global array of 16 bytes or more is 16-byte
   aligned, but game symbols keep their 3DS offsets, so `movaps` faults (`BOOT_LOG64.md:18`, stop 8; `gptr.h:31-34`,
   `ALBW_DATA_ALIGN`).
4. **Return values typed `void` by Ghidra** that ARM returns in `r0` (stop 7), and **an 8-byte argument slot** the
   decompiled caller and callee disagree on (a `u64` archive handle that is 8-aligned on ARM, stop 11).
5. **A pointer passed as one doubleword** (`undefined8` holding two floats' pointers, stop 10).

### What the arm64 attempts did

- **Issue 64** (open, 2026-12-06, opened by a third party, not the author): "On arm64 XNU the low-4GB mode in
  native/64BIT.md can't work: the whole low 4 GiB is `__PAGEZERO`, `mmap(MAP_FIXED)` below 4 GiB fails, and a binary
  linked with a small `-pagezero_size` is killed at exec." The proposal is a "guest-base model: game words hold 32-bit
  offsets from a base, and an LLVM pass rewrites the `__ptr32` addrspacecasts plus `inttoptr`/`ptrtoint` into base +
  offset, with NULL kept as 0". The requester reports 25,778 of 26,237 sources compiling for aarch64 and the blocker:
  3,656 matched sources are layout-critical and the snapshot has no Ghidra source to fall back on. The maintainer's
  reply (2026-12-11): pull requests 88 and 90 added `--ghidra-alt` export and bundled 560 converted fallbacks "out of
  4,335 layout-critical addresses"; "the remaining 3,775 addresses still compile from their 32-bit-layout matched source,
  because upstream no longer publishes `import_ghidra.py` or `eu_usa_map.json`". Not resolved.
- **Pull request 152** (open), `OTPR26/albw-native`, branch `android-arm64`: an experimental arm64-v8a APK. Their
  `tools/arm64/README.md:3-12`: "a native AArch64 build that preserves the original game's ARM32 data layouts. It does
  not execute ARM32 instructions": the game "is compiled to LLVM IR using the ARM32 frontend, so C++ objects, vtables,
  arrays, `long`, and pointers keep their original sizes. `layout_bridge.cpp` remaps game pointers into LLVM's 4-byte
  pointer address space and emits AArch64 instructions." Constraints (`README.md:33-36`): "Code, game data, game heaps,
  VRAM, and game-thread stacks must stay below 2 GiB. The bootstrap refuses a high-address library fallback." Pointers
  cross call boundaries as 64-bit addresses, zero-extended (`README.md:24-28`). It was run on an arm64-only handheld and
  loaded a save and rendered a castle (PR description); `README.md:80-83`: "Passing these tests is not evidence that the
  whole game works." and "A US ROM is not compatible with this project's current address map." Files changed: 63, of
  which `tools/arm64/layout_bridge.cpp` is 402 added lines. Not read by me: the bridge's source.
- **`wylew/albw-native-android`** (a fork, last push 2026-12-04): arm64 is a plan, not code. `README.md:148-158`: first
  target armeabi-v7a "reuses the playable 32-bit code base unchanged"; later arm64 "needs low-memory reservations
  without `MAP_32BIT` (mmap hints / `MAP_FIXED_NOREPLACE` below 2 GiB), a check that clang's `__ptr32` (`ALBW_GP`)
  works on AArch64". Its step table lists arm64-v8a as "todo" (`README.md:195`). Its upstream fixes went back as pull
  request 60.
- **Issue 2** (open): a request for a Linux arm64 build; the maintainer's answer: "A 64-bit ARM Linux build isn't done yet."

No other fork or issue turned up by search for `arm64`, `aarch64`, `64-bit` or `pointer` in the repository's issues and
pull requests (the search returned the ones above, plus pull requests that mention 64-bit in passing). The 20-fork
list was not read fork by fork.

### The fixed addresses and the host memory (`native/sdk`)

- **VRAM** (`native/sdk/gfx.c:127-129`): `VRAM_3DS_BASE 0x1F000000`, 6 MiB, in two halves (A and B). The header comment
  (`gfx.c:39-44`) says it is mapped at the 3DS address "when that host range is free (the values fit the int fields of
  the decompiled code on both -m32 and -m64); otherwise anywhere low", and four converted functions that hard-coded the
  3DS range (`00103D30`, `001339A4`, `002FF8A4`, `00504ED0`) "ask `albw_vram_base()` instead" (`gfx.c:334-340`), so VRAM
  can sit elsewhere (Android devices where the range is taken). `nngxGetVramStartAddr` (`00600660`) returns the host
  range (`gfx.c:1021-1028`). Our own search (`docs/64bit-evidence.md`, section 5) found that `00600660` is also where
  upstream's matched source returns `0x1F000000u`.
- **Physical addresses** (`gfx.c:46-49`): `GetPhysicalAddr` (`001139F8/001139FC`) "is the IDENTITY: physical addresses
  only end up in PICA words, which are discarded; host pointers must never get the 3DS FCRAM/VRAM offsets
  (+0x0C000000 / -0x07000000) applied". `native/sdk/memory.md` lists the other places that assume the 3DS map
  (`cmp 0x08000000` at `001139F8`, `cmp 0x14000000; add 0x0C000000` in the sound code `003DB6FC` and nearby).
- **Heap** (`native/sdk/memory.md`, "Boot memory flow"): the original commits 0x60000 bytes at the fixed address
  `0x08000000`, then hands the device memory to `sead::HeapMgr`; the game also calls `ExpHeap::create((void*)0x08040000,
  0x20000, "RootHeapMemory")` with the literal, which their 32-bit native binary cannot map (it is linked at
  `0x08048000`), so the decompiled function must take the host heap address instead (an open item there).
- **Shared memory and IPC buffers**: "every IPC wrapper returns success without IPC" (`gfx.c:48-50`), so no fixed IPC
  buffer is mapped. The thread-local block is a 0x200-byte per-thread block (`intrinsics.c:85`).
- **Persistent save states** pin addresses (`native/runtime/pmem.c:1-22`): the binary is non-PIE, VRAM is at its 3DS
  address, and heaps, device memory, the arena of native objects and the game threads' stacks are reserved at fixed
  addresses before anything else maps. This is why their save states work only for "the same binary".

### What this means for the choice, as far as the evidence goes

These are facts for ALBW-22, not a choice:

- Everything above keeps the 3DS's 4-byte layout in game memory. That is possible on x86-64 Linux (low 2 GiB through
  `MAP_32BIT` and a non-PIE image) and on 32-bit ARM; it is not possible as written on arm64 macOS, which is what issue
  64 reports (not tested by me).
- The cost they measured is the loss of upstream's matched sources for the layout-critical functions: 4,335 to 5,225
  addresses, depending on the count. Our build compiles upstream's sources as 64-bit natively, where 511 of them fail on a
  pointer cast, so what they replaced with Ghidra versions is exactly what our decision has to cover in some other way.
- The 64-bit bug classes above (unsigned negation, 64-bit literals, alignment, return and argument typing) apply to any
  64-bit route, theirs or ours; they are worth keeping as review items either way.
- Their milestones 4 and 5 (game data as native structs with 8-byte pointers; file loaders converting to native
  structs on load) are the "native 64-bit" route; their notes say it is the large remaining work, and BCH is the one
  format our evidence shows rewriting its image in place.
- The arm64 attempts (PR 152, issue 64) use LLVM passes over the same sources, which keeps the decompiled code as the
  source of truth, unlike a recompilation of machine code; whether that fits our rule against recompilation: not
  decided here.

The remaining parts of this survey are not written yet.
