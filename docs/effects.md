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
   function, so ours is a native function pointer (decision #865); what it does is in "What every kind of particle shares".
3. With the given heap current, two blocks of 512 KB (alignment 0x10, `0x0058FAAC`); the twelve slots' flags set.
4. Two more effect heaps (`0x001DB504`, with the C library's array header), and four pools of 8-byte entries
   (`0x002E3DD8`; 0x90 entries, then 0x20 each), which the twelve slots share by a table (`0x00694FC0`).
5. `0x002E32DC`: when the system's resource 0 is not there yet, the effect file "Effect/JackAll.ptcl" (the name a
   static `SafeString` made once, "%s.ptcl" formatted by `0x00689794`) is loaded from the "World" archive through
   the resource root (`0x001E1EDC`; alignment 0x20, read alignment 0x80), the first of the two effect heaps is given
   the root's current heap (its +0x1FA8), and the file is taken in as resource 0 in that effect heap (`0x003F7CC4`,
   below). Then the twelve slots' flags are set again.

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
7. The three handlers that step and draw emitters ("The drawing" below), 0x24 bytes each (+0x494 and +0x4A8, three each), with vtables 0x006EFDE4, 0x006EFE34 and 0x006EFE0C over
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
(`EffectSystem::SlotHandler`), and 0x002E361C is `wrapRoundScreen`.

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
Its members are in `EmitterSlot` (`effect_system.h`), the data's in `EmitterData`, the set's in `Slot288` (0x288 bytes). `SetSlot` (0x5880 bytes) is a set that a particle started. It keeps
two lists of particles (+0xDC/+0xE4 and +0xE0/+0xE8, counted at +0xC and +0x10; a particle of kind 2 is in the second)
and is itself on one of 64 lists of the system's (+0x20, by its group at +0x14); the sets particles started are on 64 more (+0x340).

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
0x003EBE38, 0x003EA664) make the particles of one emission (below, "The shapes"). The table's 16th word is -1, so a
shape of 15 would call address 0xFFFFFFFF.

**The tests.** `effect_frame_lists`, `effect_frame_matrices` and `effect_frame_update` write a scene of a system,
sets, emitters, their data, curves and particles at fixed addresses into the original's memory and, as native
objects, into ours, run the function on both, and compare every member ours models of every system, set, emitter and
particle, the calls logged and the errno; the original must write nothing else in the scene. On both sides each shape
stands in by logging its emitter and position and taking the next (calls so far mod 3) particles from a free pool onto
the emitter's first list, and the record's heap logs each block given back. The curve alone is `effect_curve`.
`effect_update_shapes` (in test_effect_emit.py) runs the update and the emission by distance over the game's own shapes
on both sides, on the shapes' scenes with the frame's members drawn as `effect_frame_update` draws them.

### The holder's step (`0x002E3DF4`)

Once a frame, from the render task's calc, while the screen isn't covered. Nothing at all happens while bit 0 of the word at `0x0070A524` is set.

1. The system's counters start the frame at 0 (`0x003F6FBC`).
2. With +0x16 of the object at `0x00712588` set, the four pools are emptied. Otherwise, with the engine singleton's +0x22 or the holder's +0xA0
   set, the pools and their commands stay as the last frame left them: the effects stand still but are still drawn.
