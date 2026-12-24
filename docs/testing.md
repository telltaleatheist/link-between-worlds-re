# Tests

## What runs

The differential tests run a function from the original code (`code.bin`, the player's own) in Unicorn's ARM emulator
and the same function from our sources built for the host, on the same inputs, and compare the results. Nothing in the
game runs under the emulator.

- `tests/differential/arm_original.py`: loads `code.bin` as the 3DS maps it, calls one function, reads `r0` and `s0` and
  any memory. Floating point starts as the game's threads run it (`docs/arm-arithmetic.md`).
- `tests/differential/native.py` and `tests/native/`: builds the sources under test (clang, `-O2 -fwrapv
  -ffp-contract=off`) into a shared library and loads it with ctypes. The harness there turns on the host's
  flush-to-zero and default-NaN modes around each call.
- **A helper for one test goes in that test's `sources`, never in a harness folder.** The ledger's harness hash covers every file in `tests/differential/` and `tests/native/` except the `test_*.py` modules, so a helper file put there marks every test in the project "not run". Put it elsewhere (the leaf tests' is `tests/leaf/leaf_run.py`), load it by path from the test module, and list it in that test's sources.
- `tests/differential/test_*.py`: the tests. Each registers with `@test(name, sources=[...])`, naming the repo sources it
  reaches. The examples: `cross_003E2298` (a vector operation), `round60_00429F94` (a float-to-int conversion),
  `strlen_00103CBC` (a string helper), and `arm_fpscr_mode` (the harness's own mode). The helpers in `src/crt/arm_float.h`
  have their own: `conv_float_to_int`, `conv_int_to_float`, `conv_float_widths` and `nan_default`, each against the VFP
  conversion instruction itself, written into scratch code space as the instruction words the game uses.
- `tests/differential/test_flush_edge.py`: the products just under the smallest normal number, where x86-64 and the 3DS flush differently. `tests/arith/flush_edge_cli.cpp` needs
  no code.bin, so it also runs alone on an x86-64 machine: `products`, `quotients`, `squares` (docs/arm-arithmetic.md, "Flush to zero after rounding").
- `tests/differential/test_upstream_linked.py`: upstream's linked functions (`upstream_<subsystem>_<n>`, up to 60 functions each),
  upstream's own sources built natively and compared with the original on drawn inputs that reach every instruction and both
  ways of every condition; the helper is `tests/upstream/upstream_run.py`. See `docs/upstream-linked.md`. They need
  `llvm-objcopy` (Homebrew's `llvm`, or `LLVM_OBJCOPY`) and `capstone` as well as `unicorn`.
- Tests that run nothing from the original register the same way (`test_menus.py`, `test_messages.py`, `test_regions.py`...). The
  dump checker's are `dumpcheck_*` in `tests/differential/test_dumpcheck.py`: one ledger test for each check in
  `tools/test_dump_check.py` (made-up NCCH images and product codes), with `tools/dump_check.py` and that file as sources. Run
  them through the ledger like the rest; `tools/test_dump_check.py` still runs alone with python3, but a pass there is not recorded.
- `szsreader_*` in `tests/differential/test_szsreader.py`: `tools/szs_reader.py` opens a file inside the player's dump in memory (RomFS path, Yaz0, SARC, inner
  file; `--check` and `--find HEXBYTES` on the command line), for tests that need real data. Its own tests build Yaz0 and SARC data themselves; the check
  of the whole dump reads the file named by `ALBW_DUMP` and is skipped without it. The archives mostly keep no file names, only hashes: an inner file is
  named by its index and hash.
- `actormap_*` in `tests/differential/test_actormap.py`: how `tools/actor_map.py` reads calls, gives a function to a kind and fills
  docs/enemies.md's tables (`tools/test_actor_map.py`), on made-up words.
- `emuprobe_*` in `tests/differential/test_emuprobe.py`: how `tools/emu_probe.py` ends an emulator (`tools/test_emu_probe.py`): which
  process a PID file means, and the idle clock; and that it sends nothing to a scripting port another process holds. No
  emulator runs.
- Python with `unicorn` (`pip install unicorn`), a C++ compiler on the path (`CXX`, default `clang++`). The same shape as the
  other rebuilds' differential tests: Python for drawing inputs and comparing, ctypes for the native side.

They run on ARM64 (a Mac, the Raspberry Pi) and x86-64 (the PC, under WSL: `CXX=g++`, a Python with `unicorn`). Hosts
differ in what a plain cast or an unprepared NaN gives, so a helper's tests pass on both or the helper is wrong:
`tests/differential/plain_casts.py` prints how many inputs a plain cast gets wrong on the host it runs on.

`code.bin` comes from `ALBW_CODE_BIN`, else `code.bin` in the repo root (git-ignored; `tools/dump_check.py
--extract-code` makes it from your own dump). Its SHA-1 is checked. No game bytes are in the repo.

Inputs are drawn on purpose: zeros of both signs, denormals, the smallest and largest normals, the int limits as floats,
infinities, quiet and signaling NaNs with payloads, then more from a fixed seed. Floats compare as bit patterns, with all
NaNs counted alike (the host may give a different NaN pattern); integers and memory compare exactly.

### The start-up tests' program, built once per change

Every start-up test runs our side through one program, tests/objects/startup_cli.cpp with the game code, which takes
about 47 s to compile from nothing (13 s with its units compiled side by side). `build_cli` (tests/objects/startup_run.py)
builds it through tests/objects/build_cache.py: beside the program in the build folder, a manifest records the key it
was built under and every file it was built from, sources and every header the compiler listed (-MD). The key covers
the compiler and its version line, each unit's flags and the link's, and each file's contents. A test that finds the
key unchanged reuses the program in well under a second; any change to a file, a flag or the compiler builds it again.
Builds go to a private folder and are renamed into place, under a lock, so tests that start together build once. The key
is hashed after the build (only then are the headers known): when any input was modified after the build started, or
in the two seconds before it, the program is put in place with no manifest, so the next test builds again. The
ledger's fingerprints are not involved: a test whose sources change still reruns. Deleting the build folder only costs
one build. The run's guard (tests/differential/run_tests.py) checks a build's files against its test's fingerprint
when it compiles; a test that reuses the program reads the same files byte for byte, and every test that runs this
program lists startup_run.SOURCES. The cache's own test is `build_cache` (tests/differential/test_build_cache.py).

#### Objects are kept between builds

A build compiles only what changed. Each object is kept in a store that all checkouts share (`_Store` in `tests/objects/build_cache.py`), so one edited
file costs one compile and a link, and a new checkout of code that was built before costs a link and the few objects that hold their own path.

**What names an object** is worked out without running the compiler, from the files the last compile listed:

- the compiler (all of `--version`, and its file's size and time), the variables it reads (`_Store.ENV`), the unit's flags, its path and contents;
- the path and contents of every file the compiler listed (`-MD`), the system's headers too;
- **for every name those files include or ask for** (`#include`, `__has_include`), in which of the folders it is looked for there is such a file. The list alone
  can't show this: a header that newly comes before another on the `-I` path, or appears where one was missing, changes no listed file.

The other way, a hash of the preprocessed text, needs no such care, but it runs the compiler's first half for every unit of every build. Reading the
listed files once for all units takes well under a second.

The checkout's folder is written `<root>` in a name, so the same code has the same name in every checkout. An object that holds that folder's path, or whose
own files say `__FILE__` or the like, is named by the checkout too. The list a build gives back names this checkout's files, as the manifest needs them, and
`run_tests.py`'s guard is told of the files of an object that was taken, as it sees those of a compile.

**What isn't kept:** a unit where the listed files can't show everything (an include whose name a macro makes, `__DATE__` or `__TIME__`, `.incbin`), one with
a flag the store doesn't know, and one for which a file it read changed, or a folder it looked in got or lost an entry, since the build began.

Every file is written beside its place and renamed, and begins with a checksum of its name and contents that is checked as it is read. What goes wrong
in the store costs a compile.

- `ALBW_TEST_OBJECTS`: where the store is. Without it: beside the ledger (`<ledger>.objects`), or in the build folder when `ALBW_TEST_LEDGER` isn't set.
  `off` keeps nothing. Deleting the folder costs only compiling.
- `ALBW_TEST_OBJECTS_GB`: its limit, 10 without it. Over it, what was used longest ago goes first.
- `ALBW_COMPILERS`: how many compilers these builds run at once over the whole machine, 12 without it. A place is a locked file in `/tmp/albw-compilers-<user id>`
  (`ALBW_COMPILER_SLOTS`), and is free when its compiler ends, also when the build was killed. Windows has no limit. A program that a test compiles with a
  command of its own, without `cached_build`, and CMake's builds use neither the store nor the places.

**A change to the builder makes no test due when it makes the same programs.** `SAME_WORK` in `tools/test_answers.py` says of a file which contents (a git blob) count
as which others, that were there before; the ledger then reads the earlier ones, and all passes stand. That is a claim to be shown, not a setting:
`build_cache_objects` compares the program built with the store and without it, byte for byte. After another change to `build_cache.py`, its tests are run, and its new
blob (`git hash-object`) goes in; until then every test that uses it is due. The builder's own tests always count it as it is. **So whoever joins a pile that
touches `build_cache.py` looks at that line**: two branches' changes joined are a third blob.

### Heap memory in the start-up tests

The start-up tests compare the bytes a call writes into the blocks it allocates. On our side a block's memory comes from
the host, which often hands back zeros, so a member our code forgets to set to 0 would read 0 and match the original's
write by luck. While `bsave` makes the save data (tests/objects/boot_ops.cpp), the test program's own nothrow `operator
new` (the allocation sead::Heap uses for its blocks) fills new memory with 0xA5, so such a member shows as a difference.
It is the test program's replacement only, on only while that operation runs; the game's code is unchanged.

### New memory filled with a pattern

On the Mac, `MallocScribble=1` in a program's environment fills new memory with 0xAA (and freed memory with 0x55, as
`man malloc` says). A member nobody has set then reads as that pattern instead of the zeros a host often hands back, so
a read of it shows: a crash at an address made of the pattern, or an answer that differs from the same input run without
the setting. `MallocPreScribble=1` alone filled nothing in a small program's blocks on macOS with Darwin 25.3: set
`MallocScribble=1`, with or without it. On Linux, glibc's `MALLOC_PERTURB_` does the same, filling new memory with the
complement of its value: 85 gives the Mac's 0xAA and 0x55.

Every start-up run of our program is filled this way, both the test runner's (`startup_run.ours`) and the ledger's when
it asks for answers (`tools/filled_memory.py` holds the environment), so a read of memory nobody set fails as an ordinary
difference. To see whether a failure comes from it, give startup_cli the test's input (the header and ops
`startup_run.run` sends) with and without the setting and compare what it prints and its exit code.

An answer that differs has one of three causes, and the original's code for the place says which:

- **The original sets it and ours does not:** a fault of ours. It is set where the original sets it.
- **The original leaves it too, and reads it:** the read stays, and the test gives both sides the same bytes.
- **Only the test reads it:** the test sets it on both sides, or leaves it out.

What the start-up tests' own side must look out for, each one a case that once gave another answer with filled memory:

- **A word the original writes back with bits it never set.** The maker of a layout material's texture map
  (`0x00404FBC`) reads the word at +8 as the heap left it, changes its low 18 bits and stores it whole. The watch marks
  all four bytes written, so our image writes 0 for the bits above 17 (tests/objects/layout_build_image.h), and
  `materialState` (layout_anim_ops.h) leaves them out. `ranim room` clears them before it makes the word count as another
  part of the material.
- **What the game does read unset:** a texture map with no texture sends the GPU a format nobody wrote (docs/fixes.md,
  `FontDrawer::textures`). `clearKinds` (render_ops.cpp) and `_clear_kinds` (startup_render.py) set it before a draw.
- **A table or a buffer an op makes and does not fill:** the uniform table of `rtab`, the block of `lbuf`. The op fills it
  with zeros on both sides.
- **Members the game's maker leaves, printed before the game sets them:** a ring slot's first word (`0x004C86E8`, `rkl`), a
  joint's scale so far (`0x00566350`; `jall` sets it).
- **A block already given back:** a text box keeps its command list's address after the list is freed. The image asked the
  freed block for its 3DS address; it now has it from the test's allocator, noted as the block goes back.
- **A file's end that was never read:** when a packed archive is cut short the original keeps what it unpacked and the
  header's size (`0x004931B0`), so the rest is what the heap held. `arinfo i n` takes the CRC of the first n bytes.
- **A made-up BYAML file with a hash and no key.** It has no key table, and the game's reader then searches the header as
  one (docs/assets.md, "The game's own reader"), past the end of a small file. `byaml_file.build` gives such a file a key
  nothing uses.

### A start-up case that hangs

Our program has 600 s for a case (`startup_run.OURS_SECS`). One that takes longer is stopped and its test ends there,
failed, naming the case and the operation it was in; the ledger records the failure and goes on to the next test. The
test's later cases don't run: a port that loops in one would most likely cost 600 s in each. `startup_hang` checks it
with programs that loop.

### What the save tests compare of a write

The tests' save archive (`tests/objects/save_fs_script.py` and `.h`) logs every write with a sum of its bytes, and `bfsum` logs
the sum of a part of a file as it is then. The sum is a 32-bit FNV-1a (`byte_sum`, `ScriptFs::byteSum`), not a CRC-32: every
part of a save ends in its own CRC-32, and the CRC-32 of bytes followed by their own CRC-32 is the same whatever the bytes are.
A CRC-32 over a sealed part, in a file or in memory, therefore says nothing about what it holds.

### Each case's boot in the start-up tests

Every start-up case begins from the state of a boot in a brand-new Unicorn instance. `startup_run.run` takes a Uc of its
own and a snapshot before anything runs; main boots once per set of answers from that state, and each later case with
the same answers restores the booted snapshot: memory, mappings, registers, the live hooks (a table on the Uc keeps
them), every test-side object and the tests/objects modules' globals. Read-only inputs (the dump's RomFS reader) are
kept as they are (`_INPUTS`). Two guards: each restore is checked against what its snapshot recorded, and one case per
test, the one run from a snapshot with the fewest ops (the latest of those, after the most restores), also runs as a
boot in a separate brand-new Uc, which must leave the same lines, stop, memory, registers and state. One case, not
more, so that no test is slower than when every case booted: a long test's cases can each take minutes.

The objects are found through the module their class names (`sys.modules`): a copy of startup_run loaded outside it
would leave the snapshot nothing to restore, so a snapshot that finds none is refused, and test_startup.py loads its
helpers once, into sys.modules, as the other tests import them. Modules are matched to tests/objects by their resolved
folder: the test modules put tests/differential/../objects on the path.

Before this (ALBW-250), each case booted after `fresh()` in the Uc the whole process shares, and `fresh()` leaves the
stack's top page, scratch-heap pages and the file caches; so a case's boot followed what the cases and tests before it
did. Checked against a brand-new boot per case (all 30 start-up tests, the dump set), the original's side differed in
these 15: startup_bch_file, bch_models, boot, effect_holder, effect_setup, file_devices, main_loop, make,
prepare_thread, primitive_renderer, render_setup, render_singleton, resource_load, root_prepare and tasks (how many
cases depends on what ran first in the process; render_setup 206 of 227, effect_setup 165 of 208, boot 1 of 133).
Every differing byte was in a block line, and every one was a byte the original did not write in that case (mark 0):
`blocks_line` prints the original's memory as it is, and `block_compare.compare` compares a value only where the
original's mark is 1 (`if wm[i] == '1' and wd[i] != gd[i]`). No marks, no written byte and nothing outside the blocks
differed, so no recorded pass depended on case order. A break shows it: a stray byte planted on the original's side in
every piece's first unwritten byte leaves startup_file_devices passing; the same in its first written byte fails it.

### Hooks and limits

Everything that runs the original does so in `arm_original.Emulator`, a class of its own on top of Unicorn's. The
runner fails a test when one of the Python files its fingerprint covers makes Unicorn's own `Uc`, and `emulator_only`
looks at every test and tool, so the rules here hold everywhere.

**A hook sees all the code it is put on.** Unicorn builds the calls of hooks into the code it translates, and it keeps
translated code. So a code, block or memory-read hook added after that code has run would see nothing, on every later
run too. `Emulator.hook_add` takes care of it:

- Between runs it drops all translated code. That costs about 9 microseconds.
- In the middle of a run (a hook added from another hook) it drops the code at the hook's address, and the next pass
  there is seen. This is how a hook at a return address works.
- What dropping code can't help is refused with an error: a hook in the block that is running, a hook on a range, a
  block hook, and a memory-read hook, all in the middle of a run. Add those before the run, and have the hook look at a
  flag if it must start later.
- A memory-write hook can be added at any time: translated code looks for those itself. `emulator_hooks` checks it on
  the machine it runs on.

A new test needs no `ctl_flush_tb()` after adding a hook. It still needs one after writing code over code that has run.

**Every run has a limit in instructions** (`count=`), and none has a time limit: a clock would fail right code on a busy
machine. The limit is not Unicorn's own count, which calls a helper on every instruction the original runs. A small
block hook in C (`tests/native/block_count.c`) adds up the length of each block as it starts, and stops the run at the
start of the block that would pass the limit. Two things follow:

- An endless loop stops at the same place every time (`emulator_limit`). The place is the start of a block.
- An instruction skipped because a hook moved the pc counts all the same, so a run can end a little sooner than by
  Unicorn's count.

The only clock is the one on the whole job (`run_capped.py --secs`). It reports a job that was killed, never a test's
result.

Measured on a loop of 6 instructions, on a busy Mac: 66 million instructions a second with Unicorn's count, 2,134 with
the C hook, 1,743 with no hook. A Python hook on every block gave 17.5.

**A run that ends inside a block leaves the state of the instruction that ended it**, and a memory hook reads the state
of the instruction it is called for: Unicorn works the pc out when it needs it (`emulator_faults` compares each kind of
end with a run that has a code hook on every instruction). Its `reg_write` of the pc turns that off up to the next
stop, which suits a hook inside a block and not an svc's, called between two blocks: after a thread switch, a write to
nothing would be reported at the start of its block. `Emulator.hook_add` has an svc's hook set the pc another way.

**Translated code also keeps where a run ends.** A run to an address in the middle of a block that ran whole before
would go past it, so the emulator drops translated code when a run ends somewhere else than the last one.

### What the watch marks

On the original's side a start-up op's blocks are compared through a watch (tests/objects/block_compare.py,
BlockWatch): every byte the original writes in the watched memory while the op runs is marked, and a marked byte is
compared, whatever block holds it when the op ends. So a byte the game wrote in a block it gave back, and that a block
made later holds, is still marked, and our image writes it too where it can know it (the game's text box writes its
commands into a list it gives back and takes a smaller one in its place: tests/objects/layout_build_image.h,
leftInGivenBack).

A heap's own bookkeeping is not compared there: while one of the heap entry points in `HEAP_ENTRIES` runs, a write
outside the heap object itself clears the byte's mark (an ExpHeap's block headers and free list; our ExpHeap keeps its
headers as host records, so our image cannot have them). A byte the game wrote and the heap then wrote over is no longer
the game's; the game's next write marks it again. Heap state is compared by the heap tests (heap_run.py).

- `HEAP_ENTRIES` is ExpHeap's vtable slots +0x14 to +0x28 (adjust, alloc, free, the two resizes, free all) and
  FrameHeap's (vtable 0x006F7D40; it keeps no records in its memory, so its entries write only its object). Not
  covered: making and destroying a heap (ExpHeap 0x0010CC7C and the like), which no op runs inside a watch over memory
  it reuses.
- A heap call ends at its return address (a code hook there), or when the emulation stops: a call the harness makes
  returns to 0x08000000, where nothing runs, and so does a heap call a harness-called function ends in by a tail call
  (0x0040411C ends in the heap's free with the harness's return address). For that, the emulator's own `emu_start`
  (the instance's, not the class's) is wrapped while a watch runs and given back when the last one stops.
- The breaks: with the skip off, Gm_KMapLight's materials differ at +0x98 (test_text_box.py); with the clearing off,
  the made-up op `rreuse` differs at +0x10.

## Cases with a common start

Most of a start-up test's time goes into the ops its cases begin with (the archives loaded, a layout built). Give
`startup_run.run` those ops as `start=`, or a list of them, the longer before the shorter one it begins with: the state after
them is kept and each case goes on from it. Only two such states are kept at once, so put the cases of each start one
after another (`by_start`, tests/differential/test_layout_build.py). With one start, or two that every case begins with,
there are never more than two states, and the order does not matter.

Each kept state but the first is one "restored state" check fewer (its first case has none). Times in seconds through
the ledger on a busy Mac (M1 Ultra), before and after these tests were given a start. "Counted" times are from before
the harness stopped counting every instruction ("Hooks and limits"), so those rows gain from both changes.

| Test | Before | After |
|---|---|---|
| startup_e_singletons | 1810 (counted) | 92 |
| startup_game_ui_setup | 1388 (counted) | 116 |
| startup_layout_archive | 1287 (counted) | 58 |
| startup_asset_singleton | 1180 (counted) | 34 |
| startup_h_enter | 962 (counted) | 59 |
| startup_model_instance | 928 | 142 |
| startup_instance_down | 923 (counted) | 63 |
| stage_entries (3 of its 72 cases share a costly start) | 722 (counted) | 291 |
| startup_bch_models | 691 (counted) | 123 |
| startup_layout | 663 (counted) | 46 |
| startup_layout_windows | 655 | 123 |
| startup_layout_capture | 636 (counted) | 42 |
| startup_messages | 601 | 58 |

## The test ledger

`tools/test_ledger.py` runs them and remembers what passed.

    python3 tools/test_ledger.py run --tests cross_003E2298,strlen_00103CBC
    python3 tools/test_ledger.py status
    python3 tools/test_ledger.py selftest

- A test's fingerprint is the content of the harness (`tests/differential/` except the tests' own modules, and
  `tests/native/`), the test's module, the repo sources it lists, the versions of Python, Unicorn and the compiler, and
  the SHA-1 of the `code.bin` it runs against, with what those sources reach and the C++ standard (below, "What a
  fingerprint covers"). A test that passed on its fingerprint is skipped. Change one test's sources and only it reruns;
  change the harness and all do. The tests on our two shared programs count in another way (below, "Tests that count by
  our program's answers").
- **A test module never reads the player's dump while it is imported.** The ledger lists the tests (`run_tests.py
  --list`) with `ALBW_DUMP` taken out of the runner's environment, so a module that reads the dump at import fails
  every listing, with the dump or without it, and the listing and fingerprints are the same on every machine. A test
  whose cases come from the dump makes them when it runs (test_layout_build.py's `cases()`).
- A run without `--tests` (everything), `--force`, and a run the ledger estimates at 30 minutes or more each need a
  `--reason`, written on the ledger's lines.
- **A stopped run keeps what it finished.** Each test's line goes into the ledger the moment the test ends, with the
  run's id, and counts by itself: after a kill, a crash or a restart, `run` with the same list runs only the rest. A run
  that ends adds an end marker, a line with no test; `status` names each run behind the results it shows that has none
  (stopped, or still going) and how many of its tests it recorded.
- Start a long run detached, in a session of its own (`setsid`; on macOS, Python's `subprocess.Popen(...,
  start_new_session=True)`), so it outlives the terminal or program that started it.
- **Side by side.** `run` splits its tests into jobs (`tools/test_jobs.py`) and runs `--jobs` of them at once (default 6),
  the longest first by each test's last recorded time. A job is one runner process with a memory cap, a time limit and
  a build folder of its own, so no two jobs write the same program.
  - Tests that declare the same file holding a compile command share a build and stay in one job, one after another. A
    test that declares a cached build (`tests/objects/build_cache.py`) is a job by itself: the built program is copied
    from job to job. A test that declares neither stays with its module's.
  - The programs jobs built are kept in `shared/` in the build folder. They are never copied into the build folder
    itself: a run by hand builds its program there and starts it by path, so it always runs the one it built.
  - Every requested test is in exactly one job, checked before the run. A job that ends without a result for one of its
    tests fails the run, whatever its exit code, and is named.
  - Over the whole machine at most 12 jobs run at once (`ALBW_TEST_MACHINE_JOBS`), for every run that shares a ledger:
    each holds a lock on a file in `<ledger>.slots/`, which the system releases when the job's processes are gone,
    however they ended. Windows has no such limit.
  - Stopping a run stops its jobs' processes, a `kill -9` of the ledger included (`run_capped.py --parent`; not on
    Windows).
  - A test must not fail because other tests run beside it: that is a bug in the test, not a reason to run it again.
  - Measured (555 tests in 70 jobs, 6 at once, on a 20-core Mac with 2 to 6 other test processes running): 506 s for 1,025 s of
    job time, about 2 times faster than one after another. One job sets the limit: the 20 upstream tests that share a build
    took 431 s by themselves.
- Each job of a run is capped (`--mem-gb`, default 4, and `--secs`, default 1800) by `tests/differential/run_capped.py`. The cap
  counts the run's whole family: its process group, every descendant (a process that starts a session of its own, as
  REA does with Ghidra's JVM, included) and anything it left behind that is still the same process, and kills all of it
  past a limit or when the run ends. It only watches and kills, so the ledger leaves it out of the fingerprints
  (`NOT_FINGERPRINTED` in `tools/test_ledger.py` says why): a change to it reruns its own test, not every test.
- **Carrying passes across a harness change.** A change to another harness file (`run_tests.py`, `check.py`, a native
  harness) marks every test "not run". When the change cannot alter what a test computes (argument parsing, say),
  `test_ledger.py carry --from <base> --allow <harness file> --reason "..."` moves each test's pass at the base to this
  commit. It refuses unless the harness differs from the base only in the allowed files, and per test unless its module
  and sources read the same; each carried row names the allowed files and the reason. Carry is a judgment on the diff:
  only the lead runs it, after reading the change. `run_tests.py` itself refuses to run with no `ALBW_TEST` unless
  `--all` is given (the ledger always names its tests), so a mistyped flag never starts every test.
- The ledger is `$ALBW_TEST_LEDGER` (one file shared by all checkouts on a machine), else `build/test-ledger.jsonl`. Every
  `run` and `status` prints `ledger: <path>` on its first line. `run` is refused without `ALBW_TEST_LEDGER` unless
  `--local-ledger` is given (for a throwaway checkout), because a private ledger makes tests that already passed look unrun;
  `status` still works and warns.
  `ALBW_TEST_PYTHON` names the Python that has `unicorn`.
- **Before a story is reported ready, `status` runs over the whole ledger, without `--tests`, on the commit to merge.**
  A file several tests list (`shared/strings.csv`, a renderer source) can mark other stories' tests "not run", and
  `status --tests` with the story's own tests does not show them; the tests it lists as not run are run then, and the
  report says "0 not run" over all of them. Rerunning only your own tests after the last edit misses them the same way.
- **`python3 tools/merge_check.py <sha>` runs the lead's whole review checklist on the commit to send**, that status
  included: one commit on a fetched `origin/main`, the noreply author and no AI trailer, the privacy grep of the added
  lines, `docs/ported.tsv` without an address twice and with the next function named in every row whose function runs on
  into it (docs/function-starts.md), no `notPorted()` in `src/` at an address it counts as fully
  ported (a full row means the game runs our port; ALBW-290), REA's `audit-function-list` on `docs/port-inventory.tsv` with no error (a
  hidden function, false start or short end fails, naming the fix; REA gets each row's kind, so it reads the Thumb ones as
  Thumb; on a machine without REA or code.bin it is a look line
  saying so, and `--no-audit` skips it), 3DS addresses and integer pointer casts in `src/` to read, every ported `.cpp` in
  `CMakeLists.txt`, no file of `tests/` in a program, the programs and the test programs the change touches built (below), and the
  ledger's status in a throwaway worktree (submodules taken from this checkout, removed afterwards). A dev runs it before
  sending and puts its last line in the report; the lead runs it before merging. `fail` stops the merge, `look` lines
  are read. It needs the same environment as `status`, plus `MERGE_CHECK_PRIVATE_WORDS`: a file outside the repository
  with the machine and volume names to refuse, one a line. Its per-game settings are flags, for another game's repository.
  The ledger check copies the submodules from the checkout it runs in, so run it where `git submodule status` shows them
  initialized (the main checkout, or a worktree set up as note #895 says); elsewhere it fails with "not initialized".
- **Its `sources` and `programs` checks look at the programs themselves** (ALBW-316): most tests compile their own
  lists of files, so with a new file missing from `CMakeLists.txt` they pass while `albw_viewer` and `albw_native` no
  longer link. `sources` fails a `.cpp` a row of `docs/ported.tsv` names that `CMakeLists.txt` lacks; a file no program
  calls can go on the tool's `OUTSIDE_PROGRAMS` list instead, with the reason. `programs` exports the commit and its
  submodules' pinned commits into a temporary folder, configures and builds `albw_startup`, `albw_viewer` and
  `albw_native` there from nothing with 4 jobs, and shows the first compile or link errors. The build adds about 40
  seconds (measured on an M1 Ultra busy with other runs, export and configuring included). `--no-build` leaves it and the
  next check out and says so with look lines.
- **Its `test-programs` check builds the test programs the change touches** (ALBW-326), so a commit whose test source does
  not compile fails before any test is run. `tools/test_programs.py` asks each function that builds a test program for its
  compiler command, without running it, and builds those that read a changed file (a source, a header it includes, or the
  Python file that builds it) through `tests/objects/build_cache.py`, in an export of the commit; nothing it builds is run.
  A new test needs nothing for this when its program is built by a function of its own that gives `native.compiler()` or
  `build_cache.cached_build` its command; one whose arguments must be real ones goes in the tool's `CALLS`.
  A change to one test's own source takes seconds; one to a source the big test programs compile builds eleven of them in about
  5 minutes (4 jobs, on an M1 Ultra busy with other runs), with the tests' own flags, so what links here links there.

Every new test is shown to fail: break the source it compares, see the failing checks, restore from a saved copy, touch
it, and see the ledger find the restored code's earlier pass.

### What a fingerprint covers

Until ALBW-231 a fingerprint covered only the files a test listed by hand, and three builds (leaf_cli,
effect_frame_cli, sound_ranges_cli) compile every `.cpp` under `src/game`. When `src/game/player/state_machine.h`
started needing C++17 (ALBW-224), those builds stopped compiling at C++14, and the ledger went on reporting their tests
as passed: nothing they listed had changed. A fingerprint now covers:

- **What the sources include.** The ledger follows every quoted `#include` from the test's module and sources to the
  end (`tools/source_closure.py`): beside the including file first, then the include folders the builds use (`SEARCH`).
- **What the Python imports.** The same closure follows every Python import (`import a`, `from a import b`, relative
  imports, at any depth in the file, read with `ast`): beside the importing file first, then the folders the tests and
  their helpers put on `sys.path` (`PY_SEARCH`: `tools/` and the `tests/` folders). Until ALBW-211 the leaf, objects
  and upstream helpers imported `tools/leaf_candidates.py`, and others `tools/port_progress.py`,
  `tools/pointer_layout.py`, `tools/game_globals.py` and the `tests/objects/` helpers, without listing them, so a
  change to `literal_words` reran none of their 233 tests. The harness's own imports (`tools/upstream_root.py` and
  `tools/cxx_standard.py` through `native.py`, `tools/source_closure.py` through `run_tests.py`) count for every test,
  like the harness. A module loaded by path (`importlib.util.spec_from_file_location`) is not seen: list that file.
  Names found in no repo folder (the standard library, `unicorn`) are not repo files.
- **A build's whole list.** A build that compiles more than its tests can list registers its list where its command
  is, with `check.build(<the file holding the command>, <files>)`, and builds from that same list. Every test that lists
  that file is fingerprinted over all of it (`check.sources_of`). The three `src/game` builds take their list from
  `native.game_sources()`, so a new file there reaches their tests.
- **The C++ standard.** Every build uses the standard `CMakeLists.txt` sets (`set(CMAKE_CXX_STANDARD 17)`): CMake's
  targets directly, the test builds through `native.std_flag()` (`tools/cxx_standard.py`). The ledger puts it in every
  fingerprint, so changing it sends every test back to "not run". Upstream's own sources (`tests/upstream/upstream_run.py`,
  `tools/native_headers.py`) are the exception: they are written for armcc's dialect and build as GNU C++14, since
  C++17 removed `register`, which some of them use.
- **The guard.** While a test runs, `run_tests.py` asks the compiler (`-MM`) what each build the test starts reads.
  The test fails if any repo file in that list is outside its fingerprint: a header in a folder `SEARCH` does not
  name, or a source the build compiles that nobody listed. Add the file to the test's sources (or the build's
  `check.build` list), or add the folder to `SEARCH`. A build reused from an earlier test in the same run is not asked
  again. Harness files are never stray: the harness hash covers them for every test (`tests/native/`, and
  `tests/differential/` but for the test modules and `run_capped.py`), and so does the harness's own library
  (`native.SOURCES`), which whichever test first needs it builds.
  **A known limit:** a program several tests share (the viewer's `viewer_tests`, say) is built once, by the first of
  them to run, and only that test is checked. A file the shared build reads but the tests do not list fails that one
  test; the others pass with the same gap. Fix it in every test that shares the build, not only the one that failed.

`test_ledger.py selftest` checks each of these, with a break for each (ALBW-231).

### Tests that count by our program's answers

The start-up tests and the leaf tests each ask one program of ours (`startup_cli`, `leaf_cli`) that is built from nearly
all of `src/game`. By the rule above, any change to a game source marked all of them "not run", some four hours of
tests, though most changes alter nothing they compare. They now count by the two sides they compare
(`tools/test_answers.py`, with `tools/test_helpers.py` for the first):

- **The original's side**: the Python that can run for the test, without its comments and docstrings. Of the start-up
  tests' helpers (`tests/objects/startup_run.py` and the modules with an `OPS` table) only the parts its operations can
  reach count: the branches of an `op()` for the operations its inputs give (`if kind == 'x'`, `in ('x', 'y')`,
  or `in NAME` for a tuple of texts the module gives that name once), and the functions, constants and members
  those name, and so on from there. So a new operation, with functions of its own, sends no other test back, and neither
  does a new helper module or a change to one ("A helper module's set-up" below says what it takes). **A helper that puts hooks
  on the emulator does it in its first operation, not in its constructor**: in the constructor it changes the run of
  every test that comes to the hook's address, and they are all due. Everything else a test lists or imports counts by
  its contents, as before.
- **Our side**: what our program answers to the test's own inputs, as one hash of its exit code, its output, its errors
  and any file it leaves. `status` and `run` record the inputs by calling the test with the runner replaced by a
  recorder, build the program if it changed, and ask it.

With both as they were when the test passed, it cannot come out otherwise, so it is passed. What follows from it:

- **After its first run a test counts by what that run ran.** See below.
- **`status` says why a test is due**: its answer changed; the original's side changed; no recorded inputs (with the
  reason); an unsteady answer; a stop was added to `NOT_PORTED`; no pass yet that counts by answers; our program gave
  no answers (it did not build).
- **Both sides hold for one machine and one copy of the game.** The compiler and its version, the C++ standard, the
  flags, the processor, the `ALBW_` and `LEAF_` variables that are set, `code.bin` and the dump's SHA-1 are part of
  what is kept. A variable that only says where something is does not count (`PLACES`); a new one counts until it is
  listed there.
- **`NOT_PORTED`**: an address put in or taken out reruns the tests whose original came to it, since it may now stop
  where it ran on, or run on. See below.
- **An unsteady answer is a fault in our program**, memory nobody set for example. An answer that changed is asked for
  four times more; when those differ, the test is due and `UNSTEADY <test>` is printed at the end, also when the test
  then passes. The same line comes when a test's own run gets another answer than the one asked for before it. Don't
  rerun it away: find the fault.
- **A test that cannot be recorded counts by its files**, as every other test does: one that looks at what the runner
  returned or at its checks so far (its next input could depend on our answer), or that starts a program or library of
  ours by itself, or puts a function of its own in the runner (another `build_cli`, say), or reads back a file it had
  one write that way. That is found when it is recorded; `TODAYS_RULE` names the ones known beforehand, which only
  saves the time to find out.
- **Numbers from a generator that tests share** (a test module's own, or `random`'s) start anew for each recorded test,
  so its inputs are the same whichever tests run before it in its process. A test whose inputs depend on earlier ones
  in another way (a table one test module adds to and another reads) belongs in `TODAYS_RULE`.
- **Each real run checks its own fingerprint.** A recorded test fails when it asks our program something else than was
  recorded, or when it runs a helper's function or operation that its fingerprint leaves out (called by a name put
  together as it runs, say). So a pass is only ever recorded under a fingerprint that saw all it did.
