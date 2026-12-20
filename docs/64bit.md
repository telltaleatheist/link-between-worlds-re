# The 64-bit plan

**Decided (Dispatch decision #847, 2026-12-16): A, native objects.** The owner chose to rewrite the game so it "works natively
and naturally on mac, windows, or linux", not laid out like the 3DS's memory, since a 3DS-shaped version already exists
upstream (the matching decomp). The recommendation below (C, the guest window) was not taken. The rules that follow from
the decision, and the first classes written under them, are in `docs/native-objects.md`; the port is also written to
outlive today's machines (#848, the same page). This page stays as the record of the options and the evidence that was
weighed.

How the game's 32-bit pointers and memory layout can work on a 64-bit PC (ALBW-22). This is a recommendation with its
options and evidence, written for the owner to decide; nothing here is decided until the owner does. The facts it builds on are in
`docs/64bit-evidence.md` (what the native build of upstream's sources does with pointers) and part 1 of
`docs/albw-native-survey.md` (what albw-native and its forks did). This page adds what was measured for it: which
targets can give a program memory below 4 GiB, a working guest window on three of them, how much of upstream's compiled
code depends on the size of a pointer, and the fixed addresses and pointer words in `code.bin` itself. Anything not
looked at is marked "not checked".

## The problem in one paragraph

The game was built for a 32-bit ARM CPU, so every address it keeps in memory is a 4-byte word: pointer members of its
objects, vtable pointers, tables of handlers, the addresses its file loaders write into loaded files, addresses held in
plain `u32` variables. Its objects are laid out around those 4-byte words, and upstream's sources reach fields by
those byte offsets (`*(u32*)(a0 + 0x1EC)`). On a 64-bit PC a pointer is 8 bytes. Either the game's memory keeps
4-byte address words, which then have to mean something on the PC, or every object holding an address is laid out
again with 8-byte pointers and every access to it rewritten. Our targets are macOS (Apple Silicon), Windows, Linux and the
Raspberry Pi 5 (#795), all 64-bit.

## What each target allows (checked 2026-12-16)

A small C program asked each system for memory below 4 GiB, at fixed addresses (`mmap` with `MAP_FIXED`, Windows
`VirtualAlloc` at an address) and by hint, and printed where the program's own code, data and stack were.

| Target | Memory below 4 GiB | Where the program itself is | A 4 GiB reservation anywhere |
|---|---|---|---|
| macOS 26.3.1, Apple Silicon (the development Mac) | **no**: every fixed request from 0x10000 to 0x80000000 fails ("Cannot allocate memory"), every hint is ignored (the result is 0x108B40000) | code and data at 0x1_04xx_xxxx, stack at 0x1_6Bxx_xxxx | yes (0x3_0000_0000) |
| macOS, a program linked with a small page zero (`-pagezero_size 0x10000`) | the system kills it at start (exit 137) | | |
| Windows 11 x86-64, default image | yes: every fixed request from 0x10000 to 0x80000000 succeeds | code and data at 0x7FF6_xxxx_xxxx, stack at 0x91_9BBF_xxxx | yes |
| Windows 11, image based at 0x400000 without ASLR | yes, from 0x08000000 up (the requests at 0x10000 and 0x100000 failed) | code 0x401490, data 0x407030, stack 0x62FE4C: all below 4 GiB | yes, at 0x7FFF0000 |
| Linux x86-64 (WSL 2, kernel 6.6) | yes: every fixed and hinted request from 0x10000 up succeeds (`mmap_min_addr` 65536) | default PIE: code 0x61DB_xxxx_xxxx, stack 0x7FFE_xxxx_xxxx | yes |
| Raspberry Pi 5, Linux arm64 | **not checked**: the Pi could not be reached for this | | |

So the Mac, a target and the machine the work is done on, cannot keep game addresses as host addresses below 4 GiB at
all. This matches what a third party reported in albw-native issue 64 (survey part 1); albw-native, whose design is
exactly that, has no Mac build. Windows and Linux x86-64 can, but only if the program
places its own code, data and every game thread's stack low too (a low image base and no ASLR on Windows, `-no-pie` and
`MAP_32BIT` stacks on Linux, as albw-native does).

## The options

Five ways seen in our evidence or in the other ports, each judged against the four targets and the cost to this
project. "Layout" means the byte offsets and sizes of the game's objects.

### A. Native structs: every pointer 8 bytes, every object laid out again

Game objects are declared as C++ structs with real pointers; the compiler lays them out for 64 bits.

- Targets: all four.
- What changes: every struct holding a pointer gets new offsets and sizes, so every access to such an object by a
  byte offset has to become a named member. Upstream's sources mostly use byte offsets (the int-plus-offset pattern is
  7,309 of 9,461 int-to-pointer warnings, `docs/64bit-evidence.md` section 2), and the source does not say which struct
  an offset belongs to, so each one has to be traced to its struct by hand. The read-only and data segments' 41,646
  code-address words and 2,324 data-address words (below) become native tables built at start. Every file format whose
  loader writes addresses into the loaded image (BCH does, `64bit-evidence.md` section 4) needs a loader that converts
  to native structs. Objects get bigger, so the game's fixed-size heaps fill sooner: either the heaps grow (a change to
  when the original runs out of memory, which can change play: an actor that fails to spawn when a heap is full) or
  they overflow. The struct size checks upstream wrote (30 files, `CheckActorSize` = 0x758 and the like) are deleted.
