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
   file (`0x0048C5C0`, docs/file-devices.md). The shader is not a loose file in the dump: it is in the region's
   boot archive, `RegionBoot.szs`, which the start-up mounts as boot record 0 (docs/file-devices.md, "The boot
   archives"). With that record made, the file is found, read and created to its end (docs/bch.md). With no
   archive mounted the load gives null, and the original faults reading the shader's +0xC4 (`0x00505130`); ours
   stops there with that address (FIX (A)). Then a uniform record is made for each of the file's shader records
   (below, "The uniform records") and the lookup table "LUT/common_lut.bch" is loaded the same way.
5. The second singleton is made (`0x002330F8`) and reset (`0x00232CA8`) with the task's second heap (its first when
   there is one root heap), then the third singleton (`0x0012F77C`, below), then the effect system's holder
   (`0x002E38E0`), its set-up (`0x002E2F78`, docs/effects.md, "The holder") and its start (`0x002E32DC`, the effect
   file), then the asset singleton (`0x00272570`, below), then the light singleton (`0x0016B550`, below) with its two
   lights. The next call after it (`0x0050450C`) is not ported: there the port stops.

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
+0x48), keeps the name in `0x0070BC40` while it loads, and calls the resource root's load.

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

## The render singleton (`0x0012F77C`, 0x2C34 bytes, at `0x0070B960`)

src/game/graphics/render_singleton.h, render_cameras.h, state_commands.h. Made once, in the current heap, with sead's
disposer at +4 (vtable `0x006EF5A8`). What it is for is not known yet; it is the renderer's largest object so far.
Its constructor (`0x00132A20`), in order:

1. Three pools: one of 0x200 slots of 8 bytes, linked free in order (+0x5C), and two of 0x200 pointers (+0x1870,
   +0x207C), each a sead array (`0x0010B3EC`). Six lists, a delegate to its own `0x0012FDB4` (+0x30), two
   projections (a frustum `0x00494EC0` and an orthographic one `0x004928E8`) and constants.
2. **The "Culling" thread** (`0x0025EDD0`, 0x90 bytes): priority 0x10, a 0x1000-byte stack, a queue of 0x20
   messages it takes without waiting. It asks for the second processor, but the game may use only the first
   (docs/native-objects.md, "Threads"). Each pass of its loop (`0x0025ED4C`) runs the second
   singleton's culling (`0x00232F40`; docs/bch.md, "The Culling thread") when its byte +0x8C is set, then sleeps a millisecond of the system
   tick (kept at `0x0070B938` the first time, behind the guard `0x0070B934`). Its priority 0x10 is kernel priority
   0x30, the main thread's, so it only runs when main waits.
3. Two locks, after the thread (their place in the heap's list of disposers depends on it).
4. Three times: a stereo camera set (`0x00388254`, 0x80C bytes) and a camera set (`0x0026ED38`, 0x528 bytes). A
   camera set holds a look-at camera (eye (0, 0, 10), target 0, up (0, 1, 0); its matrix `0x0057DAC0`), a perspective
   projection (`0x00498624`: near 1, far 10000, a 45-degree field of view, aspect 4:3), a direct camera
   (`0x0057D9FC`) and a direct projection (`0x00494058`, the identity). A stereo set adds two more direct projections
   and cameras (`0x004956E0`) and its parameters (`0x003E22D4`): zeros except the fifth float of the console's stereo
   camera settings, read once through nn::cfg (the platform layer's, FIX (A)).
5. Three GPU memory objects (`0x002FEA9C`, 0x48 bytes), each built (`0x002FE7B4`) under the display state's lock
   with two blocks of the GPU memory (docs/gfx-memory.md): 0x57000, 0x10000 and 0x8000 bytes, 0x20 records each. With
   no room for the object the original builds it all the same, through null.
6. Four command lists (state_commands.h). Two are built on the stack and uploaded to VRAM together
   (`0x001B79FC` with region 2, then `0x00504ED0`): the fixed commands (`0x003CD000`: 82 words) and a header of
   twelve entries. Two are built from state blocks of its own and copied to the current heap (`0x0058FAAC`, alignment
   0x10, then memcpy `0x0010E3C4`): a blend block's blend and depth commands (`0x00561EB4`, `0x00562488`), and a
   block with depth writes and no color writes (`0x00562488` with the write mask `0x00562280`). Each list is padded
   to 16 bytes and ended (`0x003CC030`).
7. The thread is started and its +0x8C cleared. Last, the delegate is given to the object the engine singleton keeps
   at +0x1C, once that object is checked against a type (`0x00726A44`, the game's framework, AppFramework, made
   once behind the guard `0x00726A40`; the check is its slot +0x00, `0x001333C8`): no engine singleton, a null +0x1C
   or another type faults storing the delegate (`0x001333E8`).

The upload's source is the original's stack (outside device memory), so the upload copies it into a block of its own
first; ours gives the upload the address `0x0FFFF000` for its lists so the same copy happens.

## The asset singleton (`0x00272570`, 0x7CDC bytes, at `0x0070BC60`)

src/game/graphics/asset_singleton.h and scene_env.h. The binary has no type names; ours are named for what they hold.
A singleton with sead's disposer (vtable `0x006EF6BC`), made in the current heap. Its constructor (`0x002738F4`):

1. Two pools of ten 0x620-byte switch environments (`0x00300BE4`, through the array constructor `0x00100118`), at
   +0x28 and +0x3D80, each with its count, room (10) and pointer before it (+0x1C, +0x3D74). The first pool is not
   used by anything ported; the second is the one the "_SW" lists fill.
2. A color block at +0x7AC0 (`0x0016A878`, 0xB8 bytes): four lists of 26, 5, 2 and 5 colors (the table at
   `0x0069C634`), filled by `0x0016A65C` with black, 0xFF808080, 0xFFB39999 and black (the constants `0x808080FF` and
   `0x9999B3FF` with their bytes turned around). The words after it: +0x7CA8 0, +0x7CAC -1, +0x7CB4 1, a third
   count, room 10 and pointer at +0x7CB8, +0x7CD8 0 (the environment that last made an area dark, `0x00270E38`).
3. Three scene environments from the current heap: two of 0x588 bytes (`0x001B8C78`, vtable `0x006CEF1C`) and one
   of 0x5D4 with a name of its own at +0x588 (vtable `0x006E6300`), at +0x10, +0x14 and +0x18. A block that could not
   be had leaves the word 0.
4. The post-effect filter's holder (`0x002701E0`, below), then the environments' file (`0x0027139C`).

### The scene environments (`0x001B8C78`, 0x588 bytes)

An environment holds the names of a scene's model files and its lighting, as one entry of World/Byaml/SceneEnv.byaml
gives them. Its fields are sead's FixedSafeString<64> (vtable `0x006F5C98`) for its name (+0x04), three character
models "ch0" to "ch2" (+0x50), three backgrounds "bg0" to "bg2" (+0x134), two fogs (+0x218), its color set "clr"
(+0x2B0) and post effect "pe" (+0x2FC); four floats of post-effect color "peclr" (+0x348, black at first), the
ambient light "amb" (+0x358), two fixed points "isfixed_ch" and "isfixed" (+0x368), a color block (+0x380), three
floats of "eft" (+0x568), and bytes: "sw"'s three ints and bool (+0x574 to +0x579), the post effect's flags (+0x57A:
1 "no_pe", 2 "peclr"), the fixed points' flags (+0x57B), a "changed" byte set by every key the reader takes (+0x57D),
"follow" (+0x580) and the kind (+0x581): 0 "cmn", 1 "crs", 2 "stg", 3 "obj".

The constructor writes the strings' vtables and ends, the colors, +0x57A, +0x57B and +0x57E (1). The rest is the heap's
memory until the reset (slot +0x00, `0x001B8B1C`) clears it. The reader (slot +0x04, `0x001B8290`) takes one entry:

- with a kind below 0, it first looks for one of the kinds' keys and takes the first it finds;
- "sw": its first int held to -1..5, the next two ints, then a bool; a part missing or of another type is skipped.
- the strings: each copied (at most 63 characters, sead's copy inlined), the fogs only when the kind is not 3 (obj);
- "clr": copied, then the color set it names is read (`0x001B8114`, "The color set" below);
- "amb": three floats, each held to 0..1 (a NaN is kept: the compares are false for it), the fourth part 1. A part
  the list lacks takes the last word the reader put in that stack slot: the first part takes the address of the
  "sw" list when there was one, else 0; each later part takes the part before it.
- "isfixed_ch" and "isfixed": a flag bit each and three floats; then "follow".
- "pe" (its flag cleared and its text emptied first), else "no_pe" (flag 1); "peclr" (flag 2, four floats);
- "eft": three floats, kept only when the third is not 0 (else all three stay 0).

The other two kinds (the named one's slots `0x00387E0C` and `0x00387D10`, the switch one's `0x00300780` and
`0x0030059C`) do the same and read what a dark place has; the switch one also its areas' numbers. Nothing at the start-up reaches them.
docs/startup-world.md, "Where the scene environments' own slots are reached", says where the game does; docs/lighting-setup.md, "A place's light", what for.

### The color set (`0x001B8114`)

With an empty "clr" nothing happens. Otherwise a 0x2800-byte sead::FrameHeap named "tmp" is made at the end
(direction -1) of the resource root's heap (+0x1FA8; the current heap when that is null), with no lock
(`0x004A107C`); "Byaml/ColorSet/" with the name appended (`0x00689928`, a 128-character string) is loaded from
"World" into it (both of the load's heaps, alignment 0x20, the bytes +0x34 to +0x38 7, 4, 0xF, 1, 1), and when the
load gives a file, its root is read into the environment's color block (`0x0016A508`). Then the heap is destroyed
(slot +0x10), the file with it. With no room for the heap, the load runs with no heap and the original then reads the
heap's vtable through null (`0x001B8258`); ours stops there.

The read (`0x0016A508`) first fills the block with its defaults (`0x0016A65C`), then takes the root's lists "mat",
"shd", "sdw" and "damb" (the words at `0x0070B908`) into the block's four lists in order: color k of a list is its
ints 4k to 4k + 3, the low byte of each written to the color's bytes 0 to 3 (so a list of R, G, B, A ints makes the
word 0xAABBGGRR). A list the root lacks, or a part that is missing or not an int, leaves the default there.

### The environments' file (`0x0027139C`)

"Byaml/SceneEnv.byaml" is loaded from the archive "World" through the resource root (alignment 0x20) into +0x7CA8.
Then `0x002715F8` reads its "Common" list into environment 0: the environment (the kind's place, below 3, else the
first) is given the kind, reset and named, and the list's first entry that has the kind's key as an int is read into
it. `0x00271968` does the same for "Common_SW", into the second pool: every matching entry takes the next
environment, which is reset, given the kind and name and its place (+0x582), and read. The player's file has one
"Common" entry (kind "cmn": its models, the color set "cs_common.byaml", an ambient light and "eft") and no
"Common_SW", so the second pool stays empty.

The kind's key is taken from the SafeStrings `0x005C4138` makes at `0x0074F73C`: the kinds' four keys are the last
of fourteen, so a kind from -10 to -1 takes one of the keys before them ("fog1" for -1). Past them the original reads
the words that follow; ours stops (FIX (A), docs/fixes.md). Every caller passes kind 0.

### The post-effect filter (`0x002701E0`, 0x60 bytes, at `0x0070BB80`)

A singleton (disposer vtable `0x006EF6AC`) holding a 0x38-byte filter (`0x0016D9C0`) at +0x10 and the 0x1E000-byte
heap "PEFilter" (`0x0010B954`) at +0x58. The filter makes a 0x58-byte task of its own (cleared, a disposer, a delegate
at +0x24 for its slot +0x08, six 5-byte entries at +0x39), and sets 1.0 at +0x20 and sead's zero vector at +0x28. The
holder then sets up the filter's model "Environment/GlassFilter.bch" (`0x0016CF38`, below) and gives it the color
0xFF, 0xFF, 0x48, 0xFF (the bytes at `0x0070BB88`, which the static initializer `0x005AB0E0` writes, turned around).
With no room for the filter the original sets up a filter at address 0 and faults reading its +0x24 (`0x0016CF54`).

**The set-up** (`0x0016CF38`, `PostEffectFilter::setUp`; its other caller, `0x0027054C`, swaps in the other filters,
PEFilter, PEMorningFog, PEForestFog, PEHildaFilter and PESlitFilter, and is not ported):

1. +0x34 is cleared. A heap of its own from before (+0x24) is destroyed (its slot +0x10) and +0x00, +0x04, +0x0C and
   +0x24 cleared.
2. An ExpHeap "Filter" is made in the heap given (null: the current heap) with size 0, so it takes all the room there
   is (`0x0010B954`), kept at +0x24 and made current. With no room the file goes to the current heap instead.
3. The file is loaded from the archive "World" through the render manager (`0x00504D48`): sead's load argument with
   an empty path, alignment 0x20 and bytes +0x34 to +0x38 7, 0xFF, 0, 1, 1; the name is the path, the heap the new
   one, +0x4C 0. The resource goes to +0x04.
4. An instance of the file's first model (`0x002C2D00`): type 1, mode 1, states of its own, layer 0xF0, the names
   empty. It goes to +0x00; its +0x164 gets bits 0, 16 and 19 (0x90001), its +0x134 0.0. The filter's task is attached
   to its first mesh (`0x004CE68C`), and the instance hidden (`0x004CF478`).
5. The first word of its first material's state words (`0x00584CA8`) is kept at +0x10 and +0x14, and its low 24 bits
   with a flag of 1 in the task's first entry (+0x39, +0x3D).
6. +0x37 is 1 when the path is "Environment/PEMorningFog.bch" (the same text, or a compare of up to 0x40001
   characters). +0x36 is 1 when the first model's user data (its record's +0x94) has a value named "$scroll"
   (`0x00564ABC`); then every material state of the instance gets flags 0x3000. Of the dump's loose World model files
   only PEMorningFog.bch and PEForestFog.bch have user data, and both name it.
7. With animations in the file, an animator for them (0xA8 bytes, below) is made in the current heap with one play
   of each array, each animation put in its table (`0x0016A2A4`), then set up for the instance (`0x0016A02C`); it
   goes to +0x0C. A file with none leaves +0x0C as it was.
8. +0x18 and +0x1C are cleared, +0x20 is 0.0 and +0x35 0; the heap is shrunk to what it uses (its slot +0x14) and the
   current heap restored.

The original reads through null where something is missing: no file (`0x0016D064`), no instance (`0x0016D0C8`), no
task (in `0x004CE68C`), no models when the user data is read (`0x0016D1E4`), no states with "$scroll" (`0x0016D21C`), no
animator (`0x0016A2A8`) and no "Filter" heap at the end (`0x0016D2F4`); ours stops there (FIX (A), docs/fixes.md). A
filter set up again has its heap destroyed: the .bch resource's delete lets its file go (`0x003FD0C8`, docs/bch.md
"Letting a file go"), then the model instance is taken down (`0x004D0A60`, docs/bch.md "Taking an instance down"),
and +0x00, +0x04, +0x0C and +0x24 are cleared before the set-up goes on.

**The animator** (`0x0016A2FC`, src/game/graphics/model_animator; docs/bch.md, "The animator") is the game's general
hold on a model's animations, made by hundreds of its objects; the filter's is the first the start-up makes.

## The light singleton (`0x0016B550`, 0xFAC bytes, at `0x0070BB18`)

src/game/common/object_0070bb18 (`LightSingleton`, its members past the disposer `Object70BB18`) and
src/game/graphics/light_buffers. Made once with sead's disposer (vtable `0x006EF60C`, option 3, kept at `0x0070BB1C`),
in the heap given or the current one; with no room both words are cleared and nothing is made. Its constructor
(`0x0016C9B0`), in order:

- **The buffers' object** (+0x10, 0x6C bytes): its four first words cleared, the identity matrix copied in at +0x10
  (`0x003E2134`'s static at `0x007AF2A4`, made the first time behind its guard word `0x007270F4`), 240.0 and 400.0 at
  +0x48, 0x18000000 at +0x50, 0.0 and 1.0 at +0x58, and +0x60 to +0x7C cleared. +0x54 is never written.
- **The entries' array** (+0x90, sead's ObjArray of 8 over its own slots at +0xA4, 0x38 bytes each, and pointers at
  +0x264): each free slot holds the next. Link's StageIn walks these entries (docs/link.md).
- **Two arrays of color sets** made by `0x00234AA4`: 51 at +0x284 and 6 at +0xDAC (0x38 bytes each: +0x00 zero, +0x08
  to +0x10 the float 0.0, +0x14 0 then three 1s, then two colors (0, 0, 0, 1)). +0x04 is not written here: it is the
  set's number among the 51, which an area's entry gives the sets it takes (`0x001B7960` in `0x001B78E0`, `0x001B7178`
  and `0x001B72A4` in `0x001B7070`): six times the entry's +0x04 and the set's place in the entry.
- **Two objects of vtable `0x006CEEEC`** at +0xEFC and +0xF34 (0x38 bytes: halfwords -1 at +0x04 and +0x06, zeros, 1.0
  at +0x30). Its one slot (`0x001B7980`) gives back the blocks at +0x20 and +0x24.
- +0xF74 and +0xF78 cleared, 1.0, 0.5, 1.0 and 0.85 from +0xF7C, then **two "LightHeap"s** of 0x2800 bytes made in the
  resource root's heap (`0x00712538`'s +0x1FA8, `0x0010B954`) at +0xF8C and +0xF90, and the bytes +0xF94 to +0xFAB.
  With no resource root the original faults reading its heap (`0x0016CC3C`); ours stops there.
