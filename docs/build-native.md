# The native build

A first build of upstream's matched sources as a 64-bit program with clang. It measures; it fixes nothing. The numbers below
are made by `tools/native_report.py` (rerun it after any sweep and the table updates itself).

## How to build

Upstream's sources are a submodule: `git submodule update --init` first (docs/upstream.md).

```sh
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=/opt/homebrew      # SDL3 from Homebrew (macOS)
ninja -C build albw_native                                            # the program
ninja -C build -k 0 -j 10 albw_game                                   # every source on its own; failures don't stop it
python3 tools/native_report.py build --log build.log                  # sort the failures by cause (or let it run ninja)
```

- `albw_native` (src/app/main.cpp) runs the game's start-up as far as it is ported (the `albw_startup` library;
  docs/native-objects.md, "The start-up"), prints the heap tree it built and goes on into the framework's run until the first
  function not ported yet, which it names, with the number of steps it ran (exit 90). It needs the player's dump
  (`ALBW_DUMP`, or the one set up: docs/setup.md) and keeps the player's files in a folder of its own choice of three (docs/folders.md): give a scratch one with
  `--write-dir`. With `SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy` it runs with no display or sound.
- `albw_game` is an object library: one object per source file, no link. It is left out of the default target (a plain
  `ninja` builds the program and the tests), because the files below fail on purpose and the first failure would stop the
  build; build it by name with `-k 0`. The flags that decide what the code computes are in `shared/game_flags.txt`, one
  per line with the reason beside each: `-O2 -fwrapv -ffp-contract=off -fno-fast-math -fdenormal-fp-math=preserve-sign
  -fms-extensions -fno-exceptions`. CMakeLists.txt reads that file for `albw_game`, and the tests that build upstream's
  sources or the arithmetic helpers read the same file (`tests/upstream/upstream_run.py`, `tests/arith/arith_run.py`), so
  a test compiles a function exactly as the program does, `-O2` included; the tests add only `-fPIC`. Change a flag there
  and every test that lists the file reruns. Why `-fdenormal-fp-math=preserve-sign` is there: docs/arm-arithmetic.md,
  "What armcc emitted", pattern 2. Besides those: 64-bit clang with `-std=gnu++14` / `gnu99`, include paths `src/crt` and
  `shared/include`, `-include src/crt/armcc_compat.h`, warnings off. `-ferror-limit=20` caps the errors shown per file.
  Each file is compiled through `tools/native_cc.py` (see Result).
- Upstream's sources for the functions ported by hand in our tree (`shared/hand_ported.tsv`, 25 files;
  docs/arm-arithmetic.md, "How each is handled") are left out of `albw_game` (the table's rows with no upstream source are
  initializers upstream never matched).
