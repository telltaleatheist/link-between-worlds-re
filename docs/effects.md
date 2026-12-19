# The effect system

The particle effects (sparkles, dust, smoke and the like) are run by one large object that the render task's set-up
makes: 0x002E2F78 builds a configuration on its stack and makes the system with it (0x003F8600). The code is in
`src/game/effect/`; the set-up's test is `startup_effect_setup` (`tests/objects/startup_effect.py`,
`tests/objects/effect_ops.cpp`), and the per-frame work's are `effect_curve` and the three `effect_frame_*`
(`tests/differential/test_effect_frame.py`, `tests/assets/effect_frame_cli.cpp`).

**The library:** the layout (emitter sets, emitters, particles, a renderer object shared by every system, a heap
passed in as an object with allocate and free slots, a xorshift table of random vectors made at start) is Nintendo
Ware's effect library for the 3DS. The binary names it once: the system's heap is made with the name
"nw::eft::System" (the text at `0x002E32B0`, used by `0x002E2F78`). No other strings or symbols name its parts, so
the names in our code are ours.

## The holder (0x002E38E0, 0xF4 bytes, at 0x0070A518)

src/game/effect/effect_holder.h. The render task's prepare makes it right after the render singleton (docs/render-task.md):
a singleton with sead's disposer (vtable `0x006EF780`) in the current heap, whose set-up (`0x002E2F78`) is given the
task's first heap:

1. An expanding heap of 0xA0000 bytes named "nw::eft::System" is made in the given heap (`0x0010B954`). The current
   heap's free size is asked for and not used.
2. The configuration (below) is built on the stack with the holder's effect heap (+0x1C, over the new heap), and the
   system is made in the new heap with it (`0x003F8600`). Its word 0 is set to `0x002E361C` (`0x003F8500`): a
   function, so ours is a native function pointer (decision #865), not ported yet (it stops the program).
3. With the given heap current, two blocks of 512 KB (alignment 0x10, `0x0058FAAC`); the twelve slots' flags set.
4. Two more effect heaps (`0x001DB504`, with the C library's array header), and four pools of 8-byte entries
   (`0x002E3DD8`; 0x90 entries, then 0x20 each), which the twelve slots share by a table (`0x00694FC0`).
5. `0x002E32DC`, not ported: the program stops there.

startup_effect_holder compares each block byte for byte, in heaps with and without room for each, and with no heap
given.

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
    every system after. Then the renderer's own set-up, 0x003F3854 ("The renderer" below), is called with the
    renderer, the heap, +0x4F0 (a GPU block, or none) and the byte of +0x4EC (where its tables go); its answer is not
    read. The holder's set-up gives no block and 1 (VRAM bank A).

0x003F8500 sets one of the eight words at +0x4C0; its index is a signed 64-bit number and only "below 8" is checked.
0x002E2F78 sets word 0 to the function 0x002E361C. The words are functions: ours are native function pointers
(`EffectSystem::SlotHandler`), and 0x002E361C is `holderSlotHandler`, not ported yet (it stops the program).

## The renderer (0x1118 bytes, at 0x00716270)

Its set-up, 0x003F3854, runs once: from its first success on it does nothing (+4 set). It keeps the effect heap at +0
and, from it (alignment 0x80):

1. **The vertices** (+8, 0x2B0 bytes): eight quads one behind the other, 10 units apart (z = 0, 10, ... 70), each a
   square of side 1 centred on its axis (corners at -0.5 and 0.5), from +0x180 their texture corners ((0,0), (1,0),
   (0,1), (1,1) each), and from +0x280 the six indices of each quad's two triangles (4i, 4i+2, 4i+1, 4i+1, 4i+2, 4i+3).
   With no room it gives up.
2. **The indices** (+0x950, 0x24 bytes): 0, 4, 8 ... 68, then 0 to 17. With no room the vertices are freed and it gives
   up.
3. **Their place** (0x003F3668): both tables are flushed from the CPU's cache (0x003E35DC, the GSP's FlushDataCache),
   then, for the byte 1 or 2, copied to VRAM bank A or B: VRAM from the memory hooks (0x00714820, kind 0x102) and a
   copy record (type 0: source, destination, size) put in the given GPU block's list (0x005FF398) or the current
   one's (0x005FF314), which sends the records when that block is the one being sent and the sender is idle. For any
   other byte the tables are read where they are. Their places are kept at +0xC and +0x954. With no VRAM for the
   vertices it gives up; with none for the indices it gives the vertices' VRAM back first (0x003F9A00), which the
   game's graphics allocator never lets happen (its VRAM cursor has no limit). Giving up here leaves both tables in the
   heap: a later set-up makes new ones and the old stay allocated.
4. **Three attributes** in the SDK's vertex attribute objects at +0x1B4 and +0x988 (0x00112D70, `nn::gr::Vertex` in
   `src/game/sdk/gr_vertex.h`): registers 0 (type 0xB, 12 bytes) and 1 (type 7, 8 bytes) of the first, register 0
   (type 1, 1 byte) of the second, each a load array at 0x100.