- **The buffers' block** (below): its size from `0x003FA02C` for three views, 0x33 lights, four environments and the
  table (0x16248 bytes), from the current heap at 16 (`0x0058FAAC`); laid out by `0x003F9B70`, then the table's commands
  written (`0x003FA6B0`, all its rows empty here).
- **The light set's file**: `cmn_eflight.bch` in the archive `World/Environment/LightSet`, loaded through the render
  manager (`0x00504D48`, "The default loads" above: +0x34 to +0x38 are 7, 4, 0xF, 1, 1, no heap).
- **The two lights**: 0x74 bytes each from the current heap, made by `0x0026FCE8` and set up from the file by
  `0x0026F2F4` (below), kept at +0xF9C. With no room for one, the original sets it up through null and faults at
  `0x0026F300`; ours stops there.
- **The items' array** (+0x7C, sead's ObjArray of 32 items of 0x54 bytes in one block of 0xB00 from the current heap),
  each free slot holding the next; with no room it is left empty.

### The buffers' block (`0x003F9B70`, `0x003FA02C`, `0x003FA4EC`)

The object's parts are laid out in one block from its start, from a 12-byte argument (`LightBufferParams`): views
(+0x00, one less than their count), lights (+0x02), environments (+0x04), extra words for the table's lists (+0x06),
and four flags: the fixed commands (+0x08), their blend (+0x09), the table (+0x0A) and a byte the table keeps (+0x0B).
In order:

- **With the table**: two pairs of lists (each 0xD0 bytes a light plus the extra words rounded up to 16), the rows (256
  bytes a light: eight entries of 0x20, only +0x1C and +0x1D cleared, `0x003FA678`) and two arrays of a pair of
  halfwords a light, all taken one after another from the block's start (`0x003FB500`, aligned to 4); then the table
  itself (0x64 bytes) after them. The table's +0x00 and +0x04 are the rows and their count, +0x08 and +0x28 the pairs
  (each: the halfwords' array and count, the two lists, +0x10 the lists' length in bytes, +0x1C written), +0x48 the
  current pair, +0x4C the byte, +0x50 the extra words.
- **The views** (0x6C bytes each): two bytes cleared, two identity matrices, two 0.0 floats.
- **The lights** (0x278 bytes each): a byte cleared, the lighting state from +0x04 (`0x003CBCDC`: eight 0x2C-byte parts,
  each numbered, and flags; `0x003CBC74`), eight 16-byte parts of -1 from +0x1B4 (`0x003FC2D0`), 0xFF000000 at +0x234
  and zeros to the end.
- **The environments** (0x218 bytes each): five bytes and +0x08 to the end cleared.
- **With the fixed commands** (0x1D0 bytes): a header (+0x0C the commands' place, +0x10 their words; seven parts of 8
  bytes from +0x14), then from its +0x5B rounded down to 16 the commands: the lighting head (`0x003CD350`) and enable
  (`0x003CBC1C`), a combiner (`0x003CD588`, its last stage's first source and operand 0) through `0x00563918`, and a
  default state block (`0x003CBB00`, its cull byte cleared, its blend byte set from +0x09) through each part's writer
  in turn (`0x00561F74`, `0x00561EB4`, `0x00561FF0`, `0x00562530`, `0x00562430`, `0x00561E28`, `0x00562488`,
  `0x00562280`), padded to 16 and ended (`0x003CC030`).

With no block (no room for it) the original lays its parts out from address 0: the first view is skipped (an element at
address 0 is not made) and it faults at its first write, at `0x003F9BD0` with the table (`0x003FA518` with a table of
no lists), else `0x003F9C74`, `0x003F9D0C`, `0x003F9DA8` or `0x003F9DF0` by the first part it has. Ours stops at the
same address (FIX (A)); with nothing at all to write the original keeps small numbers as its parts' places, which ours
cannot hold, and ours stops at `0x003F9B70`.

### The table's commands (`0x003FA6B0`)

For each row, each of its eight entries with +0x1C set writes to both lists of the current pair: the entry's +0x00 (to
the first) and +0x04 (to the second), a register header `0x800F0000 | (0x144 + 0x10 * entry) | n << 20` (n 4 with
+0x1D set, else 1), the halfwords +0x08 and +0x0A, with +0x1D the words +0x0C and +0x10, +0x14 and +0x18, then 0.
A row with nothing written gets 0 at its halfword +2; any other is padded to 16 bytes and ended (`0x003CC030`) in both
lists, and its place (the sum of the rows before it) and its size go to its halfwords. The pair's +0x10 gets the sum
and +0x1C is set.

An entry's words (and each pair's lists and rows) are 3DS addresses the block holds; the original reads and writes
wherever they point. Ours finds them in the block by its size, and one that points outside it (at all, or for the bytes
about to be touched) stops the program at the instruction that would have read or written there (FIX (A),
docs/fixes.md): past the block the bytes are not the original's.

### The two lights (`0x0026FCE8`, 0x74 bytes; `0x0026F2F4`)

src/game/graphics/light_ctrl (`LightCtrl`, `LightList`, `LightInstance`, our names). A light is a state machine of five
states, named in the binary `cState_Sleep`, `cState_FadeIn`, `cState_Loop`, `cState_FadeOut` and `cState_Manual`
(their handlers at `0x0069C664`; no state has an exit handler), over two lists of copies of the light set's lights.
The constructor, in order: two lists of 0x54 bytes from the current heap (`0x00270DFC`: sead's PtrArray over its own
16 places, +0x4C cleared, +0x50 2; with no room the place stays null), +0x08 0xFF, the state machine at +0x0C, +0x44 to
+0x4C sead's `Vector3f::zero` (`0x007A9260`), an array of 4 over +0x5C at +0x50, +0x6C 0.0, +0x70 to +0x73 0, 1, 0, 0;
then the tables (0x50 bytes, `0x0010BA78`, filled with null, faulting at `0x0026FDE4` with no room; the exit table of
0x28, `0x0026FE20`), the five names (`0x0010CEE0`, 0xBC bytes; none with no room, and the first name then faults at
`0x0010BEE4`) and the handlers.

