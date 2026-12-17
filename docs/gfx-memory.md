# The graphics memory manager (sead::DefaultGfxMemoryMgrCtr)

What the manager at slot +0x98 (0x00322CF4) reaches, function by function, and which part is game behavior to port and
which part our renderer replaces. Reading and disassembly only; no game code was written for this survey.

**How this was made.** A call-graph walk from 0x00322CF4 over `analysis-output/edges.txt` reached 121 functions
(25,608 bytes). Of those, the already-ported shared heap and C-runtime code is left out (see "Already ported" below), and
the remaining 92 unported functions, 22,964 bytes, are listed here. Each was read in the disassembly (address ranges
quoted below are instruction addresses); the larger ones were surveyed in groups and cross-read. Where a claim comes from
a pattern and not from a spec, the text says "inferred" or "not checked". Nothing here was run.

## The one-paragraph answer

The manager is two things stacked. The top is **bookkeeping for GPU memory**: numbered blocks (0x44-byte nodes) and
numbered buffers (0x1C-byte records) in two 32-bucket tables, a bump cursor and end pointer at 0x00715480/0x00715484, a
16-entry list of 28-byte records, and a few accessors the game reads back (0x006003D8's fifteen queries, sizes, cursor,
counts). That part is the game's own accounting: it decides how much room exists and what is where, and it is ported by
hand. The bottom is **the 3DS GPU's own handling**: a queue of requests to the graphics service (GSP) and about 80
display-controller register writes at start-up, plus the emitters that write PICA200 register packets (value word, then a
header word) into the command buffer. Our renderer replaces all of it (docs/platform-replacements.md, "Option A":
replace the builders and the command-list calls). In bytes: **(a) 6,180 (27%), (b) 13,972 (61%), (c) 1,500 (7%), not
graphics 1,312 (6%)**, of the 22,964 listed.

## Reading the bookkeeping: the sizes the game reads back

The accounting the original keeps is numbers only (#848): block ids, buffer ids, cursors, byte counts. Ours keeps the
same numbers, with no pointers into a 3DS address space.

- **Blocks.** 0x00600148 hands out n ids from a counter in the table at 0x00714820 (word +8; its use is not
  checked further) and inserts a 0x44-byte node per id in a 32-bucket table (bucket = id & 31) sorted by id; a duplicate
  id is skipped by taking the next. 0x005FF418 finds or makes the node for an id and makes it *current*: it stores the
  used size of the previous current block and sets the cursor (0x00715480 = base + used) and end (0x00715484 = base +
  size). 0x005FF850 rebuilds the current block's buffer: size `a + 28*b`, `a` bytes of command space and `b` 28-byte
  records, zero-filled.
- **Buffers.** 0x0060027C hands out ids for 0x1C-byte records in a second table; 0x005FF5DC finds or makes one and sets it
  as the active index's record; 0x005FFAF0 allocates its storage as `class * b * c`, where `class` comes from a type code
  (0x8051 gives 3; 0x8056 and 0x8057 give 2; 0x8058 gives 4; 0x8D62 gives 2). The type codes equal OpenGL enum values;
  that is a coincidence of the SDK's vocabulary and not evidence of anything (not checked).
- **Release.** 0x005FF9AC frees a list of ids: unlinks each node, frees its storage through the free hook at 0x00714824,
  tracks a low-water value at 0x00714828, and clears the current block if it was that one.
- **The record list.** Each manager owns a 0x10000 command block and a list of up to 16 records of 28 bytes (type byte,
  address, size, flags). 0x00601468 appends a record and writes three marker packets at the cursor; 0x00602214 closes a
  record; 0x0060226C walks the finished records and sends each to a GSP wrapper by type.
- **Read-back.** 0x006003D8 answers fifteen queries (cases 0x200 to 0x20E): the mode, block base, size, cursor, used
  count, record count, next record, a record's type, and two record fields. 0x0057EAC0 uses it (query 0x208) to take 0x208
  bytes of command space, have 0x00561C34 write a block into them, and give back the unused tail through 0x00601378.
  Which of the fifteen cases the game reads outside this graphics code is **not checked**; the case to handler mapping of
  the jump table at 0x006003F4 was not decoded.

How the accounting stays the original's: every number above (ids, sizes `a + 28*b`, `class * b * c`, the 0x44 and 0x1C
node sizes as *counts*, the 16-record limit, the 0x10000 block) moves to the native classes as plain integers and
containers. No node needs to be 0x44 bytes in our memory; the size is kept only where a number derived from it is read
back (the `a + 28*b` buffer size, the used-size math). The allocate and free hooks at 0x00714820/0x00714824 become one
interface that returns a handle and a size, never a 3DS pointer.

