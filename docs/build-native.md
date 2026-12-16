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
  -fno-fast-math`, 64-bit clang with `-std=gnu++14` / `gnu99`, include paths `src/crt` and `shared/include`, warnings off.
  `-ferror-limit=20` caps the errors shown per file.
- The sources come from `shared/native_sources.txt`, made by `tools/native_sources.py` from `functions.json`: every
  function with status `honest`, plus `hack` ones whose only reasons are source-shape tricks (`identical_arms`, `perm_t`,
  `dummy_local`, `volatile_dummy`, `__schedule_barrier`). Left out: `hack` with `asm` or `weak` (68 functions),
  `no_source` (173), `excluded_library` (8). `functions.json` names the one variant that matched, so only that file is
  compiled. That is 15,849 files for 18,960 functions (a file can define several).
- Mac-only so far: the Homebrew prefix in the command. Nothing else is platform-specific; Windows and Linux are not tried.

## Result

Of 15,849 source files, 13,138 compile and 2,711 do not (17 %). Of the 109 `hack` files taken, 95 fail, mostly on
`__schedule_barrier`: the intrinsic is not declared. The failures cluster by folder: work7 (1,496) and work8 (1,210),
the two biggest source folders, which carry nearly all the files.

"First error" puts each failed file under the cause of the first error it printed. "Any error shown" counts a file under
every cause that appears in its (up to 20) errors, so it shows what a first fix would uncover. Several of the biggest
causes sit in one shared header (`range.h`), so one edit clears more than a thousand files, and the counts that come
after will be different.

A trial of the link was not done; counting what the compiled objects leave undefined is cheap: **12,208 distinct symbols**
are referenced and defined in no compiled object (not sorted by kind: calls into the 2,711 failed files are among them, and
so are the game's globals and the system calls). This is not a link, only a size of the job.

<!-- generated:start -->
| Cause | Files (first error) | Files (any error shown) | A sweep would |
|---|---:|---:|---|
| hex literal ending in e, then a minus (0x8e-0xf) | 1,148 | 1,162 | put spaces round the minus in the one shared header (range.h) |
| operator new declared with a 32-bit size | 953 | 1,905 | declare the allocation operators with size_t and include <new> |
| armcc intrinsic or function-like keyword | 222 | 379 | a compat header defining each intrinsic (__schedule_barrier, __sqrtf, __current_pc, ...) and keyword |
| pointer stored in a 32-bit integer | 124 | 220 | the 64-bit pointer plan (fields that hold addresses, casts through u32) |
| missing header | 119 | 119 | provide the header (a shared range.h, armcc's stdarg.h, the per-folder headers) |
| armcc __svc declaration | 100 | 234 | a compat header for __svc, plus a host stand-in for each system call |
| function declared twice with different types | 22 | 81 | one shared declaration per function |
| other C++ the host compiler rejects | 13 | 25 | case by case |
| goto across an initialization | 9 | 9 | C++ rule armcc did not enforce; move the declarations by hand |
| undeclared function (implicit declaration) | 1 | 28 | a shared declarations header for the game's functions and globals |
| **failed** | **2,711** | | |
| compiled | 13,138 | | |

**hex literal ending in e, then a minus (0x8e-0xf)** (1,148 files)

- `func_002BFB90_nw.cpp`: invalid suffix '-0x3c' on integer constant
- `func_00688DA8.cpp`: invalid suffix '-0x362' on integer constant
- `0067F8D4.cpp`: invalid suffix '-0x362' on integer constant

**operator new declared with a 32-bit size** (953 files)

- `func_001E4414.cpp`: 'operator new' takes type size_t ('unsigned long') as 1st parameter
- `0021DBC8.cpp`: 'operator new' takes type size_t ('unsigned long') as 1st parameter
- `004C6668_1.cpp`: 'operator new[]' takes type size_t ('unsigned long') as 1st parameter

**armcc intrinsic or function-like keyword** (222 files)

- `func_002ECAFC.cpp`: unknown type name '__forceinline'
- `003D2490.c`: call to undeclared function '__current_pc'; ISO C99 and later do not support implicit function declarations [-Wimplicit-function-declaration]
- `0058FB38_0.cpp`: use of undeclared identifier '__schedule_barrier'

**pointer stored in a 32-bit integer** (124 files)

- `func_001D8F9C.cpp`: cast from pointer to smaller type 'u32' (aka 'unsigned int') loses information
- `002DEA2C.cpp`: cast from pointer to smaller type 'unsigned int' loses information
- `0036B668_3.cpp`: cast from pointer to smaller type 'u32' (aka 'unsigned int') loses information

**missing header** (119 files)

- `001432CC.cpp`: 'en207.h' file not found
- `00605598.cpp`: 'range.h' file not found
- `00689794.cpp`: '../../../../tools/armcc/4.1/b1049/include/stdarg.h' file not found

**armcc __svc declaration** (100 files)

- `func_001081CC.cpp`: a type specifier is required for all declarations
- `0010EDBC.cpp`: a type specifier is required for all declarations
- `00104944_match.cpp`: a type specifier is required for all declarations

**function declared twice with different types** (22 files)

- `00456FD0_replace_weak2tmpl_1127.cpp`: conflicting types for 'func_00532C78'
- `00459A4C_replace_weak2tmpl_1127.cpp`: conflicting types for 'func_00532C78'
- `00411354.c`: conflicting types for 'FUN_00411354'

**other C++ the host compiler rejects** (13 files)

- `func_0060BA9C.cpp`: taking the address of a temporary object of type 'SafeString' [-Waddress-of-temporary]
- `001026D8_replace_pragma1126.c`: expected parameter declarator
- `004C17C0_replace_prov1.cpp`: invalid suffix on literal; C++11 requires a space between literal and identifier [-Wreserved-user-defined-literal]

**goto across an initialization** (9 files)

- `003BDE4C_replace_prov1.cpp`: cannot jump from this goto statement to its label
- `00581FB4_replace_prov1.cpp`: cannot jump from this goto statement to its label
- `002879C8_1.cpp`: cannot jump from this goto statement to its label

**undeclared function (implicit declaration)** (1 files)

- `func_0048C028.c`: call to undeclared function 'FUN_001119f4'; ISO C99 and later do not support implicit function declarations [-Wimplicit-function-declaration]

<!-- generated:end -->

## What albw-native found on the same code

Its `native/compilefix/README.md` (GPL, read 2026-12-16) is about a different input: it lists the 283 sources of its own
build that did not compile, of which 282 are Ghidra-derived text and **one** is a matched C++ source (an armcc
`__current_pc()`, 00108FF0). Its Ghidra errors (`(T *)<float expr>` casts, labels with punctuation, `BADSPACEBASE`) do not
appear in ours, because ours are upstream's hand-matched sources. What the two builds share:

| albw-native's cause | In our build |
|---|---|
| armcc `__current_pc()` | `__current_pc`: 13 uses (10 as an identifier, 3 as a call) |
| int and pointer mismatches in strict C | "pointer stored in a 32-bit integer", 124 files; 64-bit is the same trouble albw-native handles with `-m64 -fms-extensions` plus `(uintptr_t)` casts |
| `FUN_` callees through implicit `int f()` | not seen; ours has "undeclared function", 1 file as first error |
| ARM to Thumb veneers, one-instruction thunks | not seen at compile time |

Its matched C++ builds with the headers in its `native/include` and `shared/include` (an armcc compatibility layer: not
checked, not read in this story), which is the likely reason it has one failing matched source against our 2,711. Taking
that layer (GPL, with its notice and credit) is the first sweep to try, and `tools/native_report.py` will show how much of
the table it clears.
