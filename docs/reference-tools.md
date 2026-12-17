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
python3 tools/ref.py 00394E74 --decompile
python3 tools/ref.py 00394E74 --json     # for other tools
```

What it joins, per function: the inventory row (size, subsystem and its evidence, upstream's status and source); the pointer class; the arithmetic
patterns and what blocks the function (`blocked_by` of the arithmetic table and `shared/blocker_notes.tsv`); whether it is ported, where and by which story
(`docs/ported.tsv`, `shared/hand_ported.tsv`, and a note if it was left out of the linked batch); upstream's source path, present or not; callers and
callees from the call graph, each with its status (ported, or upstream's status); data references to it; the globals its linked source uses with their
#846 verdicts; the tests that reach it; its vtable slots (the table, the index in it); and any line of `docs/glitches.md` that names its address.

**The decompile** comes from a back end you name: `ALBW_REF_DECOMPILE` is a command with `{addr}` in it, and its output is printed. REA's daemon is
the intended back end, but the daemon is not in this repository and the hook is **not checked against it**. With none set the dossier says so and
`--disasm` is the fallback. A decompile-by-address command line is what REA would need to give for the hook to be a one-liner (a note for REA's owner).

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
