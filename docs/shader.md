# Vertex shaders, as a CPU reference

`src/platform/gfx/shader/` reads the PICA200's shader programs (the DVLB/SHBIN container: a `.bsm` file, or the shader section
of a BCH) and runs one entry on one vertex: `run(program, entry, uniforms, inputs, outputs)`. With the combiner
(`docs/combiner.md`) and the lighting (`docs/lighting.md`) it is the last piece of the GPU's ground truth: the answer a shader we
generate, or a renderer, is checked against. It runs GPU programs, never the game's CPU code. No GPU code, and the game does not
call it yet. `tests/gfx/shader_tests.cpp` is the test program; `tests/differential/test_shader.py` registers each test with the
ledger (`shader_*`). The files: `shader_binary.cpp` (the reader), `shader_run.cpp` (the interpreter), `shader_float24.cpp` (the
24-bit float), `shader_disasm.cpp` (the disassembler, for docs and debugging; output stays local).

Sources: the layouts and rules were checked against albw-native's `native/assets/dvlb.c` (GPL-2.0-or-later, credit spacestate1;
it catalogues programs and never runs them, and its `native/runtime/pica*.c` is an emulator we do not use), written from the
Azahar/Citra shader interpreter and nihstro's headers (`shader_bytecode.h`, `shader_binary.h`), all read only: nothing was copied.
3dbrew answered 403 to a script, so it was not consulted.

## The container

`"DVLB"`, the number of DVLEs N, N offsets; then the DVLP at 8 + 4N (0x28 bytes: magic, version, code offset and word count,
operand-descriptor table offset and row count, then fields not read), offsets relative to the DVLP. Each DVLE (0x40 bytes
header, offsets relative to itself): type byte at +6 (1 is a geometry shader), main (+8) and end (+0xC) in words, then offset and
count pairs for constants (+0x18, rows of 0x14 bytes: kind in bits 0-1, register in bits 16-23, four words), labels (+0x20, 0x10
bytes: id, code offset, name offset at +12), outputs (+0x28, 8 bytes: type, register, mask), uniforms (+0x30, 8 bytes: symbol
offset, first and last register) and the symbol table (+0x38). Every offset and count is checked in 64-bit arithmetic and against
limits (64 entries, 4096 code words and descriptors, 4096 rows); a bad file gives a `Status`, never a read past the data.

Output types: 0 position, 1 normal/quaternion, 2 color, 3 texcoord 0, 4 texcoord 0 w, 5 texcoord 1, 6 texcoord 2, 8 view.
Uniform register numbers: 0x00-0x0F inputs, 0x10-0x6F c0-c95, 0x70-0x73 i0-i3, 0x78-0x87 b0-b15. The words at +0x10 and +0x14
of a DVLE are kept but not decoded.

## The instructions

The opcode is bits 26-31. Arithmetic: operand descriptor 0-6, second source 7-11 (7-13 in the inverted forms), first source 12-18
(14-18), address index 19-20, destination 21-25 (0-15 outputs, 16-31 temporaries). A source is 0-15 input, 16-31 temporary, 32-127
c0-c95. The descriptor (a table row): destination mask bits 0-3 (x is bit 3), per source a negate bit and four 2-bit selectors
(applied before the negation). Flow control: count 0-7, target 10-21, condition op 22-23 (or, and, just x, just y), reference
values bits 24 (y) and 25 (x); bool register 22-25 (call, if, jump), int register 22-23 (loop). MAD and MADI: descriptor 0-4,
third source 5-9 (5-11), second 10-16 (12-16), first 17-21, address index 22-23, destination 24-28. CMP is 0x2E; the x operation
sits in bits 24-26, so its top bit makes the opcode field 0x2F, which is also CMP.