## (b) What the renderer replaces, and why

- **The GSP request queue (0x003E31E4 to 0x003E3F10).** A 15-slot ring of 32-byte requests (0x003E33E0: head byte,
  count byte, load-exclusive and store-exclusive; it returns 0xD8A02BF8 for a null buffer and 0xD8A02A02 when full, and
  wakes the sender when the count goes from 0 to 1). Four builders (0x003E32EC, 0x003E356C, 0x003E36E0, 0x003E3AFC) fill
  0x24-byte requests from the global at 0x00722A38; 0x003E32EC range-checks addresses against 0x1F000000 to 0x1F5FFFFF
  (the 3DS VRAM window). Three senders use system call 0x32 (a synchronous IPC request), with command headers 0x00080082,
  0x00010082 and 0x00040080, and 0x00190000 (0x003E3DB0), and one with 0x000C0000. I read the headers and the argument
  patterns (address, buffer, size); I did **not** match them against a service command list, so the labels in the table
  ("register write", "register read", "cache flush") are inferred. Twelve of the entries are 4-byte no-ops. On a PC there
  is no GSP: nothing needs to be sent anywhere.
- **The start (0x006006B0, 3,236 bytes).** It checks it has not run, sets the screen sizes (400 by 240 and 320 by 240, at
  0x006006EC to 0x00600730), takes two callbacks, makes the 0x10000 block and the 16 records, carves a 0x30FC block into
  five sub-objects, then writes about 80 words to the 0x00400000-range hardware registers through 0x006019B4 (addresses
  0x00400400 to 0x00400598, 0x00401000 and others, values such as 0x12345678). This is display-controller programming for
  the 3DS's two LCDs and has no PC equivalent. The record bookkeeping in it (0x00600F80 to 0x0060102C) is class (a) and is
  ported with the rest of the bookkeeping. **Mixed function:** the port splits it into the (a) steps and a host call for
  the (b) steps.
- **The register-packet emitters.** 0x005902C4 and 0x0059038C write blocks of (value, header) words into the command buffer
  at the cursor; 0x00591B0C fills a 0x1774-byte shadow of the register file from two tables (0x006B2DD4, 0x006B4074) and
  three 192-bit masks; 0x00592430 writes the whole start-up state (about 60 fixed writes, 7 by 256 and 48 by 8 zero
  blocks, two table copies from an allocated buffer, then every dirty register); 0x00592D0C builds the 0x868-byte
  shader-constant object (sixteen vec4 stored as float24); 0x00561B30, 0x00561C34, 0x00561EB4, 0x00562060, 0x00562280
  and 0x00562530 write the render-target, depth and state blocks, with float24 and float16 packing. The headers have the
  shape of PICA200 register headers (inferred, not checked against a register map). docs/lighting-setup.md already reads
  0x00592430 for the lighting tables and docs/cpu-render.md covers the builders the same way: the game's logic that
  *chooses* the values is ported, the packet writing is not.

**What stays ours from this part.** Where a (b) function computes a number the game later uses (the viewport half size and
reciprocals in 0x00563A5C, already ported as `viewport_commands`), that number is kept; the packet around it is not. For
this manager, none of the (b) functions found so far returns a value to game code other than a status, which is the
reason they are classed (b). That conclusion rests on reading the function bodies, not on tracing every caller: "no
caller reads the packet words back" is **not checked**.

## (a) Proposed porting stories

Sized from the table below (bytes to KB, 1 KB = 1,024).

