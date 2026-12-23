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
`tools/falls_into.py` finds every such pair: the word before the next start is `mov r0, r0`, and the one before that
is code that does not end the function. A function can also be that `mov r0, r0` alone (0x00537F50 into 0x00537F54);
padding looks the same, so such a one counts only if a `b` or `bl` goes to it or a word of the image holds its
address. There are **930** pairs, in `shared/falls_into.tsv` and the inventory's `falls_into` column. `tools/ref.py`
lists the function that runs on into one, and that function's callers, among its callers ("falls in", "through ..."),
so a caller search no longer misses them. REA's own `falls_in_from` is a different case (a start right after a call or
a data word) and names none of these.

156 of them are the one instruction (ALBW-417, 2026-12-23), and none of the inventory's rows of one `mov r0, r0` turned
out to be padding. What reaches each:

| Reached by | Functions |
|---|---:|
| only a word holding its address (a table's slot, or an address the code loads) | 99 |
| a `bl` | 41 |
| a `b` and a `bl` | 7 |
| a `bl` and a word | 6 |
| a `b` | 3 |

A port of the first function alone looks done and leaves out the second: 0x0049F76C calls slot +0x44, then runs on into
0x0049F790, which calls slot +0x3C. So a row of `docs/ported.tsv` whose function is on the list says "runs on into
0x..." and how ours does that part, and `tools/merge_check.py` fails on one that doesn't name it. Of the 107
such rows on 2026-12-22, the 84 that did not name it were read against the machine code.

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

Settled by ALBW-287 (below): 0x003007D2 and 0x00300E40 are Thumb functions of their own after ARM code and its pool,
and the five words into 0x00100340 are linker veneers (`ldr pc, [pc, #-4]` at 0x003C90D0 to 0x003C90F0) into Thumb
functions there. 0x0030002E stays as it was: two odd pointers (0x0069B4C4, 0x0069BCAC) name it, six bytes into
0x00300028, past its push; the words around them are pairs of small numbers, so they are data, and it is not a start.

## Wrong bounds (ALBW-287)

REA's `audit-function-list` (REA-13) reads each listed function's control flow and reports a listed start that only
another function's branches reach (a false start), a branch or pool load past a function's end (a short end) and
called code inside a listed range (a hidden function). On the inventory before this story it gave 19 errors, each
read again in the machine code. The fixes are in `shared/our_starts.txt`:

- **A start that is part of the function before it** gets the kind `inside`, and `tools/starts.py` leaves it out, so
  the function runs on over it. Fifteen: 0x0010E524, 0x0010E5D0 and 0x0010E66C in memcpy (0x0010E3C4, now 904 bytes);
  0x0010E8C0, 0x0010E96C and 0x0010EA08 in memmove (0x0010E74C, 924 bytes); 0x00114C40 and 0x00114CB8 in the fplib
  routine 0x00114B1C; 0x00140A60, 0x002A87FC, 0x003F0010 and 0x004008C8, each reached only by branches of the one
  before and reading its registers; 0x004100E4, a case of 0x0040FAC4's switch; 0x00591550, powf's tail; 0x00692084, the
  remainder's infinities and NaNs at 0x00691F88. Each is reached by nothing but branches from its owner: no call, and
  no word in the image names it but 0x004100E4's, its owner's own jump table (0x0040FB98) and 0x0069E3E4, which sits in
  a table of halfword pairs and only reads as its address. The audit named 0x0010E66C, 0x0010E96C, 0x0010EA08, 0x00114CB8 and 0x00692084 only
  as short ends of their neighbors, or after the first fixes; they are the same shape.
- **Hidden functions** become starts: 0x00104248 (nn::os's thread start, 7 callers; 0x00104244 before it is a 4-byte
  function of its own, one `bl` to 0x002FFFC0, whose address 0x001041E4 stores), 0x00114A40 (a second fplib routine
  after 0x001146F8's byte table) and 0x0044B0E0 (a class table word at 0x006F1A5C).
- **Thumb functions** the start list lacked, 18 more, each after a return or an unconditional branch: 0x001000BC,
  0x001002F4, 0x0010032E, 0x00100404, 0x00100448, 0x00100460, 0x0010047C, 0x001004D4, 0x001004F0, 0x00100542,
  0x0010057A, 0x00100658, 0x00100A24, 0x00100A7A, 0x00100ABA, 0x003004F4, 0x003007D2 and 0x00300E40. Each is a Thumb
  BL target, a veneer's target, named by a word, or has its address taken pc-relative (`ldr rN, [pc, ...]; add rN, pc`,
  as vsnprintf at 0x00100150 does for its output callback 0x0010032E), except 0x00100448, a push right after a return.
  REA-19's trace of the start-up found the first three as `blx r1` and `blx r2` targets; the rest came from the same
  rules run over every Thumb function. Three more places follow a Thumb return with code that nothing found names
  (0x0010008A, 0x001000A4, 0x0010073C): not starts until something reaches them.

The audit on the regenerated inventory gives 0 errors, and `tools/merge_check.py` now runs it on every commit (ALBW-288). Its notes stay: 16 starts reached only by a tail call, one entry
sharing the next function's body (0x00691F28 into 0x00691F30), and the functions that run on into the next. It
reads the Thumb rows as Thumb, from the inventory's `kind` column (ALBW-303); read as ARM they gave 11 false gaps and, with
the REA of 2026-12-22, a false short end at 0x00100974. Three more places are entered in the middle, from
outside their function, and are not starts: 0x00110494, memclear's fill with a value in r2 (0x00110490 sets r2 to 0
first), which mem_clr (0x001164F4) branches to at 0x00116504 and 0x0011651C; 0x00110570, inside the signed divide
0x001104E4, which the unsigned one (0x00110710) branches to at 0x00110730; and 0x0010E704, memcpy's tail, now inside
memcpy. The count was then 26,067; the total size is unchanged.

## Veneers inside Thumb code (ALBW-315)

The C library's number printing picks its converter in ARM code (0x00100AD0 to 0x00100B70) with conditional branches, which
cannot change to Thumb, so the linker put an 8-byte veneer in reach of each: 0x001003FC, 0x00100474, 0x00100514 and
0x0010054C (`add ip, pc, #n; bx ip`). They sat unseen inside Thumb functions of the list. REA's reading of Thumb code
(REA-16) found them and where they lead: 0x00100448, listed already, and 0x001004FA, 0x00100532 and 0x0010056A, now starts.
0x00100584, with a push of its own and a Thumb BL from 0x00300874, was hidden inside 0x0010057A. Two more follow a veneer
directly, 0x0010051C and 0x00100554: each has its own push and pop and is reached by a `b` from the two functions after it
(0x00100532 and 0x00100542; 0x0010056A and 0x0010057A), so it belongs to neither, and without it the veneer's row would run on
over Thumb code. Five rows shrink: 0x00100340, 0x00100460, 0x001004F0, 0x00100542 and 0x0010057A. None is ported.

0x003007D2 and 0x0030096C stay two rows: the second calls the first and only shares its last instructions (0x00300860).

The audit gives 0 errors and no gap, with 66 rows read as Thumb. The count is 26,077; the total size is unchanged.