- So are the ones our own code took over since (`shared/replaced_by_ours.tsv`, generated; docs/upstream-linked.md, "Replaced
  by ours").
- The sources come from `shared/native_sources.txt`, made by `tools/native_sources.py` from upstream's `functions.json` (in `extern/albw-decomp-ai`; the paths in the table are relative to it): every
  function with status `honest`, plus `hack` ones whose only reasons are source-shape tricks (`identical_arms`, `perm_t`,
  `dummy_local`, `volatile_dummy`, `__schedule_barrier`). Left out: `hack` with `asm` or `weak` (68 functions),
  `no_source` (173), `excluded_library` (8). `functions.json` names the one variant that matched, so only that file is
  compiled. That is 15,849 files for 18,960 functions (a file can define several).
- The Homebrew prefix in the command is the Mac's; Linux and Windows are below (ALBW-106).

## Linux (x86-64)

Checked 2026-12-16 on Ubuntu 24.04 under WSL2, from a fresh clone with the submodule (`git submodule update --init`).

```sh
# SDL3 3.4 is not in Ubuntu 24.04's packages: build it once into a prefix. A headless build still needs the joystick drivers the input tests use,
# and SDL turns the virtual joystick (what tests/input drives) on only with HIDAPI.
cmake -S SDL -B sdl-build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=$HOME/sdl3 -DSDL_UNIX_CONSOLE_BUILD=ON \
      -DSDL_HIDAPI=ON -DSDL_VIRTUAL_JOYSTICK=ON -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF -DSDL_X11=OFF -DSDL_WAYLAND=OFF -DSDL_LIBUDEV=OFF -DSDL_DBUS=OFF
ninja -C sdl-build install
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=$HOME/sdl3
ninja -C build albw_viewer                                           # gcc 13 and clang 20 (with libstdc++) both build it
SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy build/albw_viewer --headless --frames 120 --dump game.3ds --write-dir scratch/
```

The ledger tests need `clang++` (a recent one: `-fdenormal-fp-math=preserve-sign`), `pkg-config` finding SDL3 (`PKG_CONFIG_PATH=$HOME/sdl3/lib/pkgconfig`,
`LD_LIBRARY_PATH=$HOME/sdl3/lib`) and Python with `unicorn` and `capstone`. Keep the host's results in their own ledger file (`ALBW_TEST_LEDGER`).
Without root, clang 19 comes from the LLVM release tarball (`LLVM-19.1.7-Linux-X64`, put first on `PATH`, with `CXX`, `CC` and `LLVM_OBJCOPY` set); give `pkg-config` a copy of `sdl3.pc` without its `-Wl,-rpath` (`datapath_binary_clean` reads the rpath as a build-machine path and fails); `ALBW_DUMP` names the reference dump for the tests that read it, and both it and `code.bin` are deleted from the PC after the run.

## Windows (x64)

Checked 2026-12-16 on Windows 11 with MSVC 19.5 (Visual Studio 2026 Community, `/fp:precise` is the default) and the SDL3 VC development package.

```bat
call "...\VC\Auxiliary\Build\vcvars64.bat"
cmake -S . -B build-msvc -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:/path/to/SDL3-3.4.8 -DCMAKE_C_COMPILER=cl -DCMAKE_CXX_COMPILER=cl
ninja -C build-msvc albw_viewer
copy C:\path\to\SDL3-3.4.8\lib\x64\SDL3.dll build-msvc
set SDL_VIDEO_DRIVER=dummy & set SDL_AUDIO_DRIVER=dummy
build-msvc\albw_viewer.exe --headless --frames 120 --dump game.3ds --write-dir scratch
```

The platform tests build with `clang++` (LLVM for Windows, in the Visual Studio command prompt for the headers) through the ledger; `pkg-config` (pkgconf) with a
small `sdl3.pc` pointing at the SDL3 package gives them the flags. See "Results on other hosts" for what does not run there yet.

## Raspberry Pi 5 (aarch64)

Checked 2026-12-17 on a Raspberry Pi 5 (4 cores, 8 GB, Debian 12, kernel 6.6 aarch64 with 4 KB pages and a 39-bit address space), from a fresh
clone, in a scratch folder, nothing installed system-wide. The Pi has gcc 12, cmake 3.25 and ninja, SDL2 only and no clang.

```sh
# SDL3 from source into a prefix (IBus needs D-Bus, so it is off; with it on the link fails on SDL_IBus_*)
git clone --depth 1 --branch release-3.4.8 https://github.com/libsdl-org/SDL.git SDL
cmake -S SDL -B sdl-build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=$PWD/sdl3 \
      -DSDL_X11=OFF -DSDL_WAYLAND=OFF -DSDL_LIBUDEV=OFF -DSDL_DBUS=OFF -DSDL_IBUS=OFF -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF
nice ninja -C sdl-build -j3 install
# the program and the viewer, with gcc (2 min 22 s at -j3)
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=$PWD/sdl3
nice ninja -C build -j3 albw_native albw_viewer
SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy build/albw_native --write-dir scratch   # with ALBW_DUMP: the heap tree, then the first stop
```

- **The tests** need clang (the platform tests and the differential tests compile with it): the LLVM 19.1.7 aarch64 tarball unpacked in the
  scratch folder and put first on `PATH`, a venv with `unicorn` and `capstone`, `LD_LIBRARY_PATH` set to the SDL3 prefix's `lib`, and
  `PKG_CONFIG_PATH` pointing at a copy of `sdl3.pc` without its `-Wl,-rpath` (the same copy the WSL run needs). Own ledger file, the
  whole ledger once: **553 tests, 0 failed, 0 not run**, about 26 minutes at `nice` on one core. aarch64's arithmetic matches the Mac's.
- **Headless viewer:** the 44 pages hash the same as on the Mac (`--headless --pages --dump-png`: the hash of the 44 files' hashes
  `3bc4ed4985a9` on both) and the 120-frame picture is byte-identical.
- **Speed**, headless, the CPU renderer, `--frames 600` over a whole run (start-up included, so the real per-frame rate is higher), the
  Pi with its owner's services running beside it, against the Mac Studio (M1 Ultra):

  | viewer arguments | Pi 5 | Mac Studio |
  |---|---|---|
  | (none: the page overlay) | 1,388 frames/s | 2,354 |
  | `--hud` | 1,071 | 3,760 |
  | `--menu --hud` | 1,199 | 3,748 |
  | `--scene FieldLight1 2` | 653 | 1,636 |
  | `--scene DungeonCastle1 --menu` | 660 | 1,772 |
  | `--scene FieldLight1 2 --menu`, 1200 frames | 1,198 | 3,344 |

  The game steps at 60 a second, so the viewer has roughly ten to twenty times what it needs on the Pi. This measures the viewer's own
  drawing (a still room under the HUD and the menu), not the game's renderer, which is not written yet; the GPU path was not measured.
- **Three things the Pi found**, none Pi-specific, all fixed:
  - The viewer freed its audio stream twice on quit (`SDL_Quit` destroys it, then `~Viewer` did again). The Mac's allocator let it pass; the
    Pi's glibc printed `corrupted size vs. prev_size` and the window mode hung. Found with AddressSanitizer (gcc's runs on this kernel).
  - `arith_vfp_mac` (and two more arith tests) failed 265 of 12,000 checks: the compiler moved the float operations across the inline asm
    that switches the float mode, so a multiply ran before flush-to-zero was on and an add after it was off. The hardware flushes correctly
    (checked with a four-line program). The six exported test functions that switch the mode are now `optnone`. The game's own code enters the
    mode once per thread, so it does not have this.
  - clang's AddressSanitizer cannot start on this kernel (its runtime reserves memory at a 47-bit address; the Pi has 39 bits), so the 39
    sound and sequencer tests died at start-up. They now probe for ASan and build with UBSan alone where it does not run.