- **What it costs.** After a change to the game's code, `status` builds the two programs and asks every input anew:
  about 4 minutes for the builds and 5 to 10 for the questions, two at once (`ALBW_ANSWER_JOBS`). A test with no pass
  on the same original's side is not asked, since it is due whatever the answer.
- **The answers are kept in `<ledger>.answers/`**, beside the ledger and never in git: one file for each program, the
  last 60 used, about 0.6 MB each. Deleting the folder costs only the asking.
- `carry-answers --at <checkout> --reason "..."` gives the passes a checkout has by its files to the same tests by
  their answers there, for the change from the one rule to the other. A test that drew shared numbers after others gets
  none: it runs once. Only the lead runs it; `--dry-run` counts.

#### What a new pin of the setup kit costs

The tests' programs read the player's dump through the setup kit's 3DS reader (`ds_dump.cpp`, `hash.cpp` and the kit's headers they include). When a
pin changes one of these files:

- **The start-up tests that count by answers stand.** The reader is on our side: our program is built again and asked, and it gives the same answers
  as long as the reader does. Measured from 2d4c047 to 8d37ef5, with nothing else changed: both sides of all 513 tests that count by answers were the
  same, 396 of them with the kit in their program. Asking for all of them took 51 and 88 minutes, one at a time on a busy machine; `status` asks only
  for the tests with a pass on the same original's side.
