# The render task's set-up

The render task (TaskRender, made by the root task's prepare; its prepare is `0x0014BDE0`) builds the renderer's
singletons before the first frame. docs/startup-world.md, "What TaskRender builds before the first frame", lists the
whole sequence. This page covers the part that is ported: the prepare up to the first file it loads, and what it makes
on the way. The binary has no type names here; the names in the code are ours.

## What the prepare does, as far as it is ported

`0x0014BDE0` (`sead::TaskRender::prepare`, src/game/sead/task_scene.cpp), in order:

1. The word at +0x224 is cleared. When the maker's argument gives a heap (+0x44), it is made current; the heap that
   was current is put back at the end.
2. The render manager is made (`0x00504C5C`, no heap given, so the current heap).
3. Two viewports are made, each in a 0x4C-byte block (`0x0010BAB4`) with the VRAM flag 1: the first over the target
   the framework gives for layer 6, the second for layer 9 (the framework's slot +0x18). They are kept at +0x1B0 and
   +0x1B4. A block that could not be had leaves the word 0 and nothing is built.
4. The manager loads its default shader (`0x00505094`). That load goes through the resource root's load
   (`0x001E1EDC`, ported: docs/native-objects.md, "The resource root's load") to the .bch factory's loader
   (`0x0049A778`, ported: "The factory loader"), which makes the .bch resource and asks the 'any' device to read the
   file. That read (`0x0048C5C0`) is not ported (ALBW-172): the program stops there. What comes after is written but
   not reached:
5. The second singleton is made (`0x002330F8`) and reset (`0x00232CA8`) with the task's second heap (its first when
   there is one root heap), then the third singleton (`0x0012F77C`, not ported).

## The render manager (`0x00504C5C`, 0x118 bytes, at `0x0070BC28`)

src/game/graphics/render_mgr.h. A singleton with sead's disposer (vtable `0x006F8164`). Its constructor (`0x0050547C`):

- registers two resource factories with the resource manager (`0x0048B8B8`): one for "bch" at +0x18 (vtable
  `0x006F6EBC`) and one for "ctpk" at +0x64 (`0x006F6EE4`). Both are sead's direct factory: a disposer, a list node
  and a 32-character extension.
- takes a 0x400-byte command buffer (alignment 0x10) and room for 0x20 records of 28 bytes (alignment 4) from the
  current heap, and starts its command list at +0xB8 (`0x005FF938`, then `0x005FF7F0`). The list is 0x44 bytes; its
  mode word +0x2C starts at 0x300. With no room for either the records are cleared through null and the original
  faults.
- has a lock at +0xFC.

+0x10 and +0x14 are the count and table of the default shader's uniform records, +0xB0 and +0xB4 the shader and the
lookup table it loads.

### The default loads (`0x00505094`, `0x00504D48`)

`0x00505094` loads "Shader/nwh3d_DefaultShader.bch" and then "LUT/common_lut.bch" through `0x00504D48`, with an
argument built on the stack: no path prefix, alignment 0x20, the archive "World", and the bytes 7, 0, 0xF at +0x34.
`0x00504D48` copies two of the argument's bytes to globals (`0x0070BC20`, which starts at 1, and `0x0070BC21`), builds
the resource load argument (the name, the argument's heap twice, 0x80, the manager's "bch" factory, the argument's word
+0x48), keeps the name in `0x0070BC40` while it loads, and calls the resource root's load. That load is where the port
stops: the rest is a separate story.

### The uniform records (`0x0050525C`, `0x005616A0`)

A record is 0x48 bytes: the uniform's number, the uniform, and eight slots of 8 bytes for the names "WrldMtx",
"NormMtx", "UnivReg", "HslGCol", "HslSCol", "HslSDir", "MatAmbi" and "MatDiff". Each slot is looked up in the shader's
symbol table (`0x005616A0`): table 0 or 1 by the slot's first byte; a symbol matches when the name is its start and is
followed by the end or a ".". The symbol's word gives the first and last register (bits 0-7 and 16-23); its bank is
known from the first: below 0x10 kind 1, below 0x70 kind 2 (less 0x10), below 0x78 kind 3 (less 0x70), below 0x88
kind 4 (less 0x78), and none from 0x88. The lookup answers whether the kind is the slot's. The record is stored in the
manager's table at its number, or in the table's first entry when the number is past the count.

## The viewports (`0x0016E5A0`, 0x4C bytes)

src/game/graphics/viewport.h. The base (`0x004A064C`, vtable `0x006F7A20`, 0x18 bytes) is a rectangle of floats and
the device posture byte (`0x00715164`, 1 in the data as loaded). It takes its size from the target: width and height
for postures 0, 3, 4 and 5, swapped for 1 and 2, nothing for 6 and above. The render viewport (vtable `0x006C8904`)
adds:

- +0x20: the area on the target (`0x00580AE8` for its corner, `0x00580C50` for its size), as integers: the corner with a
  signed conversion, the size with an unsigned one.
- +0x30: a scissor: on, the area, and limits from the size (signed).
- the GPU's words for it: ten from `0x00563A5C` (the viewport), four from `0x00563170` (the scissor, its corner clamped
  to the limits less one), padding to 16 bytes, and the end (`0x003CC030`: 1 and 0xF023D). They are written into a
  scratch buffer in .bss (`0x0074F838`) and then either copied into a block of main memory (VRAM flag 0) or put in
  VRAM: 0x40 bytes from the graphics allocator (`0x001B79FC`, alignment 0x10, either bank) and uploaded
  (`0x00504ED0`). +0x18 is the words' address (VRAM rounded up to 16) and +0x1C their count.

