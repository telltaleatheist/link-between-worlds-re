# albw-native: what it holds and what we can take

A survey of `spacestate1/albw-native` (GPL-2.0-or-later, European release) for ALBW-24. Read-only: nothing of theirs is
copied into this repository by this document. Every statement names the file and line it comes from, in their master at
`9d00a063` (2026-12-15, a one-commit snapshot), unless it names an issue or a pull request. "Not checked" marks what I
did not read.

Part 1 is the 64-bit material, written first because the ALBW-22 decision starts from it. Part 2 goes through the
`native/` tree piece by piece with a verdict for each, part 3 is their bug catalog as a review checklist, part 4 is the
shorter pass over `gminustwo/albs`.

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

## Part 2: the pieces, with a verdict for each

**How they are built, in one paragraph.** albw-native compiles upstream's decompiled functions (matched sources where they
pass its checks, Ghidra C where not: `decomp/README.md`, 17,721 Ghidra objects and 8,498 matched sources of 26,219) and
replaces functions with hand-written ones. A replacement is a strong definition named `func_<ADDRESS>` that overrides
the weak decompiled one (`native/core/README.md:5-6`; `native/sdk/os.c:3-4`). Functions of the 3DS SDK are replaced "by
what the API means" on a PC, not emulated (`sdk/os.c:1-8`, `sdk/snd.c:4-7`, `sdk/services.c:7-8`). So the platform layer
is a set of address-keyed seams in the game, and the renderer, mixer and platform code behind them is ordinary host code.
Addresses are written "USA 0010AC24 (EU 0010AC24)": the replacement is keyed by the USA address, with the EU one beside
it, and the repository holds an EU-to-USA function map (`decomp/eu_usa_map.json`, 1.28 MB). Their README says (`README.md:30-31`) "The USA and
Japanese releases do not work: the decompiled code is tied to the European release's addresses." The two statements sit
side by side in their tree; which one governs a given function (the USA name or the EU address) I did not trace. Not
checked: how their data tables (`tools/gen_data.py`) are tied to the EU file, and what would have to change for a USA
dump.

Sizes are lines of code without tests and vendored data (`stb_image.h`, `menu_font.h`, `selector_img.h`); tests are
counted apart. "Ties" are what a piece depends on that we do not share: a region's addresses, the 3DS's 32-bit layout,
fixed address ranges, OpenGL, a particular build route.