| Opcodes | Rule | Source |
|---|---|---|
| ADD MUL | per component; every result is rounded to 24 bits | Azahar `RunInterpreter`; nihstro |
| MUL, MAD, DP*: 0 x infinity | gives 0, not NaN (a NaN operand still gives NaN) | Azahar (a NaN product with no NaN operand becomes +0) |
| DP3 DP4 DPH DPHI | a sum of products from +0, the same value in every enabled component; DPH(I) takes the first vector's w as 1 | Azahar |
| DST DSTI | (1, a.y * b.y, a.z, b.w) | nihstro semantics; Azahar leaves it unhandled; not in the dump |
| EX2 LG2 RCP RSQ | the first component of the first source, one value in every enabled component | Azahar |
| FLR | floor per component | Azahar |
| SLT SGE (and I forms) | 1.0 or 0.0, a compare with NaN gives 0 | Azahar |
| MAX MIN | `a > b ? a : b`, `a < b ? a : b`: a NaN or equal pair gives the second operand | Azahar |
| MOVA | truncates toward zero into a0.x and a0.y, only the components the mask enables; NaN gives 0, out of range saturates | Azahar (conversion rules are ours: hardware question 6) |
| MOV | copies | |
| CMP | x and y each have their own operation: 0 ==, 1 !=, 2 <, 3 <=, 4 >, 5 >=; 6 and 7 leave that code bit as it was | Azahar |
| uniform indexing | the register is c[n + a], a = a0.x, a0.y or aL when the address index is 1, 2, 3; an offset outside -128..127 counts as 0; the sum is taken modulo 128; a result of 96 or more reads all ones; the index applies to the first source, to the second in the inverted forms, in MAD never to the first, to the second, or in MADI to the third | Azahar |
| IFU IFC | a true condition pushes (else address, end address) and runs on; a false one jumps to the target; the scope ends when the counter reaches the else address and moves to the end address | Azahar |
| CALL CALLC CALLU | pushes (end, return) and jumps to the target; the body is `count` instructions | Azahar |
| LOOP | aL is saved and set to the int register's y; the body runs x + 1 times; after each pass aL grows by z; on the last pass it is restored if a loop surrounds this one, else it keeps its end value | Azahar |
| JMPU JMPC | jump when the bool equals the inverse of the count's low bit (JMPU), or the condition holds (JMPC) | Azahar |
| BREAK BREAKC | end the innermost loop at once; with no loop open nothing happens | Azahar |
| end of a scope | after each instruction: calls first (up to four at once; the fourth does not move the counter), then the if, then the loop; a jump on a scope's last instruction is never taken | Azahar (comments there name the hardware bug) |
| stacks | 8 ifs, 4 calls, 4 loops: one more is `StackOverflow` | Azahar's buffer sizes; the overflow is ours: hardware question 4 |
| END | stops | |
| NOP | nothing | |
| LIT EMIT SETEMIT | `Unsupported` (the dump's one geometry entry uses EMIT and SETEMIT; LIT is not used) | |
| any other opcode | `UnknownOpcode` | |

## The 24-bit float

1 sign, 7 exponent (bias 63), 16 mantissa bits. Zero and the signed zero, infinities (exponent 127, mantissa 0) and NaNs as in the
32-bit float; a zero exponent is a denormal and reads as a signed zero. Registers hold 32-bit floats that are always 24-bit values.
`Float24Mode::Round` (the default) rounds every result to nearest even from the exact value (computed in double, rounded once),
flushes below 2^-62 and overflows to infinity from 2^64; `Truncate` cuts the mantissa; `Float32` keeps the 32-bit result, which is
what the emulators we cross-checked do (they bring only inputs and constants to 24 bits). Constants from a file are 24-bit words.

## Where the sources disagree or are silent (hardware questions)

1. **Rounding of each result** (nearest even, truncation, or none): Azahar does no per-operation rounding; the hardware has 24
   bits. All three are modes; Round is the default. Not decided by any source we can read; a hardware test would settle it.
2. **Precision inside DP and MAD**: the dot product and multiply-add are rounded after every step here (product, then sum); the
   hardware may keep a wider intermediate or fuse them.
3. **RCP and RSQ**: Azahar uses full precision; the hardware is believed to be an approximation (a few bits short). Here: the exact
   result rounded to 24 bits. The sign of RSQ(-0) is -infinity here (1 / sqrt(-0)); not known.
4. **Stack overflow, program counter wrap**: Azahar's circular buffers drop the oldest entry; here both are refused as errors.
5. **Nested loops and aL**: taken from Azahar's code as read; not confirmed on hardware.
6. **MOVA conversion** of NaN, large values and negatives (truncation toward zero assumed).
7. **CMP operations 6 and 7**: the bit is left unchanged (Azahar), unconfirmed.
8. **Descriptor ids beyond the table**: read as 0 (mask empty: nothing written).
9. **MAX and MIN with NaN and the two zeros**: the compare forms are Azahar's; the hardware's NaN behavior is not known.
10. **DST and LIT**: not used by the game's shaders, so a wrong guess costs nothing; LIT is refused, DST follows nihstro.

## The SDK's shader set-up (`0x003CA380`)

The game's own side of a shader binary, before any of it reaches the renderer: the SDK's shader object (nn::gr; 0x104
bytes made by `0x003CB558`, set up by `0x003CA380` from the .bch loader's shader step `0x003FC8DC`) reads a DVLB and
writes, into a work buffer its caller gives, every command word the GPU would need for each vertex shader alone and
with each geometry shader. Ours is `nn::gr::Shader` in `src/game/sdk/gr_shader.cpp`; the names are ours (the binary
has none).

| Offset | What |
|---|---|
| +0x00, +0x04 | the vertex shader and geometry shader chosen (-1 for none) |
| +0x08 | where their commands start: the pair index's entries for both, added |
| +0x0C | the number of shaders (the low byte of the DVLB's +0x04) |
| +0x10 | the shaders (DVLEs), 32 at most |
| +0x90, +0x94 | the DVLP's code and its length in words |
| +0x98, +0x9C | the operand descriptors' first words (copied into the work buffer) and their number |
| +0xA0 | 3 once a geometry shader is chosen, else left as it was |
| +0xA4, +0xA8 | the vertex and geometry shaders' bool uniforms, a bit per register |
| +0xAC to +0xC8 | the work buffer's tables (below), and +0xBC the number of geometry shaders |

The work buffer holds, in order: the operand descriptors; each shader's constant commands' length and the commands;
each vertex/geometry pair's output commands' length and the commands; then the offsets of each shader's constants,
the pair index (each geometry shader numbered from 1, each vertex shader the first of its pairs) and each pair's
offset. A pair takes 0x26 words with no geometry shader, else 0x30 (0x32 when the geometry shader's +0x14 is 1).

- **Constants** (`0x003CB3DC`): a bool sets its register's bit in the shader's mask; ints become their four bytes and
  a write to 0x2B1 (geometry 0x281) plus the register; floats a write to 0x2C0 (0x290) of the register and the four
  24-bit values packed in three words, then 0xEAD0FEAD.
- **Outputs** (`0x003CA75C`): the output map (registers 0x50 to 0x56, a byte per component, 0x1F for none) from the
  last stage's outputs. With a geometry shader whose +7 is set, the outputs both stages have come first, then the
  geometry shader's others, then the vertex shader's. Texture coordinates take two components (three for 8), a
  quaternion's mark and the texture-use bit follow from the types. Then the stages' entry points, masks, counts and
  the map's registers.

Quirks kept: the pair lengths, the pair index and the pair counter are bytes; matching an output of the two stages
tests the type of the vertex shader's output with the geometry shader's output's number (i), not the one it is
compared with (j); the map registers past the used ones are written with the maps from that count on, as they are;
the stage byte (+6) is added up as the number of geometry shaders. The dump's binaries (21 DVLBs: RegionBoot.szs's
loose ones, the 15 in its default .bch, and `World/Shader/primitive_renderer_ctr.bsm`, the only geometry shader) use
at most 4 shaders.

Where the original would read or write past what it was given, ours stops (FIX (A), docs/fixes.md): more than 32
shaders, a table past the binary's end, more than 64 outputs, more than 256 pairs, a shader number whose pair index
entry is past the work buffer.

The object's command lists (`0x005613D4` with everything, `0x00561808` without the code and descriptors, the mode
block `0x003CB2EC` and the load writer `0x00561600`) and the work size (`0x00561964`) are its other methods, used by
the .bch loader's shader set-up: docs/bch.md, "The shaders".

`gr_shader_setup` (tests/differential/test_gr_shader.py) runs `0x003CA380` on those binaries, read from the player's
dump at run time, and on binaries made from them in memory (their shaders listed again in other numbers and orders,
bytes of their tables changed), comparing the object and the whole work buffer, the pointers as offsets.

## The SDK's larger shader object (`0x003CD294`, 0x128E8 bytes)

A second shader object of the SDK keeps every command inside itself instead of in a work buffer, for one vertex shader
and at most one geometry shader at a time. The primitive renderer makes one for a moment while it prepares (docs/
render-task.md, "The primitive renderer"). Ours is `nn::gr::FullShader` in `src/game/sdk/gr_shader_full.cpp`; the
names are ours.

| Offset | What |
|---|---|
| +0x00, +0x04 | the vertex shader and geometry shader chosen (-1 for none) |
| +0x08 | the number of shaders (a byte) |
| +0x0C | the shaders (DVLEs), 32 at most |
| +0x8C, +0x90 | the DVLP's code and its length in words |
| +0x94, +0x294 | the operand descriptors' first words (128 at most) and their number |
| +0x298 | the mode byte: 3 from the constructor; the set-up writes 3 or puts back what it read |
| +0x29C, +0x2A0 | the vertex and geometry stages' bool uniforms |
| +0x2A4, +0x364 | the chosen pair's output commands (0x30 words of room) and their number |
| +0x368 | each shader's constant commands, 0x24A words each |
| +0x12868 | each shader's number of constant words |

- **Set-up** (`0x003CC530`): the binary read, every shader's constants written (`0x003CD0F0`, the same commands as
  `0x003CB3DC` writes), the pair chosen and its outputs written (`0x003CC61C`). `0x003CC61C` is the same machine code
  as `0x003CA75C` but for where the DVLE pointers sit (+0x0C, not +0x10) and its jump tables' addresses, so both objects
  use one function, `nn::gr::writeOutputCommands` (gr_shader.cpp).
- **Commands** (`0x00562B24`): the fixed part (`0x003CD000`); with a geometry shader its code (all of it), its
  descriptors, its constants and its bool mask; then the vertex shader's code (0x200 words at most), descriptors,
  constants and mask, the two stage switches and the outputs. Each run of words goes out through `0x00562D5C`: a
  header word with the register and the count, at most 0x80 words a run, and 0xEAD0FEAD after an even count.
- **Symbols** (`0x00562DFC`): a name looked up in the vertex or geometry shader's symbol table matches a symbol that
  starts with it and then ends or goes on with a '.'; its first register byte gives the file (inputs below 0x10, float
  uniforms to 0x6F, ints to 0x77, bools to 0x87), and the registers are kept counted from the file's start.
  `0x005616A0` is the same machine code for the smaller object, again but for the pointers' place, so both use
  `nn::gr::searchSymbol` (gr_shader.cpp).

Quirk kept: a pair of 0x32 output words runs two words past the room for 0x30, over the count (written again after it)
and the first shader's first constant word; the commands then carry that word, as the original's do. Where the
original would go past what it holds or copy a block of no words (its copy's size wraps), ours stops (FIX (A),
docs/fixes.md).

`gr_shader_full` (tests/differential/test_gr_shader_full.py) runs the constructor, one or two set-ups (as the renderer
does), the commands after each and symbol searches on the dump's shader binaries and on binaries made from them (their
shaders listed again, table bytes changed, the code and descriptors given other lengths), comparing the commands, the
searches' answers and the object's bytes.