## Results on other hosts

(ALBW-106, 2026-12-16.) The frame the viewer draws after 120 steps on the reference dump is byte-identical on the Mac, Linux (gcc) and Windows (MSVC),
and so is the page count line of `--pages`.

The platform tests, every ledger test run once on each host with its own ledger file: all pass on Linux and on Windows except the groups below, which are
about the test harness or upstream's compiled code, not our game code, and are left for the lead.

- **Windows, harness:** fixed in ALBW-114: `-fPIC` is dropped for the Windows target and the harness DLLs export their entry points. The arithmetic and conversion tests
  (`arith_*`, `conv_*`, `cross_*`, `nan_default`, `round60_*`, `strlen_*`) pass on Windows. The 45 `upstream_*` groups and `startup_chain` run there since ALBW-130 (symbols renamed by a Python COFF rewriter, `tests/upstream/coff_rename.py`; nothing installed on the PC): `startup_chain` and 24 of the 45 groups pass and
  the same 21 groups fail as on Linux (docs/arm-arithmetic.md, "The harness on Windows").
- **Linux and Windows, upstream's code:** 21 `upstream_*` groups differ on x86-64: 19 functions by a NaN's bits, 11 by float-to-integer casts outside the range and one integer divide by
  zero. Our own code passes every test on Linux x86-64. The functions, the decision and the flush-to-zero census are in docs/arm-arithmetic.md, "x86-64".

What the cross-host runs found and fixed here: MSVC's lack of `__attribute__((format))`, the `max` macro, `std::vector<std::pair<std::string, T>>` of an
incomplete `T` (libstdc++ refuses it; `ByamlField` now), a NaN's sign in four engine functions, a flush-to-zero product in the projection matrices, and a
test program reading its stdin in Windows text mode. A build of SDL3 for the tests needs the virtual joystick (the input tests drive it), which SDL builds
only with HIDAPI on; and an `rpath` in `sdl3.pc` is read by `datapath_binary_clean` as a build-machine path, so use a `.pc` without one.


## Result