- **The tests that count by their files are due**, 170 then, about an hour: the sound library, the pictures, layouts, textures, fonts and messages, the
  viewer, the file system's own tests and `setup_*`.
- **A pin that leaves the reader's files alone** makes only the six `setup_*` tests due, which list all of the kit (8d37ef5 to 16d6736).
  0091100, the pin now, is not one of those: it has a newer `ds_dump.cpp` and `hash.cpp` than 2d4c047, and a newer `sources.h` than 8d37ef5.

So move the pin seldom, and all its steps at once.

#### Counting by what a run ran

By the rule above, the helpers without an `OPS` table and the test modules count whole, and an op module counts by what an operation could reach.
So one line in a function that a single test calls could send every start-up test back. A run therefore notes which Python functions
it ran (`Follow` in `tools/test_answers.py`), and its row in the ledger names that list. From then on such a test is due by a change on the
original's side only when one of these changed:

- **a function that ran**, in the test or as the modules were imported, with its decorators, default values and any function made inside it;
- **a value one of those reads by its name**: a constant, a table, a list of hooks, a member of a class, and what that value is made from. A
  value of another module counts once something that counts names that module;
- **the names there are**: a function that did not run counts by being there, once a function that ran uses its name. So a method put over
  another, or a function taken away, makes the test due; what is written in one that did not run does not;