- Cost: the largest. albw-native calls it its large remaining work (milestones 4 and 5 of its `native/64BIT.md`,
  survey part 1) and has not started it.
- Play-identical: heap behavior and any code that depends on sizes differ unless heaps are resized by hand to match.

### B. Low 4 GiB: game addresses are host addresses below 2 or 4 GiB (albw-native's design)

Everything the game can see (the program's code and data, heaps, VRAM, game thread stacks, the thread-local block)
is placed below 2 GiB, so a host address fits a 4-byte word as it is. Pointer members become 4-byte words (clang's
`__ptr32`, or a wrapper type).

- Targets: Windows and Linux x86-64 (checked above). **Not macOS** (checked above). Pi 5: not checked (Linux arm64
  has no `MAP_32BIT`; albw-native's Android fork plans hints or `MAP_FIXED_NOREPLACE` below 2 GiB, survey part 1).
- Cost: medium. Pointer members become 4-byte words; casts between pointers and integers work unchanged. clang's
  `__ptr32` crashed the compiler in three cases albw-native lists (survey part 1).
- It rules out the Mac, so on its own it does not meet the targets.

### C. The guest window: 4-byte addresses are offsets into one region that holds the 3DS's memory map (recommended)

The program reserves one region, the guest window, and keeps the 3DS's memory map inside it at the original
addresses: the game's read-only data at window + 0x00693000, its data at + 0x006FF000 and BSS after it, the
application heap at + 0x08000000, the linear heap at + 0x14000000, VRAM at + 0x1F000000, the shared pages at
+ 0x1FF80000. A 4-byte address word in game memory holds the 3DS address (a guest address); the host address is the
window's address plus it. Null stays 0 both ways. A function's guest address is its 3DS address, and a call through
one goes through a table from 3DS address to our function.

- Targets: all four in principle; checked on three (below).
- What stays exactly as the original: every byte offset and size in game memory, so upstream's byte-offset accesses
  stay correct; the struct size checks pass and become free checks that our layouts are the 3DS's; the read-only
  and data segments are byte for byte the original's, so every vtable, handler table and string the game reads is
  where its code expects it; file loaders that write 32-bit addresses into loaded files (BCH) keep doing so; the
  fixed 3DS addresses the code uses as numbers (below) keep meaning what they meant; the heaps have the original's
  sizes, so the game runs out of memory exactly when the original would.
- What changes: every 4-byte address word in game memory becomes a guest pointer type (a pointer member, a
  vtable pointer), every cast between a pointer and an integer goes through a conversion (one add), C++ `virtual` in a
  class whose objects live in game memory becomes an explicit call through the game's own vtable, and a function
  pointer stored in game memory holds the 3DS address of the function.
- Cost: medium to large (the measure below says how much of upstream's code each part touches), but it is the same
  work on every target, and it is the only design that keeps the 3DS layout on the Mac.
- Run-time cost: one add (with a zero-extend) each time a guest address is turned into a host one, and a table load
  each time the game calls through a stored function address (a vtable call). Not measured; on arm64 the add is one
  instruction (`add x0, xBase, w1, uxtw`), on x86-64 it folds into the address (`[base + rax]`).

### D. A 32-bit build (what albw-native ships)

- Targets: Windows and Linux on x86 with 32-bit libraries, the Pi with a 32-bit userland. **Not macOS**: macOS has run
  no 32-bit programs since 10.15, and Apple Silicon has no 32-bit ARM mode.
- Rejected for the targets.

### E. A 32-bit data layout compiled to 64-bit code by a compiler pass (albw-native pull request 152)

The game's code is compiled as 32-bit ARM to LLVM's IR, then its pointers are remapped to a 4-byte address space and
the result emitted as 64-bit code (survey part 1).

- Targets: needs code, data, heaps and stacks below 2 GiB (its README), so **not macOS**.
- It also depends on a custom LLVM pass outside any shipping compiler. Rejected.

### The options side by side

| | A. Native structs | B. Low 4 GiB | C. Guest window | D. 32-bit build | E. IR pass |
|---|---|---|---|---|---|
| macOS (Apple Silicon) | yes | **no** (checked) | **yes** (checked) | **no** | **no** |
| Windows x86-64 | yes | yes (checked) | yes (checked) | 32-bit only | not checked |
| Linux x86-64 | yes | yes (checked) | yes (checked) | multilib only | not checked |
| Pi 5 (Linux arm64) | yes | not checked | not checked | 32-bit userland | not checked |
| Game memory layout | new | the 3DS's | the 3DS's | the 3DS's | the 3DS's |
| Byte-offset accesses in upstream's code | each traced to its struct and rewritten | unchanged | unchanged | unchanged | unchanged |
| Casts between pointers and integers | each integer that holds an address widened to 64 bits, with every memory word it is kept in | unchanged | a conversion each | unchanged | unchanged |
| Padding arrays placing members at 3DS offsets (7,084 sources) | each checked against the real object | unchanged | unchanged | unchanged | unchanged |
| Pointer members, vtables | native | 4-byte words | 4-byte guest words | native (4-byte) | by the pass |
| Read-only and data segments | rebuilt as native tables | linked low | copied from the player's `code.bin` | linked | linked |
| Heap sizes as the original | no | yes | yes | yes | yes |
| One code path on every target | yes | no | yes | no | no |

## The guest window, prototyped (scratch, not in the repository)

The window as part of the program image, with the game's globals as ordinary link-time symbols at their 3DS offsets
inside it (`data_00706E20` at window + 0x00706E20), a game word holding a guest address (0x14000010), and a write
through that word deep in the window:

- A **4 GiB** zero-fill section in the image does not work on macOS: dyld then cannot map the system's shared library
  cache and the program does not start (exit 134). The 3DS map needs only 512 MiB: everything the game uses is below
  0x20000000 (the shared pages end at 0x1FF82000).
- A **512 MiB** zero-fill section works on all three targets tried, with the platform's address randomization on: the
  window lands somewhere new each run (macOS 0x100DAC000, 0x102D84000, 0x1006B0000 in three runs; Windows 0x7FF770968000;
  Linux 0x58EE11443000 and 0x5AA3920F6000), the guest addresses stay the same, and the write through the guest word
  lands where it should (0xBEEF read back at window + 0x14000010).
  - macOS 26.3.1 arm64: an assembler file with `.section __DATA,__albw_window,zerofill`, labels at the 3DS offsets;
    the segment is 536,870,912 bytes and costs nothing until touched.
  - Windows 11 x86-64 (mingw-w64 14, cross-built on the Mac, run on a Windows 11 PC): the same in `.bss` (COFF takes at most 2^13
    alignment in an object file, so 2^12 was used).
  - Linux x86-64 (gcc in WSL 2): the same `.bss` file.
- Pi 5: not checked. Its kernel may use 16 KB pages, so the window should be aligned to 16 KB (the macOS file already is).

Since the game's globals are link-time symbols inside the window, upstream's sources reach them exactly as they do
now (`extern u32 data_00706E20;`); only the definition moves into the window. What fills the window at start: the
read-only data and data segments copied from the player's own `code.bin` (which every run already has, and which never
enters the repository), the BSS zeroed, the heaps handed to the game at their 3DS addresses.

## The measure: how much of upstream's code depends on the size of a pointer

`tools/pointer_layout.py` compiles every source of the native build to LLVM IR twice, for a 32-bit target (i386) and a
64-bit one (x86_64), and compares each function's memory accesses. A source gets the most demanding class of the
functions it defines, and each function that `functions.json` names in it gets that class:

- **free**: the same offsets, sizes and copies on both targets, no pointer-sized word read or written in memory, no
  cast between pointers and integers. It means the same under every option and links as it is.
- **casts**: like free, but it casts between pointers and integers. Unchanged under B and D; under C each cast needs the
  conversion; under A each integer that holds an address has to become 64 bits wide (a `u32` would cut the host
  address in half), and so does any memory word it is stored in.
- **layout**: reads or writes a pointer-sized word in memory (a pointer member, a vtable, a pointer table, a pointer
  local whose address is passed), uses a struct holding a pointer, or its offsets or copy sizes differ between the
  targets. Needs pointer members as 4-byte words under B and C, a new layout of every struct it touches under A.

Run on main 078997de's sources (configured build, all 15,849 sources of `albw_game`): 15,808 compiled on both targets;
41 did not (by text, 25 of them hold a `sizeof` or a size check; why each one failed was not sorted). The 15,808
hold 18,919 functions, 1,854.2 KB of the binary's 5,704.3 KB.

| Class | Functions | KB | Share of KB |
|---|---:|---:|---:|
| free | 7,860 | 307.8 | 16.6 % |
| casts | 932 | 113.9 | 6.1 % |
| layout | 10,127 | 1,432.4 | 77.3 % |

Why a function is in layout (one can have several reasons): it reads or writes a pointer word, 8,929; its offsets or
copy sizes differ between the targets, 8,373; it uses a struct holding a pointer, 1,892. By source rather than by
function: 6,233 free, 932 casts, 8,643 layout. By subsystem (the inventory's column), the share of KB in layout: player
92 %, game-ui 83 %, enemies 80 %, unknown 72 %, sdk/system 33 %.

What a layout source has to change is mostly a declaration, not code. Upstream declares each object's struct inside
each source, placed at the 3DS offsets with padding (`struct S0_3248F0 { char pad520[0x520]; S1_3248F0* m520; };` in
`func_003248F0.cpp`; `struct ODDB { u8 pad[0x48]; void* child; ... }` in `func_003BDDBC.cpp`), and pointer globals the
same way (`extern void* g_711F50;` in `f_00258E74.cpp`). Of the 8,643 layout sources, by text: 3,443 declare a
`virtual` function, 2,421 declare a pointer member on a line of its own, 730 cast to a pointer-to-pointer (`(T**)`), a
raw pointer word read. In a sample of 12 layout sources (seeded, `random.seed(22)`), most are one-line or few-line
functions whose only pointer-size dependence is such a declared member or global. Under C that declaration becomes a
guest pointer type that converts to a host pointer on use, and the function's code compiles unchanged; under A the
member keeps its native type but every padding array in front of it is a guess at an offset that has moved. 7,084 of
the 15,849 sources place members with padding arrays (`pad`, `gap`, `unk` byte arrays, by text).

What the classes cannot see: a source that reaches an object through raw constant offsets gives the same IR on both
targets whatever the object holds, so under option A such a function can be wrong even in the free or casts class (the
object grows); under B and C it is right, because the object keeps the 3DS layout. Which objects hold pointers
before the offsets used: not checked.

C++ `virtual`: 4,035 of the 15,849 sources declare a virtual function (by text). Compiled natively, such an object's
vtable pointer is 8 bytes and points at a vtable the compiler made, not at the game's own vtable in its read-only data;
the measure puts those sources in layout. Under C (and B) a class whose objects live in game memory keeps a 4-byte
vtable word holding the game's vtable address, and calls go through it; under A the compiler's vtables can stay, but
anything that reads a vtable word by offset or compares it to a game vtable address (the 219 stores of a global's
address into memory, `64bit-evidence.md` section 1, include vtable installs: `*(u32*)p = (u32)ro_006EFAFC`, whose first words in `code.bin` are the
function starts `003C90F8`, `003C91C0`) has to be rewritten.

## What `code.bin` holds that a plan has to cover

Counted in the player's `code.bin` (segments from the exheader, `docs/arm-arithmetic.md`): text 0x00100000, read-only
data 0x00693000 (439,800 bytes), data 0x006FF000 (166,384 bytes), BSS 555,588 bytes after it.

- **Code addresses in data**: 41,227 words of the read-only data and 419 of the data segment equal the start address of
  a function in the inventory. 32,604 of the 41,227 sit in runs of two or more consecutive ones (vtables and handler
  tables; the longest run is 61). Each word was not checked to be a real pointer. Another 1,195 and 458 words point
  inside the text but not at a function start (jump-table targets or chance values; not checked).
- **Data addresses in data**: 1,002 words of the read-only data and 1,322 of the data segment point into the read-only
  data, data or BSS (chance values not ruled out). Under C all of these stay as they are (guest addresses); under A each
  real one becomes a native pointer, which needs a list of which words are pointers.
- **Fixed 3DS addresses used as numbers.** In literal pools: 0x08040000 (`RootHeapMemory`, `003C9B68`), 0x1F180000,
  0x1F300000 and 0x1F380000 (VRAM banks: `00600660`, plus 0x1F300000 in `00103D30`, `0010A574`, `0010A644`, `001339A4`),
  0x1FF80000 (the configuration shared page, 4 functions: `00102290`, `001023F8`, `00102470`, `0010A98C`), 0x1FF81000
  (the system shared page, 8 functions: `003DB398`, `003DBB7C`, `003DE12C`, `003DFCC8`, `003E23F4`, `003E27CC`, `003E2B04`,
  `00564688`). As ARM immediates (the ones that are addresses rather than flag bits, by the instruction): `cmp #0x08000000`
  and `add #0x0C000000` in `001139FC` (the physical-address translation), `cmp #0x14000000` with `add #0x0C000000` in the
  sound code (`003DB6FC`, `003DBC50`, `003DF50C`, `003DFAC8`), `cmp`/`mov #0x1F000000` (VRAM: `0010A574`, `0010A644`,
  `001339A4`, `00103D30`, `00466004`, `00600660`), `mov #0x08000000` at start-up (`00100DA4`, `00100F68`). The same
  immediates also appear as `orr`, `bic` and `tst` in many more functions (bits 27 to 29 of flag words, by the
  instruction; not checked one by one), and `sub #0x14000000` in 12 functions (not checked whether these are addresses).
  Under C every one of these keeps its meaning, because the window holds each region at its 3DS address; the
  physical-address translations produce numbers only the GPU and sound code consume, and those are ours. Under A and B
  each is a case to find and replace (albw-native replaced four by hand: `00103D30`, `001339A4`, `002FF8A4`, `00504ED0`,
  survey part 1).
- **The file formats** (`64bit-evidence.md` section 4): SARC keeps offsets and computes pointers into its own loader
  object; BCH writes 32-bit addresses into the loaded file in place; FLIM and FFNT read by offset. BYAML, FLYT, MSBT and
  the audio containers: not checked. Under C a loaded file lives in the window, so in-place 32-bit addresses are guest
  addresses and need nothing. Under A each format that writes addresses in place needs a converting loader.
- **Locals whose address the game keeps.** The casts of a local's address are 155 errors in 91 files, almost all
  passed to a call (98) or held in a local (56); 1 is stored into memory (`004A693C`). Under C, a pointer passed in a
  register or kept in a local stays a host pointer (8 bytes, as albw-native keeps "function-local pointers"), so the
  game's thread stacks do not have to be in the window; only a local whose address is stored into game memory does, and
  such a local is placed in a per-thread guest stack area. How many unmatched functions do that: not checked.
- **String literals stored as addresses**: 37 casts, 18 stored into memory (sound effect names in a local table, then
  passed on). Under C each one is the address of the same string in the game's read-only data, or a copy put into the
  window once.

## Recommendation: C, the guest window, the same on every target

1. It is the only option that keeps the 3DS memory layout and runs on the Mac (checked), so it is the only one that
   keeps upstream's byte-offset code correct without tracing every offset to a struct on the main target.
2. It keeps the game's memory behavior play-identical without any extra effort: the original's heap sizes, the original's
   read-only tables byte for byte, file images with the original's in-place addresses, and every fixed 3DS address the
   code uses as a number.
3. One model on all four targets: a function tested on the Mac behaves the same on Windows, Linux and the Pi. Option B
   on Windows and Linux would give a second pointer model to test, for a saving that only exists off the Mac.
4. The struct size checks upstream wrote (30 files) become checks that our layouts are right, instead of being
   deleted.
5. The read-only data and data images come from the player's own `code.bin`, which every run already reads, so the
   game's tables (41,646 code-address words, the vtables among them) are never copied into the repository or typed in
   by hand.

Every function C has to touch, A has to touch too: a layout function needs its pointer members changed either way, and a
casts function's `u32` addresses are wrong under A as well. A adds the padding arrays of 7,084 sources, the 41,646
code-address words in the data, the file loaders and the heap sizes on top.

What it costs: the casts and layout classes above (83.4 % of the compiled KB, mostly through declarations) have to be converted as each function is linked (a guest pointer
type for 4-byte address words, a conversion at each cast between a pointer and an integer, explicit vtable calls for
classes in game memory, function addresses as 3DS addresses with a table to our functions), and a few rules every
port follows from then on. What it risks: a host pointer stored by mistake into a guest word would be cut to 32 bits.
The conversion from host to guest checks that the pointer is inside the window and stops with the address if not
(albw-native's `albw_check_low` does the same for its design), in every build.

## What needs the owner's decision

1. **The plan**: C, the guest window (recommended), or A, native structs. B, D and E do not run on the Mac.
2. **The game's read-only data and data at run time**: under C, the window is filled at start from the player's own
   `code.bin` (its read-only and data segments, copied at their 3DS addresses; the text is never run). It is data the
   player's copy supplies, as the RomFS is, but it is the code file. The alternative is to type the tables into our
   source as they are ported, which puts data from the game into the public repository (core memory 5).
3. **How upstream's matched sources get their conversions**: (a) by hand, function by function, as each is linked and
   tested (#837 and #841 as they stand; recommended); (b) a script that rewrites the casts across all sources at once,
   which is faster but is source drafted by a script, which #837 rules out; (c) a compiler pass that turns the casts
   into conversions without touching the sources (albw-native issue 64's proposal), which needs a custom LLVM build on
   every target and the platform's own compilers given up (Apple's clang, MSVC).

## How #834 would change under C

#834 holds porting to code whose layout no plan can change until this is decided. Under C, porting opens to any
function whose pointer words are declared as guest pointers, with these rules (they would go in a porting guide):

- A pointer word in game memory (a member, a table entry, a global) is a guest pointer: 4 bytes, holding the 3DS
  address, converted on use.
- A pointer in a register, a parameter or a local is a host pointer.
- A function address stored in game memory is the function's 3DS address; a call through it goes through the
  function table, and a call to a function not yet ported stops with its address.
- A class whose objects live in game memory keeps the game's vtable word; no C++ `virtual` in it.
- A literal 3DS address stays as it is, a guest address.

## The first stories it implies (under C)

1. **The guest window**: the 512 MiB region in the program image on macOS, Windows, Linux and the Pi 5; the game's
   global symbols at their 3DS offsets in it; the read-only data and data copied from the player's `code.bin` at start,
   the BSS zeroed; host-to-guest and guest-to-host conversions with null kept as 0 and the range check; tests on a
   made-up image with a break. This is where the Pi gets checked.
2. **Guest pointers and the function table**: the 4-byte guest pointer type for members and globals, the table from
   3DS address to our function (an unported address stops the program with its address), explicit calls through a
   game vtable; tests with a break.
3. **The game's memory regions**: the application heap at 0x08000000 handed to the game's heap manager, the linear
   heap at 0x14000000, VRAM at 0x1F000000, the shared pages at 0x1FF80000 and 0x1FF81000 filled by the platform
   layer, the per-thread block (`albw_tls()`) and a guest stack area per game thread for locals whose address goes
   into game memory.
4. **#834 replaced**: the porting rules above in a porting guide, `tools/leaf_candidates.py` widened to the new rule,
   and the pointer measure kept in the inventory (a column with each function's class) so the lead can pick
   functions that link without edits first.
5. **The first upstream functions linked**: the free class (7,860 functions, 307.8 KB) needs no edits under any plan;
   linking and testing a first batch of them, starting with those whose callees are free too (#841), is the first
   progress the plan makes countable.

## Not checked

- The Pi 5: memory below 4 GiB, the window in its image, its page size (the Pi could not be reached).
- Run-time cost of the conversions and the function table (not measured).
- Whether each code-address and data-address word counted in `code.bin` is a real pointer.
- The `orr`, `bic`, `tst` and `sub` uses of the region immediates, one by one.
- BYAML, FLYT, MSBT and the audio containers' loaders: whether they write addresses into loaded files.
- How many unmatched functions store a local's address into game memory.
- Which objects reached by raw offsets hold pointers before those offsets (the risk under A).
- Whether a save file holds anything laid out from memory with addresses in it (equal under B and C; matters for A).
- Windows on ARM.
- Whether upstream's declared layouts (the padding and member offsets in each source) are the 3DS's: the measure says
  only whether a source's meaning depends on the pointer size, not whether its declarations are right. Their match
  against the original's machine code is the evidence for that, and the size checks under C would add to it.
- The 41 sources that did not compile on both targets for the measure are in no class, and why each failed was not sorted.