3. Otherwise the other of the two command blocks is taken (0x80000 bytes each, used in turn). Each of the first twelve groups' effect sets
   goes in the group's pool with its distance along the first camera's view; one more than the pool holds is left out. The pool is put in
   order, the lowest number first (a heap sort, so sets as far as each other end up in an order of the sort's own; ours is the same sort, step for step).
   Each set then steps its emitters and writes its commands (`0x003F8250`, "The drawing" below). A group not in use is told so, unless +0xA1 is
   set and the effect's file says otherwise.
4. Only the first three pools get commands. The fourth is filled and put in order, stepped and written when the bottom screen is drawn. When a block is full, the pools left keep the commands of an older frame.
5. The holder's frame count goes up, held or not.

### The drawing

`0x002E39E8` (`EffectHolder::draw`) puts one pool's effects over the picture being drawn. Seven places in the render task's three draws call it:

| Called at | In | Pool | Left | What it goes over |
|---|---|---|---|---|
| `0x0014C19C` | the top screen, `0x0014C108` | 0 | 1 | the scene's first layer, with the fog |
| `0x0014C1E0` | the same | 1 | 1 | its second layer |
| `0x0014C4F8` | the same | 2 | 1 | the interface |
| `0x0014C86C` | the right eye's picture, `0x0014C804` | 0 | 0 | as above |
| `0x0014C8A0` | the same | 1 | 0 | |
| `0x0014CB9C` | the same | 2 | 0 | |
| `0x0014BADC` | the bottom screen, `0x0014B788` | 3 | 1 | the bottom screen's interface |

An empty pool draws nothing, and nothing is drawn while bit 1 of the word at `0x0070A524` is set. Otherwise, in the frame's command block:

1. Three constants for the effects' shaders (`0x003EF0F8`): where the camera is, the projection and the view. Pools 0 and 1 take the camera and the
   projection the scene's layers were just drawn with (+0x29F8 and +0x29FC of the render singleton), and the first camera set's place. Pools 2
   and 3 take the interface's (`0x0012E7EC`), with the origin as the place: pool 2 the eye's own, pool 3 the bottom screen's.
2. For pool 0, the fog of the lights' environment 0, laid out as a camera set's is.
3. The stencil test turned off, and what was drawn so far written out of the GPU's caches (`0x003CBA0C`).
4. Pools 0 to 2: a call of the commands the holder's step wrote. **Both eyes play the same commands**, so an effect is stepped once a frame.
   Pool 3: its sets are put in order (`0x00689C8C`, the sort the step has inline), stepped and written there and then. For this, group 7's
   flag is on unless the engine singleton's +0x22 or the holder's +0xA0 holds the effects; what it was before is put back.

**A set** (`0x003F8250`, `EffectSystem::drawSet`): its emitters, the last one first, those of its own generation (+0x0C against the emitter's
+0x20) that have a handler (+0xD4). Each is stepped by its handler (slot +0x08), and is not drawn when that ended it. Then the handler writes it
(+0x10), and its child particles (+0x14) when the data's kind is 1 and bit 0 of its +0x548 is set. The frame's counters go up, unless the set's
+0x283 or the rate's +0x0C keeps the emitter out. A held set (its group not in use, or its own +0x282) is written without a step. A set with no
emitter alive is taken off its group's list (`0x003F8470`); one with +0x282 and +0x283 both set is left alone.

**The draw moves the particles.** The step of an emitter (`0x003F77B4`) makes new particles, but doesn't move those there are. What draws them does:
`0x003F43DC`, `0x003F4D34`, `0x003F5498` and `0x003F5734` make each particle older, move it and let it go at the end of its life as they write it,
unless their fourth argument (the set is held) says not to. So:

- An effect that is not drawn does not move, and the drawing can't be left out or done twice without changing what is drawn next.
- Most of it runs in the render task's calc, not in its draws: the holder's step calls `0x003F8250` for pools 0 to 2, and `0x002E39E8` plays the
  result back. `0x002E39E8` calls it itself for pool 3 alone.
- In-between pictures for a faster screen need the positions kept apart from the step.

**The three handlers.** The system makes one of each (+0x494); an emitter points at the one that draws it:

| Vtable | Step, +0x08 | Kind, +0x0C | Draw, +0x10 | Children, +0x14 | Moved unseen, +0x18 | Its children, +0x1C |
|---|---|---|---|---|---|---|
| `0x006EFDE4` | `0x003F77B4` | 0 | `0x003F43DC` | `0x003EB73C` (none) | `0x003F4680` | `0x003ECB94` (none) |
| `0x006EFE34` | `0x003F5494` (jumps to `0x003F77B4`) | 1 | `0x003F5498` | `0x003F5734` | `0x003F62DC` | `0x003F6638` |
| `0x006EFE0C` | `0x003F4A48` | 3 | `0x003F4D34` | `0x003EB73C` (none) | `0x003F4E30` | `0x003ECB94` (none) |

All three are ported ("The plain particles", "Child particles", "The full particles", "The trails"). The last two slots are for a set run ahead,
below. The whole of what `0x002E39E8`
reaches, measured with its virtual calls and tables of functions, in the parts it is ported in:

| Part | What | Functions | Bytes |
|---|---|---|---|
| 1, ported | the draw, a set, the lists | `0x002E39E8`, `0x003F8250`, `0x003F8470`, `0x00689C8C`, `0x003EF0F8`, `0x003CBA0C`, `0x0012E7EC`, `0x0051E92C` | 2,580 |
| 2, ported | what the others share: the state and textures, the vertex writers, the motion, the fields | `0x003F0080`, `0x003EF244`, `0x005647D4`, `0x003F6E84`, `0x003F8518`, `0x002E361C`; the 16 writers at `0x007161F4` (`0x003EF2FC`, `0x003F11B8`, `0x003F1638`, `0x003F1A80`, `0x003F165C`, `0x003F21C4`, `0x003F3158`, `0x003F34C8`, `0x003F6A10`, `0x003F1204`, `0x003F1A5C`, `0x003F218C`, `0x003F6E04`, `0x003F21F8`, `0x003F317C`, `0x003F3500`) with `0x003F6A20`, `0x003F6A8C`, `0x003F6E1C`; the motion tables at `0x00725730` (`0x003EE4AC`, `0x003EF028`, `0x003EE644`, `0x003EE678`, `0x003EE6B0`, `0x003EE6E4`, `0x003EE728`, `0x003EE790`), `0x00725750` (`0x003EE348`, `0x003EE36C`, `0x003EE34C`, `0x003EE35C`, `0x003EE5C4`, `0x003EE604`, `0x003EE5A4`) and `0x0072576C` (`0x003EE450`, `0x003EE3A0`, `0x003EE454`, `0x003EE4B0`) with `0x003EF02C`, `0x003F6740`; the fields `0x003EBD0C`, `0x003ECC68`, `0x003EC100`, `0x003EB564`, `0x003EBB60`, `0x003EBDB4` | 8,068 |
| 3, ported | the first and third handlers | `0x003F43DC` (`0x003ED794`, `0x003EF924`, `0x003F13CC`), `0x003F4A48` and `0x003F4D34` (`0x003EDB8C`, `0x003F06D8`, `0x003F167C`), `0x003F41F8`, `0x003F6B40` | 7,620 |
| 4, ported | child particles | `0x003F5734` (`0x003ED284`, `0x003EF31C`, `0x003F1234`), `0x003F4E98`, `0x003F58E8` | 7,764 |
| 5, ported | the second handler | `0x003F5498` (`0x003EDE3C`, `0x003F0A54`, `0x003F17EC`, `0x003EAA08`, `0x003F5494`) | 4,608 |
| 6, ported | trails | `0x003F1AB8` (`0x003F2234`, `0x003F2E98`), `0x003F23C4` (`0x003F31AC`) | 6,420 |

Not counted, because the drawing doesn't reach them: `0x003F4680`, `0x003F4E30`, `0x003F62DC` and `0x003F6638` (1,436 bytes), the handlers' slots +0x18 and
+0x1C, and their one caller, `0x003E6F60`. `0x003F5494` is ported with part 1.

**A set run ahead (`0x003E6F60`, `Slot288::runAhead`)** goes through a number of frames at once with nothing written, so that an effect can start part way
through. Each frame every emitter of the set is stepped, its particles are moved (+0x18), and its child particles with them (+0x1C), by the code for particles that are
not written. The emitters go first to last; a drawn frame goes last to first. Once none is alive the set is taken off its list. Its one caller,
`0x004A2934`, gives the number of frames from the halfword at +0x38 of its call ("An effect started"). The first and second handlers go through their list from the
end when the data's flag 0x400 puts new particles there, so always from the newest to the oldest; the third from the head.

**Where a set is (`0x003E6DD4`, `Slot288::setMatrix`)** is given as one matrix with its scale in it. The set keeps it whole (+0x19C), the length of each of its
three columns (+0x1FC), and it again with each column made 1 long (+0x1CC): emitters go by the second, and what is sized with the set by the first. A
column of no length, or with a NaN, becomes zeros. The first two lengths, times the set's own scale (+0x208), are what its particles are sized by (+0x218).
`effect_frame_place` compares it.

**The test.** `startup_effect_draw` runs the drawing after the whole start on made-up sets, emitters and pools. What draws the
particles has tests of its own, so here each handler is answered on both sides. What each was called with is compared in the order of the calls: the slot, whose handler, the
emitter, whether held, and where its commands go; then every command, record, counter, list end and link, the pools' order and the flags.

A slot of the test's is made as the game makes one. `0x001130F4` sets an emitter's two particle counts (+0x0C, +0x10) and its lists' ends to 0 before the
emitter gets its handler, and the second handler's draw of child particles goes by the count alone (`0x003F576C`), not by the list. The set-up leaves the
slot's memory as the heap had it, so the test fills the rest of each slot with 0xA5 on both sides: a member read before it is set gives the same wrong
answer in every run.

### What every kind of particle shares

`src/game/effect/effect_particles.h` (the draw) and `effect_motion.h` (the motion). A handler's draw is: begin (`0x003F0080`), then for each
particle its 0x7C bytes and a writer, its age, fields and steps, then end (`0x003EF244`). The handlers themselves are parts 3 to 5, below, and their trails part 6.

**The draw's state** (`0x00716238`, `gParticleDraw`): where the next command goes (+0x00), the quads written and not yet drawn (+0x04), the
particles drawn (+0x08), 7 or 10 by the matrix (+0x0C), which of the particle's two colors goes in the constants and which in the commands
(+0x10, +0x14), the emitter's particles or their children (+0x18), and the set's +0x218 pair (+0x30).

**Begin (`0x003F0080`)** answers the number of the writer to use, or -1 for none. Nothing is drawn (the handler's +0x18 set) when the set's
+0x283 is set, the rate's +0x0C is 0, or the data's byte +0x180 is 0 and it is not for the children. Otherwise it writes, in this order:

1. The emitter's shader (`0x003F6E84`): the commands kept with it in the effect file.
2. Its texture's commands, from the record (+0x18, counted at +0x20).
3. What one of the system's eight functions writes (`0x003F8518`): the one the system's +0x4B8 names for every emitter, else the one the data's
   +0x34 names; -1 is none. Its one function is the screen's wrap, below.
4. Sixteen words, three of the shader's registers from 0x52 on (left out for a record with +0x56 set, but not for children): the fade times
   the emitter's strength, the set's color times the emitter's, the texture cell's size.
5. A color for each of the six registers the record's +0x28 asks for (`0x005647D4`): the first particle's, times the emitter's and the set's,
   as four bytes. The cut to a byte compares the number's bits as an integer, so a NaN is 255 and a negative number 0.

**The 16 writers (`0x007161F4`)** finish one particle's block, after the handler has written its 0x7C bytes. The number is four choices:

| Bit | From the record | Clear | Set |
|---|---|---|---|
| 1 | +0x52 | nothing | the particle's +0x38 to +0x40 at the block's +0x68, +0x64 and +0x60 |
| 2 | +0x50 | nothing | 0 at the block's +0x6C |
| 4 | +0x38 (a primitive) | one more quad waiting (`0x003F6A20`); the eighth has all eight drawn by the renderer's second list | the primitive's own commands (`0x003F6E1C`), one draw a particle |
| 8 | +0x54 clear | a 0 ends the block, 32 words long | the particle's matrix (`0x003F6A8C`), each row's last number first, then the 0: 44 words |

`0x003EF2FC`, `0x003F11B8`, `0x003F1638`, `0x003F1A80`, `0x003F165C`, `0x003F21C4`, `0x003F3158` and `0x003F34C8` are 0 to 7; `0x003F6A10`,
`0x003F1204`, `0x003F1A5C`, `0x003F218C`, `0x003F6E04`, `0x003F21F8`, `0x003F317C` and `0x003F3500` 8 to 15.

**End (`0x003EF244`)**: the quads still waiting are drawn by the renderer's third list, whose fifth word is first set to six vertices each; then
the renderer's first list. The handler's count of particles is brought up to date.

**The steps.** Three tables, one after the other. An emitter's set-up picks an entry of each for it (`0x00113F2C`, into +0x2A8 to +0x2AA) by
which numbers in its data are not 0. The last column counts the game's 2,325 emitters, by the original's own set-up on their data:

| Table | Entry | Function | What it does | Emitters |
|---|---|---|---|---|
| motion, `0x00725730` | 0 | `0x003EE4AC` | nothing | 1,005 |
| | 1 | `0x003EF028`, runs on into `0x003EF02C` | gravity: the data's +0x304 added to the velocity, turned from the world's directions with +0x17B set | 117 |
| | 2 | `0x003EE644` | drag: the velocity times the data's +0x300 | 586 |
| | 3 | `0x003EE678` | follows: a particle with matrices of its own goes where its emitter goes, but doesn't turn with it | 14 |
| | 4 | `0x003EE6B0` | drag, then gravity | 576 |
| | 5 | `0x003EE6E4` | gravity, follows | 3 |
| | 6 | `0x003EE728` | drag, follows | 5 |
| | 7 | `0x003EE790` | gravity, **then** drag, follows | 19 |
| turn, `0x00725750` | 0 | `0x003EE348` | nothing | 512 |
| | 1 | `0x003EE36C` | the angles, by the angular velocity | 965 |
| | 2 | `0x003EE34C` | the first color over the life | 166 |
| | 3 | `0x003EE35C` | the second color | 101 |
| | 4 | `0x003EE5C4` | the angles and the first color | 427 |
| | 5 | `0x003EE604` | the angles and the second color | 154 |
| | 6 | `0x003EE5A4` | both colors | 0 |
| texture, `0x0072576C` | 0 | `0x003EE450` | nothing | 1,941 |
| | 1 | `0x003EE3A0` | the texture's pattern | 149 |
| | 2 | `0x003EE454` | the texture's scroll: its offset, scale and angle each add a step | 234 |
| | 3 | `0x003EE4B0` | the pattern, then the scroll | 1 |

The set-up has no entry for the angles with both colors: it picks 0, so nothing turns and no color changes. No emitter in the game asks for it.

*The pattern* (`0x003EE3A0`) is a row of up to 36 cells (+0x344, their count at +0x342), each shown +0x340 frames, or all of them once over
the life when that is 0. With +0x33A set it stops on its last cell; with +0x339 set, and only when it repeats and has a length, each particle
starts at a cell of its own. The runtime's divide answers 0 for a divide by 0, and that is kept.

*The color over the life* (`0x003F6740`) goes from the first of three colors to the second and on to the third. The three marks are
hundredths of the period, and the period is the life over the repeats. With +0x4B0 set each particle starts somewhere else in it.

**The fields** (`gParticleFields`) push the particles further. The bits of the data's halfword +0x54C say which, and their numbers follow
each other from the data's halfword +0x556 on; each answers where the next one's numbers start. The second handler loops over them in its own code; the
plain particles have none.

| Bit | Function | What it does | Numbers | Emitters |
|---|---|---|---|---|
| 0 | `0x003EBDB4` | random: every so many frames of its age, the velocity gets the next of the random vectors times an amount | 0x10 bytes | 23 |
| 1 | `0x003EBB60` | magnet: the velocity turns toward a point, on the axes chosen | 0x18 | 8 |
| 2 | `0x003EB564` | spin: the place turned about an axis, and moved out from it | 0xC | 25 |
| 3 | `0x003EC100` | collision: under a height, in the emitter's space or the world's, the particle ends or bounces | 0xC | 20 |
| 4 | `0x003ECC68` | convergence: the place itself goes toward a point | 0x14 | 10 |
| 5 | `0x003EBD0C` | add: a step added to the place, in the emitter's directions or the world's | 0x10 | 0 |

**The screen's wrap (`0x002E361C`)**, `wrapRoundScreen` in effect_holder.cpp, is the system's function 0. Before an emitter is drawn it puts each
of its particles on the screen by the first camera set, moves one that is past an edge by more than a margin (20 times the data's +0x14, or 20) to the
other edge, and brings it back to the world. Three emitters ask for it, one each in the sets `cju_Snow`, `cji_Sparks_WallIn` and
`cji_Sparks_WallOut`. The edges are +-200 and +-120, half the screen in pixels, but a perspective's projection puts the screen between -1 and
1: with one, only a particle hundreds of screens away is moved. Which projection the first camera set has while these play is not checked.

**The tests** (`tests/differential/test_effect_particles.py`) run both sides on scenes of the frame tests' harness: `effect_steps` the 19 steps,
`effect_fields` the six fields and `effect_draw_state` begin, the 16 writers and end, on made-up emitters; `effect_player_emitters` the steps,
fields and begin of every emitter in the player's own effect file, read from their dump, with what the original's set-up picks for it. The wrap
is in `startup_effect_draw`.

### The plain particles

`src/game/effect/effect_plain.cpp`: one flat quad a particle, no fields, no trail, no children. Two of the handlers draw them. An emitter with the
data's flag 0x400000 gets the third handler (*simple* below, 274 of the game's 2,325 emitters); without it, the data's kind chooses the first (kind
0, 1,709) or the second (kind 1, 342). The title plays one plain emitter: the sets 604 (`cju_TriForceLight`, the second handler's) and 563
(`cju_PL_TriForce`, the first's) start in calc 730 and are each drawn 180 times. Left alone until it starts the game, it plays no other set.

**A draw** (`0x003F43DC`, `0x003F4D34`) begins, takes the first list in order and ends. A particle whose age has reached its life is let go, and
so is any set it started. Any other is moved a frame. It is also written when begin gave a writer. A held set's are only written, or left alone when
there is no writer. The particles moved or written are counted at the emitter's +0x29C. `0x003F43DC` first clears its handler's counts
(`0x003F11EC`); `0x003F4D34` doesn't, so its count goes on from the last emitter's.

**A particle has two pieces of code that move it**: one for when it is written, another for when it isn't. They are not the same:

| | First handler, written (`0x003EF924`) | not written (`0x003ED794`) | Simple, written (`0x003F06D8`) | not written (`0x003EDB8C`) |
|---|---|---|---|---|
| Gravity, drag | always both, in that order | the emitter's motion step | always both | always both |
| Turn | three angles | the emitter's turn step | the third angle | the third angle |
| Spin times +0x538 | yes | yes | no | yes |
| Color over the life | the one in the constants, at its age | the turn step's, at its age less one | none | none |
| Texture's pattern, scroll | yes; an offset past 1000 comes back by 1000 | the texture step; no limit | none | none |
| Second texture's (data's +0x3B0, +0x3EC) | the same | the same, no limit | none | none |
| Follows its emitter (+0xC8 of 2) | before it is placed | the motion step, after | no | no |
| Place in the world (+0x2C) | not kept | kept | not kept | kept |

All four add the velocity to the place first. Where the emitter's +0x2AC and +0x2AD are set they change the alpha and the size over the life: a step
each frame up to one age, another after a second age. A held set's particles are written by `0x003F13CC` and `0x003F167C`, which write the same
block from the particle as it is.

**The way it goes.** With the emitter's +0x2AB set (281 of the first handler's emitters), the last velocity that wasn't about 0 is kept (+0x14) and
turned into the world's directions (+0x38), and begin's writer puts it in the block.

**Stretch.** With the data's +0x504 above 0 (25 emitters: bombs, breaking shields, a boss's end) a plain particle's height grows by that share of its
speed, which is the length of its velocity plus the length of the one kept at +0x14.