| Piece | Lines (tests) | What it does | Platform or game code | Ties | Verdict |
|---|---|---|---|---|---|
| `render/` | 18,606 (16,358) | An OpenGL 3.3 core renderer with deferred execution: the game's GPU-state producers are replaced and record "native ops"; the ops run in request order (`render.h:1-24`: "no PICA200 command word is ever decoded"). Hand-written GLSL for each game vertex program (`h3d.c`, `font.c`, `effects.c`, `prim.c`) and for the PICA fragment lighting (`fraglight.c`), texture decoding (`texdecode.c`), replacement textures (`texpack.c`), shader and specialization caches (`prog_cache.c`, `spec_key.c`), frame interpolation (`interp.c`, 3,001 lines, `interp_math.c`) | platform (renderer) | OpenGL 3.3 (13 of 43 files call GL); surfaces are keyed by the game's buffer address; its inputs come from the address-keyed producers in `sdk/` | **Take and adapt** the GLSL programs and the fragment-lighting, texture-decode and texture-pack code (they describe what the PICA stages and the game's vertex programs compute: knowledge as well as code); **learn from** the deferred-op model, which is the way to run the game's own draw code unchanged; frame interpolation: **learn from** (its spec `docs/specs/SPEC-frame-interpolation.md` is the design; ours is an optional upgrade). Needs a GL-or-other-API decision before anything is taken |
| `audio/` | 1,512 (802) | A software voice mixer replacing the DSP's job: 24 voices, 160-sample frames at 32,728 Hz, PCM8, PCM16 and DSP-ADPCM, resampling, filters, two aux buses, SDL3 output with a ring and latency control (`audio.h:1-22`, `output.c:1-12`) | platform | None to an address range; "64-bit clean: pointers are native pointers" (`audio.h:20`). It follows the 3DS voice model, which the game's sound engine drives through the `nn::snd` layer | **Take and adapt.** Small and self-contained; the game-side seam is `sdk/snd.c` |
| `sdk/` | 15,420 (2,968) | The SDK seams: `os.c` (threads, sync, time on pthreads: 2,169 lines), `fs.c` (the RomFS and file layer, 2,208), `snd.c` (the `nn::snd` layer on the mixer), `gr.c` and `h3d.c`, `lyt.c`, `eft.c`, `prim.c`, `light.c` (producers for the renderer), `gfx.c` (the GPU request layer, VRAM, vblank: 1,957), `memory.c` (heaps), `services.c` (srv, APT, CFG, HID: 952), `system.c` (the shared-page reads), `boot_extra.c`; plus port features: `hits.c`, `item_strip.c`, `menu_control.c` (controller control of the touch screen's pages) | mostly platform: each function replaces an SDK or engine function, but is written against the game's object layouts | **All of it is tied to the original's object layouts** (offsets such as sead `Thread+0x68`, `ThreadMgr+0x24`, `memory.c`); all 21 `.c` files in `sdk/` name game addresses (grep for address-shaped names); fixed ranges (`0x1F000000` VRAM, `0x1FF80000` shared page, `0x08000000` heap: `gfx.c:127`, `system.c:1-3`, `memory.md`); `ALBW_GP` 4-byte words (part 1) | **Learn from**, then rewrite against our own typed structs: it is the list of which SDK functions a PC port must replace and what each one must mean (the `.md` notes: `os.md`, `snd.md`, `memory.md`, `SDK_AREAS.md`). Pieces that read as address-free logic (the pthread scheduler model in `os.c`, the `fs.c` RomFS parsing, `services.c`'s "sessions always open") are **take and adapt** candidates after retyping |
| `platform/` | 20,680 (8,058) | The SDL3 window and GL context, the 60 Hz pacer (`pacing.h`: an exact integer grid, "no drift"), keyboard and controller input (`input.c`), controller rumble mixer (`rumble.c`), screen layout engine (`layout.c`, 755 lines, no SDL or GL), the pause menu (`menu.c`, 3,120), quality-of-life features (`qol.c`, `qol_plat.c`), update notifier (`update_ui.c`), on-screen controls for touch (`vpad.c`), Android glue, the bottom screen on a second display (`screen2.c`; `drmlease.c` on Wayland: written from the DRM and lease protocols) | platform | OpenGL 3.3 through `gl.h`; SDL3; Linux (Wayland, DRM) and Android specifics; `platform.c` is 3,641 lines that `#include`s other .c files | **Take and adapt**: `pacing.h` (pure arithmetic, tested on 32- and 64-bit), `input.c` and the input format (`input.h`), `rumble.c`, `layout.c`. **Learn from**: `qol.c` (hold-to-toggle, walk scaling, record and replay of input: `qol_plat.c:1-20`), `drmlease.c` and `screen2.c` for a second panel. **Leave**: `menu.c` and `ui_*.c` (their menu is their product design; ours is the one-screen HUD with the touch screen's contents as paged menus), `update_ui.c` (the launcher's job) |
| `frontend/qt` | 3,246 | A Qt desktop front end with controller dialogs and a screen view | platform | Qt; links against their platform code | **Leave** (our launcher is a separate project) |
| `assets/` | 2,313 (459) | Native parsers: `bch.c` (models, materials, textures, skeletons: 798 lines), `sarc.c`, `yaz0.c`, `romfs.c`, `dvlb.c`, `texture.c`, a test viewer. "Asset conversion only": the command blobs in a BCH are decoded once into plain structs, "no GPU command is ever kept for, or interpreted at, runtime" (`bch.h:1-10`); BCH versions 0x21 (3,148 of 3,176 EU files) and 0x20 handled, 0x06 and 0x08 (7 files) rejected | platform (data readers) | Two files touch GL (`texture_gl.c`, `viewer.c`); none holds game addresses; written against EU files | **Take and adapt.** It is the candidate for our data-reader epic, and it is the "native structs on load" route of their milestone 5 in miniature. Check BCH versions against the USA files |
| `core/` | 2,209 (1,046) | Exact hand-written C of the most-called library functions: ARM run-time helpers, the Thumb C library, sead containers, strings, heap tree, random and CRC, math (98 functions in 11 files, `README.md:17`) | game code | USA addresses, `ALBW_GP` | **Learn from** (each carries its evidence, written "from the EU disassembly", with caller counts); do not take |
| `framework/`, `hot/`, `gameplay/`, `route/`, `robust/`, `compilefix/`, `game/` | 1,294 / 3,363 / 6,710 / 6,717 / 14,873 / 142,225 / 66,967 | Hand fixes and Ghidra conversions of game functions: state machines, the sead task framework, actor base classes; `hot` = the most-called functions rewritten; `robust` and `route` = fixes found by booting; `compilefix` = 783 files of changes needed to compile Ghidra output; `game` = 1,346 files of overrides (`func_<ADDR>.c`) | **game code** | USA addresses; the 32-bit layout (`ALBW_GP`); written for their conversion pipeline | **Knowledge, not code to take.** Each file says what was wrong in the Ghidra version and how it was verified against the machine code; that belongs in our function documentation and tests. None of it is a candidate for our tree as is |
| `refs/` | 583 (35 files) | Name evidence for functions: identified names from other published libraries (for example a message library, `identified_lms.json`, `task_factories.txt`) | data | none | **Learn from** (names and evidence for our inventory; check the sources' licenses before using names) |
| `runtime/` | 5,579 (642) | Entry, crash handling, save states (`savestate.c`, `ss_convert.c`: 2,700 lines between them: a state is the whole game memory, kernel tables and thread registers and stacks), fixed-address memory (`pmem.c`), low memory (`lowmem.c`), TLS, neighbouring-area terrain (`neighbour_terrain.c`, 641 lines: draws the areas around Link so a wider view is not blank), debug spawn | mixed | Non-PIE and fixed addresses ("a state is loaded by a later run of the same binary": `pmem.c:1-22`); x87 and 32-bit return handling | **Learn from** `neighbour_terrain.c` and `NEIGHBOUR_TERRAIN.md` (a wide view is a goal of ours: how the game's own map-model creation is called alone); **leave** save states and `lowmem.c` (tied to the low-4GB design and to saving thread stacks) |
| `arabic/` | 1,817 | Right-to-left text support hooks and a recipes table (`archive.h`, `rtl_core.h`, `hooks.cpp`) | platform | game text hooks by address | **Leave** (a language feature; our text goes through string tables) |
| `include/` | 144 | `gptr.h` (part 1), `sead.h`, `albw_native.h` | | the 4-byte pointer design | **Leave**, apart from the facts about sead layouts, which are knowledge |

Outside `native/`:

| Piece | What it is | Verdict |
|---|---|---|
| `windows/` (5,140 lines) | A loader that "runs the Linux i386 build of the port (an ELF executable) on 32-bit / WOW64 Windows": it reserves fixed ranges (game data at `0x30000000`, memory areas at `0x40000000..0x5C000000`), copies the ELF's segments, patches `%gs` canary reads, fills the import slots with Windows implementations (`loader.c:1-14`) | **Leave.** It exists because the build is a 32-bit Linux program; ours is a native Windows build |
| `tools/` (139 files, 34,762 lines) | Their build and conversion pipeline: `build_decomp.py` and its shell wrappers, `ptr32.py`, `link.sh`/`link64.sh`, `gen_data.py`, `export_snapshot.py`; and scanners that find bug classes: `indirect_args_scan.py`, `lost_float_scan.py`, `lost_vec3_scan.py`, `lost_word_scan.py`, `fallthrough_scan.py`, `matched_abi.py`, `returns_this.py`, `layout64_scan.py`, `x87check.py` | The pipeline: **leave** (tied to their snapshot and Ghidra output). The scanners: **learn from**; each names a class of defect in part 3, and the ones that read only the original's machine code (fall-through, returns-this, lost arguments) could be adapted as checks for our own matched sources |
| `decomp/` (26,887 files, 1.47 M lines, 128 MB) | A snapshot of upstream albw-decomp-ai plus Ghidra fallbacks, with its MIT notice (`decomp/README.md`) | **Leave**: ours is upstream, not a copy of theirs. `ghidra_alt/` (555 files) holds their 64-bit-converted Ghidra fallbacks, which are a fact for part 1 |
| `packaging/`, `docs/specs/` | AppImage and Android packaging; specs for frame interpolation, perf metrics, texture packs, release flow, update flow | **Learn from** the specs (design in prose); packaging: **leave** |
| `third_party/wayland` | Vendored protocol files and their licenses | **Leave** (used by their DRM lease code) |

What the data says about "how big is platform code against game code": the platform and renderer pieces we may draw on
(`render`, `audio`, `platform`, `assets`, parts of `sdk`) are about 58,500 lines of code with about 28,000 more of tests;
the game-code directories they overlay (`game`, `compilefix`, `robust`, `route`, `hot`, `gameplay`, `framework`, `core`)
are about 244,000 lines. The second group is knowledge only.

Licenses: their own code is GPL-2.0-or-later, with code contributed before the change kept under MIT in `LICENSE.MIT`
(`README.md:381-388`); the `decomp/` sources keep upstream's MIT notice. What may be taken is the task of the take-and-adapt
stories; this document takes nothing.

## Part 3: their bug catalog as a review checklist (`native/BOOT_LOG.md`)

`BOOT_LOG.md` has 321 numbered rows (405 lines) of boot-loop stops, each "where it stopped, cause, fix" with USA addresses.
128 rows carry an explicit `CLASS` label. Grouped by me from those labels (their wording varies; the counts are
approximate, from a text match of the label, and 42 labels did not fit any group):

| Class (what goes wrong) | Rows | Example row and what it shows |
|---|---:|---|
| **A register or stack argument is lost at a call**, mostly indirect, virtual or tail calls: the decompiler prototyped the callee with fewer parameters, or left a call without arguments | 34 | 44: `FrameHeap::create` "called parent->alloc without its alignment" so the heap was NULL; 54: virtual bind calls "lost r2"; 70: a find-if predicate call "lost the element" |
| **`this` is lost** in calls through pointers to members or virtual calls written with no arguments | 11 | 77, 78, 80b; 65: "no-argument `(*pcVarN)()` calls: ~190 converted files" |
| **A return value or return class is wrong**: a function typed `void` whose `r0` is the callee's result, constructors that return `this`, a `bool` read from the whole register, 64-bit results in `r0:r1` typed `int`, VFP register-pair returns | 24 | 7: constructors "return `this` in r0 (armcc ctors), Ghidra typed them void"; 50: "bool results in %al only"; 60: `__aeabi_uidivmod` typed `int`, "the remainder (r1) lost" |
| **Stack objects are not written or not read**: Ghidra dropped the stores of a stack temporary, or a variadic callee's stack arguments look like locals | 16 | 49: a `SafeString` "built at sp" referenced through a converter static; 63: "command reader at sp never initialised"; 46: a variadic formatting helper |
| **Float and integer mixing**: a float passed through an unprototyped call is promoted to double and shifts later arguments, `vpush {d0}` float arguments, float-bit compares written as conversions, FPSCR compares, copies printed as plain assignments | 15 | 56: "a float-typed word passed through an unprototyped `(code *)` call was promoted to double"; 75: "float<->int ghidra copys printed as plain assignments"; 86: VFP register-pair returns typed float |
| **Literal addresses and data relocation**: addresses written as integer literals in matched C++, relocation heuristics catching code-string words | 6 | 68: "matched sources with integer-literal data addresses" (8 sources); 45: a 3-character literal "relocated as a .bss pointer" |
| **Fall-through functions**: armcc ends a function with no return and execution runs on into the next; Ghidra copies the next function's body into it | 6 | 67 and 136, 145; `compilefix/fallthrough_thunks.c:1-11` |
| **Hardware pages read**: the shared pages `0x1FF80000` and `0x1FF81000` (for example the 3D slider) | 1 | 53 (more in `sdk/system.c:1-5`) |
| **Branches and numeric edges lost**: an "approach-from-above" branch, an exact-edge comparison | 4 | 150, 199; 160bi, 196 |
| **Undefined behaviour in the decompiled C that the host compiler folds away**: a branch on an uninitialised local compiled to nothing | 1 | 59: fixed by compiling with `-ftrivial-auto-var-init=zero` |
| Other labels (varied) | 42 | grouping not attempted |

Rows with no `CLASS` label (193) are boot-order, threading, scheduling, tooling and feature work: 43 and 52 (task factory
returns), 4 (`RootHeapMemory` before `nninitStartUp`), 12, and rows 222 to 233 which are release notes.

How to use it as a review list (each is a question a reviewer asks of a ported function, not a rule of ours):

1. For each call through a pointer, a virtual slot or a tail call: are all the registers the original passed
   (`r0`-`r3`, the stack words, `s0`-`s15` for floats) present as arguments, and is `this` passed?
2. For each function whose result is used: is the return type what the original leaves in `r0` (a constructor's `this`, a
   `bool` in the low byte only, a 64-bit pair, a VFP value)?
3. For each local that the original wrote to the stack and passed by address: is it written before the call, and is a
   variadic callee's argument area the caller's?
4. For each float argument to a call whose prototype is not known: does it travel as a float or is it promoted?
5. For each function that ends without a return in the machine code: does it fall into the next function?
6. For each literal that looks like a game address: is it an address of game data, and does the 64-bit plan handle it?
7. For each decompiled branch on a local: could it be uninitialised (undefined behaviour)? The host compiler may remove
   the function.
8. For each shared-page or hardware read (`0x1FF8xxxx`): is there a platform answer?
9. For 64-bit builds only (`BOOT_LOG64.md`): the five classes of part 1.

Their scanners (`tools/*_scan.py`, `matched_abi.py`, `returns_this.py`) automate several of these on the original's machine
code. Whether our matched upstream sources (compiled as 64-bit natively) have the same defects: upstream's sources were
checked against the original's machine code by their match, so classes 1 to 5 mostly apply to Ghidra output and to
`void`-typed wrappers in matched sources (their rows 57 and 66 are matched sources typed `void`); how many of our 19,028
matched functions are affected: not checked.

## Part 4: A Link Between Screens (`gminustwo/albs`), shorter

Read from a shallow clone at `d764d27` (2026-12-14). GPL-2 (`license.txt`) with `native/` under GPL-3 (`native/LICENSE`);
its own README describes "the game's own code, recompiled from your copy into a native program" (`README.md:8-10`): the
recompiled game is made by `tools/albw/recomp` (ARM and Thumb emitters), which is the thing our playbook says not to
build. Size: `native/runtime` 25,859 lines of C and C++, `native/runtime/albw` 16,609, `src` 7,971.

| Piece | Lines | What it does | Verdict |
|---|---:|---|---|
| `native/runtime/pica*.c` (`pica.c`, `pica_vk.c`, `pica_gl.c`, `pica_sw.c`, `pica_vsgen.c`), `gsp.c`, `kernel.c`, `dsp.c`, `services.c` | 10,282 (the five pica files and `gsp.c`) | A PICA200 command-list processor (`pica.c:1-5`: `{param, header}` pairs, draws triggered by register writes) with Vulkan, OpenGL and software back ends, a vertex-shader generator, and emulation of the kernel, GSP and DSP the recompiled code calls | **Leave.** It decodes the console's GPU command words and emulates its services: that is the emulation we do not build, and its inputs are the recompiled game's raw command lists. The back ends are a source of ideas for the PICA stages, as albw-native's hand-written GLSL is a better fit |
| `video.c` | 3,113 | Presentation: SDL2 window and Vulkan swapchain; screen layouts (stacked, side, large, single), aspect modes, nearest, linear and sharp-bilinear filters, FXAA, FSR 1 (EASU and RCAS, MIT), HDR10 and scRGB (`video.c:1-24`) | **Learn from**, and **take and adapt** the post-processing ideas (FSR, FXAA, HDR) when we plan the renderer's output stage; it presents finished 400x240 and 320x240 images, so it is the output half only |
| `albw/screen.cpp` | 1,581 | The one-screen design: the top screen fills the window at 16:9, 16:10, 21:9 or 32:9; the touch screen's menus are drawn "in the middle of the view while they are open" and, in play, the whole touch screen is pulled up over the view on a button (`screen.cpp:1-8`). It identifies what the touch screen is showing by the content hashes of the textures it draws with (`frame_keys`, `kPlayKeys`, `kDungeonMap`, `kTitleBackdrop`, `kStoryCanvas`, `screen.cpp:99-116`), and handles: play (the map, pins, zoom, B slot, Gear and Items buttons), a dungeon's map, the title ("Press A" as a card), the opening story (text as captions), the file select, name entry, cutscene Skip, Octoball Derby, dimming by dialogs | **Learn from** (the list of touch-screen states and how each is presented is our one-screen design's content: README Features lists them with their placement rules). The method (texture hashes on a command stream) does not carry: we have the game's own state |
| `albw/overlay_host.cpp`, `settings.cpp`, `launcher.cpp` | 1,078 / 326 / 4,561 | A Dear ImGui settings overlay, settings in an ini file, a launcher | **Leave** (product design; our launcher is separate) |
| `albw/camera_fov.cpp`, `draw_lists.cpp`, `neighbours.cpp` | 508 / 146 / 785 | Widescreen: a wider camera field of view with the renderer scaling draws back, the game's 300-instance draw-list budget lifted for wider views, the terrain of neighbouring areas drawn (credited to albw-native's `NEIGHBOUR_TERRAIN.md`) | **Learn from** (the culling and draw-budget limits are facts about the game's code a wide view hits) |
| `albw/textures.cpp`, `frame_interp.c`, `interp_full.c` | 792 / 1,179 / 827 | Texture packs in Azahar's naming (`tex1_<w>x<h>_<hash>_<format>.png`, CityHash64), frame interpolation to 90, 120, 144 FPS | **Learn from**; the texture-pack naming is a compatibility fact for our texture-pack option (albw-native has its own, `texpack.c`) |
| `albw/mods.cpp`, `layered_fs.cpp`, `cheats.cpp`, `music.cpp`, `rumble_glue.cpp` | 600 / 885 / 814 / 387 / 143 | Mods through a layered file system, cheats, music replacement, rumble | **Learn from** (what players ask for), **leave** the code |

Licenses: albs's `src` and `tools` are GPL-2.0-or-later and `native/` is GPL-3.0-or-later, as the project notes say; taking
anything from `native/` makes the combined program GPL-3. Not checked: the files in `src/albw` (the emulator-based build's
presentation code, which `screen.cpp` says it shares), `externals/` (96,438 lines: libraries).
