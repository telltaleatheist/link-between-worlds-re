# The effect system

The particle effects (sparkles, dust, smoke and the like) are run by one large object that the render task's set-up
makes: 0x002E2F78 builds a configuration on its stack and makes the system with it (0x003F8600). The code is in
`src/game/effect/`; the test is `startup_effect_setup` (`tests/objects/startup_effect.py`, `tests/objects/effect_ops.cpp`).

**A reading, not proven:** the layout (emitter sets, emitters, particles, a renderer object shared by every system, a
heap passed in as an object with allocate and free slots, a xorshift table of random vectors made at start) looks like
Nintendo Ware's effect library for the 3DS (the "nw::eft" System). Nothing in the binary names it: no strings or
symbols were found for it. The names in our code are ours.

## The effect heap (vtable 0x006D1A70)

An 8-byte object: its vtable and a sead heap at +4. Slot +8 (0x001DB4F4) allocates (size, alignment) through the sead
heap's slot +0x18; slot +0xC (0x001DB4E4) frees through its slot +0x1C. The effect code only ever calls the slots, so
any object with them would do. In the game it sits at +0x1C of the object 0x002E38E0 makes. `EffectHeap` in
`effect_heap.h`.

## The configuration (vtable 0x006EFE5C)

0x002E2F78 fills it on its stack; slot +0xC (0x005648E4) gives the heap at +4.

| Offset | What | The game's value |
|---|---|---|
| +0x04 | the effect heap | the object's own at +0x1C |
| +0x08 | emitters | 0x80 |
| +0x0C | particles | 0x100 |
| +0x10 | the 0x288-byte slots | 0x80 |
| +0x14 | words in the table at the system's +0x0C (less 0x10) | 2 |
| +0x18 | emitter sets | 8 |
| +0x1C, +0x1D, +0x1E | three flags, copied to the system's +0x4E4, +0x4E8, +0x4EC | 0, 0, 1 |
| +0x20 | a word, copied to +0x4F0 | 0 |

## The system (0x4F8 bytes, vtable 0x006EFE74)

0x003F8600 writes the vtable and +4 = 0, then, when the configuration has a heap, sets up (0x003F6FF4), and +4 becomes
1. The set-up, in order:

1. Stores the heap and the counts (+0x10, +0x18, +0x448, +0x44C, +0x450) and each count less one (+0x1C, +0x454,
   +0x458, +0x45C); +0x328 is the emitter count again; a row of words is cleared; +0x4B8 and +0x4BC are -1. Four
   0x100-byte blocks (+0x20, +0x120, +0x220, +0x340) are cleared.
2. The random vectors (0x003E70C8, below).
3. A table of (+0x14 x 4) + 0x40 bytes, cleared, at +0x0C and +0x4A0.
4. The 0x288-byte slots, in a block 0x20 bytes longer than they need (+0x4A4), built by the C library's array
   constructor (0x00100118) with 0x003E7050, at +0x14; each slot's first word is the system.
5. The emitter slots (0x2B0 bytes each, +0x320): +0xD4 cleared and the 0x60 bytes at +0x23C copied from an object
   0x003F35A8 makes on the stack (released with 0x003F3600 after, which does nothing: it has no heap). 0x003F35A8 does
   not set every byte of it (+0x18 to +0x27, +0x3A to +0x3F and +0x50 on), so those are whatever the stack held; ours
   are 0, and the test clears the original's stack before the call so the two compare.
6. The particle slots (0x158 bytes, +0x32C) and two tables of 0x10 and 0x18 bytes per particle (+0x334, +0x338); each
   slot points at its piece of each (+0x60, +0x6C) and its +0x138 is cleared.
7. Three 0x24-byte objects (+0x494 and +0x4A8, three each), with vtables 0x006EFDE4, 0x006EFE34 and 0x006EFE0C over
   the base 0x006EFDAC, and 0x006EFDD4 at +4; 0x00716288 is set to the system each time one is made.
8. The weights (0x003ECB98, below).
9. The emitter set slots (0x5880 bytes each, +0x33C): four words of each cleared.
10. The eight words at +0x4C0 cleared, and the configuration's flags and word copied.
11. The renderer, the first time a system is set up: 0x1118 bytes at alignment 4, kept at 0x00716270 and shared by
    every system after. What the set-up writes in it is in `EffectRenderer` (`effect_system.h`). Then the renderer's
    own set-up, 0x003F3854, is called with the renderer, the heap, +0x4F0 and the byte of +0x4EC. That one is not
    ported (ALBW-165) and stops the program; the test stands in for it on both sides and logs its four arguments.

0x003F8500 sets one of the eight words at +0x4C0; its index is a signed 64-bit number and only "below 8" is checked.
0x002E2F78 sets word 0 to 0x002E361C.

## The shared tables

**The sine table (0x006BE07C).** 257 rows of four floats: sine, the step to the next row's sine, cosine, the step to
the next row's cosine, for row/256 of a turn; the 257th row is the first again. It holds the same values as the table
`src/crt/game_sine.h` computes (0x006A6D54's), in another order. Ours is computed from that generator, never read from
the game, and the test checks it word for word against the game's (decision #876).

**The random vectors (0x003E70C8).** Two tables of 0x200 vectors (0x1800 bytes each, alignment 0x80), at 0x00716454
and 0x00716458. A xorshift128 generator (Marsaglia's, the same as sead::Random's) with the fixed seeds 0x178EAB2C,
0xE318145E, 0x45F0CDB4, 0x720A056D gives six words per vector pair. Each word becomes a coordinate in [-1, 1): the word
as a float, times 2^-32, then times 2 less 1. The first table takes three; the second takes three and is made unit
length (each coordinate times 1/sqrt of the sum of squares). The seeds are fixed, so both tables are the same every
time the game starts: the effects' "random" directions repeat from run to run.

**The weights (0x003ECB98).** 128 floats at 0x007162C0: (1 + cos(2 pi i / 128)) / 2, the cosine read from the sine
table with its step (the angle turned into 2^32ths of a turn through 0x00114608, the top byte the row, the low 24 bits
the fraction). A raised-cosine curve from 1 down to 0 and back.

## Departures

All three are FIX (A) in `docs/fixes.md`:

- A particle slot's pointer into a table that wasn't made (no room): the original stores the offset from address 0
  (16 or 24 times the slot's number); ours stores null.
- 0x003F8500 with a negative index writes before the eight words in the original; ours ignores it. The only caller
  gives 0.
- The emitter records' bytes 0x003F35A8 leaves unset: stack leftovers in the original, 0 in ours (step 5 above).

## Not ported here

- The renderer's set-up, 0x003F3854 (ALBW-165).
- The per-frame work (ALBW-167): the emitter update 0x003F77B4 and what it calls, including the 15 emission-shape
  functions in the table at 0x007162E8 (0x003E83AC, 0x003E90EC, 0x003EC2CC, ...).