The set-up (`0x0026F2F4`, with the light set's resource, no heap and 0):

- **The first list is filled** (`0x00270C14`): the list keeps the resource (+0x4C), and for each light of the file
  (the contents' +0x3C list, its count the halfword +0x40) whose byte +0x28 has bit 3, the light's two LUT entries are
  looked up (`0x003FD1EC`, below), a 0x70-byte copy is made in the heap (`0x0010CF28`, `0x002FF488`: cleared, its four
  words from +0x30 -1) and added, null too, while the 16 places last; the copy keeps the light at +0x6C and takes its
  0x6C bytes (`0x0010E3C4`). A light of kind (+0x28) 0xA or 0xB sets the list's bit 2; the list's bit 0 is set at the
  end. With no room for a copy the original writes +0x6C through null (`0x00270CC0`).
- **The sixteen effects' lights are found by name**: +0x30 to +0x3F first -1, then for each name of the table at
  `0x0070BA58` (sead SafeStrings made by the static initializer `0x005C3F70`: hit_swordA, hit_swordB, rebound_swordA,
  rebound_swordB, rebound_shield, hit_stamp, getevent_normal, rodfire, rodfire_snow, kandelaar, rodfire, treasurebox,
  treasurebox, rodfireball, rodfireball_snow, flash) the index of the first copy whose name (its word +0) is the same
  text. A name not found takes index 0, the file's first light.
- **The words at `0x0070BA40`**: the +0x54 and +0x58 of effect 7's light (the first "rodfire"). With the first list
  empty the original reads them through null (`0x0026F45C`).
- **The second list** is emptied (`0x00270BF8`) and given one copy of the first list's first light (`0x00270B6C`, its
  +0x6C that copy; with no room the original writes +0x6C through null, `0x00270BCC`), with +0x29 set, and its bit 0
  cleared.
- **State 0 is entered** (`0x00660BA4`, the light's change of state): Sleep's enter (`0x0026F78C`) sets +0x08 to 0xFF,
  clears +0x40 and the second list's copy's +0x29, fades that copy (`0x002FF068`, below) toward effect 0's light with
  `take` and 1.0, and sets +0x71 to 1 and +0x6C to 0.0. Then +0x70 is set to 1.

**A light's LUT entries** (`0x003FD1EC`, with the render manager's LUT file, `0x0070BC28`'s +0xB4): each of +0x4C and
+0x50, when it is 0 and its table's name (+0x5C, +0x64) and its sampler's (+0x60, +0x68) are set, is looked up as a
material's are: the table by name among the LUT file's (`0x00564ABC`; not found, the word stays and the result gets
0x80000020), then the table's entries (16 bytes each, from its word +0 for its count +4) for the sampler's name at +0x0C
(`0x0010FBAC`): the entry, or 0. Its result is not used.

**The fade** (`0x002FF068`, a copy, a light, `take` and t): each of the copy's twelve color bytes (+0x30 to +0x32, +0x34
to +0x36, +0x38 to +0x3A, +0x3C to +0x3E, in the order +0x34, +0x30, +0x38, +0x3C) becomes `c + -c * t` converted to
an integer and held to 0 to 255: the light's colors are not read, so the copy fades toward black by t. For kinds 0xA
and 0xB, +0x54 and +0x58 are the light's (`take`) or moved toward the light's by t, and +0x4C is the light's. For kinds
9 and 0xB, the direction (+0x40 to +0x48) is moved toward the light's by t and made unit length (`1 / sqrt` of the
squares' sum, added in order).

The light set at start-up (cmn_eflight.bch): 14 lights with bit 3 (whether it has others not checked), all of kind 0xA
with +0x29 set, every one bound to the same LUT entry; every effect's name is found. The states' handlers run in the
lights' step ("The two lights' step", below).

## The primitive renderer (`0x00494F60`, 0x54 bytes, at `0x00715190`)

sead's PrimitiveRenderer, made by the root task's prepare (`0x004ECA48`, at `0x004ECD0C`), not by the render task;
src/game/graphics/primitive_renderer.cpp. The 0x54-byte singleton holds its own disposer (+0x00, which frees the
implementation), its singleton disposer (+0x10, made first), the implementation (+0x20) and a 3x4 identity matrix
(+0x24). Its prepare (`0x004950E8`, at `0x004ECD2C`) makes the 0x48F4-byte implementation (sead's
PrimitiveRendererCTR, vtable `0x006F6DBC`) and runs its slot +4 (`0x00496958`): the file
`World/Shader/primitive_renderer_ctr.bsm` read (alignment 0x20, the heap given made current; the bytes are never given
back), then slot 0 (`0x004970E8`) on them:

1. A 0x128E8-byte shader object (docs/shader.md, "The SDK's larger shader object") is made from the heap's end.
2. It is set up for vertex shader 0 alone; nine names are bound (wvp, user, color0, color1, uv_src, uv_size, Vertex,
   TexCoord0, ColorRate), and its commands are written into the heap's largest block, which is then cut to them
   (+0x04 the block, +0x08 the words).
3. The same with geometry shader 1, and dmp_Line.width bound in it (+0x54, +0x58).
4. The meshes (`0x00497378` to `0x004978B8`, below).
5. The units' and combiners' last values, then the shader object is freed.

With the game's file the two lists are cut to fixed sizes, and they stay in the heap: every later block's address
depends on them, which is why the commands are written natively here and not behind the GPU driver. A file the dump
lacks gives null, which the original reads as a binary and faults on (`0x003CC53C`); ours stops there.

### The primitive renderer's meshes

Nine meshes (0x7AC bytes each: an attribute object, an index list, then three arrays) and four index lists, all made
in the heap the prepare was given, in this order. Each mesh's arrays (`0x00496C18`) are its positions (three floats a
vertex), texture coordinates (two) and color rates (one), then its indices (16 bits each); the shader reads them as
Vertex, TexCoord0 and ColorRate. Its vertices are made on the stack by a table function (src/game/graphics/
primitive_util.cpp, sead's PrimitiveRendererUtil), 0x24 bytes each (position, texture coordinates, a color of which
only the first value is kept), then copied into the arrays (`0x00496DE4`), which are flushed for the GPU and bound to
the shapes' symbols.

| Where | What | Vertices | Indices | Table |
|---|---|---|---|---|
| +0x32C | quad, 1 by 1 | 4 | 6 | `0x004989EC`, made once at `0x0074F8B8` |
| +0xAD8 | line, x from -0.5 to 0.5 (`0x00496CCC`, the lines' symbols) | 2 | 2 | written in place |
| +0x38E0 | the quad's outline: 0, 1, 3, 2, 0 | | 5 | |
| +0x38F0 | the cube's edges as one strip (`0x00496FEC`) | | 17 | |
| +0x1284 | cube, 1 on a side | 8 | 36 | `0x00498700`, made once at `0x0074F948` |
| +0x1A30 | sphere, 8 slices by 4 rings | 34 | 192 | `0x00498B18` |
| +0x21DC | sphere, 16 slices by 8 rings | 130 | 768 | `0x00498B18` |
| +0x2988 | circle (disk), 16 sides | 17 | 48 | `0x004988D4` |
| +0x3134 | circle, 32 sides | 33 | 96 | `0x004988D4` |
| +0x3900 | the 16-sided circle's outline: 0 to 15, 0 | | 17 | |
| +0x3910 | the 32-sided circle's outline: 0 to 31, 0 | | 33 | |
| +0x3920 | cylinder, 16 sides | 34 | 192 | `0x00498E5C` |
| +0x40CC | cylinder, 32 sides | 66 | 384 | `0x00498E5C` |

The quad's and cube's tables are function statics: made on the first call under a C library guard word each
(`0x0070BD28`, `0x0070BD2C`, set as the table is made and never released), then copied out on every call. The sphere
turns every other ring by half a slice. The shapes are a unit across, centered on 0. The color rate is 1 at the
cylinder's bottom and the sphere's south pole, 0 at the top, so a shader can blend two colors along it.

The filler flushes 16 bytes for each color rate (`0x00496E90`), four times the array: the flush runs on into the blocks
after it, as ours does, since they are in the same heap. With no room for a mesh's positions, texture coordinates or
color rates, the original writes through null in the filler (`0x00496E2C`, `0x00496E48`, `0x00496E68`) and ours stops
there; with no room for its indices the tables skip them, and the null list is flushed and its address taken.

`startup_primitive_renderer` (tests/differential/test_primitive_renderer.py) runs this on both sides with the dump's
file: the blocks made byte for byte (the lists word for word, every mesh's arrays and index lists), the two tables
made once and their guards, the heaps' trees after the shader object is freed, the disposers' destruction, and the
stops when the heap has no room (among them four in the meshes). `primitive_util` (tests/differential/
test_primitive_util.py) runs the table functions on their own for the renderer's counts and others (none, one,
negative, drawn), with and without their vertices and indices, every byte written compared bit for bit.

## After the asset singleton (start-up C)

The prepare's next calls, from `0x0014BF2C` (docs/startup-world.md, "Start-up C"):

1. The camera holder (`0x0050450C`, below).
2. The camera holder's +0x10 is pointed at the light singleton's +0x10 (the singleton at `0x0070BB18`, start-up A).
3. The shader holder (`0x002C2574`, below).
4. "ActorCommon.szs" mounted as boot record 2 (`0x001E06D0`), and group 0's model files loaded (`0x002610A0`,
   docs/actors.md, "Loading the model files").
5. The shadow shapes (`0x001B8DCC`, below), then `0x002C3034`.

### The camera holder (`0x0050450C`, 0x718 bytes, at `0x0070B9E8`)

src/game/graphics/holder_50450c. Made once (the current heap when none is given; null with no room), its singleton
disposer at +0x00 (vtable `0x006F8154`). Its constructor `0x00504698`:

| Offset | What |
|---|---|
| +0x010 | 0; the prepare points it at the light singleton's +0x10 (`0x0014BF4C`) |
| +0x014 to +0x053 | not written |
| +0x054 | a sead::FixedObjArray of 10 entries of 0x94 bytes: the array (+0x54), its free list's head and buffer, the slots at +0x068, each naming the next, then the 10 pointers at +0x630 |
| +0x658 | 0 |
| +0x65C | a perspective projection (`0x00498564`): near 0.2, far 5000, a field of view of 0.349 (20 degrees), aspect 5:3 |
| +0x714 | 0 |

The projection's two matrices are copied from a temporary on the constructor's stack, which the original never fills
there: the test leaves those 0x80 bytes out. What the entries hold is not known: nothing in the start-up makes one.

### The shader holder (`0x002C2574`, 0x37CA0 bytes, at `0x0070BA08`)

