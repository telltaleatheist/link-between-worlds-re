# The native build

A first build of upstream's matched sources as a 64-bit program with clang. It measures; it fixes nothing. The numbers below
are made by `tools/native_report.py` (rerun it after any sweep and the table updates itself).

## How to build

```sh
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=/opt/homebrew      # SDL3 from Homebrew (macOS)
ninja -C build albw_native                                            # the program
ninja -C build -k 0 -j 10 albw_game                                   # every source on its own; failures don't stop it
python3 tools/native_report.py build --log build.log                  # sort the failures by cause (or let it run ninja)
```

- `albw_native` (src/app/main.cpp) opens an SDL3 window and quits. With `SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy`
  it prints the driver name and exits 0 (checked on macOS, Apple Silicon).
- `albw_game` is an object library: one object per source file, no link. The flags are `-fwrapv -ffp-contract=off
  -fno-fast-math -fms-extensions`, 64-bit clang with `-std=gnu++14` / `gnu99`, include paths `src/crt` and
  `shared/include`, `-include src/crt/armcc_compat.h`, warnings off. `-ferror-limit=20` caps the errors shown per file.
  Each file is compiled through `tools/native_cc.py` (see Result).
- The sources come from `shared/native_sources.txt`, made by `tools/native_sources.py` from `functions.json`: every
  function with status `honest`, plus `hack` ones whose only reasons are source-shape tricks (`identical_arms`, `perm_t`,
  `dummy_local`, `volatile_dummy`, `__schedule_barrier`). Left out: `hack` with `asm` or `weak` (68 functions),
  `no_source` (173), `excluded_library` (8). `functions.json` names the one variant that matched, so only that file is
  compiled. That is 15,849 files for 18,960 functions (a file can define several).
- Mac-only so far: the Homebrew prefix in the command. Nothing else is platform-specific; Windows and Linux are not tried.

## Result

Of 15,849 source files, **15,134 compile and 715 do not (4.5 %)**; the first run (ALBW-21) had 13,138 and 2,711. 490 of
the 715 fail because a pointer is cast to a 32-bit integer, on purpose (below). The full build (`ninja -k 0 -j10`, 20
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

- **Missing headers (109)**: the files under `audit_reloc/fix/src` include `range.h`, `en207.h`, `../a5.h` and similar
  headers that are not in the repository next to them (78 `range.h`, 10 `en207.h`); there is also a handful elsewhere. The
  upstream history has no such files either (checked with `git log` on the folder). They come from an export that left them
  behind; which of the 24 `range.h` copies each wants is not known, so it is not guessed here.
- **Two declarations of one function (81)**: `*_replace_weak2tmpl_*` sources redeclare `extern "C"` functions with a
  parameter type that has a different name from the one in `weak2tmpl/units/sm.h` (the same layout under two names:
  `SafeString_006F5980` and `SafeStr_vt006F5980`). armcc did not mind; clang does. The commonest functions are
  `func_0010BEB4` (57), `func_0058A8F0` (49), `func_0010C7F8` (30), `func_002694A4` (26), `func_00532C78` (21), counted over
  all errors, not files.
- **Size checks (24)**: the `CheckActorSize`-style arrays compare `sizeof` against the 3DS layout, which is wrong while
  pointers are 8 bytes. They belong to the 64-bit plan.
- A few C++ rules armcc did not enforce: a `goto` over an initialization (9); the address of a temporary and a literal
  suffix are hidden for now behind the pointer errors (13 files between them in the sweep before the pointer fix).

The undefined symbols across the compiled objects are now **15,845** (before, with fewer objects: 12,208): the game's own
functions and globals, system calls and the C library. Not sorted by kind, and not a link.

<!-- generated:start -->
| Cause | Before (first error) | Now (first error) | Now (any error shown) | A sweep would |
|---|---:|---:|---:|---|
| pointer stored in a 32-bit integer | 124 | 490 | 512 | the 64-bit pointer plan (fields that hold addresses, casts through u32) |
| missing header | 119 | 109 | 109 | the headers are not in upstream's tree; find where they came from |
| function declared twice with different types | 22 | 81 | 81 | a source redeclares an extern "C" function with a differently named type than the shared header does |
| struct size checks that assume 32-bit pointers | 0 | 24 | 30 | the 64-bit pointer plan (the checks compare sizeof against the 3DS layout) |
| goto across an initialization | 9 | 9 | 9 | C++ rule armcc did not enforce; move the declarations by hand |
| armcc __svc declaration | 100 | 1 | 1 | a compat header for __svc, plus a host stand-in for each system call |
| call with the wrong arguments | 0 | 1 | 1 | usually a declaration that differs between files; case by case |
| operator new declared with a 32-bit size | 953 | 0 | 0 | declare the allocation operators with size_t and include <new> |
| armcc intrinsic or function-like keyword | 222 | 0 | 0 | a compat header defining each intrinsic (__schedule_barrier, __sqrtf, __current_pc, ...) and keyword |
| hex literal ending in e, then a minus (0x8e-0xf) | 1,148 | 0 | 0 | put spaces round the minus in the one shared header (range.h) |
| other C++ the host compiler rejects | 13 | 0 | 0 | case by case |
| undeclared function (implicit declaration) | 1 | 0 | 0 | a shared declarations header for the game's functions and globals |
| **failed** | **2,711** | **715** | | |
| compiled | 13,138 | 15,134 | | |

**pointer stored in a 32-bit integer** (490 files)

- `func_001D8F9C.cpp`: cast to smaller integer type 'unsigned int' from 'void *' [-Werror,-Wvoid-pointer-to-int-cast]
- `003D0874_replace_pragma1126.c`: cast to smaller integer type 'int' from 'int *' [-Werror,-Wpointer-to-int-cast]
- `004C6668_1.cpp`: cast to smaller integer type 'unsigned int' from 'void *' [-Werror,-Wvoid-pointer-to-int-cast]

**missing header** (109 files)

- `001432CC.cpp`: 'en207.h' file not found
- `006049B8.cpp`: 'range.h' file not found
- `005DCF88_replace_pragma1126.cpp`: 'range.h' file not found

**function declared twice with different types** (81 files)

- `001241EC_replace_weak2tmpl_1127.cpp`: conflicting types for 'func_0051D27C'
- `0037AFFC_replace_weak2tmpl_1127.cpp`: conflicting types for 'func_005473E0'
- `00411354.c`: conflicting types for 'FUN_00411354'

**struct size checks that assume 32-bit pointers** (24 files)

- `00188DF0.cpp`: 'CheckActorSize' declared as an array with a negative size
- `0025DFEC_replace_weak2tmpl_1127.cpp`: array is too large (18446744073709551600 elements)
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