| Story | Functions | Size |
|---|---|---:|
| GPU block and buffer bookkeeping: ids, nodes, the cursor and end, release, the typed buffer sizes | 0x00600148, 0x0060027C, 0x005FF418, 0x005FF5DC, 0x005FF850, 0x005FF9AC, 0x005FFAF0, 0x005FFBDC, 0x005FEEAC, 0x005FEF14, 0x005FEF2C, 0x00601378, 0x00601450, 0x00590520, 0x00106030 | about 2.2 KB |
| The record list and the manager's queries: append, close, and the fifteen read-back cases | 0x00601468, 0x00602214, 0x006003D8, and the (a) half of 0x006006B0 | about 1.5 KB |
| sead objects around the manager: the display buffers, the holder of four buffers, the default state objects, the per-update guard | 0x004963EC, 0x00499738, 0x00490304, 0x00491260, 0x0049F3DC, 0x0048B040, 0x0049F2C4, 0x003CBB00, 0x0057D740, 0x004966A4, 0x00322CF4 | about 2.6 KB |
| Resolve the (c) group, then place each function in one of the two above or in (b) | the (c) table | about 1.5 KB |

The 0x00322CF4 start itself is the last of these: it creates the "sead::DefaultGfxMemoryMgrCtr" heap, builds the two
display buffers from the sizes at +0x60/+0x64 (top) and +0x68/+0x6C (bottom) read as floats, runs the id and record
makers with the small int tables at 0x006A4524, 0x006A4530 and 0x006A453C (2s and 3s), stores one object at 0x00715160
and sets the per-slot entries of 0x20 from +0x16C. The three int tables were not decoded (not checked).

## The (c) group: what is not clear

0x00496204 (three calls with no literals), 0x00590564 (writes 1 to its argument), 0x005FE8B4, 0x005FEB58, 0x005FEBCC and
0x005FEDF4 (sub-objects and a flag at 0x007157D4 whose readers were not found), 0x006024D0, 0x00602598 and 0x00602630
(tables of defaults: 0x2600, 0x2901, -1000, a 16-entry table with 4 and 0x1406 and floats), and 0x00106108 (dispatches
through the hook at 0x00714824; its target was not checked). The first ask is to find each one's *readers*: a function is
(a) if game code reads what it wrote, (b) if only GPU or GSP code does.

## Open items found on the way

- 0x003E3C88 and 0x003E3D04 look like 40-byte functions with no return; they are the first half of a call that continues
  in the unlabelled 0x003E3CB0 and 0x003E3D2C (read: after the `pop` they fall into the code that builds the IPC buffer
  from the thread-local area). Their sizes in the function list are too small. The inventory should be corrected.
- 0x00591B0C's loop copies 0xBD bytes from 0x17B1 to 0x15F4 in the shadow state; whether the 0x0F bytes mean "all four
  lanes dirty" or something else is inferred from 0x00592430's reads, not checked.
- 0x00590404 (0x0059038C) uses the register base alone while 0x005902C4 adds the chunk offset; the report asked whether
  that is intended. Not checked; it is in (b), so it only matters if the packets are ever reproduced.

## Already ported (left out of the lists)

The shared heap and C-runtime code that the walk also reaches is ported already: 0x0010B954, 0x0010CEE0, 0x0010CF28,
0x0010CBE8, 0x0010CD0C, 0x0010DB90, 0x0010DF58, 0x0010F0A8, 0x0010CE7C, 0x0010DA7C, 0x0010DEF0, 0x0010E2A4, 0x0010EF18,
0x0010EEE8, 0x0010F1DC, 0x00110D44, 0x00110490 and the rest of that set. Twelve more tiny SDK accessors (0x0010AF08,
0x0010AF18, 0x0010AEF8, 0x0010BB14, 0x0010B830, 0x0010C0B8, 0x0010C160, 0x0010DEB0, 0x0010E294, 0x0010EEE0, 0x001139F8,
0x001164C4; 260 bytes) were reached and not read one by one, except 0x0010AF18, which returns the constant 0x0071592C.

## Every function

Class (a) is game behavior ported by hand; (b) is replaced by the renderer or platform layer (FIX (A) where a host call
stands in); (c) is not clear yet. The last table is code reached but not graphics.

### (a) game behavior to port: 29 functions, 6,204 bytes