src/game/graphics/shader_holder. Made the same way (disposer vtable `0x006EF724`). Its constructor `0x002C2610`
loads "Shader/gr_default_shader.shbin" from the "World" archive (boot record 0, so the region's RegionBoot.szs; b36
0xF, as the render manager's defaults) and copies its bytes into a block of the current heap (`0x0010BA78`, +0x10).
From the copy it sets up three nn::gr shader objects (`0x003CC530`, 0x128E8 bytes each at +0x14, for vertex shaders 0,
1 and 2) and binds "user", "proj" and "view" in the second (`0x00562DFC`, +0x37ADC). Then:

| Offset | What |
|---|---|
| +0x37ACC | 0, 0, 0xF0, 0x140 |
| +0x37AF4 | three empty sead::FixedPtrArrays of 4 (`0x00688BD4`) |
| +0x37B48 | the first command list in VRAM: its address and words |
| +0x37B50 | the three shaders' lists |
| +0x37B68 | a draw item (vtable `0x006EF6EC`), layer 0xF1 |
| +0x37BF8 | a draw item (vtable `0x006EF708`), layer 0xF1, +0x88 0, +0x89 1 |
| +0x37C88 | 18 bytes of 0 |

The lists are built one after another in 0x1000 bytes of its stack: first the fixed state (`0x003CBF44`, with the
defaults `0x003CBA44` and start-up A's lighting commands) and the first shader's full load (`0x00562B24`), then each
shader's switch (`0x00562F64`, its fixed part asked for), each padded so its two end words finish a 16-byte line and
ended (`0x003CC030`). VRAM is asked for all of them (`0x001B79FC`, alignment 0x10, kind 2), each list's address is
the last one's end rounded up to 16, and they are uploaded together (`0x00504ED0`).

The two draw items share a base with the model instances' meshes: `DrawItem` (src/game/graphics/draw_item.h), its
constructor inlined in `0x001712B4` and `0x002C2610`.

With no room for the holder it is null; with room for it but not the copy, the original copies the file into null
(`0x0010E4D8`) and ours stops there; with no file it reads its size through null (`0x002C2948`). Lists past the
0x1000 bytes would run over the original's stack: ours stops (FIX (A)), and the dump's file never comes near.

### The shadow shapes (`0x001B8DCC`, 0x154 bytes, at `0x0070BCD0`)

src/game/graphics/shadow_shapes. Made the same way (disposer vtable `0x006EF64C`), then set up (`0x001B8EDC`) before
its pointer is kept. It loads "Actor/ShadowCmn.bch" from "World" (boot record 2, so ActorCommon.szs; b36 0xF) and
looks its models up by name (`0x00533400`, each name made in a FormatFixedSafeString<32>, `0x006896BC`). The names
come from eight SafeStrings the static initializer `0x005CDBA8` sets at `0x0074F7E8`: cone, pyramid, cube, cylinder,
ShadowBoomerang, KnucleMaster, Togegoma, DeguRock. Only the first five are read here: the cone as "cone_f" and
"cone_b", the others by their own names. The file holds seven models: cone_b, cone_f, cube, cylinder, plane, pyramid
and ShadowBoomerang.

| Offset | What |
|---|---|
| +0x010 | the five shapes' models (cone_f first); the last three words stay 0 |
| +0x030, +0x034 | cone_f and cone_b |
| +0x038 | for each of the five, 0x1C bytes: the address of its model's box (+0xE0, the least corner then the most), the box's center and its half extents, each (a + b) or (b - a) times 0.5 |
| +0x118 | two sead::OffsetLists, offset 0x10 (`0x006874D4`, then the offset set) |
| +0x138 | an instance of "plane" (type 1, its own states, layer 0xC4, then slot +0x10 with 0x72, hidden) |
| +0x13C | a second, sharing the first's model and states, the same, and each of its meshes' +0x89 set to 1 (`0x004D0134`) |
| +0x140 | four draw items (0x98 bytes, vtable `0x006EF508`, `0x005189DC`) from the current heap: cone_f and cone_b each twice, the cone_f ones layer 0x70 and the cone_b ones 0x71, the second two with +0x89 set; each holds the singleton (+0x8C) and its model (+0x90) |
| +0x150 | 1 once set up |

Each instance's first material gets flag 0x800. With no room for a draw item its word stays 0. A shape the file
lacks would have its box read through null (`0x001B900C`); ours stops there (FIX (A)).

## After the shadow shapes (start-up D)

The prepare's next two calls, after the shadow shapes (docs/startup-world.md, "Start-up D"): the screen buffer holder
(`0x002C3034`, below) and the message manager (`0x004AE0E0`, docs/messages.md, "The message manager at start-up").
Then start-up E's and F's: the font holder (`0x0013B418`) and its fonts (`0x0013B020`, given the task's first heap),
the pause menu's holder (`0x004AB4D0`), the singleton at `0x0070B850` (`0x001664CC`), the layout singleton
(`0x00503BE4`) and its set-up (`0x00503A8C`), and the game UI's singleton (`0x0012DF9C`). None is conditional; the
calls from `0x0014BF28` to `0x0014C008` take no heap but the fonts'. The next, `0x0012D18C`, is start-up G-b's
(docs/startup-world.md); start-up H's part runs from there to the prepare's end (below). With the prepare whole, the
start-up goes on into the game's frame, through the render task's first calc ("The calc" below) and the root task's
(docs/startup-world.md, "The root task's step"), draws the top screen, the right eye's picture and the bottom
screen, and goes on. With no save it runs 182 whole frames, the first scene's 151 and the 31 of the fade that ends
it, and stops in the next, once the title is made, at the first thing it makes of the world, the lights (`0x00271494`, not ported;
startup_main_loop).

With no room for the camera holder, the original stores the light singleton's buffers through null (`0x0014BF4C`); with
no light singleton it stores 0x10 there, null's +0x10, where ours stores null. With no layout singleton, its set-up
registers its factory from null's +0x120 and faults reading +0x24 of it (`0x0048B8CC`); with no resource root,
`0x001E06D0` faults at its first read through it (`0x001E0750`). Ours stops at each (docs/fixes.md).

The tests' harness runs the static initializers these calls read before main, as the 3DS does
(`startup_render.prepare_statics`: the actors' profiles and names, the shadow shapes' names, the pause menu's statics).
What C to H made is compared ('rpwire', startup_render_setup), each piece as that singleton's own op
compares it, so a wrong argument from the prepare (the boot record's index, the group, the fonts' heap) shows.

### The screen buffer holder (`0x002C3034`, 0x28 bytes, at `0x0070BBD8`)

src/game/graphics/holder_2c3034. Made once (the current heap when none is given; null with no room), its singleton
disposer at +0x00 (vtable `0x006EF734`). The name is ours: it holds a 240 by 400 buffer of two bytes a pixel, the top
screen's size. It is the depth buffer of the pictures in its list that have none of their own (`0x002C3098`;
docs/startup-world.md, "The picture under the world"). Its constructor `0x002C3304`:

| Offset | What |
|---|---|
| +0x10 | an empty sead::ListImpl |
| +0x1C | VRAM from the graphics allocator (slot +0x08: kind 0x30000, 0x101, 0, the width times 2 times the height) |
| +0x20 | a copy of its command list, from the current heap (`0x0058FAAC`, alignment 0x10) |
| +0x24 | the list's words |

The width and height are statics beside the singleton's two words, which the static initializer `0x005CDB6C` sets
before `main`: `0x0070BBE0` and `0x0070BBE4` -1, `0x0070BBE8` and `0x0070BBEC` 0, `0x0070BBF0` 0xF0 and `0x0070BBF4`
0x190. The tests' harness runs that initializer with the others.

The list is built in 0x584 bytes of the constructor's stack: the fixed commands with value 3 (`0x003CB2E0`, which
enters `0x003CB2EC`, the same code as `0x003CD000`), 0 written to the registers 0x201 and 0x202, a 0x98-byte run of
zeros whose second word is 0x823F0203, twelve six-word entries (the entry's number, 0x803F0232, then zeros), zero words
to a multiple of 16 bytes counted with 8 more (as the shader holder's lists), and the end (`0x003CC030`). What the
registers set is not checked.

With no graphics allocator the original reads its slot through null (`0x002C335C`); with no room for the copy it
copies the list into null (faulting in the copy). Ours stops at both (FIX (A)).

## The prepare's end (start-up H)

After `0x0012D18C` the prepare (`0x0014C014` on) makes:

1. The singleton at `0x0070A500` (`0x004C8E10`, with no heap) and its set-up (`0x004C870C`, given the task's first
   heap), below.
2. The task's +0x1C0: an ExpHeap named "CaptureFader" of `0x003239BC`'s size (0x140294 bytes) in the task's first heap,
   from its top (`0x0010B954`).
3. The fader set at `0x00712450` (`0x0014A250`, with no heap) and its 15 tasks (`0x0014A168`), each made by the task
   manager under the render task.
4. +0x214 to +0x220 cleared, then the current heap put back when the prepare changed it.

The names of what follows are ours: the binary keeps the tasks' names as texts but no type names.

### The root task's slots

The task manager enters the root task (`0x0049F7D4`) once its prepare is done, through its base's slots
(src/game/sead/task_scene.cpp, `Task105C7C`). It has two method tree nodes: its calc node (+0x6C) and its draw node
(+0xBC).

| Slot | Function | What |
|---|---|---|
| +0x3C | `0x0049B800` | the calc node put in the method tree as kind 0 when its +0x61 is 0; else last under the parent task's node for 1, or as kind 1 with no parent |
| +0x40 | `0x0049B88C` | the draw node as kind 2; else first under the parent's node for 3, or as kind 3 |
| +0x10, +0x14 | `0x0049B968`, `0x0049B9D0` | the calc or the draw node's pause flag, 1 when paused |
| +0x44, +0x48 | `0x0049B918`, `0x0049B920` | the calc or the draw node out of its tree |
| +0x50 | `0x0049B928` | the calc node for 0 and 1, the draw node for 2 to 4, else none |

Kinds 2 to 4 go to the front of their parent's children (`0x00490AB8`), so the last one put in is called first; the
other kinds go to the back (`0x00490A18`). `startup_root_slots` runs them.

### A fader's calc

A fader is a `sead::Task` (src/game/sead/task.cpp) that covers the screen, changes one scene task for another and
uncovers it. It keeps the task it fades from (+0x70), the request it makes (+0x74), the task it fades to (+0xF4) and
a slot (+0xF8) told of that task once it runs (`0x0048D934`). Each frame its slot +0x60 (`0x0048DBB0`) counts its step
(+0x1D4) and works out how much of the screen is covered (+0x1E4: up to 1 as it fades out, 1 while it waits, down to 0 as
it fades in), and its calc (`0x0048DD08`) acts when the step passes a limit:

| +0x1E9 | Meaning | Past the limit |
|---|---|---|
| 0 | idle | |
| 1 | fading out, to +0x1D8 | the change below is made and the wait starts |
| 2 | covered, to +0x1DC | once +0x1E8 says the new task is there, the fade in starts |
| 3 | fading in, to +0x1E0 | idle again, detached, and bit 0 of both tasks' +0x30 cleared |

A fader can have a part of its own in this: slot +0x58, each step counted, and slot +0x5C, told 2 at the fade out's first
step, 3 when it is over, 0 as the fade in starts and 1 when that is over. In `sead::Task` both do nothing (`0x0048DD04`,
`0x0048D8C8`). Of the set's 15:

| Faders | +0x58 | +0x5C |
|---|---|---|
| 0, "LoadingFader" | - | `0x0012C6C4`: its icon brought in once the screen is covered, sent out as the fade in starts |
| 14, "BootLoadFader" | `0x0034B58C`: once the next task is there, the wait held until the start-up's icon (the game UI's +0x1848) has come in and gone again | `0x0034B4F0`: that icon let go of as the fade in starts, and its archive with it (`0x00503970`) |
| 7 to 10, "MosaicFader" | `0x003AF0BC`, not ported | `0x003AEEB4`, `0x003C4950`, `0x003C1FC4`, `0x00429D40`, not ported |
| 4, 11 and 13, over a picture of the screen | `0x003BC2A8` | `0x003BBBD4`: "The capture faders", below |
| the rest | - | - |

The mosaic ones' capture has four functions of its own too (`0x002FE1B4`, `0x002FE3D0`, `0x002FE2DC`, `0x002FE0A4`), and every
fader has its own slot +0x18 (`0x0048D8CC`): not ported, each stops at its own address. `startup_fader_step` runs all of this.

When the first scene is made the game's engine object is told (`0x0014A9B4`), and it takes the render task's calc out of the
method tree and puts it back last (`0x0049F76C`, which runs on into `0x0049F790`), so each frame the scene is stepped before
the render task. `startup_first_scene_whole` compares the trees there.

What the change is, by +0x6C: 1 kills the old task and asks for the new one; 2 pauses the old and lets the new run;
3 pauses the old; 4 kills the old task and goes back to the one it was made under; 0 and 5 do nothing here.

In way 4 with a task to go back to (+0xF4) further up than the old one's parent, the original kills that parent and
then reads its parent from it. The kill has just cleared that link, so it goes on with null and crashes. Ours stops
there with the original's fault.

`0x0048D9D0` starts a fader from the middle: the screen covered at once, its task asked for, nothing faded from. The
first scene is asked for this way (`0x0049DBDC`, when the request names a fader). `0x0014A354` picks a fader of the
set for that: none while any of the 15 is busy, else the one asked for with its steps set (its slot +0x68). For the
13th, FaderNone, it gives none, so its caller fades nothing.

`0x0014A354` takes any place and reads past the set for one above 14; ours stops there (FIX (A)).

`startup_fader_calc` and `startup_fader_set` run these with tasks made up of FaderNone. It also stands in for the
three faders whose layouts are not ported.

### The capture faders

Three faders show the last picture of the screen on a model of its own while the scene behind it is changed (`CaptureFader`,
src/game/common/fader_tasks.h):

| Fader | Its model | How it moves |
|---|---|---|
| 11, "CapFader_UraOmote": Link through a fissure | SlitChange.bch | the material's animations "inL" and "inR" as the fade out begins, "outL" and "outR" as the fade in does. The byte at `0x007128A8`, which Link's machine writes, picks the side |
| 4, "LoadingFader": into a battle | BattleChange.bch | the skeletal and the material animation "BattleChange", both going round over 80 frames |
| 13, "LoadingFaderBattleOut": out of it | the same | the same |

**As the fade out begins** (`0x003BBBD4`, step 2) the fader asks its capture for the screens' pictures and makes the model in the capture's own heap, which
is then shrunk to what is used. So the next capture frees both. For each eye it makes twelve words of commands that set texture 0 to that eye's
picture: 0x100 by 0x200 in RGB565, with no smaller sizes. Each has its own numbers for the model and how it moves:

- The slit's (`0x003BB774`) sets how long the fader takes from the model's file: the fade out as many frames as "inL", the wait 2, the fade in
  twice "outL". All four last 15 frames.
- The battle's two (`0x003A9E64`, `0x003BC468`, the same code twice) keep the fader's own numbers.

**Each frame** (`0x003BC2A8`) the capture's state steps. Once the pictures are there the eyes are made from the interface's camera and the fader does its
own step. The slit's (`0x003BBADC`) steps its animation; in the fade in it holds the animation at its start until half of the screen is to be seen. The
battle's leave out what is behind the picture: `0x003BC5B4` the whole world, which stands still too, and `0x003AA040` the world's first layer. The
fade in's start gives it back.

**The cover** (`0x003BB8EC`) puts the eye's twelve words in the model's first material as its texture and draws the model alone with the interface's eyes
(`RenderSingleton::drawAlone`), scaled 4000 times. The battle's animations step as the left eye is drawn, and the right eye shows the model where
that left it.

The loading fader has a state machine for what its scene shows meanwhile. Its first state (`0x003AA098`) waits for the picture to stand still, and its
last (`0x003AA2D4`) lets the scene go on. The four between (`0x003AA594`, `0x003AA104`, `0x003A9FB0`, `0x003AA130`, `0x003A9FF8`, with `0x003AA080`
and `0x003AA540`) are not ported, and each stops at its own address.

`startup_capture_made` and `startup_capture_drawn` compare all of this with the original's, with the game's own two models; `picture_fades` shows a
picture taken by our renderer's record (docs/renderer.md).

### The first scene

The root task's enter asks for the game's first scene (`0x0014ADB4`, `EngineSingleton::startFirstScene`): the task
"TaskFileFormatCheck" (factory `0x00688458`, constructor `0x0037B310`, 0xE4 bytes; src/game/common/scene_tasks.cpp), with
the fader set's first fader when the set is free, and the engine's first listener (+0x10B0) told of it.

Its base (`0x0025D9E8`) is a scene's task: the audio task's base with four slots of its own (+0x5C to +0x68) that its
prepare, enter, method and exit call. The task keeps 6 and 0xFFFF at +0xBC and +0xBE and a state machine at +0xC0. Making
it sets the engine's +0x25 to 1 and the +0x16 of the singleton at `0x00712588`.

| State | Enter | Each frame |
|---|---|---|
| cState_Wait | `0x0037B080` | `0x0037B2B8` |
| cState_Preparing | `0x0037B224` | `0x0037B124` |
| cState_Prepared | `0x0037B1F4` | `0x0037B0AC` |
| cState_Ask | `0x0037AFC4` | `0x0037B254` |
| cState_Confirm | `0x0037B1C0` | `0x0037AF34` |
| cState_DeleteStart | `0x0037B234` | `0x0037B174` |
| cState_Deleting | `0x0037B1F0` | `0x0037B054` |
| cState_Deleted | `0x0037B1E0` | `0x0037AF94` |
| cState_DeleteEnd | `0x0037B214` | `0x0037B0E8` |

None has an exit. Deleting's enter does nothing. docs/first-scene.md, "The questions", has what the others do.

What the task does, through its base:

- **Prepare** (`0x0025D9A0`): the resource root's scene slot opened anew with three heaps in it, the render singleton
  started again, the scene's own prepare, then the task's heap shrunk to what it holds. The scene's own
  (`0x0037AFFC`) makes the StreetPass object (docs/streetpass.md) and the message window (below), then goes to Wait.
- **Enter** (`0x0025D994`): the save data opened (docs/saves.md, "The status"), and the top screen's second mode set.
- **Each frame** (`0x0025D920`): the state's handler. Wait lets six frames pass, then asks for the next scene each frame.
- **The next scene asked for** (`0x0014ABEC`, `0x0014AA1C`): refused with no current scene, with no fader free, or
  with a flag of the object at `0x00709DF8` set. Else the manager is asked to fade from this task to the new one.
- **Exit** (`0x0025D92C`): the effects cleared, the resource root's scene slot closed.

**Where it stops.** The whole start runs the scene until it asks for the next one and tells the sound system (docs/sound.md,
"A scene change"). The next scene's fader ("BootLoadFader") then fades out over 31 frames, the first scene goes with everything it made
(docs/first-scene.md, "The scene goes"), and the title is made on the next frame, up to the first thing it makes of the world
(`0x00271494`; docs/title-scene.md, "Where it stops"). A scene that formats the archive because its description is wrong empties the
StreetPass box after the format (`0x00152220`, docs/streetpass.md) and goes on.

The tests: `startup_first_scene` compares the task as it is made and the request; `startup_first_scene_slots` the prepare,
the exit and what they and the request for the next scene call; `startup_first_scene_start` a scene past its prepare,
the saves at work behind it; `startup_first_scene_whole` the scene as the game makes it after the whole start, for every
kind of save in docs/first-scene.md's first table. The fader that brings the scene in must finish before the scene can
ask for the next one: 151 frames, the start-up's loading icon coming in meanwhile. The test steps the fader and the two
loading icons by themselves; the game UI's whole frame is in startup_calc_input's frames of the scene.

### The message window

src/game/common/message_window. The object at `0x00714248` (`0x002DF790`) holds one window for the game's own messages,
made by `0x004B9930` and hidden. The windows are three classes, each built on the one before:

| Class | Size | Constructor | What it adds |
|---|---|---|---|
| the base | 0xE4 | `0x00441330` | the layout, its text box "T_3lines_00", the message's text (0x400 bytes and four inner ones of 0x80), the arrow for more text, a machine of six states |
| the window | 0x164 | `0x00488234` | one of ten layouts by its kind, four buttons "L_Btn_00" to "L_Btn_03", a machine of six states |
| the system's | 0x164 | `0x0047353C` | the layout "Cm_MessageWindowSystemT", its save icons shown by the kind of room Link is in |

- A button's step while it shows (`0x004258DC`) is its machine's: the state's handler, the frames counted, and the count told to a
  logger when there is one (`0x00352210`). In a hidden window each button stays in Idle, whose handler does nothing.
- Each button and the arrow is a node of its own over a **part** of the window's layout (`0x00168100`): it draws and steps
  nothing by itself (flag 0x10), the window's layout does.
- A node under another (`0x004B948C`) takes the next level of its parent's list and is sorted by it, and so does its input
  object, one with a level already keeping it.
- The text's pane hangs under one of the window's three places, N_PosT_00, N_PosC_00 or N_PosB_00 (`0x00487AFC`).
- The text boxes made with the window's layout keep no draw commands until the whole window is made (`0x0070B878`).

Showing it, its message, its buttons' choices and its closing: docs/first-scene.md, "The questions". `startup_message_window` compares every block of the window, for each of
the ten kinds and the system's.

What the states do, and what the game checks, asks and deletes in a save here: docs/first-scene.md.

### The singleton at `0x0070A500` (0x29C bytes)

src/game/common/object_0070a500. Its singleton disposer is at +0x00 (vtable `0x006F8070`). Its constructor, inlined in
the maker, sets +0x28 to a vtable (`0x006E36FC`), an empty list at +0x3C, and an array at +0x48 over 0x18 slots of 0x18
bytes at +0x58. Each slot (`0x004C86E8`) has three 0.0 floats and a 1.0. +0x298 is cleared.

Its set-up makes, from the current heap (the lists' pairs too) except where a heap is named:

| Offset | What |
|---|---|
| +0x10 | a pool (`0x004A3B28`, 0x40 bytes, vtable `0x006F7E40`). It holds 300 entries of 0x40 bytes (`0x004A3734`) and a set of 16 words (`0x004A2704`), both from the heap given. It also keeps the effect holder's system (its +0x10). |
| +0x14 | a name list of 12 (`0x004A261C`): the pause groups "Default", "Join_Dark", "NoJoin_NoDark", "Join_NoDark", "StopSword", "PostEffect", "LayoutTop", "LayoutBtm", "OnlyGetPause", "PlayerJoin_Dark", "PlayerJoin_NoDark", "StopWallIn", numbered 0 to 11. The pool keeps it at its +0x28. |
| +0x18, +0x34 | the 25 ground materials ("Default", "Ground", "Soil" ... "Close2", from the table at `0x00709B0C` through `0x004B070C`), in a list looked up by name (`0x004A25E4`) and one looked up by number (`0x004A6C60`) |
| +0x1C, +0x38 | "Option_0" to "Option_9", the same two ways, from the SafeStrings the static initializer `0x0059A5F8` makes at `0x00735DE4` |
| +0x20 | the 64 light settings' names (`0x00120024`): "FieldLight", "FieldDark" ... "Dummy64", made on the first call behind the guard `0x00709E18` |
| +0x24 | a 4-byte object (vtable `0x006D2490`), which the pool also keeps at its +0x38: asked and told of as effects start and step (docs/effects.md, "An effect started") |
| +0x30 | a second pool (`0x004A7548`, 0x28 bytes, vtable `0x006F7FE4`). It holds 256 entries of 0x48 bytes (`0x004A72B4`) and a set of 16 words (`0x004A6D24`), from the heap given. |

A list's add (`0x004A25E4`, `0x004A6C60`) does not check its count against its size. Where the original reads or writes
through null (no effect holder, no first pool, a list or its pairs or a word set's words with no room), ours stops with
the original's fault address (FIX (A), docs/fixes.md).

### The fader set (`0x00712450`, 0x60 bytes) and its tasks

src/game/common/fader_set, src/game/common/fader_tasks. The set's singleton disposer is at +0x00 (vtable
`0x006EF5C8`). It has 15 task pointers at +0x10, an empty list at +0x4C, 0x30 at +0x58 and a cleared byte at +0x5C.
`0x0014A168` fills a TaskCreateArg (`0x0049FA78`) with every root heap's entry marked "adjust" and the render task as
parent. It then makes each task of the table at `0x00796774` through the manager's `0x0049D4A8`, storing each in the set.
The static initializer `0x005A7CEC` makes the table, 15 entries of kind 2, a factory each:

| # | Factory | Task | Bytes | What it holds |
|---|---|---|---|---|
| 0 | `0x006883B0` | "LoadingFader" (`0x00323C94`) | 0x2E4 | a default render state, the loading icon's node (`0x0043BDF4`), given on as 2's, and its own three step counts (0x28, 0x78, 0x1E at +0x2D8) |
| 1 | `0x00688420` | "TaskCircleWipe" (`0x0037AD48`) | 0x1EC | nothing more |
| 2 | `0x006885D8` | "TaskCircleWipe" (`0x003BCA74`) | 0x1F0 | the wipe's node (`0x00462CB0`), given to the singleton at `0x0070B800` (`0x004B9958`) |
| 3 | `0x00688490` | "LoadingFader" (`0x003A0528`) | 0x2D8 | a default render state, the loading icon's node (`0x0043BDF4`), given on as above |
| 4 | `0x006884C8` | "LoadingFader" (`0x003AA5D0`) | 0x320 | a capture fader with six states (cState_MatAnim, _Wait, _TopIn, _InfoIn, _Out, _WipeOpen; their handlers the table at `0x006A4AF4`) and a default render state |
| 5, 6 | `0x00688648`, `0x00688690` | "SimpleBlack", "SimpleWhite" (`0x003C21F4`) | 0x208 | a color (0, 0, 0, 1; white's 0.9, 0.9, 0.9, 1) and three counts |
| 7 to 10 | `0x00688500`, `0x00688700`, `0x00688610`, `0x00688738` | "MosaicFader" (four classes) | 0x1F0 | a screen capture of 0x98 bytes (vtable `0x006DE82C`). The second and fourth clear its +0x94, even when there was no room for it. |
| 11 | `0x00688538` | "CapFader_UraOmote" | 0x210 | the capture fader base (`0x003BC2F0`): a screen capture (`0x00231EE4`) and flags |
| 12 | `0x0068828C` | "FaderNone" | 0x1EC | nothing more |
| 13 | `0x006885A0` | "LoadingFaderBattleOut" (`0x003BC894`) | 0x2FC | the capture fader base and a default render state |
| 14 | `0x006883E8` | "BootLoadFader" (`0x0034B60C`) | 0x2D4 | a default render state |

The three with nodes are docs/startup-world.md's, "Start-up H2".

### The tasks' slots when the manager enters them

When a task's state becomes 4, the task manager enters it (`0x0049F7D4`): its slots +0x3C and +0x40 attach it to the
method trees, +0x10 and +0x14 clear its pauses, and +0x30 is its enter.

- **The fader tasks** (sead's Task): the calc node (+0x184) goes last under the task manager's node at +0x130
  (`0x0048D960`), the prepare node (+0x134) into the method tree as kind 1 (AppCalc) with its pause flag cleared. Their
  draw slots do nothing (`0x0025D84C`, `0x0025D850`, `0x0025D858`), nor does the mosaic faders' pause (`0x003AF0E0`).
  The enter (`0x0048DCD0`) clears +0x1E9 and detaches: the prepare node leaves AppCalc again (`0x00490C38`). So an
  entered fader runs only under the manager's node, until something attaches it again.
- **The render task**: its first node (+0x6C) goes into the method tree as kind 0 (SysCalc) when its +0x61 is clear;
  with +0x61 set, under its parent task's node for 1, or as kind 1 with no parent (`0x0048FC48`). Its draw slot
  (`0x0010EE50`) puts its nodes for kinds 7, 0x10 and 0xA in the tree as those kinds: +0xBC under TopAppDrawFinal,
  +0x15C under RightAppDrawFinal, +0x10C under BtmAppDrawFinal (`0x0048FDC8`, `0x0048FE08`, `0x00499E80`). Its pauses set
  the first node's flag, then the other three's. Its enter (`0x0014B768`) keeps the fader set at +0x1BC and starts the
  render singleton (`0x00132384`, below).
- **The method tree's attach** (`0x00499E80` into `0x00499EF4`): kinds 0 and 1 under SysCalc and AppCalc, 5 to 10 under
  the top and bottom screens' SysDraw, AppDraw and AppDrawFinal, 0xB to 0xD as 5 to 7, 0xE to 0x10 under the right eye's,
  any other kind nowhere. Kinds 2 to 4 go at the front of the screen's SysDraw, AppDraw or AppDrawFinal that +0x390
  (2) or +0x391 (3, 4) names (0 the top, 1 the bottom); that push is
  `0x00490AB8`, and the root task's draw node goes in this way.

startup_h_slots compares them against the original: 'rent' enters each fader task as the manager does, 'rfs' and 'rts'
call a fader's and the render task's slots one by one, 'rmtat' attaches a node as every kind. Each answer is every
node's four links, its lock and its pause flag.

The tests (startup_h_tasks) make each piece on both sides after main, the run and a task's heap, and compare every
block byte for byte:
- 'r70a': the singleton and its set-up, with the effect holder made and set up, made only, or missing, and with the
  room to fail at each of its 22 blocks. The lists' name words point at texts ours keeps elsewhere, so those words are
  left out and the names are compared as text in the answer.
- 'rfaders': the fader set.
- 'rfmk i': each factory but the first, whose task needs the interface (startup_layout_faders), with no room, with room
  for the task alone, and (the loading fader) with room
  for each of its blocks in turn.

### The render singleton's start

The render task's enter ends in `0x00132384` on the render singleton (0x0070B960). It:

1. Clears the singleton's +0x2C1E.
2. Once (while +0x2BE4 is null): loads `Actor/ZSurface.bch` through the render manager (`0x00504D48`; archive name
   "World", records searched from 2 down, +0x36 0xF, its +0x4C 1) and makes an instance of the file's first model
   (`0x002C2D00`: type 1, mode 1, states of its own, layer 0xC4) at +0x2BE4, hidden (`0x004CF478` with 0), then sets
   bit 0 of its +0x164.
3. Resets the six camera sets (`0x0026EC7C`), each stereo set before the camera set of the same number. A reset puts
   the look-at camera back (its eye at (5, 5, 5), sead's Vector3f::ones times 5 by `0x00115D70`; the target at the
   origin; up +y, normalized by `0x00115DC8`), makes its view matrix (`0x0057DAC0`), copies it to the direct camera
   (`0x001151EC`), keeps its inverse at +0x120 (`0x0011558C`), and calls the set's slot +0x28:
   - a camera set's (`0x0026EBF8`): the perspective at +0x68 set (`0x0049840C`) to near 1, far 1000, a field of view of
     pi/4 (with the sine, cosine and tangent of pi/8) and the aspect of the render task's bottom viewport (+0x1B4: its
     width over its height, `+0x0C - +0x04` over `+0x10 - +0x08`). Its matrix is then made (`0x0057D258`: the base at
     +0x08 by `0x0057F6C0` while dirty, the finished one at +0x48 by `0x0057D3E0` while +0x05 is set; the base
     answered) and given to the direct projection at +0x1F4 (`0x00493EE0` with pivot 0: copied, dirty set).
   - a stereo set's (`0x00388090`): the same perspective with the top viewport's aspect (+0x1B0), and nothing more, so
     its matrices are left as they were and its dirty flag set.
4. Once (while +0x2C2C is null): from the first model file of actor 0x167 (the word at 0x006935FC; the fissure,
   docs/link.md) loaded before, makes an instance of its model "StencilSphere" at +0x2C2C and of "StencilPlane" at
   +0x2C30 (`0x00533400`, then `0x002C2D00` as above). Each gets 0.0 at +0x134 and bit 0 of +0x164, is hidden, and is
   given the layer 0xF1 (the sphere) or 0xF2 (the plane) by its slot +0x10.

`0x00493EE0` turns the matrix for the other pivots as `0x0057D3E0` does (1: the first two rows swapped and the first
negated; 2: swapped and the second negated; 3: both negated; 4: the first; 5: the second; 0 and 6 up: as it is).

Ours: `RenderSingleton::start` (render_singleton.cpp) and `src/game/graphics/camera_reset.cpp`. A camera set's slot
+0x28 is chosen by its kind (`isStereo`, ours) rather than a vtable. sead's type checks of the loaded file (`0x005331B0`)
are `dynamic_cast`. Where the original reads or writes through null (no render singleton, no surface file, no camera
set, no render task or viewport, no model file for the stencils) ours stops with its address (docs/fixes.md).

startup_h_enter compares the start against the original: 'rstart' enters the render task after the boot records, the
render manager with its default files, the render singleton, the actor's model file and both viewports, and answers
the singleton's +0x2C1E, the three instances (what the start sets or reads of each) and every camera set's cameras,
inverse, perspective (with both matrices for the camera sets) and direct projection; the heaps are compared after it
as after every operation. It runs twice, with each instance word cleared between; with viewports whose aspects are NaN,
infinite and -0; with each missing piece; and 'rdpj' runs `0x00493EE0` for every pivot on a matrix holding a -0, a NaN
and an infinity.

## The calc (`0x0014B610`)

The render task's slot +0x58, once a frame, from the method tree. In order:

1. **Is the screen covered?** (`0x00520A8C`) Yes when any of the fader set's 15 faders says so (its slot +0x64: half or
   more of the screen, `0x00539404`; for the four mosaics, the wait between their two fades, `0x0055F1A8`). Or when the
   set's list holds entries which between them have bits 0 and 1 of +0x17, counting those with +0x10 clear and +0x12
   set. Nothing ported puts an entry there. The answer is kept at +0x210.
2. The counters of the first pool at `0x0070A500` (`0x004A7528`), when it has any. Nothing ported makes them.
3. **The cameras and the lights** (`0x001312BC`), unless bit 0 of +0x214 is set.
4. Only when the screen is not covered: `0x004C8F04` and the effects (`0x002E3DF4`) unless bit 2 is set, the scene
   (`0x001B9410`, `0x002C329C`) unless bit 0 is, and the input (`0x004AB57C`) unless bit 1 is. "After the drawing", below.
5. The interface's late step (`0x0012ED94`, docs/startup-world.md, "Layouts' animations") unless bit 5 is set or there is
   no interface.
6. Each entry of the fader set's list asked whether it is finished, and taken off when it is.

### The cameras (`0x001312BC` to `0x001315B8`)

With the screen not covered and bit 1 of the render singleton's +0x2C1F clear, everything that is drawn is worked out
too ("What is drawn", below). On the first frame a fader covers the screen, so the start-up goes past it.

The three stereo sets, then the three others: the second of each three first gets the first one's cameras and
projections (slot +0x14) unless bit 0 of +0x2C1F is set, then each set's calc runs (slot +0x10). A set uses its direct
camera or its look-at camera (bit 0 of +0x2C8), and its direct projection or its perspective one (bit 1).

- **A plain set** (`0x0049224C`) keeps the inverse of its view (+0x120) and of its finished projection (+0x150,
  `0x00492298`: by cofactors, the identity when the determinant is 0).
- **A stereo set** (`0x003880E8`) first makes its two eyes. `0x0048A2C4` reads the frustum back out of the projection's
  matrix and `0x003E23A4` the camera's place and axes out of its view. `0x003E27CC` then puts an eye to each side and
  skews each frustum so that the two pictures meet at the depth at +0x7F8 (0.1 at least). The distance to each side is
  the frustum's height at that depth over the screen's, times the settings' eye distance, times far / (far - depth) (0
  when the far distance is not beyond the depth), times the strength at +0x7FC, times half the slider. With +0x800 set,
  `0x003E2B04` does it instead: the camera is moved back or forward so that the depth lies where the screen is, by the
  console's settings. Nothing the first frames run sets it. Both ways panic when the strength is not from 0 to 1
  (`0x003E2810`, `0x003E2B4C`). The set's inverse projection is of the same frustum with
  the near and far distances at +0x804.

Then two views, each a box and six planes (`H3dCullView`, `0x003FB1D0`), round what the two eyes of the first stereo set see together
between the distances at +0x2C10 and +0x2C14: +0x28F0 as it is, and +0x296C with both cameras moved along their view's
third axis by +0x29F4 (2.0). The planes' normals point as the original's do; a point is outside when it lies above one
(docs/bch.md, "What the camera sees").

With the slider at 0, as ours has it, both eyes are in the same place, and the code above is otherwise the original's.
The tests move the slider: startup_render_calc compares all of this with the original's bit for bit.

### What is drawn (`0x001315B8` to the end)

After the same cameras and views, with nothing covering the screen:

1. **Did the camera move?** The point 30 behind the first stereo set's camera is compared with the last calc's
   (+0x29E8). At most 0.5 away, and with something drawn before (+0x2C1B), the camera is still. The second view's way
   back (+0x29F4) then goes from 2 (moved 0.12 or less) to 15 (moved 0.5), for the next calc.
2. **The culling singleton is given the second view** (`0x00232D34`). It has two halves, which its own thread and the
   calc take in turns. With the camera still, the half filled longer ago is taken when the thread is done with it (+0x7C
   and +0x1608), and the answer is no when it is not. With the camera moved, the half whose number is at +0xB848 is taken as it is,
   and the answer is always yes.
3. **Each instance shown** (the singleton's pool A, +0x5C): one taken down leaves the list, its slot free again. For the
   others, `0x004CEF4C` chooses the passes that draw it; one shown with a slot in the culling singleton goes to one of four
   functions (flag 0x2000000 or 0x4000000, the camera still or moved); `0x004D033C` makes it ready (docs/bch.md, "What the
   camera sees"). The original has this loop four
   times over. The fourth, for a moved camera and the answer no, never runs.
4. The items of the singleton's first list (+0x288C) are put in pool B (+0x1870), as many as it holds.
5. With the camera still and the answer yes, the half is handed to the thread (`0x00233828`).
6. **The lights' first view**: the camera in use and a projection made from the constants at `0x0070B97C`, which the
   static initializer `0x005A5A6C` sets (a field of view of 0.66, half the picture's size, its middle).

Then the lights' step, the environments and the filters, below. The lights' step runs on a covered frame too.

### The lights' step (`0x0016AAAC`)

It does nothing but clear +0xFA6 and +0xFAB until the light singleton has a scene environment (+0xF74), the engine
singleton a scene (+0x28), and +0xFA7 and +0xFA8 are clear. From then on: the area's environment (`0x00273210`); the two
lights (`0x0026F910`) and the entries at +0x90 (`0x001B74C0`), unless the game is paused; and the 51 color sets. Each
set's row of the table is cleared, and a set with lights writes its color, marks its lights changed when it must, and
gives its lights places ("How a light gets its place in the picture"). The table's commands follow (`0x003FA6B0`). Last,
+0xF88 is how far the first light of the set in use (`0x00522E00`) looks along the camera, left as it is in Link's
states 0x67 to 0x6A and unless Link's +0x28 has 1.0 at +0x04.

### The two lights' step (`0x0026F910`)

Each of the two is a light an effect lends the scene: a sword's hit, a treasure chest, the fire rod's flame. It does
nothing while +0x70 is 0. Its state's execute handler runs, then +0x72 (whether anyone still asks for it) and the
points at +0x50 are cleared: whoever wants the light says so again each frame. +0x73 (it was given its place) clears
+0x71 (it changed) first. The states:

**Set off** (`0x0026F4EC`, `LightCtrl::start`): its effect, its place, and state FadeIn from the first frame. Not while the effect it has ranks higher (the byte +0 of
its row at `0x0070BA58`: 3 for "flash", 2 for the two "rodfire" of 7 and 8 and for the second "treasurebox", 1 for getevent_normal, the
second "rodfire", the first "treasurebox" and the two fire balls, 0 for the rest). An equal one gives way.

- **Sleep** (`0x0026F78C`, `0x0026F4D8`): off, marked changed for two frames.
- **FadeIn** (`0x0026F81C`, `0x0026F550`): the copy takes the reach of its effect's light and moves to its colors by
  (frames + 1) / n each frame: n is 60 for effect 0xF ("flash"), 30 for 0xC, 8 for the others that hold and 3 for those
  that do not. The step is a share of what is left, so the light comes up faster than evenly. At 1 or more it goes on to
  Loop, or straight to FadeOut for an effect that does not hold (0 to 5; the byte +1 of its row at `0x0070BA58`).
- **Loop** (`0x0026FCC0`): on until no one asks for it.
- **FadeOut** (`0x0026F67C`): the copy toward black (`0x002FF068`) over 30 frames, or 20 for those that do not hold.
- **Manual** (`0x0026F8A4`, `0x0026F654`): a caller keeps the light itself. `0x0026F16C` asks for it: effect 0xF's number,
  the light's place, the state when it is another, and it answers the copy, for the caller to color. Not asked for in a
  frame, it goes to Sleep.

The end of a fade is tested on the float's bits as a signed word. An effect's number past 15 reads outside its row's
table: a fade's handler stops there (FIX (A)).

Effects 7 and 8 (the rod's fire) follow the points given that frame: the light's place (+0x44) and its spread (+0x6C, how
far the middle of the points is from the first) each move 0.07 of the way to the points' middle and spread, and the
light's reach (+0x54, +0x58) is "rodfire"'s own plus the spread. So the light drifts after the flames, and reaches
farther the more they part.

**A light moved toward another** (`0x002FEC08`; a copy, its source, `take`, t): each color byte moves to the source's by t,
held to 0 to 255. +0x54, +0x58 and +0x4C go as in the fade, for kinds 0xA and 0xB and a source that is not of kind 9, and
the direction as there.

### The areas' lights (`0x001B74C0`)

Each entry at +0x90 is the lights of an area (the one shown is at +0xF74, where `0x0016B5B8` puts it): up to six color
sets (+0x08), and a fade (+0x34 on, +0x28 frames done of
+0x2C, +0x30 a frame's share). While it fades, every light of its sets moves toward the light it is a copy of, and each
set's color toward its second one (`0x0049C154`), by the share the frame has reached; the set's lights are marked changed.
A set with no list or no color of its own (+0x14) is passed over. Then the entry's two objects step (+0x24, +0x20;
below, "Where an area's lights shine from"), and with +0x35 set, whether +0x20's +0x154 is 0 says whether the fourth set
has a color.

### The area's environment (`0x00273210`)

The asset singleton's ten environments that wait on a flag (`SwitchSceneEnv`: +0x578 the flag's bank, +0x576 its number,
+0x579 the value waited for, below 0 in +0x578 none) come on when the flag has that value; kind 3 only when +0x7CB0 is
one of its numbers. They are listed in the order they came on (+0x7CC4, +0x7CB8 of them, at most +0x7CBC). Only the last
one goes off, when its flag changes back; the one before it then counts again. A count of them below 0 or past ten would
read around the list; ours stops there (FIX (A)). All that waits on the map's flag 4 of bank 1.

The last on the list is the environment in use (+0x7CAC). When it changes, its number (or, with none, the old one's)
goes to +0x7CB4, its place in the pool to the room Link is in (`0x004ACC38`, the room's +0x3FC), and the lights and the
asset singleton's four parts are told, in this order (`src/game/graphics/area_change.cpp`; startup_area compares them):

1. **The lights** (`0x0016B5B8`): the entry whose +0x06 is the area becomes the one shown, and fades from the old one over
   the number's frames (`0x001B6F24`): each of its sets takes the old set's lights and color and moves from there. A number
   below 1 is one frame. The model instances with an owner take the number their actor asks for (`0x00130134`,
   `0x004CF51C`), and Link's own models and whatever he holds take the new entry's first and fourth sets' (`0x0016B8DC`,
   `0x001DD0C0`). An area with no entry of its own is written through null (`0x001B6F40`): ours stops there (FIX (A)).
2. **Where they shine from** (`0x0027355C`): below.
3. **The colors** (`0x00271AB8`): the asset singleton's own block (+0x7AC0) is filled anew, then the color sets are laid over
   it. A color whose top byte is 0xFF is one its set does not have.
4. **The picture's filter** (`0x00271D94`): "pe" names a file of `Environment/`, "peclr" its color, "no_pe" none. Nothing of it
   happens while the engine singleton's +0x25 is set.
5. **What effects are drawn with** (`0x00272C20`): "eft", three numbers at +0xF7C of the lights; 2, 0.9 and 1 where none is
   given.

**Which environment counts.** The area's own takes the place of the one of its kind (+0x3D68: common, course, stage) for as long
as the function runs. One of kind 3 stands before all three. Then the stage's is asked, the course's and the common one's, and
the first that says something wins; only the colors go the other way round, the later over the earlier. "no_pe" in one of the
three only counts when nothing before it named a filter, but it doesn't stop a filter named after it from being found.

**A filter comes in** (`0x0027033C`). The filters' holder has room for two (+0x14, +0x18), made in its own heap. The one asked for
is looked for by its file's name; when both places are taken by others, the second is given up if it is not shown, and then
the first always, and the new one takes the free place. The others fade to clear while it fades to its color, over the area's
frames, or 30 when none are given and another filter was there, or 1. Its model's first animation starts. A filter given up has its
heap destroyed and its own block freed.

### Where an area's lights shine from (`0x003879FC`)

An entry has two objects (+0x20, +0x24) that give its color sets their places (+0x08 to +0x10 of a set). An object has three places
(+0x58) and a list of sets, each with the number of the place it takes. The first place follows Link: on the line from him to the
camera, a distance off (+0x7C: 4.8, or 0 when the environment's "follow" is 1). It moves there by a part of the way each frame
(+0x80, 0.08). After Link has landed (+0xFAA of the lights, docs/link.md) it takes 20 frames, each a larger part of the way,
and is then there; while he comes off stairs (+0xFA9) it stays where it is. The other two places are the environment's "isfixed_ch" and "isfixed", or the first place where
it has none.

The object at +0x20 (class `0x006E757C`) is a dark area's: before its places move it picks the light that shines
(`0x0039A96C`; docs/lighting-setup.md, "A dark place").

### How a light gets its place in the picture

The GPU has eight lights, and what is drawn with a color set uses the eight of that set's row. A light gets one of them
each frame, first come first served, in the order of the lists:

1. **The two effect lights** first, when the set lets them in (+0x17). `0x0026FB60` writes a light only when it changed or
   is not asleep, and marks the row changed. It answers whether the light is on, and only one that is on moves the next
   light one place further: a light that is off is written over by the next.
2. **The set's own list** next (`0x00270D04`), from the place reached: each light takes a place, on or off. They are
   written off when the list is not filled (bit 0) or the set has no color of its own. All of them go to the set's
   center (+0x08): the lights of a list shine from one place.

**Nothing chooses among them.** No light is nearer, brighter or more important than another, distances are never
compared, and no one counts to eight. A ninth light is written to a ninth place, which is the row's other fields (its
colors over the row's own words, its entry over the next row's first). Whether any of the game's own lists is that long
is not checked; the original's writes are kept as they are, up to the block's end.

A light is written in two halves, each off with one byte when the light's +0x29 is 0:

- **How it shines** (`0x00567904`), in the row's lighting state: on; for a spot (kind 0xB) its edge's LUT, with the two
  halves of +0x2B and the LUT's first bit; for one that fades with distance (+0x2A bit 1) its LUT, and the bias and
  scale that bring the distances +0x54 to +0x58 to 0 to 1, as the GPU's 20-bit floats; +0x2A's bit 0; and its four
  colors. Nothing guards equal distances: the scale is infinite then, and its exponent, too big for those floats, runs
  into their sign bit.
- **Where it is** (`0x00567AFC`), in the table's row, once for each eye's view, and the left eye's in the state too: its
  place, or for a light with only a direction (kind 9) the way back to it, as 16-bit floats (`0x003CBDDC`); for a spot
  the way back too, in 12-bit fixed point (`0x003CC140`).

The table's commands then send each row's places, one list for each eye.

Ours: light_ctrl.cpp, light_give.cpp, light_calc.cpp and asset_singleton.cpp. startup_light_calc runs the step for many
frames with the lights set up as the start-up does, and compares the light singleton, its lights and sets and the whole
block after each.

### The environments' step (`0x00503F50`)

The camera holder keeps the last calc's inverse projection (+0x14); when one of four words of it changed, every entry is
written again. Each entry's number names one of the light buffers' environments. An entry kept at two heights has its start and end worked
out first (`0x00504804`; docs/lighting-setup.md, "Fog"). An entry that is on fades one float
toward its target, and is written whole (`0x00564B90`; docs/lighting-setup.md, "Fog") when anything changed, or by its four small bytes when only they did.

### The filters' step (`0x002709CC`, `0x0016D47C`)

The post-effect filter's color goes to its target byte by byte. The filter is shown while its color's alpha is not 0 and
+0x34 is set. It is put right in front of the camera (`0x0016D37C`): at the set's depth, as large as the picture is there.
The morning fog's (+0x37) is made larger by the picture's height at that depth: 1.7 times at 5.5, 0.7 less for each 3.1
more, never below 1. One
whose model has "$scroll" (+0x36) moves its two textures: each by its own drift, and against the camera's move at the
rates at `0x0070BBA0` (its static initializer is `0x005AB0E0`), kept from -5 to 5. A filter with an animation steps it
(`0x00169A80`, `0x00168E9C`: docs/animations.md, "How the game plays one"). The holder's fade (`0x00270954`) starts a filter's 30 frames to a clear color.

### After the drawing (`0x004C8F04`, `0x002E3DF4`, `0x001B9410`, `0x002C329C`, `0x004AB57C`)

1. **What the effects are tied to** (`0x004C8F04`), while the singleton at `0x0070A500` has +0x298 set. Each object of its list at +0x3C is
   stepped (`0x003524B0`). Then its ring of up to 24 links (+0x48): one whose object's count (+0x04) is 0 or less is taken out, the
   later ones moved up; each other is placed (`0x00352034`). Neither function is ported: each stops the program, so an empty list and
   ring go through.
2. **The effects** (`0x002E3DF4`): docs/effects.md, "The holder's step".
3. **The shadows** (`0x001B9410`). There are two kinds, and each has a list of what casts it. When a list holds something, and
   +0x151 is clear, the kind's plane is shown and put in front of the camera, one unit away and 16 times its size, turned
   as the camera is: it is what the shadow's color is painted on, over the whole picture. Its two draws join the render singleton's first list,
   and leave it when there is nothing. The planes' colors are the first two of the area's third color list, the
   second taking the first's when there is only one.
4. **The views that follow a model** (`0x002C329C`, `0x002FFDE8`): each view in the holder's list looks at a point beside
   its model, from one unit away, turned about the model's own upright by the view's angle. Its projection is made again
   only when flag 8 asks, once. At a frame's end each is told to clear what it draws into (`0x002C2FFC`, its slot +0x10,
   `0x002FF4C0`, not ported).
5. **The input**: docs/input.md, "The menus' input".

Ours: `Object70A500::stepLinks`, `EffectHolder::step`, `ShadowShapes::step`, `Holder2C3034::step`, `GameInput::step`.
startup_calc_input compares them.

Ours: camera_calc.cpp, light_calc.cpp, holder_50450c.cpp, fog.cpp and filter_calc.cpp in `src/game/graphics/`.
startup_calc_draw compares what the calc leaves after each call, and startup_fog the fogs.

### The shadows drawn (`0x00518694`)

src/game/graphics/shadow.cpp. A shadow (0xA8 bytes, vtable `0x006DBB28`, made by `0x002C3980`) is a solid shape, one of the five of
ShadowCmn.bch or another, placed over what casts it so that it goes through the ground. Each joins the list of its kind when it is made
and leaves it when it goes (`0x002C3B08`).

A kind has two draws, one with cone_f's material and one with cone_b's, in the layers 0x70 and 0x71. Each writes its material once (its
shader, no fog, its lights), then every shadow of its kind that is seen, with that material and the shadow's own shape: where it stands
(`0x002C3870`), then its model's first mesh. The materials are named for a front and a back. The plane that comes after them (layer 0x72)
is what has the color; that the two mark in the stencil where it shows is a guess from the names and the order, not checked. After them
nothing the render singleton remembers of the last mesh holds, so it is cleared.

**Which are seen** (`0x002C35A4`). A shadow's box is put around it where it stands and looked for in the first of the render singleton's two
views (`0x0051E740`: the view's own box, then each of its planes against the box's farthest corner). One that is seen isn't looked for
again for the next 300 times it is asked, and both draws of its kind ask, for each eye: 150 pictures at the most. Its first wait is a
random number below 300, so that shadows made together aren't all looked for in the same picture. One of a shape past the first five has no box and is always drawn.

`startup_shadow` (tests/differential/test_shadow.py) compares it on the game's own shapes.

## The 3D slider

The cameras of the game's frame read the 3DS's 3D slider from the kernel's second shared page: the byte at `0x1FF81084`
and, when it is 0, the float at `0x1FF81080` (0 all the way down, 1 all the way up). Any other byte makes the slider 0.
Three functions of the first frame read it so: `0x003E27CC` (at `0x003E2884`) and `0x00564688` (at `0x005646A0`) in the
render task's calc, and `0x003E23F4` (at `0x003E2590`) in its draw. The slider scales how far apart the two eyes' cameras
are. `0x003E2B04`, the cameras' other way to make the two eyes, reads it the same way; the first frames do not run it.

Ours has one screen and no 3D, so `nn::os::Get3DSlider` (src/game/sdk/os_slider.h) answers 0, the slider all the way
down: the original's own code then puts both eyes in the same place. The byte's rule is in that function, and only the
tests change the page. FIX (A), docs/fixes.md.

## The tests

startup_first_frames (tests/differential/test_first_frames.py, tests/objects/startup_frames.py) runs the original alone
past the port's stops, through seven frames of the game, with another slider and byte in each. Every read of the page by
the three functions must give the slider the rule above gives, both screens' refreshes must go up by one a frame, the
frames must be at least a refresh apart, and another thread must have run in a wait. What the harness answers there:

- **The wait for the refresh.** `0x003E336C` waits for the GPU's next interrupt. In `0x0060188C`'s loop both screens'
  counts go up by one and the wait takes 16.715 ms; in `0x006017F0`'s (the command lists) the manager's busy byte is
  cleared and it takes 1 ms. The threads that are ready run meanwhile. With no wait the original loops for good at
  `0x0060188C`. These two hold in every start-up test.
- **The services**, in this test only: every service or kernel call the harness does not model succeeds with zeros,
  `0x00108CDC`, `0x00152220` and the buffer swap `0x003E34D8` give 0, and `0x003C7DEC` gives 0xC8A04554, no save yet.
  These are stand-ins, not what a 3DS would answer.
- **The static initializers**: all but `0x005A39C8` and `0x005F30B8`, which stop at system calls the harness doesn't answer.

Op `sl3d` of startup_main_loop sets the page on both sides and compares the slider `0x00564688` works with to ours.


startup_render_setup (tests/differential/test_startup.py, tests/objects/startup_render.py) runs both sides after main
and the framework's run, in a heap of its own under the task manager's: the prepare in heaps with every amount of room
its blocks need (only the stop is compared, since it stops in the load), and each piece on its own with every block it
makes compared byte for byte: the manager, the viewports at every posture and for odd targets (huge, negative and
fractional sizes), the VRAM allocation with full and negative cursors, the second singleton and its reset, and uniform
records over a made-up symbol table. The GPU's part of the upload is skipped on the original's side and logged on both.

startup_render_singleton runs the third singleton the same way: every block it makes compared byte for byte (the
Culling thread's stack aside), its globals, the thread list and the VRAM cursors, the GPU memory through the state
line; a second call; other stereo settings; no render manager and no graphics heap; the constructor's end with no
engine singleton and with +0x1C null or not; the Culling thread run twice and with +0x8C set; and heaps short of each
of its 28 blocks. render_pica_commands and render_camera_matrix run the command builders and the two cameras'
matrices as leaf functions on random inputs (tests/differential/test_render_commands.py).

startup_asset_singleton runs the asset singleton the same way: every block it makes and both singletons' globals
compared byte for byte (the singleton, its environments, the holder, the filter and its task), in heaps short of each
of its blocks, made again with the holder already there; then made-up SceneEnv.byaml files
(tests/objects/byaml_file.py) read into it: every key, keys missing or of another type, NaN and out-of-range parts,
texts longer than 63 characters, the kinds 3, 4 and below 0, lists and names the file lacks, and the "_SW" fill up to
its first match. The color set is read from the player's cs_common.byaml, and from no file (an empty name, a name the
archive lacks), with the resource root's heap too small for the frame heap or none; made-up color-set files are read
into the colors with op `rclr`: lists with parts past a byte, short ones, parts of other types, lists missing. The
filter's cut (docs/startup-world.md, "The cut") is on in every case that gets past it. The frame heap itself is
compared on its own by frame_heap (tests/differential/test_frame_heap.py, docs/native-objects.md).

startup_lights (tests/differential/test_lights.py) runs the light singleton after the asset singleton: to its end with
its two lights cut (`rlcut`: each turn of the lights' loop skipped on both sides), asked for again, made again over a
cleared instance, and as the prepare makes it, its two lights made and set up from the light set; with no room for the
singleton, its block, its first light and its items, and inside the first light for its lists and tables, its exit
table, its names, its first copy and its second list's copy; the buffers' set-up alone on other parameters (every
part, the commands with and without the blend, no table, one view) and with no block for each kind of first part; the
table's commands for rows with and without the entries' second pair, on both pairs and with no rows, and for a pair
past the block (FIX (A): ours stops, `ours@3fa6d0`). A light is also made and set up again (`rlredo`) after the light
set is changed in place on both sides (`rlname`, `rlbyte`, `rlword`, the last moving our relocation and binding with
the word): names not found, every way the LUT entries are looked up or skipped, kinds 9 and 0xB, lights without bit 3,
and none at all (the first list empty, a fault at `0x0026F45C`); and the fade runs alone (`rlblend`) on every kind it
tells apart, taken or moved, with t past both ends, NaN, -0 and a denormal. Every byte written of the singleton, its
lights, their blocks, the records' words they write and the globals is compared. render_light_pica_commands runs the eight command writers the buffers use as
leaf functions on random state blocks (the depth range's floats from the values its compares and conversion turn on),
random combiners and both head flags.

startup_world_singletons runs start-up C's pieces the same way: the camera holder and the shader holder with every
block they make compared byte for byte (the holder, its copy of the file, the VRAM cursors and the upload), made twice,
in heaps short of each block, and with no file; the actors' names (op `rnames`: every name, group, count and model name
against the original's `0x005D0FF8` run); group 0's 81 model files loaded (op `rgrp`, the profiles first as the 388
initializers leave them), every allocation and call compared and each profile's slots; and `0x0019B064` on single
profiles (op `rload`: a group-1 actor, the any-device path, a given heap, a profile already loaded, one with no files).
One case loads the whole group (about 2.6 s; docs/startup-world.md, "What the actors' loads cost the tests").

startup_calc_input (tests/objects/startup_calc_input.py and calc_input_ops.h) runs the steps after the drawing on the objects the
whole start makes: each with menus, buttons, views, effects and links of its own, the four functions with no port answered on both sides and noted. Then the game's
own first scene, once its fader is in: 50 calcs, from the third on with the four hidden buttons of the message window stepping
(`0x004258DC`), from the second on with the Culling thread working on the half the calc handed over (`0x00232F40`; the scene has no model with a
slot, so it finds nothing to cull). Nothing stops the scene while it waits: 500 calcs in a row were run once, the same on both sides.
Then its end: with the next scene's fader ("BootLoadFader") a step a frame from the 13th calc on, the calc runs 43 times, and the step after
it takes the scene away.

## What was found

- The scratch buffer at `0x0074F838` lies past the end of code.bin (0x728000): it is .bss.
- The first survey's run (startup-world.md) never reached `0x0016E5A0`: its heap had no room left for the viewports'
  blocks, so it went straight to the load. With room, both viewports are made and both are uploaded before the load.
- The scissor's clamp subtracts one from a limit that can be the smallest integer (a target over 2^31 wide); the
  original's wraps to the largest. Ours does the same in unsigned arithmetic.
