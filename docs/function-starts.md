# Function starts

The inventory (`docs/port-inventory.tsv`) sizes every function as the distance to the next known start, so a missing
or false start skews both the function count and the KB the forecast runs on. The starts are upstream's `funcs.json`
with ours added in `shared/our_starts.txt`, read by `tools/starts.py` for every inventory tool. This page is the check
of that list against REA's `propose-3ds-function-starts` (ALBW-203) and the machine code (ALBW-213, 2026-12-20).

## REA's starts against the inventory

REA proposes 25,439 starts from BL targets, prologues after a return or pool, pool and table words, and Thumb entries.
It finds 25,281 of the inventory's 26,009 entries. Every one of the 728 it misses was read in the machine code
(by the word before the start, nop padding skipped):

| Before the start | Entries | Reached by a `b` | Named by a word | Run on into | None of these | What it is |
|---|---:|---:|---:|---:|---:|---|
| a literal pool | 168 | 168 | 0 | 0 | 0 | a function reached only by tail calls |
| a return or branch | 162 | 141 | 0 | 0 | 21 | the same |
| padding or a data word | 224 | 32 | 165 | 0 | 27 | after a table or string; most named by a pool or table word |
| `mov r0, r0` after code | 168 | 18 | 0 | 168 | 0 | a function the one before runs on into (below) |
| Thumb code | 3 | | | | | ARM functions after Thumb code, in the mixed stretches (below) |
| a `0xFFFFFFFF` word | 3 | | | | | not a function (below) |

So the 722 ordinary misses stay in the inventory: REA has no rule for a start reached only by a `b` (armcc's tail
call) or by running on from the function before. Of the 48 with none of these, all sit after a return or data, where
armcc starts a function, and 32 are matched byte-exact upstream as functions of their own; how the other 16 are reached
is not checked. REA's 158 extra starts all fall inside a declared function (ALBW-203's count).

## Functions that run on into the next

armcc places a function that ends by calling another straight before it, and leaves `mov r0, r0` where the branch
would be: 0x00407880 sets up its arguments and runs on into 0x0040789C, the actor init, with no call (ALBW-218).
`tools/falls_into.py` finds every such pair: the word before the next start is `mov r0, r0`, and the one before that is
code that does not end the function. There are **774**, in `shared/falls_into.tsv` and the inventory's `falls_into`
column. `tools/ref.py` lists the function that runs on into one, and that function's callers, among its callers
("falls in", "through ..."), so a caller search no longer misses them. REA's own `falls_in_from` is a different case
(a start right after a call or a data word) and names none of these.

## Entries that are not functions

0x00167E44, 0x0059F7E4 and 0x005A8ACC are each one word of `0xFFFFFFFF` after a return and its pool, before a function
aligned to 8 bytes. No pc-relative load reaches them and no word in the image points to them. Their rows stay, kind
`padding`, so the sizes on either side are unchanged; Ghidra is no longer seeded with them.

## The mixed ARM and Thumb stretches

Two short stretches hold Thumb code, which the inventory had folded into ARM entries:

- **0x00100048 to 0x00100B84** (before the C runtime's ARM code): 9 ARM-to-Thumb veneers the linker made
  (`add ip, pc, #1; bx ip`, and one `#0xb` at 0x00100974) and 31 Thumb functions. 0x00100110 was one 2,484-byte entry:
  it is the veneer into 0x00100118 (769 BLX callers), and 0x00100174 inside it has 4,275.
- **0x002FFFC4 to 0x00301824**: 11 Thumb functions between ARM ones, and 2 ARM functions after Thumb code
  (0x00300548, 0x00300BE4).

Each new start is a BL, BLX or veneer target, or a push right after a return, and `shared/our_starts.txt` gives its
evidence. The inventory's `kind` column marks them `thumb` or `veneer`; Ghidra's seed list
(`tools/rea_session.py`) leaves the Thumb ones out, as Ghidra would decode them as ARM. Eight entries shrink:
0x00100048 (200 to 4 bytes), 0x00100110 (2,484 to 8), 0x002FFFC4 (224 to 100), 0x003000A4 (220 to 44), 0x0030022C
(876 to 320), 0x00300780 (1,260 to 492), 0x00300E2C (84 to 30), 0x00300E80 (580 to 516). None is ported. The total KB
is unchanged; the count is 26,061.

Not settled, left as they are:

- 0x00300780 is ARM at its start, but Thumb returns sit at 0x003007D0 and 0x00300862 before 0x0030096C. No BL, BLX or
  odd pointer names a start there.
- 0x00300E2C is 16 bytes of ARM, then a Thumb leaf at 0x00300E40 to 0x00300E49 that nothing calls directly.
- 0x00100340 runs on to 0x001006E0 (928 bytes). Five odd words in the image point inside it (0x00100460, 0x001004D4,
  0x001004F0, 0x00100542, 0x0010057A), which may be a jump table or more entries.
- 0x0030002E: two odd pointers (0x0069B4C4, 0x0069BCAC) name it, six bytes into 0x00300028, past its push. It is not a
  start of its own.