5. **Six command lists**, copied from its stack to blocks of the heap (+0x10, +0x1C, +0x28, +0x958, +0x964, +0x970:
   list, words, heap): two fixed lists of 18 words for each index table (their physical address from VRAM bank A's
   start, their count: +0x944 holds 0x30 for the quads' indices, +0x97C 0x12 for the second table's), and for each
   attribute object its state: the blend and mask commands of a default state block (0x00561EB4, 0x00562280), then for
   each of the twelve registers its array's or its constant's words. A list's block is made again only when its count
   or heap changes; with no room it is left without one.

The SDK's attribute object keeps its twelve enabled flags at +0x154; 0x00112D70 and 0x001138EC read and write the flag
of the register a symbol names as the byte at +0x154 plus the register, so a register past the twelve sets a byte in
the load arrays. Ours does the same through the object's bytes (its layout is the original's); a register past the
twelve with that byte set stops ours, where the original reads the constant past the object (FIX (A)).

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

## Each frame

`src/game/effect/effect_frame.cpp`. What calls the emitter update each frame is not ported yet; the functions are
tested by direct calls on a made-up scene (below).

**An emitter (0x2B0 bytes)** belongs to an emitter set (+0x18) and reads its data from the effect resource (+0xD8).
Its members are in `EmitterSlot` (`effect_system.h`), the data's in `EmitterData`, the set's in `SetSlot`. It keeps
two lists of particles (+0xDC/+0xE4 and +0xE0/+0xE8, counted at +0xC and +0x10; a particle of kind 2 is in the second)
and is itself on one of 64 lists of the system's (+0x20, by its group at +0x14); sets are on 64 more (+0x340).

**The update (0x003F77B4)**, in order:

1. The fade (+0x90): when the set's byte +0x280 is set it falls by the data's step (+0x53C) and the emitter stops
   once it is 0 or less, or when the step is not positive and the data's +0x31C is 0x7FFFFFFF; while it fades the
   emitter emits only if the data's byte +0x17D is 0. Otherwise the fade rises by the step and is held at 1.0. That
   hold compares the float's bits as a signed integer, so a NaN fade also becomes 1.0.
2. The curves (0x003F4750), when +0xFC is set: each curve (+0x100 of them at +0x104) gives its value at the frame
   number (0x003F42A4) to one of the 25 floats at +0x168. With flag 4 the floats then make the two local matrices:
   +0x1FC from the scale (+0x170), the angles (+0x17C, radians, x then y then z) and the translation (+0x188), +0x1CC
   from the angles and translation alone. The sines and cosines come from the sine table with its steps, the angle
   turned into 2^32ths of a turn.
3. The world matrices: +0x24 is the set's +0x1CC times +0x1CC, +0x54 the set's +0x19C times +0x1FC (0x00114E74, a copy
   of the 3x4 product 0x001157FC).