**The block**, 0x7C bytes, which the writer finishes. Three or two numbers in a row are written last one first:

| At | What |
|---|---|
| +0x00 | where the shader puts this quad of the eight: ten registers each, from 1 |
| +0x04, +0x0C | the headers of the two runs of registers |
| +0x08 | the alpha, times the particle's +0xA8 (simple: the alpha) |
| +0x10 | the color that goes in the constants |
| +0x1C, +0x20 | the second and first texture's angle |
| +0x24 | the height and width: the particle's, times the set's +0x218 pair and the particle's +0xAC (simple: without +0xAC) |
| +0x2C, +0x34 | the first texture's scale and offset |
| +0x3C, +0x44 | the second's (simple: left as they were) |
| +0x50 | the place in the world, then 0 |
| +0x60 | the way it goes, with +0x2AB set |
| +0x70 | the three angles |

What is not written stays as the memory was: +0x4C, and +0x60 and +0x6C where neither this nor the writer sets them.

**The third handler's step** (`0x003F4A48`, `updateSimpleEmitter`) is the update above with less in it: no curves, no last position kept on its
first frame, and a fading emitter ends only at a fade of 0 or less. Two things differ:

- The rate is cut to a whole number *before* it is multiplied by the wait. Below 1 it is 0, and every frame emits.
- After new jitter the emitter's two matrices are not made again: they become copies of its set's. For the rest of that frame, its drawing
  included, it is exactly where its set is. The next frame starts from the jitter. Two emitters have both, in `cju_DegTail_DeadBombEnd`.

**The tests** (`tests/differential/test_effect_plain.py`): `effect_plain_draw` runs both draws on made-up emitters, held and not, written and not,
and reaches every branch of the ten functions; `effect_simple_step` the step, up to six frames running; `effect_plain_player` two to twenty-five
frames of step and draw with the game's own shapes on all 1,983 plain emitters in the player's effect file, each set up by the original's own code.

### Child particles

`src/game/effect/effect_children.cpp`. A particle of the second handler's (the data's kind is 1) can do two things more than a plain one: leave a
trail behind it, and throw off particles of its own. Of the game's 342 emitters of this kind, 48 have child particles and 17 have trails.
`cju_TriForceLight`, on the title screen, is one of the 48.

**What a particle leaves behind it (`0x003F4E98`, `leaveBehind`)** is asked once a frame for each particle in the emitter's first list, after it has
moved, by the handler's own draw ("The full particles", below). "Its age" here is the age less one: the frame it has just lived.

*Its trail*, when the data's +0x328 is 5 and it has a set (+0x148). The set keeps its last places in a ring of 256 entries of 0x58 bytes (+0x0C): the
oldest is +4, the next to be written +8, and how many there are +0x580C. The data's halfword +0x55A leads to the trail's numbers.

1. The place, the particle's width and the emitter's matrix go in. With bit 0 of the data's +0x550 the place is in the emitter's space and the matrix is
   the identity.
2. Unless that bit is set, a trail longer than 3 whose +0x20 is below 1 is **rounded**, from the particle's fourth frame on. One point follows the
   particle by that share of the way, a second follows the first, and the two places before this one are moved: the older onto the second point, the
   newer to 0.7 of the way from there to the particle.
3. The way it goes (+0x4C) is from the place before to this one. From the third frame on it turns toward that only by the share +0x24.
4. The way it is wide (+0x40) is across both that and the matrix's second axis; with the trail's first word at 2 it is that axis itself.
5. The ring moves on. When it is full, the oldest place is lost.

Every trail in the game has +0x20 at 1, so nothing is ever rounded, and only the one in `cju_I_Strip` turns slowly (+0x24 is 0.078). None has bit 0 of
+0x550, and none is longer than 60.

*Its child particles*, with bit 0 of the data's +0x548. Nothing happens before +0x564 hundredths of its life less one. Then +0x560 of them are thrown
off at once, and again whenever +0x154 has counted +0x56C frames. An interval of 0 with a child's life of 1 starts them every frame, whatever +0x154 holds.

**A child's start (`0x003F58E8`, `startChildren`)**: one is taken from the pool with kind 2; with none free, that child is left out. Its numbers are the
data's from +0x560 on, or the other particle's by the bits of +0x548:

| Bit | Taken from the particle that throws it off |
|---|---|
| 0x2, 0x8000 | the first color, the second |
| 0x4 | the alpha, as it is then |
| 0x8 | the size, times the data's +0x658 and the emitter's animated scale |
| 0x10 | the angles: all three, or only the one +0x668 names (1 to 3), the others 0 |
| 0x20 | the velocity it is known to go by (+0x14), times +0x574 |

It leaves in the next random direction at the speed +0x578, with each axis of a random vector times +0x57C added, and starts +0x588 off in that direction.
The first frame's motion is taken off its place, since the first frame adds it. A size is made smaller by a random part (+0x664). A spin turns round, and
the angle with it, half the time for each axis with its byte at +0x6A0; an angle that was taken from the other particle doesn't. A child goes to the head of
the emitter's second list.

Its matrices are the emitter's own with bit 0x40 (33 of the 48 emitters), copied anew each frame, so that it moves with its emitter. Otherwise they are copies
of the emitter's as it starts, so it stays behind; for an emitter that gives each particle its own (+0xC8), copies of the other particle's. In that last case
+0x130 and +0x134 are left pointing **into the other particle's slot**. The place comes from the copy, but gravity in the world's directions, the way it goes and
the matrix in its commands come through the pointers. Once the other particle is gone and its slot is taken again, a child follows a stranger's. Six emitters
have such children: one in each of `cji_Float_up`, `cju_MGanon_BallBreak`, `cju_WirtShield_Land`, `cju_WirtShield_Opning`, `cji_Dahlian_Spark` and
`cji_Link_SwingHit`. Whether it can be seen in any is not checked.

**Their draw (`0x003F5734`)** is a plain draw over the second list, counted at the emitter's +0x2A0, with the shader and the other words begin has for child
particles. One whose life is over is only taken off its list: unlike `0x003EA528`, this leaves the list's tail (+0xE8) as it is, and any set the particle
had started. With the last child gone the tail still points at it. Nothing ported reads the tail to add to: children go to the head.

Again one piece of code moves a child that is written (`0x003EF31C`) and another one that isn't (`0x003ED284`), and here they do the same in the same order:
its velocity added to its place, then drag, gravity, alpha, size, turn, the spin's drag, the texture's pattern and the fields, by the bits of the emitter's
+0x238 (the data's +0x570) and, for the fields, bit 0x800 of +0x548. The ages where its fades start and end are frames, not hundredths. They differ in two
things:

| | Written | Not written |
|---|---|---|
| The way it goes (+0x238's 0x10) | its velocity, which the drag and gravity have already changed | how far its place moved, the fields' part included |
| Place in the world (+0x2C) | not kept | kept |

Against the plain particles' code: drag comes before gravity, not after; the alpha's steps need no flag of the emitter's; no color changes over the life, no
texture scrolls, and there is no second texture. The block is the plain one with the size not multiplied by +0xAC, no stretch, and
the second texture's words left as they were. `0x003F1234` writes it for a held set.

Three things here are never asked for in the game's file: fields for child particles, a pattern that starts at a random cell, and a trail's rounding.

**What is shared.** `effect_parts.h` has what the plain, the child and the full particles do with the same sums in the same order: the block, the place in the world
(from +0x134, or for a child from its own copy) and the way it goes. The gravity, the pattern and the fields are effect_motion's, with the data's numbers for child
particles, and the drawn cell is effect_emit's.

**The tests** (`tests/differential/test_effect_children.py`): `effect_children_draw` the draw on made-up emitters, held and not, written and not, with
particles whose life is over anywhere in the list; `effect_children_leave` the trail and the start; both reach every branch of the six functions.
`effect_full_player` (below) runs both on all 342 emitters of the kind in the player's effect file.

### The full particles

`src/game/effect/effect_full.cpp`: the second handler's own (the data's kind is 1; 342 of the game's 2,325 emitters). They are the plain particles with
everything else the library has: the fields (75 of the 342), a pulse (207), a trail (17), one trail through all of them (18) and child particles (48).

**The draw (`0x003F5498`)** is the plain one with three things more:

1. **A particle whose life is over stays while its trail runs out.** It is not moved, written or counted. Each frame the oldest place comes off its trail and
   its two textures scroll on, whatever the data's flags say. Once no place is left it is let go, with its set.
2. Each particle that was moved lays down its trail and throws off its child particles (`0x003F4E98`, above). A held set's do neither.
3. After the end, with a particle still on the list, the trails are drawn ("The trails", below): `0x003F1AB8` when the data's +0x328 is 5, `0x003F23C4`
   when it is 6. This is asked even when begin found no writer.

**The pulse (`0x003EAA08`)**, with bit 0 of the data's +0x54E: the alpha (bit 1) and the size (bit 2) come and go as the particle ages (eight more emitters have bit 0
alone, which changes nothing). Each is multiplied by
1 less a depth times one of the 128 weights (the wave at `0x007162C0`, which goes from 1 to 0 and back). The data's halfword +0x558 leads to its three
numbers: the depth, the speed in 128ths of the wave each frame, and a whole number times the particle's random number, for where in the wave it starts. That
last one is 0 or 1 in the game's file: with 0, all of an emitter's particles of one age twinkle together. The result is kept at the particle's +0xA8 and +0xAC.

**Again two pieces of code move a particle**, and they differ:

| | Written (`0x003F0A54`) | Not written (`0x003EDE3C`) |
|---|---|---|
| Drag, gravity | always both, in that order (a plain one: gravity first) | the emitter's motion step |
| Turn | three angles | the emitter's turn step |
| Color over the life | the one in the constants, at its age | the turn step's, at its age less one |
| First texture's scroll | once; no limit (a plain one's comes back at 1000) | the texture step, **then again** with the flag 0x400 |
| Pulse | before the alpha and size of its life | after |
| Follows its emitter (+0xC8 of 2) | before it moves | the motion step, after |
| The way it goes, for the drawing | with the emitter's +0x2AB | with 0x10 of its +0x234; in the game's file the two go together (18 emitters) |
| Place in the world (+0x2C) | not kept | kept |

