# Model geometry (BCH models)

The reader is `src/platform/assets/bch_model.{h,cpp}`, built on `bch_view` (the container). It reads every model's bones, meshes, vertex
layouts, index buffers, bone palettes and the file's shader list. Vertex and index bytes stay in the file: a mesh holds offsets, and
`read_vertex_attribute` and `read_index` decode one value at a time, bounds-checked. Nothing draws.

Sources: the layout follows `native/assets/bch.c` of albw-native (GPL-2.0-or-later, by spacestate1, credited), read against files of the
USA dump. The game's own model code was **not** checked for this story: the addresses in albw-native's notes are for the EU build
(decision #829), none was verified in our `code.bin`. What is stated below rests on albw-native's reader and on the dump check at the end.

## Layout

Model object (0x98 bytes, from the models table, content section 0): +0x04 world matrix (12 floats, 3x4), +0x38 material count, +0x40/+0x44
mesh table and count (0x38 bytes each), +0x48 eight words, four ranges of mesh records for layers 0 opaque, 1 translucent, 2 subtractive,
3 additive, +0x68/+0x6C culling table and count (0x1C each), +0x70/+0x74 bone table and count (0x64 each), +0x84 name.

Mesh record (0x38): +0 material (u16), +2 flags, +4 visibility node (u16), +7 priority, +8/+0xC command list and word count, +0x10/+0x14
sub-mesh table and count (0x34 each), +0x20 center (3 floats). The list uses the same {word, header} command format as materials.

Mesh command list registers: 0x201/0x202 attribute formats (4 bits each: type in bits 0-1, components minus one in bits 2-3; the count minus
one in 0x202 bits 28-31; the fixed mask in bits 16-27); 0x2BB/0x2BC what each attribute is (position, normal, tangent, color, texcoord 0-2,
bone index, bone weight, user); 0x203 + 3k, +1, +2 vertex buffer k: address (offset in the raw section), the attribute order (4 bits each,
12 and up is padding of 4 x (n - 11) bytes), and bits 16-23 the stride, 28-31 the entry count; 0x232 and 0x233-0x235 fixed attributes (four
float24 in three words); 0x2C0-0x2C8 vertex shader constants: c6 position offset, c7 and c8 the scales. Types: 0 s8, 1 u8, 2 s16, 3 f32.
A scale of 0 on a stored attribute reads as 1, as the shader sees an unset constant. Values are raw x scale, with no alignment between
attributes inside a vertex. The lists are read by `src/platform/assets/bch_lists.h`, as the materials' are. A mesh has one more, +0x18/+0x1C,
that lets its buffers go after its groups.

Sub-mesh record (0x34): +0 skinning (0 none, 1 smooth, 2 rigid), +2 palette size (capped at 20), +4 twenty u16 bone numbers, +0x2C/+0x30
index command list: 0x227 address (bit 31 = 16-bit indices), 0x228 count, 0x25E bits 8-9 primitive (0 triangles, 1 strip, 2 fan), 0x2B0 bits 0-15 the
vertex shader's switches. A mesh
with no sub-mesh records and a culling entry takes its index lists from the entry (+16 table, +20 count, eight bytes each, +24 flag word
whose high half is a bone, or 0xFFFF for none: rigid to that bone).

Bone record (0x64): +0 flags, +4 parent (s16, -1 none), +8 scale, +0x14 rotation (euler, radians), +0x20 translation, +0x2C inverse bind
(3x4), +0x5C name. Shaders (content section 2, 0x30 bytes): +0 binary, +4 size, +0x20 program number, +0x28 name ("N@DefaultShader"); a
material's shader name ("2@DefaultShader-rs-nl") belongs to the program of exactly that name. The model files list no shaders: one file of
the dump lists all 60, named in full (variants "-rs", "-nl", "-hs", "-s2", "-ss", "-u2" and combinations), so the lookup runs against that file's list.

## What is refused and what is flagged

Refused (the whole result is cleared): a table or list that does not fit the file, more than 4,096 models, shaders, bones or sub-meshes per
mesh, 65,536 meshes per model, 16 million indices per list, a vertex buffer that points outside the file's sections, a bone parent that is
not -1 or a bone of the model, or parents that loop. Flagged on the mesh: indices that reach past the vertex data (`indices_past_buffer`; the
vertex count is cut to what the buffer holds and the accessors refuse the rest), an attribute that does not fit its stride, a material
number past the model's materials, and registers nothing here takes (`unmapped`).

The raw section's stated length can run into the raw-ext section where the vertex data of large models lies (seen in the dump), so a buffer
is measured to the end of whichever section holds its start.

## Local check on the dump (counts only, not committed)

3,164 BCH files: 3,157 read, 7 not read (six version 6, one version 8). 2,866 files hold models: 4,027 models, 17,106 meshes, 6,034,973
vertices, 6,130,383 triangles, 17,213 bones (most in one model: 59). Layers: 15,858 / 1,175 / 7 / 66. Every mesh has one vertex buffer.
Position is f32 x3 in 17,104 meshes (s8 and s16 in one each); normals s8 with a scale in 13,465, f32 in 78; colors u8 with a scale in 8,911
and s8 in 1,448; texcoord 0 f32 x2 in 16,707 (u8 in one), texcoord 1 f32 x2 in 217; bone index u8 in 1,400 and s8 in 14; weights u8 with a
scale in 634. Fixed attributes: normal 3,397, tangent 1,216, color 2,939, bone index 1,906, weight 576. Sub-meshes: 81,307, all triangle
lists (the primitive register is written with byte 3 enabled only, so strips and fans do not occur in this dump); skinning none 77,047,
smooth 2,081, rigid 2,179; 16-bit indices 74,561, 8-bit 6,746; palette sizes 1 to 20 (largest 20). Shader programs listed: 60. Indices past
their buffer: none after measuring buffers as above; material out of range: none; attribute past stride: none.
Registers in mesh lists that nothing here takes: 0x000 (padding), 0x200, 0x22F, 0x231, 0x23D, 0x242, 0x245, 0x25F, 0x2B0, 0x2B9.

Shader link: each mesh's material gives a shader name (17,106 of 17,106 meshes have one, none has a missing material). Looked up in its own
model file's list, 0 resolve, because those files list no shaders; looked up in the one file that lists the 60 programs, all 17,106 resolve and none is left over.

Not checked: the skeleton's world matrices (this reader gives the local transforms and inverse bind matrices; animation is the next story); the game's
own model code.