Of the 15,824 source files `albw_game` builds (the list's 15,849 less the 25 left out for hand ports), **15,272 compile and 552
do not (3.5 %)**, the same 552 as before the hand ports left; the first run (ALBW-21) had 13,138 and 2,711, the sweep (ALBW-28) 15,134
and 715. 511 of
the 552 fail (490 before: files that stopped on a header or a declaration now reach their pointer casts) because a pointer is cast to a 32-bit integer, on purpose (below). The full build (`ninja -k 0 -j10`, 20
cores) takes about 3 minutes (176 s). The sweep
(ALBW-28) changed no upstream file. It added:

- `-fms-extensions`: clang then lexes `0x8e-0xf` as three tokens, as armcc did (1,148 files, all from the many copies of
  `range.h`), and accepts `__declspec` and `__forceinline`. A side effect, checked: the same flag turns the error for a
  pointer cast to a smaller integer into silence (next section).
- `src/crt/armcc_compat.h`, force-included into every source of the native build only (`-include`): armcc's keywords and
  intrinsics (`__svc`, `__schedule_barrier`, `__sqrtf`, `__current_pc`, `__usat`, `__uqsub8`, `__ldrex` and the rest), each
  commented with what armcc did. The `__svc` calls are plain declarations; the platform layer will provide them.
- `tools/native_cc.py`, a compiler launcher, because two things have no compiler switch. A source is first compiled as it
  is; only one that fails on a known message (the `operator new` size, the thread-local register, armcc's own include
  folder) is preprocessed, fixed and compiled again: (1) a declaration of `operator new` / `new[]` gets `size_t` as its size type, where the
  sources say `u32` (armcc's `size_t` was 32 bits; 953 first errors); (2) the read of the 3DS's thread-local block from a
  coprocessor register becomes a call of `albw_tls()`, which the platform layer provides. It also points an `#include` of
  armcc's own header folder at the host's, and compiles the upstream `.c` files that say `extern "C"` as C++. Nothing it
  changes is on disk; diagnostics keep the original file names and lines.

## The pointer casts

The game keeps addresses in 32-bit words, and the sources cast between pointers and `u32`. On a 64-bit host the cast from
a pointer to a smaller integer cuts the pointer in half. clang calls that an error, but `-fms-extensions` (needed for the
hex numbers) turns it into a warning, and the first version of this sweep hid it with `-w`, so 197-odd files built clean
and would have truncated pointers at run time. Now the build says what it means: all warnings are off except
`-Werror=pointer-to-int-cast` (a pointer cast to a smaller integer fails the file) and `-Wint-to-pointer-cast` (an
integer widened to a pointer is shown, not an error yet).

- **490 files fail on the first, 512 in all** (the table's first row). They wait for the 64-bit plan (ALBW-22), which
  will either fix each cast or hold game pointers in 4-byte words.
- **The reverse cast** shows as a warning: 9,461 warnings at 8,113 distinct source lines, in 1,365 compiled files
  (a header that casts is counted once per file that includes it). Not an error yet.

With the pointer errors showing, a file stops reporting later errors only at 20, so the other causes below are a lower
bound for the files that also have a pointer cast.

## What did not move

- **Missing headers (109), fixed by ALBW-30.** `tools/native_headers.py` reads the missing name from each failing
  source, finds every file in the repository the name could mean (the same trailing path; 24 copies of `range.h`), and
  compiles the source once per choice, adding the next folder when another include is missing too. Its result, in
  `shared/native_includes.tsv` (source, then folders for CMake to pass as `-iquote`), is used for 109 files, each only
  for itself, and no upstream file is touched. A choice counts only if the source compiles; where several do, their
  object files are compared and the file is taken only when they are byte-identical, so the file does not use anything
  that differs between the copies. Of the 109: 23 had exactly one compiling candidate; 86 had two to 24 candidates that
  all gave the same object (2: 2 files, 3: 2, 4: 1, 22: 3, 23: 2, 24: 76); none was left with candidates that give
  different objects, and none unresolved. "Same object" is checked on this host's 64-bit compile; the tool says so if a
  file ever differs.
- **Two declarations of one function (81), fixed by ALBW-30.** The `*_replace_weak2tmpl_*` sources join several
  per-function sources, each in its own namespace, and each declares the same `extern "C"` callee its own way (a
  `bool` or an `int` return, `void*` or a struct pointer, and `SafeString_006F5980` against `SafeStr_vt006F5980`).
  armcc does not compare them; clang does, because `extern "C"` names are one function across namespaces. The launcher
  (step 3 in its header) takes each name clang calls conflicting and removes the `extern "C"` (and a surrounding
  `extern "C" { }` block) from that name's declarations in that one file, so each namespace has its own function of the
  name; it is a rewrite of the preprocessed text only. The consequence for the link: these declarations are now C++
  names, so they will not resolve to the C-named function until the platform layer decides which signature is the
  game's (one per function, with the casts at the callers); that is part of ALBW-22. One C source (`00411354.c`) had
  `extern int f();` against a later definition with parameters, which C accepts; the declaration is dropped the same
  way.
- **Size checks (30; 24 before ALBW-30 let six more files get that far)**: the `CheckActorSize`-style arrays compare `sizeof` against the 3DS layout, which is wrong while
  pointers are 8 bytes. They belong to the 64-bit plan.
- A few C++ rules armcc did not enforce: a `goto` over an initialization (9); the address of a temporary and a literal
  suffix are hidden for now behind the pointer errors (13 files between them in the sweep before the pointer fix).

The undefined symbols across the compiled objects are now **16,089** (before ALBW-30: 15,845; at ALBW-21: 12,208): the game's own
functions and globals, system calls and the C library. Not sorted by kind, and not a link.

<!-- generated:start -->
| Cause | Before (first error) | Now (first error) | Now (any error shown) | A sweep would |
|---|---:|---:|---:|---|
| pointer stored in a 32-bit integer |  | 511 | 512 | the 64-bit pointer plan (fields that hold addresses, casts through u32) |
| struct size checks that assume 32-bit pointers |  | 30 | 30 | the 64-bit pointer plan (the checks compare sizeof against the 3DS layout) |
| goto across an initialization |  | 9 | 9 | C++ rule armcc did not enforce; move the declarations by hand |
| armcc __svc declaration |  | 1 | 1 | a compat header for __svc, plus a host stand-in for each system call |
| call with the wrong arguments |  | 1 | 1 | usually a declaration that differs between files; case by case |
| **failed** | **** | **552** | | |
| compiled |  | 15,272 | | |

**pointer stored in a 32-bit integer** (511 files)

- `func_001D8F9C.cpp`: cast to smaller integer type 'unsigned int' from 'void *' [-Werror,-Wvoid-pointer-to-int-cast]
- `003FF260.c`: cast to smaller integer type 'int' from 'int (*)[]' [-Werror,-Wpointer-to-int-cast]
- `004C6668_1.cpp`: cast to smaller integer type 'unsigned int' from 'void *' [-Werror,-Wvoid-pointer-to-int-cast]

**struct size checks that assume 32-bit pointers** (30 files)

- `001241EC_replace_weak2tmpl_1127.cpp`: array is too large (18446744073709551600 elements)
- `0025DB38_replace_weak2tmpl_1127.cpp`: array is too large (18446744073709551600 elements)
- `func_00314978.cpp`: array is too large (18446744073709551608 elements)

**goto across an initialization** (9 files)

- `003BDE4C_replace_prov1.cpp`: cannot jump from this goto statement to its label
- `00581FB4_replace_prov1.cpp`: cannot jump from this goto statement to its label
- `002879C8_1.cpp`: cannot jump from this goto statement to its label

**armcc __svc declaration** (1 files)

- `00437E0C_replace_drafter_1211.cpp`: a type specifier is required for all declarations

**call with the wrong arguments** (1 files)

- `003FB500.c`: too few arguments to function call, expected at least 3, have 2

<!-- generated:end -->

## What albw-native found on the same code

Its `native/compilefix/README.md` (GPL, read 2026-12-16) is about a different input: it lists the 283 sources of its own
build that did not compile, of which 282 are Ghidra-derived text and **one** is a matched C++ source (an armcc
`__current_pc()`, 00108FF0). Its Ghidra errors (`(T *)<float expr>` casts, labels with punctuation, `BADSPACEBASE`) do not
appear in ours, because ours are upstream's hand-matched sources. What the two builds share:

| albw-native's cause | In our build |
|---|---|
| armcc `__current_pc()` | `__current_pc`: 13 uses; now a constant 0 in `armcc_compat.h` (it only tags a diagnostic) |
| int and pointer mismatches in strict C | the pointer casts above; albw-native handles them with `-m64 -fms-extensions` plus `(uintptr_t)` casts, and its `gptr.h` keeps game pointers in 4-byte slots |
| `FUN_` callees through implicit `int f()` | not seen; ours has "undeclared function", 1 file |
| ARM to Thumb veneers, one-instruction thunks | not seen at compile time |

Its armcc compatibility layer is `native/albw_native.h` (about 35 lines; `native/include` holds only gptr.h and
sead.h): `armcc_compat.h` follows its mappings for the keywords and adds what it lacks, and THIRD-PARTY.md credits it. It
does not need `operator new` or the thread-local fix because its matched C++ is built for 32-bit x86.