The target comes from the framework's slot +0x18. `0x0057F3D0` (GameFrameworkCtr) answers by layer: 2 the bottom
screen's target when the dual-screen method tree manager's byte +0x390 is set, else the top's; 3 and 4 the same by
+0x391; 5 to 7 the top's; 8 to 10 the bottom's; anything else none. The game's framework overrides it (`0x0057FEF0`)
with the top's for 11 to 16. A layer with no target makes the viewport read through null.

### VRAM (`0x001B79FC`)

The graphics allocator works out the room left in its current region of each bank (the cursor rounded up to the
alignment, up for a cursor of 0 or more and down below 0), then picks: preference 0 bank A, else B; 1 B, else A; anything else the
bank with more room, and only that one. When neither fits, a size above 0 comes from main memory (the allocator's
main-memory heap, or the current heap when it has none), and anything else is 0.

### The upload (`0x00504ED0`)

Only for a destination in VRAM (0x1F000000 to 0x1F5FFFFF) and a size above 0. Under the manager's lock, bytes outside
device memory are first copied into a block of their own (alignment 0x10). The rest is the GPU's: a DMA through the
manager's command list, run and waited for under the display state's lock. **FIX (A):** ours hands the bytes to the
renderer (`GpuDriver::uploadToVram`) under the same lock; docs/fixes.md has the row.

## The second singleton (`0x002330F8`, 0xB908 bytes, at `0x0070B928`)

src/game/graphics/holder_2330f8.h. What it holds is not known yet. Two halves of 0x5C1C bytes (`0x002334E0`), each six
slots of 0x10, then a counted array of 48 entries of 0x70 (`0x001B80C0`, each with its own lock) at +0x8C, six more
slots, and a counted array of 320 entries of 0x38 (`0x003A40D0`) at +0x1618. Then six slots of its own and two locks.
The slots' constructor (`0x00421450`) is empty, and most of each entry is left as the heap's memory was.
`0x00232CA8` empties both arrays of both halves and sets the bytes before each count to 1 and 0, with the given heap
current meanwhile.

## The tests

startup_render_setup (tests/differential/test_startup.py, tests/objects/startup_render.py) runs both sides after main
and the framework's run, in a heap of its own under the task manager's: the prepare in heaps with every amount of room
its blocks need (only the stop is compared, since it stops in the load), and each piece on its own with every block it
makes compared byte for byte: the manager, the viewports at every posture and for odd targets (huge, negative and
fractional sizes), the VRAM allocation with full and negative cursors, the second singleton and its reset, and uniform
records over a made-up symbol table. The GPU's part of the upload is skipped on the original's side and logged on both.

## What was found

- The scratch buffer at `0x0074F838` lies past the end of code.bin (0x728000): it is .bss.
- The first survey's run (startup-world.md) never reached `0x0016E5A0`: its heap had no room left for the viewports'
  blocks, so it went straight to the load. With room, both viewports are made and both are uploaded before the load.
- The scissor's clamp subtracts one from a limit that can be the smallest integer (a target over 2^31 wide); the
  original's wraps to the largest. Ours does the same in unsigned arithmetic.