So the texture of 18 emitters scrolls twice as fast on a particle that is not written.

Both push it by its fields last. How far it came in the frame, the fields' part included, is the way it goes (+0x14), kept while that is about 0. A plain
particle's is its velocity. Stretch (the data's +0x504, three emitters) goes by the speed before the fields changed it, plus the way it went the frame before.

The block is the plain particles' own, word for word, and `0x003F17EC` writes it for a held set.

**The tests** (`tests/differential/test_effect_full.py`): `effect_full_draw` the draw on made-up emitters, held and not, written and not, with trails to run
out, fields, pulses and particles that throw off others; it reaches every branch of the five functions. `effect_full_player` runs all 342 emitters of the
kind in the player's effect file as the game does: the step, the draw and the child particles' draw where it ended, frame after frame (200 for those with
trails or child particles, 60 for the rest), once shown and once with the set's +0x283 on, so that nothing is written. The trails are drawn in both.

### The trails

`src/game/effect/effect_trails.cpp`: the ribbons of the second handler's particles. There are two kinds, and an emitter has one or neither.

| Data's +0x328 | | In the game's file |
|---|---|---|
| 5, `0x003F1AB8` (`drawTrails`) | each particle draws a ribbon of its own, through the last places it was at | 17 emitters, among them the pendants and the heart container as they appear, a fairy's healing and the flight by weather vane (`cji_I_BirdLift_Fly`) |
| 6, `0x003F23C4` (`drawRibbon`) | one ribbon through all of the emitter's particles, in the order of their list | 18 emitters in 10 effects, among them `cju_Keese_eye`, `cji_DeguRock_eye`, `cju_MGanon_Harai` and `cju_HagureBoss_kaiten` |

**A strip.** Both write pairs of corners, one on each side of the ribbon's middle. There is no buffer of corners: they go among the commands, as constants of the shader,
four registers each, in blocks of 36 words a pair. The shader has room for 18 corners. When those are there, the strip is drawn, and the last pair is written
again as the first of the next strip. If the trail ends just there, the pair written again is never drawn. What a strip is drawn with (the colors, where the two textures lie, the
emitter's matrix) comes after its corners, then one of the renderer's fixed lists: +0x964 for a full strip, +0x970 for the last one, whose fifth word is the number of
corners. The whole ends with the list at +0x958.

**The trail's numbers**, from the data's halfword +0x55A on:

| | |
|---|---|
| +0x00 | which way it is wide: 1 across the way it goes, 2 along the matrix's second axis; 0 the shader's own choice |
| +0x04 | 1, unless +0x00 is 0: all of it is drawn twice, the second time wide the other way, so that it is a cross |
| +0x08 | for one ribbon: 1 closes it to a ring, 2 has it start at the emitter |
| +0x0C | 1: the texture is not stretched while the ribbon grows |
| +0x10 | the places each particle keeps |
| +0x14, +0x18 | the alpha at its start and at its end |
| +0x1C | how many places are drawn at most |

The game's file asks for little of this. No trail is crossed, closed, tied to the emitter, keeps its texture's length or fades toward its end. The 17 trails have
+0x00 at 0, but for `cju_I_Strip`'s 1.

**A particle's own trail** goes from its newest place to its oldest but one. When there are more places than +0x1C, it takes that many spread evenly over them. It
needs three places. A particle whose life is 0 is passed over, and one without a set ends the drawing for all after it.

**One ribbon through all** needs two particles. At each one it goes the way to the next, and turns toward that only by the share +0x24. An emitter with one particle draws nothing.

**Two slips of the original's, kept.** The state of one ribbon takes the height of its first texture from the second's numbers (+0x410 and +0x408); in the game's file both are
always 1, so nothing shows. And the first number of a texture cell's size (+0x368, +0x3E0) is read by a particle's own trail as if the float's bits were a whole number. It lands in
two words of each pair, +0x40 and +0x48; whether the shader reads them is not checked.

A trail's color in the constants is cut to a byte by its low eight bits, so one above 1 would come round to dark; a particle's own stops at 255.

**How much room it takes.** The original never asks whether a trail fits in the frame's block. The longest in the game's file has 60 places. Ours knows where the block ends
and stops there instead of writing on.

**The tests** (`tests/differential/test_effect_trails.py`): `effect_trails` runs both on made-up emitters and reaches every branch of the five functions: rings of 1 to
256 places at every turn, trails of none, one and two, closed, crossed and tied ones, and nothing to write. `effect_trails_player` runs the 35 emitters of the player's effect file
for 200 frames, as they are and with their emission and their particles' lives ended early (some live for ever), shown and not, and compares every word of the commands after each frame. `effect_moved_unseen` runs the
handlers' last two slots, and `effect_run_ahead` whole sets of the player's effects.

## A particle's start

`src/game/effect/effect_emit.cpp`. A shape takes a free particle for each one it makes, sets the particle's position
and velocity in the emitter's own space, marks it in use (+0x138, the emitter's data) and starts it: by 0x003E8730
when the data's flag 0x400000 is set, by 0x003E728C otherwise (shape 12, 0x003EEC6C, shows the choice).

**Taking one (0x003F856C).** The system's particles are a ring (+0x32C, its last index +0x458 as a mask): from the
cursor (+0x330) on, at most +0x44C of them are tried, the first not in use is counted (+0x478) and given the kind its
caller passes (+0x14C; the shapes pass what the virtual function at +0xC of the emitter's +0xD4 object answers). None free
gives null, and the cursor is left on the last one tried.

**Linking it (0x003E8698).** Into the emitter's first list: at its end when the data's flag 0x400 is set, else at its
head, and the list counted (+0xC). 0x003E728C has the same code inline.

**Starting it (0x003E728C)**, in order. "A draw" is the emitter's seed stepped (above), its old value as an unsigned
number times 2^-32, so in [0, 1] (the largest round up to 1):

1. The speed kept: 1 less the data's random part (+0x2E0) times the set's +0x244 times a draw. The speed is the
   emitter's animated +0x1A8 times the set's +0x240.
2. The matrices: the emitter's (+0x24, +0x54), or, when the emitter's +0xC8 is set, copies of them in the particle
   (+0xD0, +0x100); +0x130 and +0x134 point at the ones in use.
3. With the data's +0x314 set, the position moves that far along the next of the random unit vectors (0x00716458, its
   index the emitter's 16-bit +0x86, counted on, taken modulo 0x200).
4. The velocity gains the direction times the speed, all of it times the speed kept. The direction is the set's
   (+0x254) when its byte +0x281 is set; else the data's (+0x2E4) with no cone (+0x2F0 of 0); else a direction drawn in
   the cone round the data's: its height (along +y) drawn between 1 - angle/90 and 1, its turn round y drawn in a full
   turn (the sine table), then turned from +y onto the data's direction by the rotation between the two (a quaternion
   from their cross and dot products; when 1 plus the direction's y is 2^-23 or less, its bits compared as an integer,
   the half turn round x).
5. The velocity gains the next of the random vectors (0x00716454, index +0x84) times the data's +0x2F4, axis by axis.
6. With the data's +0x318 set, the emitter's own motion since its last frame is added at that share: where it is and
   where it was (+0x94), both taken into the space of its scaled matrix by the inverse 0x00114F58, subtracted.
7. The set's velocity (+0x248) through the set's matrix (+0x1CC) is added; the result is also kept at +0x14, and the
   age (+0) is 0.
8. Its random number (+0x150): the seed's old value, one step.
9. Its life (+4): for ever (0x7FFFFFFF) when the data's +0x31C says so; else the emitter's animated +0x16C less the high
   word of a step's old value times the data's +0x320, times the rate object's +8, cut to a whole number.
