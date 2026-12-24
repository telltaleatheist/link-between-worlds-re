# The game's .bch loader

What the game does with a .bch file once it has read it: `BchResource::create_` (`0x00233F4C`, the .bch resource's
slot +0x18) places the file's parts, prepares the file and sets up its shaders (`0x003FCCF8`), binds its models'
materials, sends the moved parts to VRAM, then makes an object for each model and animation. Ours is in
`src/game/graphics/render_mgr.cpp` (`create_`, `place_`, `bindModels`) and `src/game/graphics/bch_file.cpp`
(`prepareBch`, `setUpBch`, `relocateBch`, `setUpShaders`, `bindMaterials`, `findName`); the models' objects in
`src/game/graphics/bch_model.cpp` (`BchModel`) over NintendoWare's h3d model state in `src/game/sdk/h3d_model.cpp`.
the animations' objects in `src/game/graphics/bch_animation.cpp` (`BchAnimation`) over NintendoWare's h3d animation
binding in `src/game/sdk/h3d_animation.cpp`. `create_` is whole, and the start-up goes on past the default shader's
load, through the shader's uniform records and the LUT file's load (docs/render-task.md). The renderer's own reader of the format, which leaves the file untouched, is
`src/platform/assets/bch.h` (docs/texture-files.md). This page is about the game's loader, whose state is the
game's.

## The header (version 0x21)

| Offset | What |
|---|---|
| +0x00 | "BCH\0" |
| +0x04, +0x05 | the version, twice (the loader wants +0x04 at most 0x21 and +0x05 at least 0x21) |
| +0x08 to +0x1C | the six parts' offsets: contents, strings, GPU commands, data, the data's extension, relocations |
| +0x20 to +0x34 | their sizes (the relocation count is +0x34 / 4) |
| +0x38, +0x3C | the sizes of two blocks the loader makes for the file (A and B) |
| +0x40 | flags: bit 1 the file is prepared, bit 2 keep no list of the GPU's places |
| +0x42 | how many places the list must have (16 bits) |

Of the dump's 443 .bch files (loose and in archives), 415 are version 0x21; 21 are 0x20, 6 are 6 and 1 is 8, which
the loader refuses. 431 have the flags 1, 5 have 0, 6 have 0xB4 and 1 has 2.

## Placing the parts (`0x00233F4C` up to `0x003FCCF8`)

The resource keeps ten places at +0xE4: the six parts (each in the file, when its size isn't 0), block A (+0x38
bytes from the load's heap, aligned to 4), block B, the commands as read, and block B's heap block. Block B
(+0x3C bytes, aligned to 0x10) comes from the heap; when the last load allowed VRAM (`0x0070BC20`) and there is room,
it goes to VRAM and the heap's block is kept at +0x108. With VRAM allowed:

- **The commands** move to VRAM when there is room for them (aligned to 0x10); the place they were read is kept at
  +0x104 and +0x118.
- **The data** moves to VRAM (aligned to 0x80) when there is room; the place read is kept at +0x110.
- **The data's extension** moves too (+0x114 keeps the place read): beside data in bank A, to bank B if B has room,
  else to A; beside data in bank B, to A first; with the data not moved, to whichever bank has room
  (`0x001B79FC`, which picks the roomier bank).

+0x11C is set once any part moved; +0x11D is the last load's +0x37 (`0x0070BC21`). The prepared file's object (0x34
bytes, +0xC4) is made in the load's heap with +0x20 to +0x30 cleared.

## Preparing the file (`0x003FCCF8`)

The checks, each an error bit (bit 31 with each): a part not aligned as the GPU needs (commands 0x10, data and its
extension 0x80, block A 4, block B 0x10, as 3DS addresses: `0x80000020`), no "BCH" (`0x80000040`), +0x04 past 0x21
(`0x80000002`), +0x05 under 0x21 (`0x80000004`), a file already prepared (`0x80000008`). Any of them returns the
bits and nothing is written. Then the relocation (`0x003FCE5C`); if it fails, its bits are returned with the
checks'. Otherwise the object takes the ten places, block A as it was before the list, the file and its contents,
and the shader set-up follows; then +0x40 bit 1 is set (the file is prepared) and the checks' bits are returned.

## The shaders (`0x003FC8DC`)

The contents' +0x18 is a list of shader records (their number at +0x1C), each 0x28 bytes read: +0x00 its shader
binary (a DVLB, docs/shader.md), +0x04 the binary's size (0: the record is skipped), +0x20 and +0x22 the vertex and
geometry shader's numbers (16-bit, -1 for none). For each record:

- **In block A**, from its cursor, each aligned to 4: the SDK's shader object (0x104 bytes: `0x003CB558`, then three
  uniform slots made by `0x003CBE60` and four more as it makes them), then the work buffer setUp needs (`0x00561964`
  measures it from the binary: the descriptors, the constants, the outputs of every vertex/geometry pair and the
  tables). setUp (`0x003CA380`) fills both; with a geometry shader the object's +0xA0 is 3.
- **The uniforms** TexMtx0, TexMtx1, TexMtx2, TexTran, TexcMap, MatAmbi and MatDiff are looked for in the vertex
  shader's symbols (`0x005616A0`, slots at +0xCC).
- **In block B**, from its cursor, three command lists: everything the GPU needs for the shader (`0x005613D4`: the
  mode block of `0x003CB2EC`, the code, the descriptors, the constants, the bool uniforms, the mode registers and the
  pair's outputs), the same without the code and descriptors (`0x00561808`), and that with the mode block. Each ends
  with zeros to a multiple of 16 bytes with `0x003CC030`'s two words (a list is always an even number of words, so 2
  zeros or none). Code and descriptors go out through `0x00561600`: 0x80 words per write, with one pad word each.
- **The record** takes each list's address and length in words (+0x08 to +0x1C) and the object (+0x24). When block B
  is in VRAM the lists were written in its heap copy, and their addresses are moved to VRAM (`0x003FCC44`).

Ours keeps each object in the prepared file's object (`H3dResource::objects`; a native object holds host pointers and
doesn't fit 0x104 bytes) with its place in block A as a number, and each record's set-up as a `BchShaderSetUp`: the
record's part and offset, the object and the three lists as offsets and lengths in block B's place. The work buffer
and the lists are written in the blocks, as the original writes them. The only file in the dump with shader records is
the default shader (`Shader/nwh3d_DefaultShader.bch` in RegionBoot.szs: 60 records over 15 binaries of 4 vertex
shaders, no models): of the dump's 3,164 .bch files, loose and in archives, it is the only one with any.

Where the original would read or write past what it was given, ours stops (FIX (A), docs/fixes.md): a pointer the
relocation didn't make an address in main memory, a list or record past its part, no room left in block A or B,
code past its binary, a shader the binary doesn't have.

A quirk kept: a geometry shader whose +0x14 is 1 counts its pairs as 0x32 words, but the outputs writer fills the
last two only when its +0x16 is set too; otherwise the lists copy two words of the work buffer nothing wrote. No
shader in the dump is a geometry shader with +0x14 of 1 (the only geometry shader is in
`World/Shader/primitive_renderer_ctr.bsm`, not a .bch).

## The models' materials (`0x0023437C`, `0x003FC460`)

`create_` binds each model of the contents' list (their number at +4) through `0x003FC460`: each of its materials
(the model's +0x34, their number at +0x38; 0x2C bytes each) gets its shader, its LUTs and its textures by name.

- **The material:** +0x00 its parameters, +0x04 to +0x0C its three textures, +0x10 its command list (and its length
  at +0x14), +0x18 its texture mappers (16 bytes per unit), +0x1C to +0x24 its textures' names.
- **The shader:** when the parameters' +0x08 is 0, the name at +0x104 is looked up in the contents' shaders (+0x18);
  found, +0x08 becomes that shader, else the result gets `0x80000010`.
- **The LUTs:** for each of six (+0x8C), when it is 0 and both its table's name (+0xD4) and its sampler's (+0xEC)
  are set, the table is looked up in the contents' LUTs (+0x30); not found, the result gets `0x80000020`; found, its
  entries (16 bytes, the name at +0x0C) are searched for the sampler (`strcmp`), and +0x8C becomes the entry, or 0
  when none matches (with no error).
- **The textures:** for each of three that is 0 with a name, the name is looked up in the contents' textures
  (+0x24); not found, the result gets `0x80000008`. Each unit with a texture is then configured from it (its format
  +0x18, its mipmap count +0x19) and its mapper (the kind byte, the wrap modes, the filters, the LOD bias and range,
  the border color), in an SDK texture set (`nn::gr`, `0x003CD3DC`).
- **The commands:** when any texture was found by this call, the set's GPU commands (docs/shader.md, "Texture
  commands") are written over the material's command list, padded to 16 bytes and ended (`0x003CC030`); where the
  commands moved to VRAM, the list's place in the commands as read is written, otherwise its length is set too.

A name is looked up in the section's patricia tree (`0x00564ABC`: 12-byte nodes, the bit to test, the left and right
nodes, the name); the result is the entry's number or 0xFFFF.