- **a statement outside every function**, unless it only gives a name a plain value or imports something;
- the branches of an `op()` for the test's own operations, any other file it lists, and the harness, all as before.

These no longer send other tests back: a new operation, an entry in a list of source files, a new helper that does nothing when it is made, a new
test in a module, a function changed that few tests run.

**Which of the original's code ran** is in the list too (`Passed`): a block hook in C (`tools/blocks_passed.c`) notes every block the emulator
enters, whole. Three more things then count only for the tests whose original came to the address:

- **a stop**, put into `NOT_PORTED` or taken out of it. A test that stops at a stop came to it: its block was entered.
- **a hook that a helper's constructor puts on.** One on a range counts for a test that came to any address in it. Recording a checkout's
  inputs makes one object of each such helper, with a stand-in for the emulator, to see where its hooks go. That is only done for a
  constructor that does nothing but set its own members up and put code hooks on, with no `if` or comparison; when an
  address comes from the emulator's side, or the constructor or the module does anything else, the helper counts for every start-up test.
- **a stop or an answer put on by the helper a test does use.** Its constructor ran, so it counts, but these two statements in it (`Hooks` in
  `tools/test_helpers.py`) count as the hooks the run came to, and not at all when it came to none:

      orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._answer, None, A, B))
      for at in STOPS:
          orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._answer, None, at, at))

  So an address added to `STOPS` sends back only the tests whose original goes there. The statement stands at the constructor's top level; what is
  called is a method of the helper or of `orig`; and the addresses are numbers, constants the file gives once outside its functions, and sums of
  those: `STOPS + (LINE, SOUND)` is known if `STOPS` is a tuple of the same file. All else counts as it is written: a hook on every address, on
  blocks or on memory, a callback that is a call or a lambda, a pair or a dict to loop over, `arm_original.HEAP + 4`, a second statement in the loop,
  its variable read later, a file that sets the constant from outside. So does every such statement once a file reads the original's list of hooks
  in any way but `.append(...)`, `for h in x.hooks` and `not x.hooks`.