## Texture commands (`0x00563710`)

A material's texture units (an `nn::gr` set, `src/game/sdk/gr_texture.cpp`) become GPU commands, each a value word
then its header (the register in the low 16 bits, the byte mask 0xF at bits 16 to 19), written by `0x00563710`:

- **0x80, the configuration** (`0x00563220`), first cleared (0x80 written 0, with two more words): bit 0 the first
  unit on (its kind is not 5), bits 1 and 2 the second and third on, bit 10 the fourth on, bits 8 and 13 two more of
  the units' bytes, and 0x11000.
- **The first unit, 0x81 to 0x8E** (`0x005632B0`): the border color, the size (width at bits 16 to 31, height at 0 to
  15), the parameters, the LOD word, the address (/ 8; a cube map's six faces at 0x85 to 0x8A, all but the first
  keeping only the bits the GPU has), and the format at 0x8E. The parameters: the magnification filter at bit 1, bit 2
  for the minification filters 3 to 5, bit 5 for format 0xC, the wrap modes at bits 8 and 12, bit 20 for the kinds 2
  and 4, bit 24 for the minification filters 2 and 5, and the kind at bits 28 to 31.
- **The second and third units, 0x91 to 0x96 and 0x99 to 0x9E** (`0x00563548`, `0x00563750`): the same without the
  kind's bits, one address.