4. On its first frame the emitter's last position (+0x94) is where it is now.
5. Between the data's frames +0x2C8 and +0x2CC (counted from the set's +0x260) it emits:
   - **by distance** (0x003F44EC, data byte +0x181): one emission on its first frame; after that, the distance from
     where it was to where it is (a move under +0x2C0 counts as none; the distance is held between +0x2BC and +0x2B8)
     is added to what was left over (+0xA0), and every +0x2B4 of it gives one emission at that point on the line, the
     translations of both world matrices moved there for the call and put back after.
   - **by time**, otherwise: the wait (+0x8C) times the rate (+0x1C's +4), cut to a whole number, against a counter
     (+4): an emission when the counter has reached it (the counter starts again) or when it is 0; between them, an
     emission every frame unless flag 8 holds it. An emission calls the data's shape (+0x250) once per offset of the
     set (+0x270 of them at +0x274), each time moving the particles that call made by that offset; with data byte
     +0x183 the emitter then gets new jitter and matrices (0x0011410C: angle jitter unless flag 2, translation jitter
     unless flag 1, each a draw in [-1, 1) times the data's range, added to the data's angles and translation; the
     data's scale has 0 added, which turns -0 into +0). Then the next wait: the data's base (+0x2D0) plus the high word
     of the old seed times the range (+0x2D4).
   Past its frames, an emitter with no particles left is stopped.
6. Flag 0x10, the last position kept, and the frame number counted on.

**The emitter's random numbers** come from its own seed (+0x88): seed = seed x 0x41C64E6D + 0x3039, the value drawn
being the seed before the step. These are the constants of the C standard's example rand().

**Stopping an emitter (0x003F7B0C)** releases its particles (0x003EA528: off the list, the count less one, +0x138
cleared, and any set the particle started, +0x148, taken off its list by 0x003F7BE8), gives back its record's buffers
(0x003F3544, the same code as 0x003F3600), counts one emitter fewer in its set (a set left with none counts one fewer
at the system's +0x474), one slot free at +0x328, marks +0x20 as -1 and takes the emitter off its group's list. The
update stops emitters through the system at 0x00716288 (the one whose callbacks were made last), not the one it is
given.

**The shapes.** The 15 functions in the table at 0x007162E8 (0x003E83AC, 0x003E90EC, 0x003EC2CC, 0x003EAA88,
0x003E9470, 0x003EC6A4, 0x003ECD88, 0x003EAE54, 0x003EA164, 0x003EB748, 0x003EE804, 0x003E9B28, 0x003EEC6C,
0x003EBE38, 0x003EA664) make the particles of one emission. They are not ported (ALBW-170): `gEmitShapes` holds a stop
for each. The table's 16th word is -1, so a shape of 15 would call address 0xFFFFFFFF.

**The tests.** `effect_frame_lists`, `effect_frame_matrices` and `effect_frame_update` write a scene of a system,
sets, emitters, their data, curves and particles at fixed addresses into the original's memory and, as native
objects, into ours, run the function on both, and compare every member ours models of every system, set, emitter and
particle, the calls logged and the errno; the original must write nothing else in the scene. On both sides each shape
stands in by logging its emitter and position and taking the next (calls so far mod 3) particles from a free pool onto
the emitter's first list, and the record's heap logs each block given back. The curve alone is `effect_curve`.

## Departures

All are FIX (A) in `docs/fixes.md`:

- A particle slot's pointer into a table that wasn't made (no room): the original stores the offset from address 0
  (16 or 24 times the slot's number); ours stores null.
- 0x003F8500 with a negative index writes before the eight words in the original; ours ignores it. The only caller
  gives 0.
- The emitter records' bytes 0x003F35A8 leaves unset: stack leftovers in the original, 0 in ours (step 5 above).
- In the per-frame work, an index past one of our arrays stops ours: a shape past the table, a group past the 64
  lists, more than 25 curves, or a curve target past the 25 animated floats. The original reads or writes whatever
  follows. So does a write through null (an emitter or set not at its list's head with nothing before it, or new
  particles whose list ends before the old head): the original faults.

## Not ported here

- What sends a GPU block's records (0x0060226C and the GSP request queue under it) and the cache flush: there is no
  GSP on a PC, and the renderer is handed the bytes and the records instead (docs/fixes.md).
- The 15 emission shapes (ALBW-170), and what calls the emitter update each frame.