10. The alpha and scale over the life (its blocks at +0x60 and +0x6C, the system's tables): the frame the fade in ends
    and the fade out starts, as hundredths (+0x4C8, +0x4CC, +0x4D8, +0x4DC) of the life less one, each cut toward
    0; the step per frame of each; the starting alpha (+0x5C) and scale (+0x64). The scale is the data's (+0x4E4), or
    the emitter's animated +0x1AC when one of its curves (+0xFC) drives target 17, times the set's +0x210 and 1 less
    the data's +0x4E0 times a draw. A life of 1 changes nothing over it: the fade in ends at -1 and the fade out
    starts at 0x7FFFFFFF.
11. Its angles (+0x44: the data's +0x508 and the set's +0x264, plus the data's +0x514 times a draw) and spin (+0x50:
    +0x520 plus +0x52C times a draw); for each axis whose data byte (+0x184 to +0x186) is set, a draw over one half
    (its bits compared as an integer with 0.5's) turns both round.
12. Its two colors (+0xB0, +0xC0): the first of three rows of the data's (+0x430, +0x460), or, when the data's +0x428
    or +0x42C is 1, the row its random number modulo 3 picks.
13. Ten numbers drawn round a base (+0x7C to +0xA4): base + range - draw x range x 2^-31 with the draw the unsigned
    old value, so between base - range and base + range.
14. Its texture cells (+0x74 and +0x90): with more than one cell (+0x33D, +0x3B5), one drawn among them, its column
    and row (the runtime's divide 0x001104E4 by the cells across, +0x33B, +0x3B3) times the cell's size.
15. With the data's +0x328 of 5, an emitter set of its own (+0x148; 0x003F80EC, on the system at 0x00716288, below).
16. Its emitter (+0x144), +0x154 (the frames since it last threw off child particles) = 1000000.0, +0xA8 and +0xAC = 1.0, and the link.

**A particle's own set (0x003F80EC).** The system's sets are a ring too (+0x33C, stride 0x5880, its last index +0x45C
as a mask): from the cursor (+0x444) on, at most +0x450 are tried, and the first whose +0x5814 is 0 is taken (none
gives null). It goes at the head of the list of the emitter's group (+0x340 + 4 x the group), and holds the particle at
+0, the emitter's data at +0x5814 (which marks it in use) and its group at +0x5810; +4, +8, +0x580C and +0x5818 are 0,
and +0x4C to +0x54 a function's static zeros (0x007AF274, guard 0x007270EC, shared with shape 0).

**The simple start (0x003E8730)** sets the kind to 3 and has no random position, no cone and no motion of the
emitter's: its speed is the data's +0x2DC times the set's +0x240, its own velocity is added to itself at the data's
+0x318 share, its random number comes from the effect library's generator (below), its scale is always the data's,
it draws five numbers (+0x7C to +0x88 and +0x70) and its cell is the data's (+0x374, as bits).

**The effect library's generator (0x007A3548)** is a sead::Random (xorshift128) of its own, which 0x00112388
returns. Its static initializer (0x005A819C) sets it to 1, 0x6C078967, 0x714ACB41, 0x48077044. The other callers of
0x00112388 (0x00111F60, 0x001124F0, 0x003F614C) only draw from it. One more reference to its address, in 0x00101538,
passes it to nn::os's thread start (0x00104248) as the first argument on the stack, beside the entry 0x001023E4: by its
place among the arguments it is the new thread's stack top, which a descending stack writes below, not at. That role
is read from the argument's position, not traced through 0x00104248, so whether anything reseeds the generator stays
open.

**The tests.** `effect_particle_take`, `effect_particle_link` and `effect_particle_start` use the frame tests' scenes,
with the particles in a row as the ring needs, the alpha and scale blocks, an animation block, both tables of random
vectors (drawn, odd values included) and the effect generator's state. `effect_particle_start` draws singular scaled
matrices, cones straight up and down, lives of 1 and of for ever, cells of 0 across, and NaN and infinite values, and
rings of one or two sets for a particle's own set. An emitter's +0xD4 object is a table whose +0xC answers the object's
+4 on the original's side (a native class on ours).

## The shapes

`src/game/effect/effect_shapes.cpp`, all 15 in the table at 0x007162E8: 0 (0x003E83AC), 1 (0x003E90EC), 2
(0x003EC2CC), 3 (0x003EAA88), 4 (0x003E9470), 5 (0x003EC6A4), 6 (0x003ECD88), 7 (0x003EAE54), 8 (0x003EA164), 9
(0x003EB748), 10 (0x003EE804), 11 (0x003E9B28), 12 (0x003EEC6C), 13 (0x003EBE38) and 14 (0x003EA664). Each runs the
same frame round its own placing (5 and 6 differ in two ways, below):

- **How many.** The emitter's animated +0x168 times the rate object's +0 is added to what it owes (+0x22C). On its first
  frame (+0 of 0), owing less than one (the bits compared as an integer) but something (a NaN counts) makes it one. The
  count is that cut to a whole number, or 1 by distance (the data's +0x181), and it is taken off what is owed, so a
  count by distance can leave a debt. None: the shape answers null and leaves the emitter's flags alone.
- **Each one.** The particle's kind is what the virtual function at +0xC of the emitter's +0xD4 object answers; a
  particle is taken (0x003F856C) or, with none free, that one is skipped. It gets the data (+0x138) and no set (+0x148),
  is placed, pushed and started (above). The shape answers the first taken.
- **The push** (the data's +0x310, nonzero): along the particle's position in the horizontal plane, or, when that is
  2^-126 squared or less (bits compared as an integer), along x and z each drawn between -1 and 1; made unit length
  (0 when it has none), times +0x310, added to the velocity.
- **The end.** The emitter's flag 8 is set (+8).

"Size" below is the data's +0x254 (x, y, z) times the set's +0x220 times the emitter's animated +0x1C0 (each axis);
"speed" is the emitter's animated +0x1A4 times the set's +0x23C. An angle in 2^32ths of a turn becomes radians times
2 pi / 2^32 (0x30C90FDB).

- **0, a point:** at the emitter (a function's static zeros), moving along the next of the 0x200 random directions
  (0x00716458, the emitter's +0x86 counted on) at the speed.
- **1, a circle round y:** at an angle from the start (+0x260, or drawn in a full turn when the byte +0x17F is set) over
  a drawn share of the arc (+0x264), on the ellipse of the x and z sizes, moving outward at the speed (no y).
- **4, a sphere:** a point drawn on the unit sphere: its turn as for the circle, its height drawn between -1 and 1. With
  the byte +0x182 set it is a cap instead: the turn drawn in a full turn, the height between the cosine of +0x270 and 1,
  then turned from +y onto the axis +0x274 (as the start's cone is) unless the axis is exactly (0, 1, 0). The position
  is that point times the size, the velocity that point times the speed.
- **11, a box less a core:** +0x26C is the share of the box, from its surface in, that particles fill, so the empty
  core is 1 less it (a core of the whole box, a fill of 0, is taken as 0.999: a thin shell). With no core (a fill of
  1), each axis drawn between -1 and 1; else one of three slabs between the core and the corner, chosen
  by its share of the volume, a point drawn in it, and each axis turned round on a draw under one half. Times the size;
  the velocity is outward from the middle at the speed.
- **3, a disc or ring in xz:** at a turn drawn as for the circle, a distance out drawn so the points spread evenly over
  the ring's area, from 1 less +0x26C (the share filled from the edge in) out to 1; times the x size and, for z, the
  z size with the emitter's +0x1C4 (not +0x1C8). The velocity is the same point times the speed, so slower nearer
  the middle.
- **7, a sphere filled from its surface in:** shape 4's point, then a distance out from 1 less +0x26C to 1 (its square
  root of a draw, so denser outward), applied to the position only; the velocity is the unit point times the speed.
- **8, a cylinder round y:** at a turn drawn as for the circle and a height drawn between -1 and 1, times the size;
  moving outward in the horizontal plane at the speed.
- **9, a cylinder filled from its surface in:** as 8, with the distance out drawn as for 3 (the turn's draw, then the
  distance's, then the height's); the velocity outward at the full speed.
- **14, a rectangle's edges in xz:** one draw picks the x edges or the z edges, the next which of the two (each the
  draw's old seed compared as an integer with 0x7FFFFFFF), then two more give a point along it (only the one the
  edge needs is used); x is the x size, z the z size with the emitter's +0x1C4. The velocity is outward from the
  middle in the horizontal plane at the speed.
- **12, a line along z:** x and y 0; z drawn along the length (the z size), less half of the length plus +0x280's share
  of it (so centered when +0x280 is 0); the velocity (0, 0, speed).
- **13, a line along z, evenly spaced:** as 12, but the particles are spaced evenly from one end to the other (the n-th
  of a count at n / (count - 1) of the length, a count of one in the middle), with no draws. The share moves on only
  for a particle taken.
- **2, a circle round y, evenly spaced:** as 1, but the angles step evenly from the start (+0x260 as a signed number,
  or with +0x17F the old seed of one draw, all 32 bits): the arc (+0x264) over the count less one, or with an arc of
  0xFFFFFFFF a whole turn over the count, by the runtime's unsigned divide; one alone steps nothing. With +0x268 set,
  each angle moves by up to that many degrees either way (a draw less a half, times +0x268, over 90, times pi). The
  radii are the x size and the z size with the emitter's +0x1C4.
- **10, a box's faces:** a draw's old seed in thirds (unsigned: under 0x55555555, under 0xAAAAAAAA, the rest) picks the
  z, y or x faces, the next draw's (0x7FFFFFFF or more) the negative one, and three more give the point on it (x from
  the first, y from the second, z from the third, each between -1 and 1; the face's own axis is the size). The
  velocity is outward from the middle at the speed.
- **5 and 6, the points of a list:** the table at 0x00716338 holds 71 lists of unit points, in one block from
  0x006B4D88: lists 0 to 7 hold 2, 3, 4, 6, 8, 12, 20 and 32 points (by their angles: two opposite points, three not
  evenly spaced, then the corners of a tetrahedron, octahedron, cube, icosahedron, dodecahedron, and those two
  together), lists 8 to 70 hold 2 to 64 points scattered over the sphere. Shape 5 uses the list the byte +0x17E names; shape 6 the one 10 after it. Each pass takes the next point
  of the list, as many passes as the count, so a count past the list's end goes on into the next list. With the
  byte +0x182 set and +0x270 at most 0x40490E38 (a little under pi, as an integer), a point whose height is not above
  the cosine of +0x270 is passed by without a particle (a cap round +y), and those kept are turned from +y onto the
  axis +0x274 as shape 4's cap is. The position is the point times the size, the velocity the point times the speed.
  Unlike the others, a pass that finds no particle free ends the emission. The two words after the table are the
  pointers to the random vectors and directions (0x00716454, 0x00716458), so lists 71 and 72 are those. The lists
  are the game's data: ours reads them from the player's code.bin (`albw::GameTables`, docs/native-objects.md).

**The tests.** `effect_shapes` calls each shape on the start's scenes with a ring of particles (some in use), a +0xD4
object, the counts owed drawn (none, fewer than none, by distance, NaN), sizes of 0, cores of 0 and 1, caps on +y,
on -y and turned, rectangles of no size, draws of exactly 0 under a square root (seeds stepped back from 0), and
pushes; every list of shapes 5 and 6 and the random vectors as lists, caps on their limit and points on a cap's edge,
spacings of one and of a whole turn, and box faces on the lines between thirds and sides. Both starts run for real
under it; the original's stack under each 0x003E728C is cleared as ours has it (below).

## The effect file (`0x003F7CC4`, `0x003F99B8`, `0x003F8674`)

src/game/effect/effect_resource.h. An effect file (".ptcl", "SPBD") becomes a resource of the system at its number
in the table (+0x0C): a resource already there is released first (`0x003F9538`, below), destroyed and freed; then a
0x3C-byte object (vtable `0x006EFE88`) is made in the effect heap and set up from the file. The game's one file,
World/Effect/JackAll.ptcl in the boot archive, has 782 emitter sets, 2,325 emitters, 445 shaders and 54 primitives.
The file's header gives, as offsets from its start: the strings (+0x10), the texture data (+0x14), the shaders
(+0x1C), the tables an emitter's +0x138 points into (+0x24), the primitives (+0x2C) and the emitters' command tables
(+0x40); its +0x08 counts the sets, whose 0x1C-byte entries follow the header from +0x48. A file with no sets is
left there. Otherwise:

1. **The areas.** Two bytes and a GPU block come from the system's +0x4E4, +0x4E8 and +0x4F0 (or the set-up's
   last argument, which the game never gives): the VRAM bank the textures and the primitives' buffers are copied
   to (1 bank A, 2 bank B, anything else none). The game's configuration gives 0 and 0: nothing goes to VRAM.
2. **The shaders.** For each 0x2C-byte record a 0x10-byte object (`0x003F41E0`). When its binary has a size
   (`0x003F41C8`, `0x003F6EC0`), the renderer's vertices' physical address (its indices' for records of kind 5 and
   6), less VRAM bank A's, is written into the binary's command word the record's +0x24 names; and its vertices'
   +0x180 into the one at +0x28, when there is one. The object keeps the binary and its size.
3. **The primitives.** For each 0x50-byte record a 0x810-byte object (with an SDK vertex object at +0x68, which
   nothing here sets): with positions, texture coordinates and indices in the file, four buffers in the effect heap,
   each copied to VRAM when there is an area (`0x003F9AA4`) and flushed from the cache: the positions; the colors
   (the file's, or 1.0 for each of four floats a vertex when it has none; when the record's +0x10 / +0x14 is 1 and
   +0x00 / +0x04 is not, its first 16 bytes repeated over +0x14 x that x 4 bytes); the texture coordinates (1.0 when
   the file has none); and the indices, the low 16 bits of each 32-bit one.
4. **The sets.** A 0x3C-byte record for each, from the effect heap: its entry, the emitters' list (8 bytes an
   emitter: its offset, and the address written after it), their count, the name (also written into the entry's
   +0x0C), the shaders' and primitives' tables and counts, then +0x00 to +0x0C again at +0x10. The count is
   signed to the loop (`0x003F8FE8`) but not to the records' block: a count of 0x80000000 or more makes a block of
   the count's wrapped size (or finds no room) and writes nothing in it, and the release then frees it.
5. **The emitters.** For each one a list names: its name (+0x3C); its three textures (+0xB8, +0x134, and +0x628 for
   an emitter of type 1 with bit 0 of +0x548). A texture the file has already tiled (+0xB0 above 0) is used where it
   is, or copied to VRAM; one it has as rows of pixels (+0xA8 above 0) is tiled into a block of the effect heap
   (`0x003EEF24` over the SDK's `0x003C9E8C`, formats 1 and 2 as the SDK's 0x65 and 0x64), the block given back when
   that fails. Only two of JackAll's textures are rows to tile. When +0x140 is set, +0x138 points into the header's
   +0x24 tables. Each texture's physical address / 8 is written into the emitter's command table (+0x158 into the
   +0x40 tables): at the word a "MATC" header's byte +4 names (the table's first word without one), the second at
   +8's; the third into the table at +0x714.

The original writes every pointer it makes into the file's own words. Ours writes only the GPU's numbers there (the
shaders' and the command tables' words); the pointers are kept beside the file in native objects (#847), and a test
writes them back in to compare. `0x003F9538` gives everything back: each emitter's tiled textures to the heap (those
in VRAM released, `0x003F9A00`), the shader objects (`0x003F6F80` would give back a binary the set-up did not mark,
which it never leaves), the tables, the sets' records and each primitive's buffers, and clears the words it gave
back.

The SDK's tiling (src/game/sdk/gx_tiling.h): 8x8 tiles of pixels in Morton order (x bit 0, y bit 0, x bit 1, ...),
the rows taken bottom first, for twelve formats (0x64 to 0x6F; 32, 24 and 16-bit ones, 8 and 4 bits). The 32 and 24-bit
formats and 0x69 are byte-swapped per pixel into a work buffer first, and a texture tiled in place goes through a
second; both come from the GPU manager's memory hooks. Its error hook (0x00725838) is never set: the only reference
to it is its own read.

startup_effect_resource takes in made-up files (tests/objects/ptcl_file.py) and compares every block made, the file
and the system's table byte for byte; JackAll itself is taken in by the start-up (startup_render_setup).

## An effect started

`src/game/effect/effect_start.cpp`, and an entry's own part in `effect_played.cpp`. "An effect by its name" below says how a call comes to be started.

**An entry's emitters** (`0x00111AA0`, `PoolEntry40::startEmitters`): the call's set, from its file, in the call's pause group or, with none (0xFF), the link's, every
emitter of it wanted, at the origin. The entry keeps the set and its generation, and three things to do at its next step: bit 0, put it in its place, but
not for a call whose +0x30 is 0, which stays at the origin (1,063 of the 3,836 calls); bits 4 and 5, give it its color and its alpha. Before and after, an object at the pool's
+0x38 is asked; it always says yes (`0x004A274C`) and does nothing (`0x004A2748`).

**A set** (`0x00111F1C`, `EffectSystem::startSet`) starts nothing when the file has no such set or fewer emitters are free (+0x328) than it has. Else:

1. The next set with none alive is taken, going round the 128 from the last one taken (`0x00112448`). It starts white, unscaled, at the matrix given, with a generation of its own (+0x490).
2. It goes last on its group's list of those drawn (`0x00112D2C`).
3. One random number is drawn for the whole set.
4. For each emitter the mask asks for, the last one first, the next free of the system's 128 is taken (`0x00112394`) and goes first on its group's list. None free: the set makes do with
   what it has. An emitter that never stops (data +0x31C is 0x7FFFFFFF) marks the set as endless (+0x284).

**An emitter** (`0x001124C8`, `EffectSystem::startEmitter`):

1. **Its seed** is a new random number (data +8 is 0, 2,212 of the 2,325), the set's own (-1, 54: emitters that are to be alike), or the one the file gives (59: the same
   every time). Its halves say where in the random vectors it starts.
2. **It is as new** (`0x001130F4`): no particles, its counts 0, not faded, its wait drawn, the last place it was at taken from the world matrix that whoever had the slot before
   left there. It is shaken once (`0x0011410C`), as it is at each emission when the data asks for that.
3. **What draws it**: the third handler with the data's flag 0x400000, else the first or second by its kind. It gets its shader and what its record keeps of the data
   (`0x00112F74`: its textures' commands, its color rows), and its children's when it has any.
4. **Its numbers** (`0x00113A34`): the 25 floats at +0x168 from the data, with the shake added; the curves that drive them, with flags for those that move the matrices; the matrices.
5. **How its particles move** (`0x00113F2C`, on which both of the above run on): which entry of each of the three step tables, by which of turning, scrolling, falling and drag
   the data has ("What every kind of particle shares").
6. **A shape of the file's** (data +0x324 is 1, 454 emitters; children, 1): the shape's arrays and constants, then the commands that draw it are written into a buffer of the emitter's
   own from the effect heap (`0x0011300C`, `0x00112F38`), which goes back when the slot is taken next (`0x0011307C`). A shape with no colors is white.

**A step of an entry** (`0x004A2934`, `PoolEntry40::step`), each frame. It answers 1 once the effect is over.

1. A thing not seen (the link's +0x42) ends an effect whose call's +0x37 is 0.
2. **An endless group's** effect that has not been told to end asks again when the ground or the option is another than its call wants: its emitters fade, and the call that fits now is started in its place, or none
   until one does.
3. By the call's +0x37 while the thing is not seen: 1 stops the set until it is seen again, then starts it anew; 2 holds it still, not drawn; 3 leaves it be. One told to end
   ends at once but for 3.
4. With no emitter alive it is over, but for an endless group's.
5. It is put in its place (below) while bit 0 is set; a call whose +0x31 is 1 (1,629 of them) is put there once and stays.
6. **Its color and alpha** (`0x004A2828`): the call's times the entry's own (+0x28), once after a start. Then it is lit (`0x0020029C`, below).
7. In its first step it is run ahead by the call's +0x38 (23 calls, 10 to 120 frames: `0x003E6F60`).
8. It gives its light, if it has any (`0x001FFE2C`, below).

**Where it goes** (`0x004A323C`, `placeEffect`). The call gives a size, a move and three angles; the value it was started for may have any of the seven in their place (+0x18's bits 1 to 7), and with bit 0 the
place is the owner's value of its name. Else the place is the call's own, a position alone or a matrix, or the thing's when it has none. With +0x32 set the turn is the thing's whatever the place.
What the effect takes of its place goes by +0x30:

| +0x30 | calls | turned as the place | sized as the thing | its move sized too |
|---|---|---|---|---|
| 0 | 1,063 | yes | yes | no |
| 1 | 403 | yes | yes | yes |
| 2 | 731 | yes | no | no |
| 3 | 12 | no | yes | yes |
| 4 | 1,627 | no | no | no |

The thing's own size counts only for its own matrix, a position, or with +0x32; for another matrix it is 1. For 2 and 3 the place's axes are made 1 long. The step never asks for 0's place, so its row is what the function would do.

**The tests:** `effect_start` (tests/differential/test_effect_start.py) starts each of the 782 sets of the player's file, plays those that have between them all there is in it to their end, frame by frame, and starts others with
drawn numbers in their data. `effect_entry` (tests/differential/test_effect_entry.py) puts all 3,836 calls and 1,997 values of the player's links where they go, and
starts, hides, shows, moves and ends one of each kind. Both have the system, its lists, sets, emitters, particles and trails, the shapes, the buffers and the commands drawn compared after each step.

## An effect and the light

`src/game/effect/effect_lit.cpp`. An effect isn't lit as a model is, by the GPU from its lights: once, as it gets its color, the whole set is given a color that suits the light where it is. The
high bits of the word at +0x0C of its record in the effect file say how. Of the player's 782 sets:

| Bit | sets | what it says |
|---|---|---|
| 0x00010000 | 393 | the area's light leaves it alone |
| 0x00020000 | 25 | it is lit anew each frame |
| 0x00080000 | 4 | it shines, with the first of the two effect lights |
| 0x00100000 | 9 | it shines with the second |
| 0x00200000 | 7 | the area's fourth color set lights it, not the first |
| 0x00400000 | 12 | by which way the camera looks now, not as the frame's start had it |
| 0x00800000 | 5 | half again as bright in a dark area |
| 0x20000000, 0x40000000, 0x80000000 | 0, 2, 2 | in the dark it goes toward a blue, toward white, or toward the same blue |

**The area's light** (`0x0016BCBC`) takes the color set and the first light in it. How much of that light there is goes from 0 when the camera looks against it to 1 when it looks along with it; a light with a
place (kinds 0xA and 0xB) shines from there to the effect. The color is the set's own, and so much of the light's two colors (+0x34, and +0x38 times the lights' +0xF80), all times the lights' +0xF7C. In a dark
area those two numbers are 0.3 and 1.

**The dark** (`0x0016C0FC`) is for the pause groups 0, 1 and 9 alone, in an area that is dark. The nearer to the light that shines there, by x and z alone, the less it does: nothing within half the light's
+0x58, all of it past eight tenths of its +0x54, and in between a share. All of it is the area's color; with one of the three bits, that mixed with the bit's own color, by the word's low byte of 255. The four sets with a bit
have 255 there: the two with white are not darkened at all.

**Lit anew** (`0x0020029C`, `0x00352034`): those with the bit, in the same three groups, are put in a ring of 24 with the color they had, and each frame lit from that (docs/render-task.md, "After the
drawing"). With the ring full one keeps the light it was started in.

**Its own light** (`0x001FFE2C`): each frame, one of the two effect lights is held at the newest particle of the set's first emitter (`0x003E6D64`). Its four colors are the
emitter's first four color rows times that particle's alpha (`0x003EEF88`, held to 0 to 1), and its reach the particle's two sizes. There are two such lights for the whole world, so when two effects ask for the same one the last to
be stepped has it.

**The tests:** `effect_lit` (tests/differential/test_effect_lit.py) has a set of three emitters in made-up lights: each kind of light, dark and not, near and far, each bit, the ring empty, full and
going round its end, and each effect light given by particles of its own numbers. Then the player's own effects, all 13 that give light and one of each other kind, are started and stepped where there is one light, several and none.

## The links

A thing in the game need not know which effects and sounds it has. It has a name (an actor's kind, or "CommonUser" for the effects that are
nobody's own) and calls out what happens to it ("Death", "ReactFire"). Two files in the "World" archive say what is then seen and heard:
`Elink/Jack.bin` for the effects and `Sound/Slink.bin` for the sounds. The code is `src/game/effect/effect_links.cpp` and
`sound_links.cpp`, with what the two share in `link_read.h`; "user", "call", "group" and the other names here are ours.

In short: an actor is made, and asks for its links by its name. Each file is searched for that name. What is found there is worked
out once for all actors of the kind (names become numbers), and the actor gets a link of its own to it, which keeps where its
effects go and what is playing. When the actor ends, its links stop what they play and are let go, and with the last actor of the kind
goes what they shared.

**`Elink/Jack.bin`** starts with "eflk", the version (9), how many users it has, where its texts start, and for each user where its
part is and where its name is. The player's has 592 users with 3,836 calls; 124 of them have none. A user's part:

| what | bytes each | what it holds |
|---|---|---|
| a header | 0x1C | the version (9), how many calls, values, groups and slots, where its texts start (from the header), how many words each call has |
| the calls | 0x68 | one effect each: the names of its ground, its option and its light, the emitter set (+0x20), the place it is put at (+0x28), its pause group (+0x2C) |
| the calls' words | 4 | not read by what is ported |
| the groups | 0x14 | a name that can be called out, and the first and last call that go by it |
| the values | 0x3C | one thing a slot calls out as time goes on: the group it calls for (+0x08), the frames from and to (+0x10, +0x14), and a value asked of the thing by its name (+0x1C). `0x004A1860`, not ported, reads the first three |
| the slots | 0xC | a name (a state or a clip of the thing's), and the first and last value it stands for |

**`Sound/Slink.bin`** starts with "SLNK", its size, its version (0x32) and its count of users, then where each user's part is and all the
texts. A user's part, its numbers from the part's start:

| what | bytes each | what it holds |
|---|---|---|
| a header | 0x3C | where its name is (+0x08), how many groups, slots, sounds and slots' calls (+0x0C to +0x18) |
| the groups | 0xC | a name that can be called out, and the first and last sound that go by it |
| the slots | 0xC | a name, and the first and last call it makes |
| the sounds | 0x44 | the names of its ground (+0x08), its option (+0x10) and its sound in the archive (+0x18), the place it is at (+0x3C), and whether the two numbers are the file's own (+0x42) |
| the slots' calls | 0x3C | a group's number (+0x08), or with bit 4 of +0x18 set the name of a sound (+0x0C) |
| its own texts | | when the word there is not 0; else its names are among the file's. A place's name always is |

The player's has 336 users with 330 groups, 606 slots, 364 sounds and 1,436 slots' calls. 1,410 of those name a sound themselves. 38
users have neither groups nor slots, and 158 have no slots. None has texts of its own, and no sound names a place. 209 names are in both files.

**Reading them** (`0x004C8C3C`) is the first thing a scene with a world in it does. The object at `0x0070A500` has room for 16 files of
each kind, and each file goes into the first free place. Then "CommonUser" is made and its links are started. When the scene ends the
files are let go (`0x004C90A4`).

**A thing's links started** (`0x003525AC`), once:

1. Its sounds' link, when the caller gives an owner for sounds (an actor's is at its +0x408, made when the file has its name). See below.
2. Its name is looked for in each effects' file (`0x005810A4`). When none has it, or it has no groups there, and there are no
   sounds either, nothing is made.
3. A link is made (`0x004A3968`). Links of one name in one heap share a user, so the file's part is worked out once.
   It gets three lists if its user has groups and slots, and none if not: then nothing it calls out is played.
4. The file's part is taken in (`0x004A21F8`): each name of a call becomes its number in the list it belongs to (-1 when it is not
   there), and its set's name the first effect file that has a set of that name, with the set's number. A call is endless when one of the set's
   emitters is, or when its own byte +0x3A says so, and a group when one of its calls is.
5. The thing is asked where each named place is (`0x004A1D58`): "skl_root", "head". It answers with a matrix. A call with no name,
   or one the thing doesn't know, uses the thing's own matrix and position. The values are asked for in the same way.
6. The link joins those stepped each frame, and "onInitialize" is called out, then the state the thing is in and the clip it plays.

**Its sounds' link** (`0x004A72F4`, then `0x004A6528`) goes the same way as its effects'. Its user is found or made, and the link gets
three lists, or none when its user has no slots: then nothing it calls out is heard. The file's part is taken in (`0x004A693C`): each ground and
option becomes a number (0xFFFF when there is none), and each sound's name its number in the sound archive (`0x00581924`), -1 while no
archive is open. That is done again for each link, but a number that is there already is kept. Then the thing is asked for the places
its sounds name (`0x004A6568`), and a byte is set aside for each slot's call. A name no file has still gets a link, with nothing in it.

**A thing's end** (`0x00352A28`), when it has links:

1. While the links are stepped each frame (the singleton's +0x298), and unless its +0x3A was cleared (`0x004ECDE8` does, for an actor told to go),
   "onFinish" is called out and both links are stepped once more. While they are not stepped, its effects are told to end by themselves
   and its lists are emptied (`0x004A1B00`).
2. Every effect still going is ended and every sound stopped.
3. Each link leaves its user. When that was the user's last, the user leaves its pool and its memory is given back. The link's own
   memory, and the user's part of it, stay taken until the heap goes.
4. The thing leaves the list of those stepped.

Starting, stepping and ending an effect and a sound are ported ("An effect by its name", "The sounds that go").

**Where an actor's places are** (`0x00544010`): with a model that has joints, the matrix of the joint of that name; with one that has none,
the model's own; without a model, nowhere.

The original writes what it works out over the file's own words, addresses too. Ours keeps it beside the file (`EffectCalls`, `SoundCalls`); the
test puts both side by side, word by word.

**What the title's run gives:** "CommonUser" has 12 calls in one group but no slots, so its link has no lists. The sounds' file doesn't have it.

**The test** (`effect_links`, `tests/differential/test_effect_links.py`, `tests/objects/links_read.py`) reads the player's two files, compares
every block, and starts 32 users spread over the effects' 592 and 48 over the sounds' 336, and ends the last 48 again. The
sound archive's answers are made up. An actor's end runs with effects and sounds going, while links are stepped and while they are not.
Made-up files (`tests/objects/link_file.py`) have what the player's don't: another kind or version, no users, counts of 0 and below,
names no list has, texts of a user's own, places for sounds, and each thing missing. After each step every user, link, list and entry is
compared on both sides.

## An effect by its name

(`src/game/effect/effect_played.cpp`.) A thing calls a name out: "onInitialize", the name of its state, or the name of the clip its model starts
(`0x0010DBB4`, at the end of each start of an animator whose +0xA4 names the thing's links). Its effects' link looks for a **slot** of that name in its user's part of
the file. A slot is a stretch of values, and each value says: from this frame (+0x10) until that one (+0x14), start the effects of this group (+0x08).

A link has three lists: 0 for what its clip calls for, 1 for its state, 2 for what is called out once. Each is at one slot and one frame.

**A slot is played** (`0x0010F958`, `0x0010F970`, `0x0010FD9C`) in a list, from a frame:

1. The slot is looked for by halves (`0x001102AC`): the file has them in the order of their names. With no such slot the list ends up with none.
2. No value of the slot counts as started any more (+0xC of the link's own four words for it).
3. Each value the frame is in is started. When the file gives it a number (+0x04, not 0) and a value of the slot before has the same, that
   one's effect goes on as this one's. Otherwise what the value had going is told to end and it starts anew.
4. The values of the slot before that are not in the new one too are told to end.

In step 3 a slot played over itself finds itself: such an effect goes on, but the link forgets it had started it. It then ends by itself or
with the link, and not when the slot does. Kept as it is.

**A value starts** (`0x001107D8`) by its group's name, looked for by halves too (`0x00111008`). An effect can also be started by itself, by its group's name and
in no list (`0x004A1B9C`).

**An effect starts** (`0x00110DF0`):

1. Which of the group's calls (`0x001113A0`) goes by the link's ground (+0x24), option (+0x28) and light (+0x2C). A call may ask for any of the three, or none (-1). The
   first that asks for just these three is taken. Else a call that asks for something else is out, and of the others the one that asks for
   most wins, the first of equals. A call that asks for all three can only win as the first kind.
2. With none, nothing starts, unless the group is endless: then an entry is taken that has no emitters (bit 6 of its +0x3C) and waits.
3. The next free entry of the pool's 300 is taken (`0x001112A8`), looking on from the last one taken. With none free, nothing starts.
4. The entry gets what it was started with, the link, and a number of its own (`0x00714AB0`, counted up, never 0). Whoever keeps an effect keeps
   both, and once the entry has another number the effect is over.
5. Its emitters are made (`0x00111AA0`: "An effect started") when the call has a set: bit 7. While the thing's model is not drawn (the link's +0x42), a call whose +0x37 is 0
   makes none, and one whose +0x37 is 1 makes none and is marked with bit 2.
6. A thing with sounds is asked for the sound "el_" and the group's name, cut to 63 letters (`0x0035229C`, `0x003522A8`).

**Each frame** (`0x003524B0`) a thing with effects tells the first list of both its links what frame its model's first clip is at, notes whether the model is drawn, and has both
links stepped, the sounds' only while neither pause of the sound system (+0x79, +0x7A) is on. A link's step (`0x004A1F20`) first steps its lists (`0x004A1860`):

- A value whose first frame has come since the last step, and whose last has not, starts, in place of what it had going. One the file marks (+0x1A) starts once a slot, however
  often the frame comes round.
- A value whose last frame has gone by since the last step is told to end.
- When the frame is behind the last step's, the clip has gone round: the last step counts as the frame before this one, so only a value that starts at just this frame starts.

Then each effect that goes is stepped (`0x004A2934`: "An effect started"), and one that says it is over leaves the link and its entry is free.

**An effect is told to end** (`0x00110848`): bit 3 is set and bit 2 cleared, and an endless one's emitters fade out. **It is stopped at once** (`0x003F7FA0`, `0x003F7FB0`)
when its link is let go of: each emitter of its set is killed with its particles, as `0x003F7B0C` does it, and the set leaves the list of those drawn. Who has started one
may also tell it to end with its emitters fading out whether it is endless or not (`0x004A3788`, `EffectPlayed::fadeOut`): the sword's charge goes so. A list's
step does the same to a value whose last frame has gone by.

**Put at a place** (`0x004A2F38`, `PoolEntry40::putAt`): the effect's call has a size (+0x3C), a move (+0x40) and a turn (+0x4C, about x, then y, then
z). The set gets the matrix of all three, then the place, if the set is still this effect's and has an emitter alive. Bit 0 of the entry's +0x3C is
cleared either way.

**One that is nobody's** (`0x004C8AFC`, `Object70A500::startCommon`) goes through the CommonEffects, whose place (+0x44) and size (+0x50) it keeps: no
place given leaves the last one's, no size is 1, 1, 1. Its ground and option are set, the effect of the name is started, and it is put at the place.
The matrix made here has the call's own size and not that one.

**What it is for.** A thing's effects and sounds are chosen by the ground and by an option, both kept in its links: `0x0035227C` sets the first and
`0x003521F0` the second (`ActorEffects::setGround`, `setOption`). A thing with no effects is told nothing, though it may have sounds.

**What went wrong** (`0x0011130C`, `0x00111C58`) is written in one of six places when the pool has them, with the user's name and a kind: 1 no entry free, 2 a set no effect
file has ("eset:"), 3 a place the thing does not know ("bone:"), 5 a call that needs a place and has none, 6 and 7 a file of another kind or version. A
user can have kinds of its own left out (+0x30). Nothing ported makes the six places, so nothing is written.
Kinds 1, 6 and 7 are written with no user, which the game would read through null.

**The tests:** `effect_played` (tests/differential/test_effect_played.py) has made-up users with every kind of call and value: slots and groups looked for by names that are there and names
between them, 40 drawn runs of 60 things a link may be asked for, each ground, option and light, a slot stepped frame by frame and back, the pool full,
the six places filled, and what is read through null. An effect's emitters, its own step and the sounds are answered, with what they were given noted; every byte of the links, of
each entry ever started, of the sets answered with and of the six places is compared. `effect_frame_ended` ends whole sets with their emitters and particles. `effect_fades` has effects told
to fade out, and the option. `startup_model_anim`,
`startup_model_play` and `startup_area` start clips of animators that tell their effects.

## The sounds that go

`src/game/effect/sound_play.cpp`. A link has lists (three for a thing's own); each list follows one of its user's slots, the thing's state or clip.

**A name said** (`0x0010F9AC`, with the frame and the list). The slot of that name is looked for (`0x00110318`, sorted by name). What the slot
before started is stopped, for each of its calls whose fade is 0 or more (`0x00110118`). The new slot's calls that are due at this frame start:
a call is due from its start frame until its end frame, or for good when the end is below 0.

**A slot's call** makes a sound by its own number in the archive (flag 0x10) or through one of the user's groups: the group's name is looked up
(`0x00110B44`) with the link's two numbers, the ground's material and the option (`docs/sound.md`, "Parameter ranges"). What it is held with
(flag 8), or the call's byte +0x40, decides the rest: a held sound asked for again while it goes is kept going (`0x001108B0`), any other is new
(`0x00110988`).

**The sound of an effect's name** (`0x004A6694`) is the call the group of that name has for the link's two numbers, started in no list.

**Each step** (`0x004A6784`). Each list starts the calls whose start the frames since the last step passed, a held one at every step inside its
frames and, once started, outside them too; a call with flag 1 starts once. A call whose end was passed has its sounds stopped over its fade.
Then every sound that goes steps (`0x004A6E40`): it waits a delay drawn for it, takes a sound object from the link's owner and starts
(`0x004A7058`), and is given its volume, pitch and third value, its own and the call's drawn and combined. One that is over is let go
(`0x004A6DE0`): the object goes back to the owner. That function stops a held sound first only when its second argument is not 0, and the step
gives 0.

**The entries** are the second pool's 256 (0x48 bytes each). A new one takes the next free, looking once round from where the last look
ended (`0x00110FA0`); with all taken the sound is left out. Each gets the next number of a count that skips 0.

**An actor's sound object** (`0x0029788C`) is one of the sound system's, listed with the actor. Its start (`0x0019A4D4`) asks the archive for
the sound's name, lets a placed actor's marks change it or refuse it (`docs/sound.md`, "A placed actor's sounds"), and prepares it; its hold
(`0x0019A364`) goes by the number.

**Never used by the game:** a link made with its byte +0x38 set takes a sound object and makes nothing (`0x004A6848` leaves it 0), and a
filter may stand over the pool (+0x24), which nothing ported makes.

**The test** (`startup_sound_play`, `tests/differential/test_sound_play.py`, `tests/objects/sound_play_read.py`) runs made-up sounds' files with
a made-up sound library, and users from the player's own link file, comparing every library call in order and the links, the entries
and the sound objects.

## Departures

All are FIX (A) in `docs/fixes.md`:

- A particle slot's pointer into a table that wasn't made (no room): the original stores the offset from address 0
  (16 or 24 times the slot's number); ours stores null.
- 0x003F8500 with a negative index writes before the eight words in the original; ours ignores it. The only caller
  gives 0.
- The emitter records' bytes 0x003F35A8 leaves unset: stack leftovers in the original, 0 in ours (step 5 above).
- 0x003E728C does not read whether its inverse (0x00114F58) worked: with a scaled matrix that cannot be inverted it
  carries on with what its stack held there, and ours with 0 (with a cone, the cone's direction in its last row, as in
  the original).
- In the per-frame work, an index past one of our arrays stops ours: a shape past the table, a group past the 64
  lists, more than 25 curves, or a curve target past the 25 animated floats. The original reads or writes whatever
  follows. So does a write through null (an emitter or set not at its list's head with nothing before it, or new
  particles whose list ends before the old head): the original faults.
- A shape with no +0xD4 object, or no system at 0x00716288, and a particle's own set with no system or for an emitter
  whose group is past the 64 lists: the original faults or writes past the lists; ours stops.
- Shapes 10 and 11 with a particle at the very middle of their box (a size of 0), and shape 14 at the middle of its
  rectangle: the original skips making the direction unit length and uses what three (two) VFP registers held (left
  by its set-up or the last particle's start); ours uses 0.
- An effect file read or written past its end (an offset or count past it), a count whose block size wraps past 32
  bits, a repeated color whose size is not a multiple of 16, or a 4-bit texture tiled in place (its work buffer has
  0 bytes): the original reads or writes whatever follows; ours stops. A release that would give the heap a texture
  word the set-up did not tile there, an emitter that is not in its list, or no room for one of the set-up's objects
  or tables: the original frees an address the heap never gave or writes through null; ours stops. A file with no
  sets leaves the resource's +0x18 as the heap's memory was, which its release would free; ours has null there.
- In the drawing, a group past the 64 lists, more than 16 emitters in a set, or an interface camera that is neither of its two: the original
  reads what follows. An emitter, rate, data, camera, projection or singleton that isn't there: it faults. Ours stops at all of them.
- Shapes 5 and 6 reading past the last list's block or the random vectors, a list past the two vector pointers, or
  the vectors before they are made: the original reads what follows (or faults through null); ours stops.

- In what every kind shares: an inverse that failed (`0x00114F58`: a scale of 0) leaves the original with what its stack held, and ours with 0, in
  three of the fields. A texture pattern past its 36 cells, a step past the tables, a color past the two or a writer past the 16: the original
  goes on into what follows; ours stops. So it does at a rate, shader, renderer, list, random vectors or place for commands that isn't there,
  and an emitter begun with no particles: the original faults.
- In the plain particles' draws, a particle with no numbers for its alpha or size where its emitter asks for them, or no place for its commands: the
  original faults; ours stops. The same goes for child particles, for those of an emitter whose kind has none, and for one started with no system or no
  random vectors. A child's pattern past its 32 cells and a trail past its 256 places: the original goes on into what follows; ours stops.
- In the trails: commands past the end of their block, a place past the ring's 256 and a color past the two: the original goes on into what follows; ours stops. A
  particle's set given back, no renderer or no list in it, a ring's emitter with no last particle: the original faults; ours stops. A ribbon through one particle whose emitter
  counts more goes on in the original from what six registers held; ours from 0.
- In the links, a file read past its end, or a group or slot that names a call or value its user doesn't have: the original reads what follows;
  ours stops. Something missing that the original reads through null stops ours too. An effect that did not start has the number 0 in ours; the original
  leaves what a register held there; the callers ported look at the entry first. A list past those a link has, and an emitter past a set's 16: the original reads what follows; ours stops.
- As an effect is lit: with no lights, no singleton at `0x0070A500`, or a color set with no light in it, the original reads through null; ours stops.
- As an effect starts: a file, a group, a kind of emitter or a shader past those there are, a set of more than 16 emitters, one of more than 25 curves, an emitter with no data, no room for the commands
  of a shape: the original goes on in what follows or faults; ours stops. Textures' commands that aren't all in the file are none in ours, and data past the file's end is 0. A call whose +0x30 is
  above 4 is put as its place is; the original goes on with what its stack held. None of the game's are.

## Not ported here

- What sends a GPU block's records (0x0060226C and the GSP request queue under it) and the cache flush: there is no
  GSP on a PC, and the renderer is handed the bytes and the records instead (docs/fixes.md).