The LOD word is 0 with the minification filters 0 and 3. Otherwise the bias is a signed 13-bit number with 8 fraction
bits: (bias + 16) * 256 then made relative to 4096 (0 when the bias is 0, infinite or NaN; 4096, that is -16, when it
is below -16; 4095 from 16 on), with the maximum LOD at bits 16 to 23 and the minimum at 24 to 31. The list is always
42 words (52 with a cube map's faces) before its padding.

## A local check (not committed, counts only)

Every shader in the player's own dump was read and run once on fixed inputs (a test program kept outside the repo): 66 programs
(60 in BCH shader sections, 5 loose DVLBs, 1 loose `.bsm`), 249 entries, of which 248 are vertex
shaders and 1 is a geometry shader; 970 constants, 3,793 labels, 10,375 uniform symbols. The opcode census over the code words
(which includes padding) found: mov, dp4, mul, dp3, add, call, nop, ifc, cmp, mad, rsq, ifu, end, mova, jmpu, rcp, callc, jmpc, max,
callu, slti, setemit, loop, lg2, ex2, flr, emit, madi. Not used: dst, lit, dph, dphi, dsti, sge, sgei, slt, min, break, breakc. All
248 vertex entries ran to their `end` on fixed inputs (unit vectors in the inputs and uniforms) with 4,847 output components, none
non-finite. Deepest nesting seen: 2 ifs and 2 calls; no loop was reached on those inputs.