| Address | Size | What it does | Group |
|---|---:|---|---|
| 0x00106030 | 144 | walks a list at 0x0071548C and clears entries | GPU buffer ids, blocks and records (the command-list manager's bookkeeping) |
| 0x00322CF4 | 1124 | the manager's start: makes the "sead::DefaultGfxMemoryMgrCtr" heap and calls everything below | sead object constructors and the display buffers |
| 0x003CBB00 | 284 | initializes a 0x80-byte struct (constants, self-pointers, floats) | sead object constructors and the display buffers |
| 0x0048B040 | 96 | constructs a 0x100-byte object, vtable 0x006F4FE8, stored at 0x00715160 | sead object constructors and the display buffers |
| 0x00490304 | 252 | constructs a display/image rectangle object from x, y, w, h and a 0x48-byte description | sead object constructors and the display buffers |
| 0x00491260 | 216 | default-fills a 0xC0-byte state object (vtable 0x006F5CAC) | sead object constructors and the display buffers |
| 0x004963EC | 232 | builds a two-buffer display struct and allocates both buffers (2, 3 or 4 bytes a pixel) through the allocator at 0x00714FC0 | sead object constructors and the display buffers |
| 0x004966A4 | 48 | stores the allocator at 0x00714FC0 and starts the GPU manager with an allocate and a free callback | GPU buffer ids, blocks and records (the command-list manager's bookkeeping) |
| 0x00499738 | 104 | a holder of four buffers: 0x20000 and 0x30000 bytes from two allocators (0x00600660, 0x0010BB14) | sead object constructors and the display buffers |
| 0x0049F2C4 | 256 | per-update guard: a stamp and a count gate begin and end callbacks | sead object constructors and the display buffers |
| 0x0049F3DC | 52 | constructs the 0x38-byte base object (vtable 0x006F7860) | sead object constructors and the display buffers |
| 0x0057D740 | 40 | makes an object current: a virtual call, then stores it at 0x00715148 | sead object constructors and the display buffers |
| 0x00590520 | 68 | links a new 0x28-byte record into the two-pointer struct at 0x0071548C | GPU buffer ids, blocks and records (the command-list manager's bookkeeping) |
| 0x005FEEAC | 104 | allocates and zeroes a 0x28-byte record | GPU buffer ids, blocks and records (the command-list manager's bookkeeping) |
| 0x005FEF14 | 24 | reads and clears a one-shot word at 0x00715488 | GPU buffer ids, blocks and records (the command-list manager's bookkeeping) |
| 0x005FEF2C | 48 | maps 0x400 or 0x410 to the manager's active index | GPU buffer ids, blocks and records (the command-list manager's bookkeeping) |
| 0x005FF418 | 360 | finds or creates a 0x44-byte block node by id and makes it current (cursor and end at 0x00715480/84) | GPU buffer ids, blocks and records (the command-list manager's bookkeeping) |
| 0x005FF5DC | 264 | finds or creates a 0x1C-byte buffer record by id | GPU buffer ids, blocks and records (the command-list manager's bookkeeping) |
| 0x005FF850 | 232 | (re)builds the current block's buffer: a + 28 x b bytes through the allocator | GPU buffer ids, blocks and records (the command-list manager's bookkeeping) |
| 0x005FF9AC | 324 | releases a list of ids: unlinks the nodes and frees their buffers | GPU buffer ids, blocks and records (the command-list manager's bookkeeping) |
| 0x005FFAF0 | 236 | allocates a typed buffer (type code to element size) for the active record | GPU buffer ids, blocks and records (the command-list manager's bookkeeping) |
| 0x005FFBDC | 60 | sets a flag byte on the current block's record | GPU buffer ids, blocks and records (the command-list manager's bookkeeping) |
| 0x00600148 | 308 | makes n block nodes and returns their ids (hash of 32 buckets) | GPU buffer ids, blocks and records (the command-list manager's bookkeeping) |
| 0x0060027C | 312 | makes n buffer records and returns their ids | GPU buffer ids, blocks and records (the command-list manager's bookkeeping) |
| 0x006003D8 | 472 | accessor: fifteen queries on the manager (sizes, cursor, counts, record types) | GPU buffer ids, blocks and records (the command-list manager's bookkeeping) |
| 0x00601378 | 24 | adds to the bump cursor | GPU buffer ids, blocks and records (the command-list manager's bookkeeping) |
| 0x00601450 | 24 | sets a manager word | GPU buffer ids, blocks and records (the command-list manager's bookkeeping) |
| 0x00601468 | 408 | appends a 28-byte record to the manager and three marker packets to the command cursor | GPU buffer ids, blocks and records (the command-list manager's bookkeeping) |
| 0x00602214 | 88 | closes a record of the list being built | GPU buffer ids, blocks and records (the command-list manager's bookkeeping) |

### (b) replaced by the renderer / platform layer: 42 functions, 13,972 bytes

| Address | Size | What it does | Group |
|---|---:|---|---|
| 0x003E31E4 | 4 | no-op | GSP request queue and system-call wrappers |
| 0x003E32EC | 128 | builds a 0x24-byte request (type 0) and queues it | GSP request queue and system-call wrappers |
| 0x003E336C | 4 | no-op | GSP request queue and system-call wrappers |
| 0x003E33E0 | 248 | pushes a request on the 15-slot queue and wakes the sender when it was empty | GSP request queue and system-call wrappers |
| 0x003E356C | 112 | builds a request (type 2) and queues it | GSP request queue and system-call wrappers |
| 0x003E35E0 | 48 | fetches the GSP handle and sends the cache-flush message | GSP request queue and system-call wrappers |
| 0x003E3610 | 4 | no-op | GSP request queue and system-call wrappers |
| 0x003E36E0 | 100 | builds a request (type 4) and queues it | GSP request queue and system-call wrappers |
| 0x003E3AFC | 108 | builds a request (type 3) and queues it | GSP request queue and system-call wrappers |
| 0x003E3B68 | 4 | no-op | GSP request queue and system-call wrappers |
| 0x003E3B9C | 4 | no-op | GSP request queue and system-call wrappers |
| 0x003E3C28 | 4 | no-op | GSP request queue and system-call wrappers |
| 0x003E3C74 | 4 | no-op | GSP request queue and system-call wrappers |
| 0x003E3C88 | 40 | first half of the register-read call (loads the GSP handle); the rest is the unlabelled 0x003E3CB0 | GSP request queue and system-call wrappers |
| 0x003E3D04 | 40 | first half of the register-write call (loads the GSP handle); the rest is the unlabelled 0x003E3D2C | GSP request queue and system-call wrappers |
| 0x003E3D74 | 60 | sends the cache-flush message (system call 0x32) | GSP request queue and system-call wrappers |
| 0x003E3DD8 | 40 | sends the queue-trigger message (system call 0x32) | GSP request queue and system-call wrappers |
| 0x003E3F00 | 4 | no-op | GSP request queue and system-call wrappers |
| 0x003E3F10 | 4 | no-op | GSP request queue and system-call wrappers |
| 0x00561B30 | 260 | emits the framebuffer address, format and size words | register-packet emitters and shadow state |
| 0x00561C34 | 500 | emits the render-target block (mode, depth and color setup) | register-packet emitters and shadow state |
| 0x00561EB4 | 192 | emits a short state block | register-packet emitters and shadow state |
| 0x00562060 | 544 | emits the depth range and offset as float24 | register-packet emitters and shadow state |
| 0x00562280 | 432 | emits the end-of-state block (write masks, buffer flags) | register-packet emitters and shadow state |
| 0x00562530 | 400 | emits a state block with a 24-bit scaled value and two float16 | register-packet emitters and shadow state |
| 0x005902C4 | 200 | writes a block of register words with one value | register-packet emitters and shadow state |
| 0x0059038C | 404 | writes a block of register words from memory | register-packet emitters and shadow state |
| 0x00591B0C | 2120 | fills the 0x1774-byte shadow register state and three 192-bit masks from tables | register-packet emitters and shadow state |
| 0x00592354 | 220 | sets the base values and runs the full emitter | register-packet emitters and shadow state |
| 0x00592430 | 2268 | emits the whole register state: about 60 fixed writes, 7x256 and 48x8 zero blocks, two table copies, then every dirty register | register-packet emitters and shadow state |
| 0x00592D0C | 1176 | initializes the 0x868-byte shader-constant object: sixteen vec4 packed to float24 and a 16-entry attribute table | register-packet emitters and shadow state |
| 0x005FEA68 | 240 | writes 0x1C00 and sets bits in a word of the object at 0x007157A4; falls into 0x005FEA90 | register-packet emitters and shadow state |
| 0x00600660 | 80 | returns the VRAM bank base for 0x20000 or 0x30000 | display and GPU start-up |
| 0x006006B0 | 3236 | the start: manager globals, screen sizes 400x240 and 320x240, the 0x10000 block, about 80 display-controller register writes, the first record | display and GPU start-up |
| 0x00601914 | 4 | forwards to the cache-flush wrapper | GSP request queue and system-call wrappers |
| 0x0060191C | 4 | forwards to the register-read wrapper | GSP request queue and system-call wrappers |
| 0x00601920 | 20 | forwards a request (0x003E32EC) | GSP request queue and system-call wrappers |
| 0x00601954 | 32 | forwards a request (0x003E3AFC) | GSP request queue and system-call wrappers |
| 0x00601974 | 32 | forwards a request (0x003E356C) | GSP request queue and system-call wrappers |
| 0x00601994 | 32 | forwards a request (0x003E36E0) | GSP request queue and system-call wrappers |
| 0x006019B4 | 4 | forwards to the register-write wrapper | GSP request queue and system-call wrappers |
| 0x0060226C | 612 | sends each finished record to the GSP request wrappers | GSP request queue and system-call wrappers |

### (c) not clear yet: 11 functions, 1,512 bytes

| Address | Size | What it does | Group |
|---|---:|---|---|
| 0x00106108 | 232 | dispatches on a code and calls a hook at 0x00714824 | not clear yet |
| 0x00496204 | 52 | gets a buffer id, selects it, and (re)builds its block (0x00600148, 0x005FF418, 0x005FF850) | GPU buffer ids, blocks and records (the command-list manager's bookkeeping) |
| 0x0057EAC0 | 60 | takes 0x208 bytes, has 0x00561C34 write into them, trims the unused tail | GPU buffer ids, blocks and records (the command-list manager's bookkeeping) |
| 0x00590564 | 12 | writes 1 to its argument | not clear yet |
| 0x005FE8B4 | 436 | object with six 0x44-byte entries and sub-objects (0x00602598, 0x006024D0); sets 0x007157D4 | not clear yet |
| 0x005FEB58 | 116 | 0x854-byte object with a 16-entry constants table (0x00602630) | not clear yet |
| 0x005FEBCC | 12 | stores 0x42 | not clear yet |
| 0x005FEDF4 | 64 | sets up three sub-objects (0x005FEA68, 0x00590564, 0x005FEBCC, 0x00592354) | not clear yet |
| 0x006024D0 | 200 | 0x1CC-byte table of sampler-like defaults (0x2600, 0x2901, -1000) and three slots | not clear yet |
| 0x00602598 | 152 | 0x78-byte table like the one above | not clear yet |
| 0x00602630 | 176 | 0x348-byte table: 16 entries of 4, 0x1406, floats | not clear yet |

### Not graphics (C runtime, system wrappers): 10 functions, 1,312 bytes

| Address | Size | What it does | Group |
|---|---:|---|---|
| 0x0010818C | 24 | atomic test-and-set | not graphics |
| 0x0010A938 | 84 | atomic negate and release of a semaphore | not graphics |
| 0x0010BE9C | 24 | semaphore release system call | not graphics |
| 0x0010E3C4 | 352 | memcpy | not graphics |
| 0x0010E524 | 172 | memcpy tail | not graphics |
| 0x0010E5D0 | 156 | memcpy tail | not graphics |
| 0x0010E66C | 224 | memcpy tail | not graphics |
| 0x00115F28 | 12 | tick system call | not graphics |
| 0x001163A0 | 136 | memcpy | not graphics |
| 0x00116428 | 128 | memmove | not graphics |