A model's shaders are never in its own file: the first call fails, and `create_` tries again with the render
manager's default shader (+0xB0's file), then its LUT file (+0xB4's), then a fourth file: the one at `0x0070BC24`,
else the map object's (`0x0070C8E0`, its +0x7728), stored at the resource's +0xE0. Each call binds only what is still
0, so the four calls together fill in what each file has. Some files' textures are in another file (dgn_MiniCommon's
sand textures in dgn_SandCommon, BoomerangR's RentalMark in ItemCommon): the fourth file is where they come from.

Ours keeps what the binding writes beside the file, as the relocation's records are (#847): each word set is a
`BchBinding` (the word, the file and place it names), each list written a `BchTextureList`, in the order written; a
word is read through them first, then its relocation, then the file's own bytes. The command words themselves are
plain data, written into the file's bytes as the original writes them.

## After the models (`0x00234448`)

When the file's parts moved to VRAM, each one with a size and both places (the commands, the data, its extension,
block B) is sent there (`0x005FF314`) under the display state's lock. Then the resource gets an array for the models'
objects (the contents' +4) and one for the animations' (+0x64, +0x70 and +0x7C added up), and makes the objects: a
model's (0x104 bytes, `0x0016E460`, read by `0x0016DAD0`: below) and an animation's (0x18 bytes, its six words 0,
`0x00133984`, bound by `0x00133600`: below).

## The models' objects (`0x0016E460`, `0x0016DAD0`)

A model's object holds what the renderer needs of the model beside the file. `0x0016DAD0` reads the model's record
into it, its blocks from the load's heap:

- **The sizes** (`0x0056613C`, 24 words at +0x4C): the bytes of six blocks and each array's count and bytes in them,
  from the record's materials (+0x38), bones (+0x74, with a third array for a model of kind 2, byte +1), a number of
  bits (+0x80) and a table of 0x1C-byte records (+0x68, +0x6C), a culling tree for each mesh ("A model's culling
  trees" below). No model in the dump has no bits. Of the dump's 4,031 models (in its .bch files and its archives'
  .bch entries), 1,228 have the table, one record a mesh, and exactly those have byte 0's bit 2; the start-up's files
  have none.
- **Two sets of material states** (+0x0C and +0x18, `0x00566A28`): 0x154 bytes a material in one block, two work
  arrays each in a second (16-byte aligned, a fixed size for three texture coordinate sets), each state filled from
  its material (`0x00566508`): the parameters' flags and colors, the texture mappers' words, and for each of the
  three textures its two command words and whether its format byte (+0x18) is 0xC. A state whose flags lack bit 0
  has bit 8 cleared after.
- **The skeleton** (+0x28, `0x00566350`): the bones' numbers, poses and inverse matrices in one block. Each pose
  (`0x00566750`) is the bone's flags with bit 1 set, its scale and the rotation of its angles (radians, turned into
  the sine table's units, reduced by 65536 until below it) moved by its translation; each inverse is the bone's
  matrix inverted, when it can be.
- **Each material's uniform record** (+0xAC, +0xB0, `0x0058BAF0`): the render manager's record whose shader is the
  material's, or null.
- **Two flags a material** (+0xB4 to +0xC0): whether its command list leaves depth writes off and turns the alpha
  test on, read command by command (register 0x107's bit 12, 0x104's bit 0) until both registers were seen or the
  list ends. Each command ends on 8 bytes from the list's start.
- **Each material's command list** (+0xF8, +0xFC): its parameters' +0xD0 word.
- **The bounding box** (+0xD0 to +0xF7): over each shape's user data named "OBBox" (a center, a 3x3 orientation, a
  size), the unit cube's corners scaled, turned and moved, their least and greatest; the center between them and the
  radius the largest half extent. A shape with no user data ends the walk; a model with no box keeps 0 and +/-FLT_MAX.

The object also writes the file's h3d resource into the model's record (+0x90). Ours keeps the object's arrays in
native types and the 3DS addresses of the work arrays beside them (#847). The h3d part (`0x0056613C` to `0x00566C0C`,
`0x003FB500`) is NintendoWare's and has no game header (#898).

## The animations' objects (`0x00133984`, `0x00133600`)

Each animation's object (0x18 bytes, its six words 0 when made) is bound to the file's first model, when it has one
(`0x00133600`). The animation's record: byte +5 its kind (0 a skeletal animation, 1 a material one, 2 a visibility
one), +0x0C and +0x10 its tracks' list and count (each track's entry: +0 its name, +4 its kind, +6 6 for a texture
track), +0x18 and +0x1C its textures' names and count. The object:

- **+0x00 the record, +0x04 the model** (left 0 with no model).
- **+0x08 a target for each track** (a halfword each, from the load's heap, 0xFFFF until bound): the number of the
  bone (the model's record +0x74), material (+0x38) or shape (+0x88) the track's name names, through the record's
  name tree (`0x003FA1C8`, `0x003FA0B0`, `0x003FA2E0`, the same code over the three offsets); 0 for a track of kind
  0x30; 0xFFFF for a name not found. An animation of any other kind is left unbound.
- **+0x10 a texture for each texture name** (a word each), made only for a material animation with a texture track:
  the contents' texture of that name (`0x003FB084`, through the contents' +0x28 name tree), else 0.
- **The model's material states marked** (`0x005675BC`) for each track bound to a material, by the track's kind:
  0x200 for 7 to 11 and 0x400 for 1 to 11 when one of the six nibbles of the state's +0x08 is the kind less one, 0x800 for 0x12, 0x8000 for 0x0C, 0x0E and 0x10, 0x1000, 0x2000 and 0x4000 for 0x13
  to 0x15, 0x16 to 0x18 and 0x19 to 0x1B. What reads them is not checked.

The binders' answers (0x80000001 for more tracks than room, 0x80008000 for none bound, 0x4000 for a name not found)
are dropped by `create_`. Ours keeps a texture as the contents' word it was copied from (#847). The binding
(`0x003FA0B0` to `0x003FB1CC`, `0x005675BC`) is NintendoWare's and has no game header (#898).

## The relocation (`0x003FCE5C`)

Each word of the table names a word of the file to rewrite: the top 3 bits its part, the next 4 its type, the rest
its offset in the part (in words; in bytes for type 1). A word in the commands is read where the commands were
read, when they moved. The word there is an offset into the type's own part (0 to 3 their own, 4 to 8 the data, 9 to
13 the extension, 14 and up the contents), and it becomes:

| Type | The word becomes |
|---|---|
| 0, 1, 2, 4, 9 | the place's address |
| 3 | the address in the commands as read, when they moved (else as 2) |
| 5, 10 | the place's physical address / 8 |
| 6, 8, 11, 13 | its physical address less VRAM's (`0x00600660` through `0x001139F8`) |
| 7, 12 | the same with bit 31 set |
| 14 | VRAM's physical address / 8 |
| 15 | nothing: the error bits get `0x80000080` |

Types 5 to 8 and 10 to 13 are also added to a list in block A (each at the next word aligned to 4), unless +0x40 bit
2 is set; then the list's length must be +0x42, or the error bits get `0x80000080`. The dump's files use the parts 0
and 2 only, and the types 0, 1, 2, 3, 5, 6, 7, 8, 10, 11 and 14.

## A model's instances (`0x002C2D00`)

The model loaded from a file (`BchModel`) is shared; what is drawn is an instance of it
(src/game/graphics/model_instance.h), made by `0x002C2D00` from a 0x40-byte argument (`ModelInstanceArg`):

