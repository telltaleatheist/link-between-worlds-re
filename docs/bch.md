# The game's .bch loader

What the game does with a .bch file once it has read it: `BchResource::create_` (`0x00233F4C`, the .bch resource's
slot +0x18) places the file's parts, prepares the file and sets up its shaders (`0x003FCCF8`), binds its models'
materials, sends the moved parts to VRAM, then makes an object for each model and animation. Ours is in
`src/game/graphics/render_mgr.cpp` (`create_`, `place_`, `bindModels`) and `src/game/graphics/bch_file.cpp`
(`prepareBch`, `setUpBch`, `relocateBch`, `setUpShaders`, `bindMaterials`, `findName`). The model and animation
objects (`0x0016E460`, `0x0016DAD0`, `0x00133600`) are not ported: the program stops there, so a file with neither
(the default shader, the LUT file) is created to its end, and the start-up goes on past the default shader's load
(it stops at `0x00505134`, in `0x00505094`: the shader's uniform records and the LUT file's load are not ported). The renderer's own reader of the format, which leaves the file untouched, is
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
model's (0x104 bytes, `0x0016E460`) and an animation's (0x18 bytes, its six words 0, `0x00133600`), not ported.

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

## In native objects (#847)

The original's relocation turns offsets into 32-bit addresses written into the file. Ours never writes the file
(decision #847, the lead's word on ALBW-187): each place is a `BchPlace` (a host pointer for main memory with the 3DS
address the original would have, which its alignment checks read; a number for VRAM, #848), and each relocated word
is a `BchRelocation` record kept in the prepared file's object, in the table's order: where the word is (part,
offset), what it names (part, offset) and its type, the form the GPU would read. Block A's list is kept the same way
(`H3dResource::appended`). The later stories read a pointer of the file through these records (the word at a part
and offset names that part and offset), never through the file's bytes, so the file stays as read and every pointer
is a host pointer or a span.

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
