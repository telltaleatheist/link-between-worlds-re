# Reference tools

Two read-only tools gather what is known, so a function or a class is rewritten from all the evidence at once (#847, #849). They collect and show;
they write no code for the game (#837). Both read this repository's tables, upstream's tree (`extern/albw-decomp-ai`, docs/upstream.md) and the Ghidra
export's call graph; they keep no game bytes. `ALBW_ANALYSIS` names the export's folder (default `analysis-output/` in the repository), `ALBW_CODE_BIN`
the player's own `code.bin`. Python with `capstone` is needed for the machine-code parts (the same environment as the tests).

## tools/ref.py: the dossier of a function

```
python3 tools/ref.py 00394E74            # the dossier
python3 tools/ref.py 00394E74 --source   # + upstream's source text
python3 tools/ref.py 00394E74 --disasm   # + the machine code (reads code.bin, prints to the screen)
python3 tools/ref.py 00394E74 --decompile   # + REA's decompile (needs a running REA session, below)
python3 tools/ref.py 00394E74 --xrefs       # + every reference to it in REA's analysis
python3 tools/ref.py 00394E74 --footprint   # + everything it reads, writes, calls and returns (our REA build, below)
python3 tools/ref.py 00394E74 --json     # for other tools
```

What it joins, per function: the inventory row (size, subsystem and its evidence, upstream's status and source); the pointer class; the arithmetic
patterns and what blocks the function (`blocked_by` of the arithmetic table and `shared/blocker_notes.tsv`); whether it is ported, where and by which story
(`docs/ported.tsv`, `shared/hand_ported.tsv`, and a note if it was left out of the linked batch); upstream's source path, present or not; callers and
callees from the call graph, each with its status (ported, or upstream's status); data references to it; the globals its linked source uses with their
#846 verdicts; the tests that reach it; its vtable slots (the table, the index in it); and any line of `docs/glitches.md` that names its address.

**The decompile and the references** come from REA (rea.tools, installed on its own with Ghidra 12.2): `tools/rea_session.py` holds one REA session
over code.bin and answers by address. Start it once; the first start analyses the whole binary (about three minutes, 2.4 GB), and after that each
question takes under a second:

```
python3 tools/rea_session.py serve                       # its settings from tools/rea.local.toml
python3 tools/rea_session.py decompile 004ECA48           # also: xrefs, callers, callees, footprint, stop
```

**The footprint** (`--footprint`) is what a function needs set up before it runs alone in a test: the memory it reads
and writes, by parameter path (`param_1+0x18`), stack slot (`stack-0x34`) or global, with the width, the values written
and the instructions; the data references; the calls, with the argument registers' values at each; the values returned;
the branches the decompiler proved dead (`dead`, with the branch never taken); and the branch conditions. Its first line
is the count of instructions with a memory operand or a call whose accesses are NOT in it, then a summary; those
instructions follow (`missing:`), to read in `--disasm`. `0` means every such instruction is accounted for, but
aliasing and the callees' own effects never are. `--json` gives the whole of it.

**Our REA build.** The footprint is in our build of REA, not in npm's: the local branch `albw/integration` of a REA checkout,
installed in a prefix of its own beside npm's 7.2.0, with `rea` in `tools/rea.local.toml` pointing at its `bin/rea`.
When the branch moves, rebuild it, then restart the session (`rea_session.py stop`, then `serve`):

```
(cd <rea checkout> && git switch albw/integration && npm ci && npm pack --pack-destination "$TMPDIR") && npm install -g --prefix <prefix> "$TMPDIR"/rea-agents-*.tgz && rm "$TMPDIR"/rea-agents-*.tgz
```

`npm pack` builds REA first. The branch is upstream's main from after the 7.2.0 release, which still says 7.1.0: the
release's version bump and its release-tool fix are on the release tag alone, so `rea --version` prints 7.1.0.

`serve` needs REA 7.2 (npm's `rea-agents`) on Node 24.22.1 or newer, Ghidra 12.2 (the official zip has no macOS
decompiler: REA's installation guide builds it from the zip's source), a JDK 25 (macOS's `/usr/bin/java` is only a
stub) and code.bin. It reads where they are from `tools/rea.local.toml`, one per machine in the main checkout and read by
its worktrees too, never committed; `tools/rea.example.toml` lists the keys. An environment variable already set wins
over the file (`ALBW_REA`, `ALBW_REA_NODE_BIN`, `GHIDRA_INSTALL_DIR`, `JAVA_HOME`, `ALBW_CODE_BIN`; `ALBW_REA_CONFIG`
names another file). REA 6.7 refuses the `detail` that `xrefs` asks for. `rea doctor --provider ghidra` checks the setup;
when REA will not open code.bin, `serve` runs that doctor itself and prints the missing setting and its fix.

It opens code.bin as a raw ARM image at 0x100000 (REA's `--target-format raw-binary --architecture arm --entry-point 0x100000`, the same import as the
Ghidra export) and gives Ghidra every start of `docs/port-inventory.tsv` as a seed; without the seeds Ghidra finds about 15,500 functions, and none that
only a table points at (0x004ECA48, the root prepare, has no caller but its vtable word). It runs under a memory cap counted over its whole process tree
(`--mem-gb`, default 5: REA starts Ghidra's JVM in a process group of its own, which `tests/differential/run_capped.py` does not count) and stops after
`--idle-min` minutes without a question. `ALBW_REF_DECOMPILE`, a command with `{addr}` in it, still names another decompile back end instead. With
neither, the dossier says so and `--disasm` is the fallback. What REA does not do yet for 3DS code is listed in the ALBW-199 stories.

### A worked example: 00394E74, the fading wave (ALBW-102)

```
== 00394E74 ==
size 300 bytes, subsystem unknown (no evidence)
upstream: unmatched
pointer class: not measured
blocked by: nothing recorded
ported (full) in src/game/engine/fading_wave.cpp fading_wave_step, story ALBW-102: decompiled by hand from the machine code (upstream never matched it); reads the global 0x00709A38 by name
callers (1): 00351CB0 ported
callees (0):
global use verdict: none recorded
tests reaching it: decomp_fading_wave_step
vtable slots: none
glitch entries: none
```

Read it top to bottom: upstream never matched it (`unmatched`, no upstream source), so the native version is written from the machine code (`--disasm`) and
is already ported; the one caller is ported too; no virtual table holds it; one test reaches it. A function with an upstream source and a pointer class
would also show the source path and the patterns to take care of; `python3 tools/ref.py 001507A8` is such a case (a shift pattern, blocked by another
function, 29 callers, one vtable slot).

## tools/field_atlas.py: classes from evidence

```
python3 tools/field_atlas.py --out DIR [--only 00694528,...]     # about 20 seconds for every class
```

**A class** is a vtable and the code that installs it. The vtables are the runs of function addresses in code.bin's data (the `@slot function V` lines of
`edges.txt`); the vtable's start is the word before its first function slot by 0, 4 or 8 bytes (two header words in front of the slots: this is what
the loads show, 8 for most); the installer is a function that loads that start address from its literal pool (`ldr rd, [pc, #imm]`) and, within the next
23 instructions, stores the register at offset 0 of something. In `classes.tsv` an installer written with a `?` loads the table but no such store was
found in range: the evidence is weaker (a store further on, or through another way). A vtable nothing loads is not a class here.

**Its fields** are merged by offset from two kinds of evidence:

- *declared*: upstream's sources each declare a partial struct for the object they touch (padding arrays and fields named `mXX`). For each method of the
  class that has an upstream source, the struct of its first parameter is read (`parameter`), and the struct the parameter is cast to inside the function
  (`cast`). Offsets are worked out from the declarations (natural alignment; arrays, nested structs, pointers 4 bytes); a struct with a base class, a
  length that is not a number or a member of an unknown type has no known layout and is skipped.
- *accessed*: the machine code of each method (every vtable slot's function and the installer): loads and stores through `this` (r0 at entry and what it
  was copied to, until overwritten or a call), with the offset and the width, and `add rd, r0, #n` as "the address of a member at n".

`fields.tsv`, one row per class and offset: the width (declared size, else the accessed widths), the types and names declared, the functions that read,
write or took the address, the structs and sources the declarations came from, a confidence, and the conflicts. Confidence: `high` is declared as the
type of a method's own first parameter, accessed, no conflict; `medium` declared with one of the two and no conflict; `low` declared with a conflict, or
seen by several functions with nothing declared; `single access` one access and no declaration. **Conflicts are listed, never chosen**: declared sizes that differ, declared names that differ
(names that are just `m` and the offset do not count), a name that disagrees with the offset in its own struct, an access of a width the declared
element does not have, several access widths with nothing declared.

What it does not do: which class a plain function (not a slot, not an installer) belongs to is not worked out, so its accesses are not merged; how a derived
class's fields relate to its base class's is not worked out (each class lists what its own methods show); constructors that install a
table through another way than a literal load are not found; a struct only reached through a cast of something else than the first parameter is not
read. The output (a folder you name, never committed) is addresses, offsets and upstream's names only.

## Tests

`reftools_dossier`, `reftools_declared_fields`, `reftools_accesses`, `reftools_installers` and `reftools_merge` (tests/differential/test_reference_tools.py)
run on made-up folders, source text, instruction words and records. Each was broken on purpose and failed.
