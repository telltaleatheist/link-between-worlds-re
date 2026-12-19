# The game's .bch loader

What the game does with a .bch file once it has read it: `BchResource::create_` (`0x00233F4C`, the .bch resource's
slot +0x18) places the file's parts and prepares the file (`0x003FCCF8`), then walks its models. Ours is in
`src/game/graphics/render_mgr.cpp` (`create_`, `place_`) and `src/game/graphics/bch_file.cpp` (`prepareBch`,
`setUpBch`, `relocateBch`). The shader set-up (`0x003FC8DC`) and the walk of the models (from `0x0023437C`) are not
ported: the program stops there. The renderer's own reader of the format, which leaves the file untouched, is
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

## Preparing the file (`0x003FCCF8` up to `0x003FC8DC`)

The checks, each an error bit (bit 31 with each): a part not aligned as the GPU needs (commands 0x10, data and its
extension 0x80, block A 4, block B 0x10, as 3DS addresses: `0x80000020`), no "BCH" (`0x80000040`), +0x04 past 0x21
(`0x80000002`), +0x05 under 0x21 (`0x80000004`), a file already prepared (`0x80000008`). Any of them returns the
bits and nothing is written. Then the relocation (`0x003FCE5C`); if it fails, its bits are returned with the
checks'. Otherwise the object takes the ten places, block A as it was before the list, the file and its contents,
and the shader set-up follows (then +0x40 bit 1 is set: past the stop).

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
factory, makes a .bch resource, then runs `create_` up to its call of `0x003FCCF8` (`bcreate`) and `0x003FCCF8` up to
its call of `0x003FC8DC` (`bsetup`), each on both sides. The original's side ends each call where the pc reaches the
next one (`_Original.call_until` in tests/objects/startup_run.py); ours calls `place_` and `prepareBch`, the same
code split at the same calls. Everything written is compared byte for byte: the resource, the object, block A's list
and the file's relocated words.

**The converter** (tests/objects/bch_image.h) writes our records as the original leaves memory: `bchWord` gives the
word the original stores for a record (its address, physical forms through `nn::gx::virtualToPhysical`),
`writeBchPlaced` and `writeBchPrepared` the words of each step. The stories after this one extend it with what the
shader set-up, the textures and the models write.

Edges the dump's files don't reach are bytes of the loaded copy changed at run time (`bpoke`): each part off its
alignment, the magic, the versions, the prepared bit, a type-15 word, a wrong count, bit 2 with every listed type,
an empty table, block B, and the VRAM routes (sizes that fill bank A or B, or fit neither). What no case reaches is
listed in the test's waivers with its reason.