- **The model:** the given one (+0x10); a source instance's (+0x14, whose states are shared too); else the resource
  root's current slot is searched for the resource named at +0x00 (`0x00504CC0`: `0x001E1064` with slot -1, then
  sead's type check for a .bch resource) and its model named at +0x08, or by the resource's own name when that is
  empty (`0x00533400`).
- **The states:** given (+0x34), the source's, or the model's own (+0x24); they are built for the instance (8 bytes
  from the heap at +0x20, `0x00522E7C`) when none are given and +0x38 is 0 or the flags' bit 0 is set. Sharing the
  model's own sets the flags' bit 30.
- **The skeleton:** given (+0x30), else 0x24 bytes built over the model's bones (`0x00522E1C`).
- **The instance:** type 0 (0x190 bytes, `0x002C4098`), 1 (0x178 bytes, `0x004D08D4`) or 2 (0x220 bytes,
  `0x002C1754`); any other type leaves none, and the next read faults (0x002C2EEC). Its init (slot +0x1C,
  `0x004CE0BC`) and layer (slot +0x10, `0x004CF230`) follow; it joins the render singleton's list (+0x50,
  `0x001329C4`) and its model's list (+0xC4).

Types 0, 1 and 2 are ported (ALBW-241, ALBW-237, ALBW-263). The start-up makes only type 1.

**Type 0** (vtable 0x006DBB44) draws each mesh twice. Its init (`0x002C3B70`) runs type 1's, which makes no draws (type
0's slot +0x14, `0x002C3D9C`, gives none), then for each mesh makes two 0xB8-byte draws over type 1's (`0x001712B4`),
each naming the other at +0xAC: the first (vtable 0x006E18C0, `0x00330D98`) with +0xB0 set when the first command for
register 0x107 in its material's list has bit 12 (depth writes) clear and +0xB1 the model's alpha-test flag for the
material; the second (vtable 0x006E18A0) with +0xB0 and +0xB1 the model's own depth and alpha flags (+0xB8, +0xC0;
material 0's when past their count). The firsts go to +0x178 and the seconds to +0x184; then the instance's meshes
(+0x5C) become the firsts and its second list (+0x68) the seconds, and the flags gain bit 29. Its layer (`0x002C3DA4`)
keeps the layer at +0x16A and gives it to each first draw (+0x87 and bits 19 to 26 of the key) and one more to each
second; both get, at +0x88 and the key's bit 27, whether +0x154's bits as a signed number are below 1.0's (0x3F800000).