A test that would come to a new stop only because our program answers otherwise needs no rule of its own. The original is given the test's
inputs, which are recorded, and nothing our program says; a test that looks at an answer before it goes on has no recorded inputs. And where
the runner's comparison depends on our answers, a changed answer makes the test due by itself.

What cannot be followed falls back to the rule above, and `status` says "its last pass has no list of what it ran, so its files count":

- a pass from before there were lists, or one whose list is gone;
- a test that was not the first of its process. An earlier test may have left it something ready made, a table say, by functions its own list would
  not have. Every start-up test has a process of its own; of leaf tests that share a build only the first gets a list.

A list from before runs noted the original's code stays good for everything else. For such a test an address added to `NOT_PORTED`, or any change to
what a constructor hooks, makes it due, and one taken out does when its answers stop there.

A file that uses `globals()`, `vars()`, `eval()`, `__dict__` or the like reads names it does not spell out, so it counts whole
(`startup_run.py`'s snapshots are known). So does one with a function made in a way this does not follow, under an `if` say.

The lists are in `<ledger>.answers/ran/`, about 12 KB each, the last 3,000 used. Only a function's first call is noted, which costs a fixed
part of a second however long the run is; the block hook costs too little to measure. `status` takes about 0.1 s for each test whose files changed.

`test_ledger.py selftest` checks these on a small project of its own (`tools/test_answers_selftest.py`).

#### A helper module's set-up

`startup_run.py` imports every helper module with operations (an `OPS` table) and makes its object for every start-up test, used or not. So
a module counts only for the tests that use it as long as those two things **change nothing but the module's own names and the object's own
members**: a test that uses neither cannot tell what is in them. `Still` in `tools/test_helpers.py` reads the code for that. It knows:

- tables worked out at import: loops, `TABLE.update(...)` on a table the module made itself, calls of the module's own functions;
- a file read at import (`startup_title.py` reads the addresses in `src/game/common/file_select_list.h`): it counts with the module;
- in a constructor: its own members and the tables they hold, its base's constructor, an object of a class of `tests/objects` for which all this holds too (`block_compare.BlockWatch`, another
  module's operations), `self.reset()`, and code hooks, which count by their addresses (above);
- `self.x.reset()` and `self.x.close()` on a module's object, as `startup_run.py` calls them for every case. A loop there over a member that is
  always empty until an operation runs (`for h in self.hooks`) does nothing;
- something put in another such module's table or in a list of its object (`orig.life.more.append(...)`), when that one has no `reset` or `close`:
  the module then counts for the tests that use either;
- the lines that adding a module takes in `startup_run.py` or `startup_render.py`: the import, the object, `if kind in M.OPS`, and those calls.

Every statement and every call must be of a kind it knows. Anything else makes the module count for every start-up test at each change to it:
a member of the runner's set, a call of the emulator, a `while`, a function handed on that isn't known. A module that needs such a thing does it
**in its first operation**. The snapshots keep the test side's objects and the modules' tables, so a case that begins from a kept state has what
that state had.

`merge_check.py`'s `helpers` check fails for a module that counts for every start-up test, with the line that does it, and `status` prints a
`HELPER` line for it. One that must count is in `COUNT_FOR_ALL` (`tools/test_helpers.py`) with its reason: what every case runs names it. Even
then a new operation, function or constant in it sends no test back that doesn't use it.

A test that counts by its files (above) has no such rule: one that imports `startup_run.py` is due at each change to a helper module. One that only
needs its list `GAME`, to build the game's sources into a program of its own, takes it from `tests/objects/game_list.py`, which reads the list from
the file's text without importing it. The files in the list are then the test's own sources, so a change to the list or to one of them counts. The
list itself stays in `startup_run.py`: there the rule knows it for a list of sources, while in a module of its own it would count whole, and each
file added to it would make every start-up test due.

**What this can't see:** an import or a constructor that raises an error stops every start-up test, whoever uses the module. The passes of the others
stay, since what they compared is as it was, and the next run of any start-up test shows the error.

**A change to the rule itself** gives what counts for a test another name, so every start-up test would be due. `test_ledger.py carry-rule --at
<checkout> --reason "..."`, with the new tool on a checkout of the commit that has the passes, writes each pass that checkout has by its own tools again
under the new name: the same code, the same list of what the test ran, the same answers. One whose answers are others when the new tool asks
(it may fill new memory otherwise) is not carried. What changed since that commit is then for `status` to find,
as for any pass. Only the lead runs it; `--dry-run` counts.

A change that can keep the old way of naming beside the new one needs no carrying. `BY` in `tools/test_helpers.py` is the rule's number, and a row
keeps the one it was named by (`by`; none is 1). Each pass is judged by its own rule, so an old one stands until something changes that the old rule
counted, and a run or `carry-rule` names it by the new one.

## Drawing: what our renderer is told, against the 3DS's own words

The 3DS's graphics chip keeps every setting until it is changed, so one that the game's code forgets to tell our renderer can show as a wrong
color in some other drawing. The tests catch it where it happens: `tests/gfx/words_check.h` reads the GPU words a function wrote into the
registers they set, and at each draw compares those with what the same function told. docs/draw-record.md, "What the test needs", says what it
compares. No program has it in it: merge_check's `tests-apart` check refuses an include of a file of `tests/` in `src/`, and a target that has
one or links one, unless its name ends in `_tests`. The lists in the model files are the one place where GPU words are read by the program itself,
once, as a file's format; the `file-lists` check keeps their reader to that.

**To add a new kind of drawing:**

1. Let its functions tell what they set (docs/draw-record.md, "How a function fills it").
2. For a function that writes words from settings alone, add it to `tests/gfx/told_tests.cpp`: made-up settings the 3DS has, through `Both::run`.
   Run some one after another on the same `Both`, so that a setting left over from the one before shows.
3. For a drawing from the player's files, make a `ToldCheck` (`tests/objects/told_ops.h`) before the op of the start-up's test program that
   draws, and call its `finish` with the first and last word (`CursorCheck` and `BlockCheck` find those themselves). A difference comes out in the op's answer as `;told:`, and the test fails.
4. When it fails with "this reader doesn't know it", the drawing sets a register, or tells a setting, that no other did before. Add a `part(...)`
   line to `compare`: a name, the register and its bits, the setting's `State::Part`, and what the register holds for it. A bit that means nothing
   for the picture goes in `leftOut`, with what it is. Nothing the reader doesn't know passes, not even a 0.
5. Add the setting's numbers to `numbers` in `told_tests.cpp`. `record_told_caught` then tells each setting wrongly, one thing at a time (left
   out, left over from the draw before, each number changed), and fails for one the reader never sees.

## Input tests

`tests/differential/test_input.py` registers the controller and keyboard tests (`input_*`) in `tests/input/`. They do
not run the original: they build the input module with SDL3 and run it headless (dummy video and audio drivers, SDL's
virtual joystick), and the ledger fingerprints their module and sources like any test. They need SDL3 (`pkg-config
sdl3`) as well as the Python and Unicorn the rest need. `docs/input.md` lists their breaks.

## Recording what is ported

A story that ports a game function fills `docs/ported.tsv` in the same commit: the address, `full` (every branch reproduced and
checked, normally by a differential test above), where it lives, the ledger test names that reach it and the story; a part of a
function is `partial` with what is missing. Then `python3 tools/port_progress.py --fill` writes the inventory's `ported_where` and
`reaching_tests` columns, and `python3 tools/port_progress.py` prints KB ported and left (`--stories` per story, which sets a
check-in's size). See `docs/inventory.md`.