**Type 1's init** (`0x004CE0BC`) copies the model's bits (`0x00522F44`), makes an 8-byte pair from the world object
at 0x00706E20 (its +0x3DBDC and +0x3DBE0; the first's +0x2C and +0x30 go to +0x134 and +0x138, and its +0x23 of 2
adds 0x90000 to the flags), makes one draw object per mesh (`0x004CE738`, 0xB0 bytes, `0x001712B4`) and sorts them
by their 64-bit keys (`0x0048C258` with `0x00429EB4`), and for a skinned model (the record's byte 0, bit 1) makes the
weights (three floats a bone) and marks the first pose. A bone whose flags have any of 0x70000 sets the flags' bit
28. The shadow mode is 0x0070BB68 when it is 0 or more, else the argument's +0x1D. The record's byte 0, bit 2 takes a
slot in each half of the render holder for the model's culling (`0x002335E0`, below), with the argument's +0x28 as
the heap (the current heap when null) and +0x2C as the second half's; a slot sets the flags' bit 25, and mode 1 (once:
it sets bit 12) makes the instance each slot's owner with its matrix (`0x001B8048`) and culls its meshes again
(`0x001B7F54`). Otherwise mode 0 with a radius above 0 (a NaN radius takes none) claims a shadow slot in
each half of the render holder (`0x0023328C`: a slot let go is taken again, else one more up to 0x140). Last, under
the render singleton's second lock, it takes a slot of the singleton's pool (`0x001300D4`, 0x200 slots).

**The culling slots** (`0x002335E0`, 0x70-byte entries of each half's first array, `0x001B80C0`): with the given heap
current, each half takes its first entry not taken, else one more while there is room, else its last again,
taken or not. Under the entry's lock: an entry given back (+0x6D) is cleared first; the model's culling arrays are
built in it (`0x00522FA4`, below), from the first heap for the first half and the second for the second; room for a
byte a run is made (+0x18, its count +0x10 and room +0x14) and cleared; then +0x6C is set and +0x4C names the
instance. The answer is the first half's entry. `0x001B8048` names the instance again and copies its matrix to
+0x1C: a skinned instance's skeleton's first inverse, else its +0x104. `0x001B7F54` culls the model's meshes again
when the entry is taken by an instance.

**The start-up's six filter models** (PEFilter, PEMorningFog, PEForestFog, PEHildaFilter, PESlitFilter, BlackFilter,
each one model in World/Environment) all have byte 0 of their model record 0, read from the dump (records at 0x1DC,
0x1DC, 0x1DC, 0x1FC, 0x20C and 0x1CC): none is skinned and none reaches `0x002335E0`.

**Shown** (`0x004CF478`): under the same lock, shown takes a pool slot when it has none (or clears the slot's +4);
hidden marks its slot to go (+4) only when the flags have all of bits 1 to 5. **Attach** (`0x004CE68C`): an
object (+0x10 a list node, +0x38 attached) leaves the list it is in and joins the mesh's links (0x14 bytes,
`0x003714B4`). **A state's word** (`0x00584CA8`): word w of material i's state, `states + i * 0x154 + w * 4 + 0x24`.

`startup_model_instance` (tests/differential/test_model_instance.py) makes instances on both sides after the start-up's
render task, manager and singleton, with files from the dump (some bytes changed for the edges), and compares every
block made and every byte written (tests/objects/instance_image.h). The ops are in tests/objects/startup_resload.py.

## Type 2 (`0x002C1754`)

Type 2 (src/game/graphics/model_instance2.h) is a type 1 instance with GPU command lists of its own: two passes of
three vertex arrays of 0x5A elements each, which nothing in this constructor fills. The only call that asks for type
2 found so far is `0x002D3620` in `0x002D34B4` (called from `0x00344264`), which loads Actor/FrescoBase.bch; of the
other call sites of `0x002C2D00`, the 57 whose type could be read ask for other types, and the rest are not checked.

Its vtable (0x006DBB00) is type 1's but for four slots: +0x00, `0x004D0A5C`, runs on into type 1's destructor
(`0x004D0A60`, ALBW-262) with nothing of its own, so the blocks below are let go with the heap they came from, as on
the 3DS; +0x08, `0x00543D14`, is sead's type check (`checkDerivedRuntimeTypeInfo`), which answers yes for type 2's
type object (0x007266FC, made behind its guard 0x007266F8) and type 1's (0x007277EC), so `ModelInstance2` derives from
`ModelInstance`; +0x14 makes its meshes; +0x1C is its init.

**The constructor** (`0x002C1754`) runs type 1's (`0x004D08D4`), then:

- +0x178: a 0x24-byte object (nine words 0) from the current heap, later given the first pass's three arrays and
  0x5A (`0x00432EC0`: each array's count, room and block; an array with no block gets none).
- +0x17C: two passes of 0x28 bytes (`0x002C126C` clears all but +0x18 and +0x1C); +0x1CC to +0x1E0 cleared; +0x1F0
  the 3x4 identity (0x007A96F0); the flags (+0x164) get 0x90000.
- The heap is the resource root's current heap (+0x1FA8), made the current heap meanwhile when there is one.
- The indices: 0x10E halfwords 0 to 0x10D (aligned 0x10) at +0x1D4 with their count at +0x1D0; their physical
  address at +0x1D8, count 0 and halfwords (+0x1DC, +0x1E0).
- Each pass: arrays of 0x5A elements for attribute registers 0 (0xCA8 bytes, +0x04), 1 (0xCA8, +0x14) and 4 (0x870,
  +0x0C), each with its count before it (the elements' constructors do nothing); a list of commands made on the stack
  ("Type 2's commands"), copied to a block of the heap (+0x20, its words at +0x24); the list then walked
  (`0x003FAFD8`) for the parameter words of registers 0x2B0 (+0x18) and 0x228 (+0x1C), stopping at the second.

With no room for the indices the original writes them at address 0, and with none for a list it copies the list to
address 0; ours stops at both (`FIX (A)`, docs/fixes.md). The original's array constructor (`0x00100118`) and
function-local static guard (`0x00100174`) are the C runtime's: ours are a loop and a C++ static.

**Its meshes** (slot +0x14, `0x002C1490`): type 1's draw object (`0x001712B4`) with the vtable 0x006C8B14 and +0xAC
the instance as type 2, found by sead's type check through the instance's slot +0x08: C++'s `dynamic_cast` in ours.

**Its init** (slot +0x1C, `0x002C1294`) runs type 1's (`0x004CE0BC`), then gives the states the number
`0x00522DDC` answers (the object at 0x0070BB18: the number of its +0xF74's fourth color set, +0x04, else 3) through `0x004CE804`.
Each material's parameters' +0xC4 of 0.0 becomes -3.0, in the file itself; a state whose texture words +0x140,
+0x148 and +0x150 are set gets the flags 0x1000, 0x2000 and 0x4000. The first shape's +0x10 object's commands (+0x2C,
+0x30 words) give the parameter word of 0x2B0 (+0x1E4, left as it was when there is none), and the first material's
first texture's commands give those of 0x85 (+0x1E8) and 0x82 (+0x1EC).

**The state number** (`0x004CE804`, type 1's, which only type 2's init calls among the ported code): nothing when the
instance has the number already (+0x15C) and the last argument is 0. With the model's own states, the model's two
sets are looked at in turn for the number, the model's byte +0x100 taking the index of each set with none (below 0)
on the way; with no set numbered, the last of those (else the other set than +0x100's, which becomes its index) is
given the number (+0x08) and each state's +0x20 its material's +0x54 plus the number. The set with the number becomes
the model's +0x24 and the instance's +0x20. With states of its own, each state's +0x20 is so set and its flags get
0x100. The number goes to +0x15C.

### Type 2's commands

Each pass's list, as words: the vertex object's commands for its three arrays (`0x00113388`: the attribute count,
the input permutation, the attribute buffers from 0x007149BC's base, and none of the constants); then 0x80000006,
0x804F02C0 and four zeros; the static floats (1, 1, 0, 0, 1, 0, 0, 0 at 0x0074F648, made behind the guard 0x0070B9D0)
as 0x80000007, 0x000F02C0, f3, 0x007F02C1, f2, f1, f0, f7, f6, f5, f4, 0, 0x7FFF0000, 0x000F02B0; the draw of the
indices (`0x001132E8`, 18 words); for each of the twelve attribute registers either its array's four words
(0, 0x802F0203 + 3i, 0, 0) or its disabling two (0, 0x000F0205 + 3i), and with a constant six more; padding to 16
bytes; and the end (`0x003CC030`).

0x007149BC is set by a static initializer (`0x005A3960`) before main, when the VRAM flag (0x00715919) is still 0 (the
GPU's start, `0x0010190C`, sets it later), so the base is VRAM bank A's flag-0 start (0x03000000 in 8-byte units)
whatever the flag is later; ours computes that where it is read (docs/gfx-memory.md).

**Its mesh drawn** (`0x00171510`). Nothing is drawn while the first pass's first array has a count of 0. Otherwise the material is given to
the shader as any mesh's is, then +0x1F0 as the place it stands, and then the commands of the pass +0x1CC names (the first for a number
past them). Two of their words are changed first: how many corners are drawn, three times that count, whichever pass is in use, and the
shader's switches, those of the file's first shape. So the file gives this mesh its material and its shader, and the game its triangles.
What fills the arrays and +0x1CC isn't ported yet. `startup_own_mesh` (tests/differential/test_own_draw.py) compares it.

`startup_model_instance_two` (tests/differential/test_model_instance_two.py) makes type 2 instances on both sides on
the painting's model from the player's own ActorCommon.szs and on other models, with the object at 0x0070BB18 set by
the test ('mbb18'), the root's current heap set or not ('lch') and the heap running out at each step, and compares
every block made and every byte written (tests/objects/instance_image.h). `gr_vertex_commands` and
`instance_two_leaves` compare the commands' leaves and `0x003FAFD8` and `0x00432EC0` alone.

## The shader holder's draws

The shader holder (docs/render-task.md) has two things to draw of its own (+0x37B68 and +0x37BF8), and an array for each of its three shaders
(+0x37AF4, room for four). Each thing in an array has a byte (+0x12) that says which of four ways it can be drawn, a virtual function for
each:

| Draw | Pass | Bit | Slot |
|---|---|---|---|
| the first, `0x002C1E4C` | 0 | 1 | +0x0C |
| the first | 1 | 2 | +0x14 |
| the second, `0x002C21E0` | 0 | 4 | +0x08 |
| the second | 5 | 8 | +0x10 |

A draw calls the holder's fixed commands, then goes through the shaders: those whose byte for the pass (+0x37C88, six for each) is set have
their array's things drawn, the shader given before the first of them. It says it drew in any pass below 6. A bit of the word at 0x0070BA10
leaves it out, and then it says so too.

**Nothing in the game uses them.** The holder is found through 0x0070BA08, and seven places in the binary name that address: its making, its
end, the start's setting it to 0, these two draws, and two that take its second shader's symbols (`0x002C02C4`) and its lists (`0x0054391C`). None puts anything in an array, sets one of
the bytes or puts a draw in one of the render singleton's lists, and only the two draws name 0x0070BA10. They are ported, never called.
`startup_shader_draws` (tests/differential/test_own_draw.py) compares them on made-up things.

## A model's culling trees (`0x00522FA4`, `0x00567198`, `0x005688C0`)

A model whose record's byte 0 has bit 2 has a table at +0x68 (+0x6C records of 0x1C bytes), one for each mesh,
written by the converter: +0x00 its tree's nodes, +0x04 their count, +0x08 and +0x0C an array as long (not read by
the culling), +0x10 its segments, +0x14 their count, and +0x18 a word (0xFFFF6E89 or the like; not read). A node is
8 bytes: +0 its first child (itself for a leaf), +1 a second, +2 the node to go on to (itself at the end of the
walk), +3 its first segment and +4 how many. A segment is two words: a start and a length; bit 31 of the first
segment's start is a shift that every distance between starts takes.

`0x00522FA4` builds an instance's arrays for the culling, as the other blocks of an instance are built: from the
sizes' fifth, an 8-byte entry a record with room for a 0x18-byte box (the least x, y and z, then the most) for each
node (`0x00566D08`); from the sixth, a 12-byte entry a record with room for (segments + 1) / 2 runs of 8 bytes and a
count (`0x00566E28`). It then culls each mesh (`0x005688C0`) through a view on its stack with neither a box nor
planes, which keeps everything.

`0x005688C0` culls one mesh: the runs' count is cleared, and each call of `0x00567198` gives the next run of nodes the
view does not leave out, written as the first segment's start and the last one's length plus the distance between
their starts (shifted). `0x00567198` walks the tree from the cursor's node: a node is tested against the view's box
(when used) and up to six planes (a point is outside a plane when `a·x + b·y + c·z + d` is above 0; the node's box is
tested at its nearest and farthest corners), giving outside, inside or across. Outside goes on to +2; across with
children goes down to the first child; inside, or across at a leaf, starts a run, which the following nodes extend
until one is outside. Only the per-frame caller (`0x004CFF08`) gives a view with a box or planes and fills the nodes'
boxes; the tests call `0x005688C0` directly with drawn views and boxes.

Four changes give the same results on every input, so no test can see them, and breaks of them are not caught:
- The two parts of the walk pick a plane's nearest x corner by `a < 0` and by `a >= 0`. These differ only when `a`
  is NaN, and then the product is NaN either way.
- A node left out while a run is extended sets the cursor to its +2. Setting it to the node itself instead gives the
  same next run, because the next call tests that node again, finds it outside and goes on to its +2.
- A slot given back is cleared before it is taken again. Everything the clearing writes is written again afterwards,
  once there is room for the slot's bytes.
- `0x001B7F54` culls a slot again through a view with nothing in it, which gives the same runs as the first time.

## What the camera sees

Every frame the render singleton's calc (`0x001312BC`) asks each instance in its list which passes draw it, places it in
the render holder, and makes its meshes ready. This is the part before the list of what is drawn is sorted and sent:
src/game/graphics/model_cull.cpp and holder_2330f8.cpp.

**Which passes** (`0x004CEF4C`, +0x168, a bit for each of seven): none when the instance is hidden (+0x30), when it keeps
an actor (+0x54) that is gone or not to be drawn (`0x00584150`: the actor's +0x2D6), or when it is faded out (+0x154 not
above 0.0; a NaN too). Otherwise every pass whose bit is clear in +0x164, unless the instance has a shadow slot (+0x164
bit 26) and the slot's byte says it is out of the view. The passes of the frame before go to +0x169, 0 when the
instance missed that frame, so the frame it comes back is known. Bit 17 of +0x164 says it was out of the view.

**The room's fade** (`0x004ECF14`, `0x00582014`), for an instance with bit 29: +0x154 becomes +0x158 times the +0x3F8 of
the room its actor is in, through the instance's slot +0x18. The actor whose number is the one Link's object names is left
alone. Types 1 and 2 only keep the number; type 0 (`0x002C3EB4`) holds it to 0.0 to 1.0 and, when a fade starts or ends,
moves its meshes to the room's layer after its own (+0x3FD) and back. 1.0 is told from less by its bits as a signed
number, so a NaN counts as solid or fading by its sign.

**The halves.** The render holder has two halves and fills one while the other is in use: +0xB848 is the half being filled,
and +0xB904 tells `0x002330A4` and `0x002333F4` to place the instance in the other. Those two only place it (its
number and matrix); `0x002331F0` and `0x00233450` also work out what the half's view leaves out. Each half has a view for
each kind of slot, at +0x00 and +0x158C: a box and up to six planes (`H3dCullView`).

**A model with culling trees** (`0x001B7D64` over `0x004CFA28`): each tree's leaves are the model's own boxes (a center
and half its size) moved by the instance's matrix, a skinned one's by its bone's; each other node is the box round its
two children, taken from the last node to the first. Then every mesh is culled through the view (`0x005688C0`, above), and
the slot's byte for a mesh is 1 when nothing of it is left.

**A model without** (`0x004CF600`): one sphere, the model's center moved by the matrix with its radius times the largest
of the instance's three scales. It is out of the view when it is wholly outside one plane; touching counts as in view,
and so does a NaN.

**The Culling thread** (`0x0025ED4C`, `0x00232F40`, `0x001B7E40`). When the camera is still, the calc only places the
instances in the half that is not drawn and hands it over (`0x00233828`: +0x7D and +0x1609 set, +0x7C and +0x1608 cleared). The thread
wakes every millisecond and, with its byte +0x8C set (the calc writes there whether the camera was still), takes the half
that is not drawn:

1. Which half that is, read under the holder's second lock (+0xB8E8). Nothing more unless both +0x7D and +0x1609 are set.
2. The second array: each slot used, of an instance and not given back gets its +0x35 from `0x004CF600`, under the holder's
   first lock (+0xB8CC), taken and let go for each slot. Then +0x1609 is cleared and +0x1608 set.
3. The first array (`0x001B7E40`): each such slot's meshes culled as `0x001B7D64` does, under the first lock and the
   slot's own, the first let go first. Then +0x7D cleared and +0x7C set.
4. With +0xB904 still set, the half's +0x5C18 is the number of the calc (+0xB8C8), under the second lock. The next calc
   draws from the half with the higher number and fills the other.

Both loops run to the count there was at their start, and look at the first slot for one past the count by then. Whether a slot is
in use and whose it is are read before its lock is waited for: a slot given back meanwhile is culled all the same.

What both threads touch, and what guards it:

| What | The main thread | The Culling thread | Guard |
|---|---|---|---|
| the half drawn, +0xB848, and the halves' +0x5C18 | chosen and written in `0x00232D34` | read, and its half's +0x5C18 written | the second lock where the camera is still; the camera moved: none |
| a half's four bytes | read in `0x00232D34` and by whoever draws; set by `0x00233828` | read first, turned round when done | none |
| a half's views, its slots' matrices and instances | written before the half is handed over | read | the four bytes: a half handed over is not written until it is done |
| the slots' instances, forgotten before a half is filled again | `0x00232D34`, only in a half that is done where the camera is still | read | the first lock there; the camera moved: none |
| a slot given back, +0x6D and +0x6C | `0x00232C04` | read | the slot's lock for the write, none for the read |
| a second array's slot given back, +0x36 and +0x34 | `0x00233370` | read | none |
| the counts and the thread's +0x8C | the calc, and an instance made or taken down | read | none |
| the instance's size, ball and joints | everything alive | read | none |

Where it says none, the one processor is the guard: the thread has the main thread's own priority (0x30 to the kernel), so it runs only
while the main thread waits, and the other way round (docs/native-objects.md, "Threads"). The same holds for ours, whose threads
hand the core over under one host mutex, so nothing is read on one while it is written on the other.

**Made ready** (`0x004D033C`), for an instance some pass draws:

- The first time (bit 23), an instance with an actor and no number for its states yet (+0x15C below 0) asks for one: the
  actor's slot +0x2C (`0x00588C58`), which gives a number of the lights of the actor's room, or the lights' own with no
  actor. Then its pose is set (`0x004CEAF0`, docs/poses.md).
- Each mesh is brought up to date (`0x001710CC`): +0x9C says whether its bit shows it and its slot's byte leaves it in; its
  key takes the number of its material's state when that changed. Then each mesh the pass 0 draws, or that has +0x9D
  set, goes in the render singleton's array at +0x1870 (`0x0012F880`, 0x200 at most; more are dropped).
- Its two colors move a step (`0x0026EEE0`). A color asked for is reached in 20 frames (0x0070BA28), at once in the frame
  the instance appears; the colors are the asset singleton's first two lists (a scene's "mat" and "shd"). They are written
  in the states' +0x24 and +0x28 only when bit 14 asks for it, and bits 19 and 16 keep one or both of them out of it.
- Its pose again, unless it was set just now (bit 27) or the caller says not to. Last, with bit 28 and its skeleton's bit
  0, the parts that always face the camera (`0x003FA428`, not ported: ours stops there).

**Type 0's pairs.** The first of a pair (`0x00550954`) is drawn when its material writes depth and the instance is not
faded out; the second (`0x005507F0`) when it doesn't, or while the instance is partly faded. The second takes the first's
+0x9C (`0x00330D80`).

`startup_model_cull` (tests/differential/test_model_cull.py) runs all of it on instances of the player's own
WaterFlowB1Ea, Quicksand (skinned) and FrescoBase, with the views, actors, rooms, lights and colors made up. It
compares everything these functions can write; on the original's side a write anywhere else fails the test
(tests/objects/startup_cull.py). `startup_calc_draw` runs it inside the game's own calc (`0x001312BC`), where the view is the
one the game's cameras make: the camera passes by an instance until it is out of view on each side, moved and still, and with
the thread at work between two calcs. `startup_culling_thread` runs the thread's work by itself, by direct calls and by the thread, with the
main thread holding each lock in turn and changing what it guards.

## A mesh's drawing

A mesh is drawn by calling lists of commands that were made when its file was loaded. What the game writes each frame is only what can have
changed since: src/game/graphics/mesh_draw.cpp. A mesh is asked for with the kind of pass (`0x00170328`, its slot +0x08); one that isn't in
that pass (slot +0x10) says no and writes nothing.

**The material** (`0x001708A0`, src/game/graphics/mesh_material.cpp) comes first. The render singleton remembers what the last mesh drawn left
in the GPU, and only what differs is written:

| What | Written | |
|---|---|---|
| the shader | when it isn't the last one's (`0x00170378`) | its lists are made when the file is loaded: one with the whole program for another file's shader, one for another shader of the same file, and one more for when a geometry shader comes or goes (none of the default file's 60 has one). The view of the layer goes with it |
| the fog (flags bit 4) | its switch and color always; its table of 128 steps when the environment is another (`0x00565130`) | without the bit, fog is turned off |
| the lights, the tables and the textures | nothing for the same material again; for one with the same name and the same light, the material's own lists only | otherwise the lights whole, from what the material's state kept (`0x00564C14`; docs/lighting-setup.md, "A material's lights, step by step"), or written anew when the light's row was filled for this frame (`0x005655D0`) |
| the values the shader reads | for a material that has some (flags bits 9 to 15, +0xE4) | `0x00565204`: "What a material gives the shader", below |
| the instance's own two colors (instance flags bit 18) | always | in each of the six stages that takes one of them (`0x004CF6E0`); bits 19 and 16 leave one out |
| the tables of the eight lights | when the light is another one and changed this frame | how a cone fades to its edge, and a light with distance (`0x00565904`) |
| the stencil | for an instance with bit 21, 20 or 15 | with the first two the mesh leaves the mark 0x80 or 0x40 wherever it is drawn; with the last it is drawn only where the mark 0x20 is already, and leaves it. The word at `0x0070BB6C` says which of the bits count: all three, and nothing found changes it |

An instance with bit 13 has its lights written there and then each time (`0x00565B8C`). Last, what is attached to the mesh is called, in its
order. A lighting table is looked up for the size of an angle alone or for both its signs: that is a bit of the table's own first byte,
gathered for all six in one word (`0x00565A10`).

`startup_mesh_material` (tests/differential/test_mesh_material.py) compares it on dgn_MiniCommon's twelve materials, Demo10's, TitleLogo's,
BowA's and GtEvBottleBee's, each after itself, after another and after nothing, with the lights the game makes.

**What a material gives the shader** (`0x00565204`, src/game/graphics/mesh_uniforms.cpp). What the file's own lists say of a material never
changes. An animation, or the game, changes the copy in the material's state instead and sets a bit of its flags, and from then on that part is
written each time the material is:

| Flag | What is written |
|---|---|
| bit 10 | the constant color of each of the six stages, one of the state's colors by a digit of +0x08: 0 to 10 those from +0x24 on, 11 the one at +0x50. (12 to 15 would be the first row of the first texture's matrix. No material of today's format in the dump asks for one.) |
| bit 11 | the color blended with at the end (+0x50) |
| bits 12 to 14 | the first, second or third texture's place is worked out again |
| bit 15 | the three textures' border colors (+0x130) |
| bit 9 | MatAmbi and MatDiff, the colors for the light around and a light's (+0x40, +0x44), each byte divided by 255; MatAmbi's last number is the parameters' +0x88 |
| bit 0, with bit 9 or when the light's row was filled for this frame | the colors of the row's lights that are on, each times the material's (`0x00565D80`, `0x00562A88`), then the light around: the row's times the material's plus what the material gives off (+0x3C), at most 255. A light's second shine is left as the light has it when bit 4 of the parameters' +0x06 is set |

**Where a texture is taken from** (`0x003FA8AC`). A texture's place is a record of 24 bytes in the state (+0xE8 on): whether it is to be worked
out (bit 0 of its first byte, which is then cleared), how its scale, turn and move are put together, its mapping, a camera's number, and the
numbers. They make a matrix (src/game/engine/texcoord_math.h), and the mapping says what becomes of it:

| Mapping | |
|---|---|
| 0, 2 and above 4 | the matrix as it is. 0 is by the corners' own coordinates; for 2 the shader takes them from where the surface faces |
| 1 | the lights' buffers' own matrix (+0x10) in its place |
| 3 | times a view's projection, then the view: the texture lies on the screen, not on the thing |
| 4 | the same from a light's place, with the depth made to go from 0 to 1 by the view's near and far (its second byte: 0 and 2 all three rows by one over the distance between them, 1 only the third) |

The view is one of the lights' block, by the camera's number plus one; those of 1, 3, 4 and 5 are worked out again each time when the view is in
use. With 3 and 4 the texture's move is kept apart, in TexTran: the first pair for the first texture, the second for the others. With 4 it is
always the first pair, whichever texture it is.

The shader has three matrices, TexMtx0 to TexMtx2 (3, 3 and 2 rows). Which of them a texture's goes to depends on the material's kind (the high
four bits of the parameters' +0xA4), so that one texture's place can serve two. When any is made, all eight rows are given. Of the 16,537
materials of today's format in the dump, 16,350 have mapping 0 for their first texture and 186 mapping 2. One has 3 (SlitImage, in ActorCommon), and
none was found with 1, 4 or 5 for any texture.

`startup_mesh_uniforms` (tests/differential/test_mesh_uniforms.py) compares each part on ten of the game's models, SlitImage among them, and
on made-up states, views and lights, with numbers that are none, endless, tiny and 0.
**What is attached to a mesh** changes something of its material before the shape is drawn. Two kinds are known. A texture of its own
(`0x00330018`; four places make one) takes the place of the material's on one of its three units. The picture's filter's
(`0x0038789C`) replaces the constant colors the material's six color stages take: it has six colors of its own, each used or not, and
the state's +0x08 says which of the six each stage names.

**A model that fades** (type 0, src/game/graphics/mesh_pairs.cpp) has two things to draw for each mesh, so that its far side doesn't show
through its near one while it is see-through:

| | The first (`0x00330B40`, in the instance's layer) | The second (`0x003308E0`, in the layer after it) |
|---|---|---|
| solid | the mesh as any other | nothing |
| partly faded | only how far away it is, in the depth buffer: nothing seen | the mesh, mixed with the picture by how solid it is, only where its depth is the very one the first wrote |
| faded out | nothing | nothing |
| a material that doesn't write depth | nothing | the mesh as any other, solid or not |

The first needs no colors, so it takes the plainest material there is, the one of the hidden surface the render singleton keeps
(+0x2BE4). With an alpha test on, the material's own texture says where the holes are, so its own is used, without its lights and with
the writing of colors turned off by a list (+0x2BF0). The second starts its material over when the last mesh drawn was a first of
the same material. It turns the alpha test off and calls the list that mixes and compares the depth (+0x2BE8). How solid it is goes in the mixing color's
alpha, from 0 to 255, rounded down.

`startup_mesh_pairs` (tests/differential/test_mesh_pairs.py) compares both, and both attached things, on BowA's, dgn_MiniCommon's and
TitleLogo's meshes, at each solidity and after each kind of mesh.

**Where it stands** (`0x00170558`). The shader keeps a matrix for the instance and, for a mesh with bones, up to 20 more. With the last mesh
drawn one of the same instance, the first is there already. Otherwise it is given again: the instance's own (+0x104), or for one with
bones no movement at all, since each bone's matrix has it in it.

**The shape** is the mesh's opening list, then its triangles, then its closing list. There are four ways:

| Bones | A culling tree (+0x164 bit 25) | |
|---|---|---|
| no | no | `0x005681C0`: the first group's list, all of it |
| no | yes | `0x00568798`: only the segments the camera sees, each a run of the list of corners |
| yes | no | `0x005683D0`: each group's matrices, then its list |
| yes | yes | `0x00568224`: one bone's matrix, then the segments seen |

**The groups.** A mesh with bones is cut into groups, each with the numbers of its bones: at most 20, which is all its record in the file and
the game's own memory have room for. Bit 0 of a group's first byte says its corners are shared between bones (smooth): each matrix is the
bone's now times the inverse of where it was when the model was made (the bone's +0x2C). Bit 1 says each corner has one bone (rigid): the
bone's matrix as it is. With neither, only the first bone's is given. Of the 4,027 models looked at (each archive's copies counted), no
mesh with bones has a group with neither bit, with no bones or with more than 20.

**The segments.** The slot of the instance in the render holder has the runs `0x005688C0` found ("What the camera sees"), of the half looked at
last, or of the other while that one isn't done. Each run is nine words for the GPU, each with the
register it is for: where the run starts, how long it is, and the order to draw. The table's
entry for the mesh (0x1C bytes, the model's record +0x68) has the shader's switches at +0x18 and the bone at +0x1A.

`startup_mesh_shape` (tests/differential/test_mesh_draw.py) compares every word written, for BowA, BowR, TitleLogo, GtEvBottleFairy, Bee,
WaterFlowB1Ea and Quicksand, posed anyhow, with bytes of the first ones' groups changed for what no file has.

## Letting a file go (`0x003FD0C8`, `0x003FC784`)

A .bch resource's delete (`0x002347C8`) calls `0x003FD0C8` on its prepared file when the last load's +0x37 was set
(the resource's +0x11D), as the post-effect filter's heap is destroyed when the filter is set up again. It undoes what
the loader did, so the file could be prepared again (`releaseBch`, src/game/graphics/bch_file.cpp):

- A file not prepared (the header's bit 1 clear) is left alone (answer 0); one with the header's bit 2 (no list in
  block A) too, with the answer 0x80000010.
- Every model's materials (the contents' +0x00, each material 0x2C bytes) have their shader (+0x08 of their
  parameters), six LUT entries (+0x8C to +0xA0) and three textures (+0x04 to +0x0C of the material) cleared to 0:
  what `0x003FC460` bound. The parameters' words are cleared only when the material has parameters (all of the dump's
  do); the textures' words always.
- Each entry of the contents' list at +0x3C whose byte +0x28 has bit 3 has +0x4C and +0x50 cleared (the dump's
  LightSet files; all but bg_dgn_Dark's second have the bit). Nothing of the loader's writes them.
- `0x003FC784` walks the relocation table again in its order and turns each word back into a number: the number in
  it now, type 3's moved from the commands as read back to the commands, types 5 to 8 and 10 to 13 taken instead from
  the next word of block A's list, less the address of its type's part (types 14 and 15: the contents). For every type
  but 14 that gives the offset the file had. **Type 14's words don't come back:** the relocation stored VRAM's physical
  address / 8 there, which has nothing to do with the offset, so the release leaves VRAM's physical address / 8 less
  the contents' address (a number that depends on where the file was loaded). A word both cleared above and relocated
  would come back as 0 less its part's address; none of the dump's files has one. Type 15 can't be met: a table with
  one fails the relocation, so its file is never prepared.
- The header's bit 1 is cleared and the prepared file's +0x2C (the file) set to 0.

Ours writes the original's numbers into the file's bytes and drops the relocation, the bindings and the texture lists
from the prepared file, whose words then read as the original's do; the words written are listed in its `released`
for the tests. Where the original reads through null or past a part (no prepared file `0x003FD0D4`, a prepared file
with no file `0x003FD0E0`, a released file's pointer, records past their parts) ours stops (FIX (A)).

The test, startup_bch_release (tests/differential/test_bch_release.py), lets go of the dump's files of each relocation
type, with the commands moved to VRAM, with lights with and without bit 3, with no models, three, and a model with no
materials, and with no relocation table; a file not prepared, with bit 2, let go of twice, not set up, and with no
prepared file.

## Back from VRAM (`0x0023387C`)

A .bch resource's slot +0x1C (`BchResource::leaveVram`), called for each file of the stage being left (docs/world-frame.md, "The next stage"). A file with nothing in VRAM (+0x11C 0) is left alone, and the other kinds of
resource do nothing there (`0x0014AFE4`). Otherwise, with the render holder's first lock held and the given heap current:

1. The file is let go of (slot +0x20, the section above), so its words are offsets again.
2. It is set up as `create_` does, with the flag that lets parts go to VRAM (`0x0070BC20`) cleared: every part stays where the file was read, and blocks A and B are new ones from the given heap. The code for
   parts in VRAM is there all the same and can't run. The old blocks are not freed.
3. The models' materials are bound again. The last file looked in is the one found the first time (+0xE0), or else the map's.
4. Each model (`0x0016E354`) gives its materials' states their textures again (`0x00566C34`), marks them changed (bit 8), and puts each material's command list back in its parameters.
5. Each of its instances (`0x004D0804`) does the same for its own states, gives back its slot for culling and claims a new one, and sets bit 14 of its +0x164.

**A quirk**: only the file's own models are told. A model of another file that borrowed a texture from this one keeps the texture's old place in VRAM. In ours a texture's word is read through its file when it is
used (`BchWordFrom`), so there it follows the file. Whether the game ever has such a model on screen then was not checked.

A file that can't be set up again and has models faults in the original; ours stops (FIX (A)). Tests: `startup_neighbor_leave`.

## Taking an instance down (`0x004D0A60`)

Type 1's destructor (`0x004D0A60`, `ModelInstance::~ModelInstance`) is reached when the heap holding an instance is
destroyed, as the post-effect filter's is when the filter is set up again. In order:

- **Its pool slot** (+0x4C), when it has one: the slot's instance cleared and its byte +4 set (the slot is to go), +0x4C
  cleared.
- **Its shadow slot** (+0x13C), when 0 or more: with the flags' bit 25 the render holder's first arrays give it back
  (`0x00232C04`: in each half the entry the slot names, the first when the slot is past the count, when taken (+0x6C):
  under its lock +0x6D set and +0x6C cleared); else with bit 26 its second arrays (`0x00233370`: the same way, +0x36
  set and +0x34 cleared); with neither, nothing. Then +0x13C is -1 and bits 25 and 26 cleared.
- **Its places in the render singleton's list (+0x10) and its model's list (+0x3C)**, left.
- **The four walks over the draw lists**, each told "out" (below).
- **Every slot of every mesh** (+0x5C, then the second list at +0x68), seven a mesh, taken out of the list it is in;
  a null mesh is read through (`0x004D0B9C`, `0x004D0C10`).
- Last, sead's IDisposer's destructor (`0x004A1520`): its vtable, out of its heap's list of disposers
  (`0x0049AFE4`), and its heap word set to the word at 0x007151D8 (1), so a second destruction leaves the heap alone.

**The draw lists.** A mesh (0xB0 bytes) has seven list places (+0x04 on, 0x10 bytes each: sead's list member, its
list at +0x0C). Four walks put an instance's meshes in or out of four of the render singleton's five lists (+0x288C,
0xC bytes each): `0x004CE4C8` slot 1 in its second list, `0x004CF864` slot 3 in its third, `0x004CF294` slot 4 in its
fourth and `0x004CF118` slot 5 in its fifth. Each list function (`0x0012F7EC`, `0x00130040`, `0x00130778`, `0x001306E4`
in, `0x0012FBAC`, `0x001302A8`, `0x00130930`, `0x001308BC` out) works under the singleton's first lock (+0x2BAC) and
does nothing to a node already in a list (in) or in none (out). Given a mesh number (the first two walks), a walk puts
that mesh in or out of both mesh lists (in also clears the flags' bit 1 or 3), with no check of the flags. Given none,
it reads a bit of the flags (+0x164; set means out), returns when it already says what was asked, else writes its own
bit and walks every mesh of both lists:

| Walk | Reads | Writes | Index: in clears |
|---|---|---|---|
| `0x004CE4C8` | bit 1 | bit 3 | bit 1 |
| `0x004CF864` | bit 3 | bit 3 | bit 3 |
| `0x004CF294` | bit 4 | bit 4 | (no index) |
| `0x004CF118` | bit 5 | bit 5 | (no index) |

Two quirks: the first walk reads bit 1 but writes bit 3 (the second walk's), so it never stops itself from running
again and it turns the second off or on; and every "out" function lowers the count of its own list, not the list the
node was in (the same list in all the code ported so far). A mesh number past a list's count gives no mesh, which the list function
reads through (`0x0012F7F8`, `0x0012FBB8`, `0x0013004C`, `0x001302B4`, `0x00130784`, `0x0013093C`, `0x001306F0`,
`0x001308C8`); with a shadow slot and no render holder the release reads through null (`0x00232C30`, `0x0023339C`).
Ours stops at each (FIX (A)). Nothing ported fills the second mesh list (+0x68); the tests give it one.

The test, startup_instance_down (tests/differential/test_instance_down.py), calls the walks ('mlist') and the
destructor ('mdel') alone on instances 0x002C2D00 made: every mesh into each list and out, again, by number, with
"in" given as 2, out of lists they are not in and in twice, an instance with no meshes, a second mesh list (the
first's array, or another instance's in the lists, or shorter than the first), a mesh number past either list, no
pool slot, and the shadow slot given back by each array, kept, not taken, and past the arrays' counts. Every word of
the lists it changes is compared, but the instance's heap's list of disposers, of which only the instance's own node
and its neighbors in the test's blocks are (tests/objects/instance_image.h).

## The animator (`0x0016A2FC`)

A model's animator (0xA8 bytes, src/game/graphics/model_animator; the names are ours): the game's hold on the
animations it plays on an instance, made by hundreds of its objects. The start-up's first is the post-effect filter's
(docs/render-task.md, "The post-effect filter"). Its constructor (`count` animations, an unread pointer, `plays`):

- **+0x00 the kind** -1, then the first animation's (its record's +5) once one is put in (`0x0016A2A4`).
- **+0x04, +0x08 the table**: `count` words from the current heap (`0x0010CEE0`), each 0; none when `count` is not
  above 0 or there is no room. An index past the table writes its first entry; with no table at all the original
  writes through null (FIX (A)).
- **+0x0C and +0x18 two play arrays** (a count 0, room and pointer each): `plays` elements of 0x28 bytes each, from the
  current heap through operator new[] (`0x0010BA78`, `0x00100118`), each -1, 0, 0.0, 0.0, 1.0, 0.0, 0 and bytes 0
  (+0x1C), 0xFF, 0, 1 (+0x24 to +0x26) (`0x00270A2C`); +0x1D to +0x23 and +0x27 are left as they were.
- **+0x24 what the next step is to start** (docs/animations.md, "How the game plays one"): a fixed array of three (count 0, room 3,
  its own +0x30), then a fade of 10 frames at +0x78 and byte 0 at +0x7C (what played before stands still); +0x80 0,
  bytes +0x84 and +0x85 0, +0x88 0.0, +0x8C 1.0.
- **+0x90, +0x94 twice `plays` slots** of 0x14 bytes (`0x00169A28`: four words 0), and +0x98 to +0xA4 0.

**Its set-up** (`0x0016A02C`, tracks, frames, an instance): the most tracks (record +0x10) and frames (record +0x06,
a halfword) over the table's animations, or the arguments when above 0. One block of the current heap (its slot +0x18,
alignment 4) holds, for each slot one after another, room for that many targets (2 bytes each, from the next word:
`0x003FA3F4`, each 0xFFFF) and frames (32 bytes each: `0x003FAF74`, words +0x00 and +0x04 0 and floats +0x08 and +0x0C
0.0); each slot's +0x10 is cleared. With no block the arrays start at address 0, so only the first is null and the
rest are at small addresses (ours stops, FIX (A)). Then an array of tracks + 1 halfwords (+0x98 0, +0x9C, +0xA0),
not written; with an instance each animation is bound to it again (`0x0013388C`); +0x85 is set.

**Bound again** (`0x0013388C`): the animation's +0x04 becomes the instance's model (+0x50), and by its kind its
targets are bound to that model's bones, materials or shapes as in `0x00133600`; a material animation with a texture
track has its textures bound again, and the materials it moves marked in the instance's own states (+0x20) when it has
them. Its answer, 1 unless the binder's has bit 15, is not used by the set-up. In the filter's set-up the instance is
of the same model the file's animations were first bound to (`0x00133600`), so the model it stores and the textures it
binds again are the ones already there: a break that skips either is not seen by the test (the markings in the
instance's own states are).

**Bound to a model alone** (`0x00133790`): the same with a model in place of the instance, and the model's own states marked. The model can be another file's than the animation's, as Link's
is (docs/link-models.md): the tracks' names are looked for in the model's file. `0x00533304` finds an animation in a file by its name and its record's kind, null when there is none.

`startup_post_filter` (tests/differential/test_post_filter.py) sets up the filter with the dump's environment files and
others (a texture track: GetItem/GtEvNet.bch; visibility animations: Demo/Demo7.bch; no frames:
PlayerItem/BoomerangA.bch), and with rooms at which each of the animator's blocks is missing.

## In native objects (#847)

The original's relocation turns offsets into 32-bit addresses written into the file. Ours never writes the file
(decision #847, the lead's word on ALBW-187): each place is a `BchPlace` (a host pointer for main memory with the 3DS
address the original would have, which its alignment checks read; a number for VRAM, #848), and each relocated word
is a `BchRelocation` record kept in the prepared file's object, in the table's order: where the word is (part,
offset), what it names (part, offset) and its type, the form the GPU would read. Block A's list is kept the same way
(`H3dResource::appended`). The later stories read a pointer of the file through these records (the word at a part
and offset names that part and offset), never through the file's bytes, so the file stays as read and every pointer
is a host pointer or a span. A relocated word the game writes over later is kept the same way (`H3dResource::given`, `bchGive`) and `bchWordAsRead` answers it:
the address of the picture in the commands of the texture of Link's painting (docs/link-models.md, "The painting"). It is forgotten when the file is let go of or prepared again. Our renderer is not told of it.

The 3DS forms (an address, a physical address, VRAM-relative) are not stored: our renderer is the platform's, not
the 3DS GPU. The test writes them from the records.

## Testing

`startup_bch_file` (tests/differential/test_bch_file.py) loads .bch files from the player's dump with the direct
factory, makes a .bch resource, then runs `create_` up to its call of `0x003FCCF8` (`bcreate`) and all of
`0x003FCCF8` (`bsetup`), each on both sides. The original's side ends the first call where the pc reaches the next
one (`_Original.call_until` in tests/objects/startup_run.py); ours calls `place_` and `setUpBch`, the same code split
at the same call. Everything written is compared byte for byte: the resource, the object, block A's list, the
file's relocated words, and for each shader record its object, work buffer, lists and record words. The default
shader is read through the boot record of RegionBoot.szs (`fload` on device `a0`), as the start-up makes it.

**The converter** (tests/objects/bch_image.h) writes our records as the original leaves memory: `bchWord` gives the
word the original stores for a record (its address, physical forms through `nn::gx::virtualToPhysical`),
`writeBchPlaced`, `writeBchPrepared` and `writeBchSetUp` the words of each step, `writeBchModels` the words the
models' binding wrote.

Edges the dump's files don't reach are bytes of the loaded copy changed at run time (`bpoke`): each part off its
alignment, the magic, the versions, the prepared bit, a type-15 word, a wrong count, bit 2 with every listed type,
an empty table, block B, and the VRAM routes (sizes that fill bank A or B, or fit neither). For the shaders: block B in
VRAM, a geometry shader chosen (with +0x14 of 1 and of 0), a record with no binary, code past 0x200 words, binaries
cut to 3, 1 and 0 shaders (their program header moved up with the table), shaders with no constants or with int and
unknown ones, no records; blocks A and B are grown in the header where the edges need more room. What no case
reaches is listed in the test's waivers with its reason.

`startup_bch_models` (the same file) runs the models' walk alone (`bmodels`: a stub enters `create_` at `0x0023437C`
with its registers, up to `0x00234448`; ours calls `bindModels`) and all of `create_` (`bfull`), after a start-up
with the render manager holding the default shader and the LUT file (`bmgr`); `bfall` and `bmap` set the fourth
file. The dump's model files give one value for most of the mapper's bytes, so the rest are poked: every kind of the
first unit (a cube map among them, whose list is padded), every filter, LOD biases of 0, infinite, NaN, below -16,
around 0 and past 16 on each unit, format 0xC, materials with their shaders already set, a model with no materials,
a material with no parameters or a LUT with no sampler (the relocation moved off the word), a sampler not in its
table, an empty table (the LUT file's), a name tree whose root points at itself, and the fourth file from each
place. `create_`'s end: the uploads (block B alone, each part with no room in VRAM), the heap with no room for a
model's or an animation's object (`lfill`), and an animation in each list (SlitChangeFirst's moved to the third).

`startup_bch_objects` (the same file) runs all of `create_` over model files with no animations (Bow, Hookshot,
Heart, GtEvBoomerang, OreSword and Demo10 end at their animations' objects) and compares the models' objects byte
for byte. The dump gives most paths; the rest are poked: a state's flags without bit 0, no materials, command lists
of none, one, a cut-short and a misaligned command, both registers' bits, a bone moving, turned past 65536 units
each way and with no inverse, no box, no user data (the relocation moved onto the record's +0x68 word, which then
names two records), a box longest in its third axis, no shapes, no bits, a material with no parameters, the render
manager's records for each of the default shader's shaders, and the heap with no room for each block in turn.

`startup_bch_animations` (the same file) runs all of `create_` over files with animations of each kind
(BoomerangA's skeletal one, BombS's and GtEvNet's material ones, Demo7's visibility ones, and SlitChangeFirst and
Demo050_Common with no model) and compares the animations' objects and the states they mark. Pokes give every track
kind a material animation marks, names not found (moving a name's word, as a name's text may be shared with what it
names), kinds 2 and 3 on a model, no tracks, no textures, kind 0x30 for bones and shapes, a texture track and none,
and the heap with no room for the object and each array.
