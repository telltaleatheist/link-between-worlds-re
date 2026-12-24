# What the game builds before its first frame (ALBW-134)

A survey, with nothing ported: the root task's prepare (`0x004ECA48`, TaskRoot slot +0x28, vtable `0x006ED7DC`,
924 bytes) traced to everything it reaches, classed, and cut into porting stories. Written 2026-12-17.

## How it was traced

From `0x004ECA48` the walk follows direct calls, data references that are function starts (delegates, handler
tables), the vtable slots of every vtable the code stores (as ALBW-119 did for the sound handlers), and functions
that run into the next one without a return (nine tiny entries do, e.g. `0x00108630` into `0x00108634`; the call
graph misses those). That gives **322 functions, of which 244 are not ported yet: 47,744 bytes (46.6 KB)**. (This walk was not complete: it missed TaskRender's prepare and the input task's; see "What TaskRender builds before the first frame (ALBW-148)" at the end.) The 78
others are already native or partly native (rows marked "partial" in docs/ported.tsv count as ported, and
`0x0057EA74` is native inside method_tree.cpp). The lead's figure of 232 functions and 46.8 KB is the same walk before the fall-through
entries and what they lead to were added (12 more functions).

Each function was read in an annotated disassembly (callees with sizes, strings, ported flags). Five Haiku helpers
wrote the first description and class of 231 of them. I read the disassembly of every class (c) row and every
tiny row, 14 random others, and checked every address and constant the descriptions quote against the
disassembly (20 of 231 did not match textually; each looked at). Corrected: the name lookup `0x00562DFC`, six
fall-through entries, and the "does nothing" stubs, which were not stubs. The 16 rows I added myself say so in the
table. Not checked: running the original past the prepare (waits for ALBW-127's scheduler).

Classes: **a** game behavior to port; **b** replaced by the platform layer (3DS service calls, locks, GPU command
lists, C runtime copies); **c** unclear (none left after the review). Flags: F reads the player's files, G reaches
graphics, S reaches sound.

## What the prepare does

In order (disassembly read): stores two delegates (`0x004A07BC`, `0x0014B1B0`) on its stack; makes a task-like object
(`0x0049D4A8`) and runs it; calls `0x00588054` and `0x0049F920`; **registers five named records** through
`0x001E06D0` (twice; the strings at `0x004ECD70` are "RegionBoot.szs" and "LanguageBoot.szs", the game's boot
archives, so this is where the player's RomFS is first asked for, through the loading thread of ALBW-127); builds the
engine singleton and the World objects (`0x0014A834`, `0x0014A6A4`), the sound objects (`0x004EC564`) and the
renderer objects (`0x00494F60`, `0x004950E8`); runs `0x0049F838`; and ends by setting the byte at +0x10C of the root.

Only one function in the set reads files itself: `0x003C7EEC` (reads the title's icon block over the file service,
3DS system data, class b, not needed on the PC). Everything else reaches files through the loader the root starts.

## Totals

| class | functions | bytes |
|---|---|---|
| a | 165 | 35300 (34.5 KB) |
| b | 77 | 12152 (11.9 KB) |
| c | 2 | 292 (0.3 KB) |

## Proposed stories, in the order the prepare needs them

Class (a) only; KB of original code. Class (b) is not ported (next section).

| story | KB | functions | what | entry points |
|---|---|---|---|---|
| 135 (134-A) | 5.7 | 39 | The task and registration objects the root builds first, the named-object helpers, and the delegate glue | 0x0049D4A8, 0x00588054, 0x0049F920, 0x0049F838, 0x004A07BC, 0x0014B1B0, 0x006887E0, 0x0068821C, 0x00494F60 |
| 136 (134-B) | 5.5 | 26 | The five named records the prepare registers (the boot archives) and the singleton behind them | 0x001E06D0, 0x0014A834 |
| 137 (134-C) | 4.1 | 42 | The engine singleton, the World objects (types 0x12, 0x13) and the shared 0x4DEC-byte object | 0x0014A6A4 (engine part), 0x0019AB64, 0x003AE8B8, 0x004C3914 |
| 138 (134-D) | 4.2 | 17 | Sound parameter objects, first half | 0x004EC564 (first half) |
| 139 (134-E) | 3.4 | 12 | Sound parameter objects, second half (0x003DBB54 to 0x0040D2DC) | 0x004EC564 (second half) |
| 140 (134-F) | 3.4 | 6 | Float sine, cosine and tangent with their large-argument reduction, and powf | 0x005909A0, 0x0059163C, 0x00591804, 0x005919C4, 0x00590EC8 (with its tail 0x00591550) |
| 141 (134-G) | 4.5 | 16 | Renderer objects: the engine object, the data block loader and its tables | 0x004950E8, 0x00497E80, 0x003CC530, 0x004970E8 |
| 142 (134-H) | 3.4 | 9 | Renderer mesh and float tables built once at start | 0x004988D4 to 0x00498E5C, 0x00496C18 to 0x00496FEC |
| 134-0 | 0.9 | 1 | The root prepare itself, last | 0x004ECA48 |

Sizes run 3.0 to 6.0 KB. D and E split one subsystem at its natural seam. F (sine and cosine) depends on nothing
and can go first. The prepare calls each of the others with simple arguments, so each can be tested in Unicorn alone
as 123 was. The renderer pair (G, H) feeds the GPU command code of class b, so its tests compare the objects built,
not the command words.

## Replaced by the platform layer (class b)

77 functions, 11.9 KB: the 3DS service calls and IPC wrappers (console configuration, the icon read, GSP cache flush), kernel locks and counters (ldrex/strex, svc wrappers), the error reporter, the PICA200 command-list writers (`0x003CC61C` 2.5 KB, `0x003CD0F0`, `0x003CD000`, `0x00562B24`, `0x00562D5C`), the GPU memory record helpers, and C runtime copies (the memcpy realigners `0x0010E524` to `0x0010EA08`, divide, strcmp, memset). None is ported by hand: the host table and the renderer replace them. The input to the command writers (the object fields) is what stories G and H build.

## Table

| address | bytes | class | story | flags | what |
|---|---|---|---|---|---|
| 00102550 | 56 | b | platform | - | Writes an error record (code, a value and the caller's address) into the global block at 0x0079CCA8 with tag 0xCACA, then calls the report routine 0x00104560. |
| 00104338 | 48 | b | platform | - | If the 64-bit argument is below 0x3477 it converts it with a fixed-point multiply by 0x44A2FA85 and calls 0x00106348; otherwise it tail-calls the supervisor call 0x0A wrapper. |
| 00104560 | 284 | b | platform | - | Under a lock, gets or re-gets the OS handle kept in global 0x00714960, closing the old one, waiting and retrying on error code 0xD0401834, and logging other failures through 0x00104164 and… |
| 00106358 | 24 | b | platform | - | Thin wrapper: makes supervisor call 0x2D and stores the returned word through the pointer it was given. |
| 00106370 | 24 | b | platform | - | Thin wrapper: makes supervisor call 0x35 and stores the returned word through the pointer it was given. |
| 00106394 | 8 | b | platform | - | Thin wrapper: makes supervisor call 0x0A and returns. |
| 0010818C | 24 | b | platform | - | Atomically stores 1 into the word at r0 with an ldrex/strex loop, ignoring the old value. |
| 00108630 | 4 | b | platform | - | Entry that falls into the next function (no return of its own): callers run 0x00108634 too. With 0x00108634: one IPC request (header 0x00010082, svc 0x32) on the service handle at 0x0071679… |
| 00108634 | 76 | b | platform | - | One IPC request on the service handle at 0x00716798 (header 0x00010082, svc 0x32), returns the reply word. |
| 00108784 | 56 | b | platform | - | Sends a fixed IPC request on the handle given (header word 0x00010800 in the thread buffer, 0x80 bytes copied from the second argument) and returns the reply word when the call succeeds. |
| 0010961C | 20 | b | platform | - | Returns the lock address (the pointer at +0x3c plus 0x10) when that pointer is set; otherwise does nothing. |
| 00109698 | 20 | b | platform | - | If the pointer at +0x3c is set, releases it through 0x0010EEE0. |
| 0010A7BC | 200 | b | platform | - | Waits until a shared state word is free and claims it with an ldrex/strex compare-and-swap when it reads 0, calling the wait helper 0x0010BE9C while it is busy. |
| 0010A938 | 84 | b | platform | - | Atomically negates the word at r0 with ldrex/strex; if the result is above 1, calls the wait wrapper 0x0010BE9C with the lock address. |
| 0010A98C | 112 | b | platform | - | Error reporter: when the flag read at fixed address 0x1FF80014 or the global at 0x00716118 is set, or the error bit is set in its argument, it records the failure through 0x00102550; otherw… |
| 0010AC24 | 48 | b | platform | - | Records a failed result: writes the failure value and the caller's address into a fixed global block tagged 0xCACA, then tail-calls the report routine at 0x00104560. |
| 0010AF18 | 12 | b | platform | - | Returns a literal word (a global address passed on to the IPC call of 0x003E35E0). |
| 0010BE9C | 24 | b | platform | - | Thin wrapper: loads two stack arguments into r4 and r5 and issues svc #0x22. |
| 0010BFD4 | 40 | b | platform | - | Takes a counter atomically with an ldrex/strex loop: a positive value is negated (taken), and a non-positive value only clears the exclusive monitor. |
| 0010C0B8 | 8 | b | platform | - | Entry that falls into the next function (no return of its own): callers run 0x0010C0C0 too. Adds 0x10 to its argument (the lock inside a structure) and then takes the recursive lock there. |
| 0010C0C0 | 56 | b | platform | - | Takes a recursive lock: when the current thread (read from the TLS register) is not the recorded owner, it acquires the lock and records the owner, then increments the depth count. |
| 0010C160 | 32 | b | platform | - | Lock release: decrements the count at +8; when it reaches zero, clears the owner at +4 and calls 0x0010A938 to wake waiters. |
| 0010C180 | 56 | b | platform | - | Acquires the kernel handle at [r0] once: when the byte at +4 is zero, it waits on the handle with svc #0x24, reports a failure through 0x0010A98C, and sets the byte at +4 to 1. |
| 0010C1B8 | 8 | b | platform | - | Entry that falls into the next function (no return of its own): callers run 0x0010C1C0 too. Sets r0 to 0 and then runs 0x0010C1C0 (calls the callback at 0x0071495C once, then svc 0x3C). |
| 0010C1C0 | 80 | b | platform | - | Calls the callback stored at 0x0071495C once (clearing it first), then svc 0x3C. |
| 0010D0EC | 8 | b | platform | - | svc 0x3C wrapper. |
| 0010DA24 | 24 | b | platform | - | Reads the 64-bit system tick (svc #0x28) into the object it is given and returns that object. |
| 0010DEB0 | 28 | b | platform | - | Initializes a lock object: atomically sets its first word to 1 via 0x0010818C, then zeroes the words at +4 and +8. |
| 0010E294 | 16 | b | platform | - | Reads the per-thread pointer from the CP15 thread-ID register and returns the word at that thread's slot index [r0]. |
| 0010E3C4 | 352 | b | platform | - | Copies n bytes forward from source to destination (C runtime memcpy), with word-aligned block copies and byte/halfword tails. |
| 0010E524 | 172 | b | platform | - | Forward copy helper for a destination one byte off a word boundary: keeps the first byte and shifts source words by 8 bits to realign them. |
| 0010E5D0 | 156 | b | platform | - | Forward copy helper for a destination two bytes off a word boundary: keeps two bytes and shifts by 16 bits to realign. |
| 0010E66C | 224 | b | platform | - | Forward copy helper for a destination three bytes off a word boundary: keeps three bytes and shifts by 8 and 24 bits to realign. |
| 0010E74C | 372 | b | platform | - | Copies n bytes from one buffer to another, backwards when the ranges overlap (C runtime memmove); the non-overlapping case branches to the forward copy FUN_0010E3C4. |
| 0010E8C0 | 172 | b | platform | - | Backward copy helper for a destination one byte off a word boundary: shifts words by 8 bits, walking from the end. |
| 0010E96C | 156 | b | platform | - | Backward copy helper for a destination two bytes off a word boundary: shifts by 16 bits, walking from the end. |
| 0010EA08 | 224 | b | platform | - | Backward copy helper for a destination three bytes off a word boundary: shifts by 8 and 24 bits, walking from the end. |
| 0010EEE0 | 8 | b | platform | - | Adds 0x10 to its argument and tail-calls the lock release 0x0010C160. |
| 0010FB48 | 100 | a | 134-C | - | Pops the first entry off a free list (head at +0x24) under the lock at +0x30, counts it at +0x2C, passes it to 0x0010F8B8 when the flag at +0x14 bit 0 is set, and returns it (zero when the… |
| 001103B0 | 192 | b | platform | - | Initializes an object: stores its first argument at [r0], zeroes the fields at +0x20 to +0x2C with ldrex/strex loops, sets two halfwords to 0x7FFF, and calls 0x0010DEB0 on the member at +0x… |
| 001104E4 | 556 | b | platform | - | Signed 32-bit divide returning the quotient in r0 and the remainder in r1 (restoring shift-and-subtract loop with sign handling); C runtime. |
| 00111A20 | 68 | b | platform | - | Formatting wrapper: calls the formatter at 0x0010013C into the buffer of its first argument, then clears the last byte when the output was too long or failed. |
| 00112D70 | 304 | b | platform | - | Appends a GPU memory record (block id, size, type and status words) to the object's 12-slot record table at +0x160, after releasing any record already in that slot through 0x1138EC. |
| 001138EC | 268 | b | platform | - | Releases the GPU memory record for block id r1: clears its flag byte, clears the matching slot in the 12-slot table at +0x160, and resets the table words when no slot is left in use. |
| 0011629C | 240 | b | platform | - | C runtime string compare (strcmp/strncmp-style) with a word-at-a-time fast path; returns the difference of the first unequal bytes, or 0. |
| 001164C4 | 16 | b | platform | - | Byte-fill helper: replicates the low byte of r2 across a word and jumps to the common fill loop at 0x001164F8, a memset-style routine. |
| 001164F4 | 64 | b | platform | - | Zero-fills a buffer of n bytes (memset to 0), aligning the start first. |
| 0014A6A4 | 104 | a | 134-C | - | Stores its arguments into the object at +0x14 and +0x18, calls the shared singleton helpers and the setup at 0x0014A728, then tail-calls 0x004C3914; what the object is is not clear. |
| 0014A728 | 236 | a | 134-C | - | Creates three sub-objects in the object at +0x1000 (at +0x1128, +0x112C and +0x1130) from block sizes 0x110, 0xB4 and 0xB8, runs their constructors (0x003AE8B8, 0x0025D488, 0x0034B2BC), and… |
| 0014A834 | 100 | a | 134-B | - | Lazy getter for a singleton: on first use it allocates 0x1144 bytes, builds an object at that memory, initializes it with FUN_0014AE80, and stores the pointer in global 0x00712468. |
| 0014A898 | 232 | a | 134-B | - | Tears down the singleton at global 0x00712468: clears it when it points at this object, releases two sub-objects at offsets 0x1000+0xEC and 0x1000+0xB0, frees them, and then frees this obje… |
| 0014A9B4 | 20 | a | 134-B | - | Stores its second argument at this+0x28 and forwards to FUN_0049F76C with the object held in global 0x00712F70. |
| 0014AE80 | 352 | a | 134-B | - | Initializes a large object at its argument: clears fields, creates sub-objects with vtables 0x006F54FC, 0x006F54DC, 0x006F7AC4, 0x006F7AB8, and calls FUN_0010BA78(60) with 0x10000; the mean… |
| 0014B1B0 | 36 | a | 134-A | - | Makes r0 the global object at 0x00712F70 if that global is empty, and sets its flag byte at +0x1AC to 1. |
| 0014CEE4 | 140 | a | 134-A | - | Constructor for a 0x228-byte object: runs 0x0049FE74, sets vtable 0x006C7CA8, zeroes fields from +0x1AC to +0x224, sets a list head at +0x10, and calls 0x0010BE38 through the address at 0x0… |
| 0014CF70 | 48 | a | 134-A | - | Destructor for the 0x228-byte object: sets vtable 0x006C7CA8, clears global 0x00712F70 when its byte at +0x1AC is set, then tail-calls 0x0049FF98. |
| 0019AB64 | 100 | a | 134-C | - | Creates the game's input singleton on first use (docs/input.md): an 0xA80-byte block, its singleton disposer at the start of it (vtable 0x006EF62C), then its constructor 0x0019AF4C; both words stored at 0x007124F0. |
| 0019ABC8 | 92 | a | 134-C | - | Destructor for the engine singleton: sets vtable 0x006EF62C, clears the singleton pointer at 0x007124F0+4 when it is this object, frees the block through 0x00100950 with the no-op callback… |
| 0019ACC8 | 136 | c | 134-C | - | Once, when the pointer at +0xA78 is empty, sets up the sub-object at +0x600 with defaults and allocates a 0x1000-aligned buffer (size from 0x003E41D0) into +0xA74 and +0xA78; what the buffe… |
| 0019AF4C | 256 | a | 134-C | - | Initializes the 0xA80-byte singleton: builds an array with constructor 0x0038F438 (arguments 0x190 and 4), zeroes flags and counters, sets up four entries (0x004981A4 and 0x0048F4A4), and s… |
| 001E06D0 | 1060 | a | 134-B | - | Builds one of up to five named records (the index in r1 picks the case), formats a 108-byte name for it, creates the record through FUN_001E1228 and stores it in a table at this+0x1C00+0x3D… |
| 001E1228 | 720 | a | 134-B | - | Creates a record object: copies its input fields, allocates a buffer of at least 0x50000 bytes (sized from the slot +0x3C query when a second object is given) and builds sub-objects around… |
| 001E26CC | 84 | a | 134-C | - | Looks up the node at the object plus its offset stored at +0x1C, within the list at +0x10, and if found removes it and decrements the count at +0x18, all under the lock at +0x30. |
| 0025B1B4 | 368 | a | 134-D | - | Fills two parameter blocks (at +0x6c and +0x74) with fixed integers and floats, builds two objects through FUN_00493800 in modes 5 and 6, and checks each object's size against 0x34800 befor… |
| 0025B324 | 116 | a | 134-D | - | One-time setup (guarded by the byte at +0xd8) that makes a 0x34800 (214,016-byte) object through FUN_0010B954(268,ported), stores it at +0x64 and runs FUN_0025B1B4 on it; what the object is… |
| 0025D488 | 108 | a | 134-C | - | Creates an engine object of type 0x12 through the base constructor 0x0025D640 (size argument 0x2800), sets its vtable to 0x006D6928, and clears its word at +0xB0. |
| 0025D640 | 160 | a | 134-C | - | Base object constructor: runs the base init through 0x0049BEAC, sets vtable 0x006D6988 and its second table at +0x18, zeroes the fields from +0x8C to +0xAC, and clears two 52-byte blocks th… |
| 0025D6E0 | 4 | a | 134-C | - | Entry that falls into the next function (no return of its own): callers run 0x0025D6E4 too. It is the destructor 0x0025D6E4 entered one instruction early. |
| 0025D6E4 | 128 | a | 134-C | - | Destructor for the object with vtable 0x006D6988: when its flag byte at +0x8C is set, it removes the object from the list at global 0x007125B0, runs its shutdown (virtual slot +0x24, or 0x0… |
| 00293C24 | 76 | a | 134-C | - | Allocates and constructs two blocks: one with constructor 0x004E9534 (arguments 0x1604 and 3), and a smaller one through 0x0010BE38, then returns the main block after a call to 0x0058FB00. |
| 00297AD8 | 364 | b | platform | - | Reads the console's system settings (language and other config bytes and words) into the object's fields and two string fields, with the string defaulting to "US_English". |
| 00297C44 | 484 | a | 134-B | - | Constructs a named object: stores its name and two 32-byte name buffers, sets up a list sentinel and FUN_00110490(84) on the object, and zeroes six words far into it. |
| 00320EBC | 8 | a | 134-D | - | The volume ramps' delegate target: hands the object's first word (a sound player) and the ramp's new value, left in s0, to the volume setter 0x00407F88 (ported). Corrected by ALBW-138: there is no fixed argument; the value is the float in s0. |
| 00320F90 | 968 | a | 134-D | - | Builds three arrays at this+0x16c, +0x180 and +0x194 with a slot for each sound player (the count at +0x1c): a volume ramp, the player (0x00588A64), and a sead delegate (vtable 0x006F7BCC) that the ramp calls. Corrected by ALBW-138: the two words at 0x006A36C8 are the delegate's pointer to member {0x00320EBC, 0}, not floats; the arrays are made once (its one caller is 0x004EC564). |
| 0034B2BC | 128 | a | 134-C | - | Creates an engine object of type 0x13 through the base constructor 0x0025D640, sets its vtable to 0x006E30F8, clears the flag bytes at +0xB0 and +0xB1 and the halfword at +0xB2, and sets th… |
| 0034B33C | 4 | a | 134-C | - | Forwards straight to the destructor at 0x0025D6E4. |
| 0038F438 | 24 | a | 134-C | - | Creates an object through 0x0049481C and sets its vtable to 0x006E6E20. |
| 003AE8B8 | 244 | a | 134-C | - | Constructs a "World" object: builds its base through 0x0025D640 with argument 0x2800, sets its vtables (0x006E8FB0 and 0x006F5988), stores the name "World" and default fields, then calls 0x… |
| 003AEAD8 | 40 | a | 134-C | - | Destructor for the "World" object (vtable 0x006E8FB0): sets its vtables, runs the base free 0x0049116C, then tail-calls the generic destructor 0x0025D6E4 on the enclosing object. |
| 003C7EEC | 640 | b | platform | F | Sends IPC requests that open a file-like object tagged "icon" and read a 0x36C0-byte block (the size of a 3DS SMDH, not checked), returning the object or zero. |
| 003C90F8 | 64 | b | platform | - | Packs its arguments into a four-word block and sends it as one IPC request through 0x003C9A84, after getting an object from 0x00561354. |
| 003C9278 | 192 | b | platform | - | Opens a service object: refuses arguments above 0x200 bytes with code 0xE0E046BF, otherwise sends the open request through 0x003C99A8, takes an entry from the pool at 0x0079CE10, and closes… |
| 003C9764 | 96 | b | platform | - | Sends an IPC request with header 0x080C00C2 carrying the given words, and copies the 8-byte reply to the output pointer when the result is non-negative. |
| 003C97C4 | 48 | b | platform | - | Sends an IPC request with header 0x080E0080 and three data words, and returns the reply word when the result is non-negative. |
| 003C99A8 | 116 | b | platform | - | Sends an IPC request with header 0x080201C2 and six argument words, and copies the returned handle to the output pointer when the call succeeds. |
| 003C9A84 | 88 | b | platform | - | Sends an IPC request with header 0x080200C2 carrying three words and a size, and copies the returned handle to the output pointer when the result is non-negative. |
| 003CC530 | 236 | a | 134-G | - | Loads one data block (its header gives entry counts and offsets) into the object's tables at +0x8c, +0x90, +0x94 and +0x294, then runs the GPU command builders 0x3CD0F0 and 0x3CC61C and sto… |
| 003CC61C | 2520 | b | platform | G | Builds the large PICA200-style GPU command list from the object's per-entry records: marks unused slots with 0x1F1F1F1F, packs 4-bit attribute indices using the 0x76543210 and 0xFEDCBA98 pe… |
| 003CD000 | 240 | b | platform | G | Writes a 0xF0-byte block of PICA200-style command words (headers 0x0002025E, 0x00900251, 0x01D00200, 0x00010229, 0x00010244 with 0xEAD0FEAD filler); its second argument picks the first word… |
| 003CD0F0 | 420 | b | platform | G | Writes PICA200-style GPU command words for each entry counted at +0x8, packing per-entry attribute fields into 32-bit words with 0xF0000 byte-mask headers and filling unused slots with 0xEA… |
| 003CD294 | 76 | a | 134-G | - | Initializes a large engine object: sets its first words to 0 and -1, sets the byte at +0x298 to 3, zeroes words from +0x90 to +0x364, and clears 0x80 bytes at +0x12868 with a memset-style h… |
| 003CD328 | 40 | a | 134-G | - | Zeroes the pointer at r0, then constructs twelve one-byte elements after it with element constructor 0x676AF8. |
| 003CD3DC | 128 | a | 134-G | - | Initializes four small nodes through 0x3CD388, sets a type byte of 5 on the first, zeroes the link words, and stores back-pointers to the owning object. |
| 003CD45C | 88 | a | 134-G | - | Zeroes an 18-byte record at r0. |
| 003CD4B4 | 112 | a | 134-G | - | Fills an 18-byte record with default byte values (byte 0 = 1, bytes 5 and 14 = 3, bytes 6 and 15 = 0x0f, byte 9 = 1, the rest 0); not clear which setting these are. |
| 003CD524 | 100 | a | 134-G | - | Constructs a 13-byte record by running four element constructors (alternating 0x676AF4 and 0x676AF0) over runs of three one-byte elements at offsets 1, 4, 10 and 13. |
| 003CD588 | 456 | a | 134-G | - | Fills a table of six 0x18-byte records (each element constructed by 0x3CD524) with flag bytes and a halfword code from 0xC0 to 0xF8, then copies the six records into the output array at str… |
| 003CD764 | 48 | b | platform | - | Takes a counter atomically (ldrex/strex): a positive value is negated and 1 returned, otherwise 0. |
| 003CD8E0 | 8 | b | platform | - | Entry that falls into the next function (no return of its own): callers run 0x003CD8E8 too. Adds 0x10 to its argument and then takes the recursive lock there (0x003CD8E8, 0x003CD764). |
| 003CD8E8 | 68 | b | platform | - | Takes a recursive lock: records the thread (TLS) as owner through 0x003CD764 or counts one more. |
| 003D2360 | 60 | b | platform | - | Reads one byte of the console configuration (the top byte of the word returned for request 0x000B0000, using global 0x006B4784) through a service call and returns it. |
| 003D239C | 60 | b | platform | - | Reads one byte of a system setting through a service call (global 0x006B4780, request word 0x000A0002) and returns it. |
| 003D23D8 | 56 | b | platform | - | Reads a 0x1C-byte configuration block (request 0x000A0000) and copies its six words into the object. |
| 003D2410 | 128 | b | platform | - | Reads a configuration word (request 0x000D0000) under a lock, and when the call at 0x003C7EEC succeeds, returns whether that 16-bit value is at least the 16-bit value at 0x00703000+0x2C; wh… |
| 003D2490 | 156 | b | platform | - | Reads console configuration blocks (requests 0x000B0000 to 0x000B0003, two of them 0x800 bytes) into the object and stores two halfwords from the last read at +0x1004 and +0x1006. |
| 003D252C | 56 | b | platform | - | Reads a 0xC0-byte configuration block (request 0x000C0000) and returns bit 5 of its first word as 0 or 1. |
| 003D2564 | 60 | b | platform | - | One IPC request (header 0x00020000, svc 0x32); stores a reply byte through its argument. |
| 003D25A0 | 4 | b | platform | - | Entry that falls into the next function (no return of its own): callers run 0x003D25A4 too. With 0x003D25A4/0x003D2564: reads one byte of console configuration over IPC (header 0x00020000,… |
| 003D25A4 | 28 | b | platform | - | Reads one byte of console configuration through 0x003D2564 and returns it. |
| 003DBB54 | 40 | a | 134-E | - | Initialises a 16-byte record with the same layout as the one at 0x003DC2BC: three words zero, bytes 0, 0xff, 0, 0. ALBW-138: nn::snd's DSP delay, made by the factory's kind 6; ported there (DspDelay). |
| 003DC2BC | 40 | a | 134-E | - | Initialises a 16-byte record: three words zero, a zero byte at +0xc, 0xff at +0xd, zero bytes at +0xe and +0xf. ALBW-138: nn::snd's DSP reverb, made by the factory's kind 5; ported there (DspReverb). |
| 003DFF78 | 304 | a | 134-E | - | Validates a request record against two float bounds and, when the flag at +0x56 is 1, an id check; then writes its scaled values (times 1000 through a magic-constant multiply, floats to int… ALBW-139: nn::snd FxDelay's parameters (SndFxDelay::setParameter), made only by the factory's kinds 1 to 4, which nothing asks for; ported as never called (src/game/sound/cpu_effects.h). |
| 003E00A8 | 156 | a | 134-E | - | Constructor for an object: sets vtable 0x006EFD70, 250 at +4, floats at +8 and +0xc, clears its fields, and sets an entry count of 4 at +0x55 with its arrays cleared. ALBW-139: nn::snd FxDelay's constructor (SndFxDelay), made only by the factory's kinds 1 to 4, which nothing asks for; ported as never called (src/game/sound/cpu_effects.h). |
| 003E0500 | 500 | a | 134-E | - | Recomputes this object's output values (the same kind of pow-curve scaling as FUN_0040CE44) and then zeroes the buffer at +0x28 (size at +0x2c) through FUN_001164F4. ALBW-139: nn::snd FxReverb's filter update (CpuReverbCore::update), made only by the factory's kinds 1 to 4, which nothing asks for; ported as never called (src/game/sound/cpu_effects.h). |
| 003E0828 | 372 | a | 134-E | - | Validates a request record against float bounds, a per-slot kind byte at +0x104 and integer limits at +0xf0 to +0x100; when accepted copies the record into the slot at +4 and calls FUN_003E… ALBW-139: nn::snd FxReverb's parameters (SndFxReverb::setParameter), made only by the factory's kinds 1 to 4, which nothing asks for; ported as never called (src/game/sound/cpu_effects.h). |
| 003E099C | 340 | a | 134-E | - | Constructor for an object (the 0x003E0 counterpart of FUN_0040D2DC): sets vtable 0x006EFD80, integers 60, 4000 and 100, floats, copies a table from 0x007A0694, sets the 0xBE0, 0xE60 and 0x8… ALBW-139: nn::snd FxReverb's constructor (SndFxReverb), made only by the factory's kinds 1 to 4, which nothing asks for; ported as never called (src/game/sound/cpu_effects.h). |
| 003E35DC | 4 | b | platform | - | Entry that falls into the next function (no return of its own): callers run 0x003E35E0 too. With 0x003E35E0: GSP FlushDataCache of an address range (IPC header 0x00080082, via 0x003E3D74). |
| 003E35E0 | 48 | b | platform | - | GSP FlushDataCache(range) over IPC through 0x003E3D74 (header 0x00080082) with a handle read through 0x0010AF18. |
| 003E3D74 | 60 | b | platform | - | IPC request with header 0x00080082 (svc 0x32): the service call behind 0x003E35E0. |
| 003E40F4 | 220 | a | 134-C | - | Initializes a 0xDC-byte object: sets the word at +4 to 1, zeroes most fields, sets halfword 0xFDE8 at +0x20, sets several words to -1, and clears two blocks through 0x001164F4 and 0x0011049… |
| 003E41D0 | 156 | c | 134-C | - | Returns a memory size: if the field at +0x10 is set, it returns -1 for values of 3 or more and 0 otherwise; if not, it computes a size from fields and flag bits, takes the larger of two siz… |
| 00409F74 | 24 | a | 134-D | - | Returns the table entry for an index: clears the top byte of the index (the tag), then returns the table base at +0x1c plus index times 92 bytes. |
| 0040C8EC | 296 | a | 134-E | - | Validates a request record (two float fields against a constant and 1.0; an id check against two limits when the flag at +0x5e is 1), converts the value at its first word (times 1000, divid… ALBW-139: nw::snd FxDelay's parameters (NwFxDelay::setParameter), made only by the factory's kinds 1 to 4, which nothing asks for; ported as never called (src/game/sound/cpu_effects.h). |
| 0040CA14 | 168 | a | 134-E | - | Constructor for an object: sets vtable 0x006F043C, the value 250 at +0xc, floats at +0x10 and +0x14, 0x10000 at +0x50, clears its arrays and sets an entry count of 4 at +0x5d. ALBW-139: nw::snd FxDelay's constructor (NwFxDelay), made only by the factory's kinds 1 to 4, which nothing asks for; ported as never called (src/game/sound/cpu_effects.h). |
| 0040CE44 | 464 | a | 134-E | - | Recomputes this object's output values from fields +0xc, +0x10, +0x14, +0x18, +0x1c and +0x24 to +0x28, using pow-curve calls and float-to-int scaling, stores the results as integers, then… ALBW-139: nw::snd FxReverb's filter update (CpuReverbCore::update), made only by the factory's kinds 1 to 4, which nothing asks for; ported as never called (src/game/sound/cpu_effects.h). |
| 0040D150 | 396 | a | 134-E | - | Checks an incoming request record: its four float fields must lie between a constant (probably 0) and 1.0 and its pointers must be set; when accepted it takes a free node from the list at +… ALBW-139: nw::snd FxReverb's parameters (NwFxReverb::setParameter), made only by the factory's kinds 1 to 4, which nothing asks for; ported as never called (src/game/sound/cpu_effects.h). |
| 0040D2DC | 356 | a | 134-E | - | Constructor for an object of at least 0x110 bytes: sets vtable 0x006F045C, default integers 60, 4000 and 100, zeroes its fields, and sets the 0x0BE0, 0x0E60 and 0x0820 fields from table 0x0… ALBW-139: nw::snd FxReverb's constructor (NwFxReverb), made only by the factory's kinds 1 to 4, which nothing asks for; ported as never called (src/game/sound/cpu_effects.h). |
| 00489CE0 | 36 | a | 134-B | - | Calls the object's virtual slot +0x4C with the argument when the object's flag byte at +0x4C is set and the argument is nonzero; otherwise returns 0. |
| 0048B7E4 | 48 | a | 134-A | - | Drains the list at +0x20 (sentinel at +0x1C), calling 0x0049F6F4 on each entry's +8 pointer until the list is empty. |
| 0048B814 | 164 | a | 134-B | - | Looks up a name in the list with its sentinel at this+0x10 and returns the matching entry's value at +8, or the default stored at this+0x34 when no name matches. |
| 0048B994 | 60 | a | 134-B | - | Releases a registration entry: when the pointer at +0xC is set it clears it, frees the node with FUN_0010F1F8(48) and decrements the count at this+0x18. |
| 0048BAB8 | 60 | a | 134-B | - | Releases a registration entry like FUN_0048B994, but decrements the count at this+0x30 instead of +0x18. |
| 0048BAF4 | 60 | a | 134-A | - | Clears a node's link word if set, frees the 48-byte node through 0x0010F1F8, and decrements the counter at this+0x24. |
| 0048BB48 | 372 | a | 134-B | - | Finds an entry by name in the list at this+0x28 (building the name with FUN_0049B570 when no key is given) and calls the found entry's virtual slot +0x14, or falls back to FUN_0048B814. |
| 0048BD40 | 156 | a | 134-B | - | Resets a registration node in a list: when it holds an entry it releases that entry, then links it into the list at global 0x0079DB90 and increments the count there. |
| 0048BFBC | 56 | a | 134-B | - | Destructor for a second named object (vtable 0x006F50C8): unregisters it through FUN_0048BAB8 when the manager at global 0x007153D0 is set, then frees it. |
| 0048C0C0 | 44 | a | 134-C | - | Releases the sub-object at +4 through 0x006766E8, and when the pointer at +0 is set, releases it through 0x0058FA08 and clears it. |
| 0048C144 | 72 | a | 134-C | - | Releases the pointer at +0 (through 0x0058FA08, then zeroed), then releases the 12-byte block at +4 through 0x006766E8 and 0x00676724. |
| 0048C7CC | 28 | a | 134-D | - | Destructor: sets vtable 0x006F5230, calls 0x004A1520 (ported free), then releases through 0x0058FA5C. |
| 0048C7E8 | 16 | a | 134-D | - | Destructor: sets vtable 0x006F5230, then 0x004A1520. |
| 0048C7F8 | 292 | a | 134-D | - | Gets a buffer for a handle object from its source object (virtual slots +0x1C, +8, +0xC, +0x3C), allocates its 0x1C-byte record and a buffer of the size needed, and fails (freeing it) when… |
| 0048C91C | 100 | a | 134-D | - | Releases a handle object: calls its source object (slot +0x14), frees the record and its buffer. |
| 0048C980 | 16 | a | 134-D | - | An effect holder's work buffer size: slot +0xc of its wrapper, which falls into nn::snd's size of the DSP reverb (0x003DBD0C into 0x003DBD18) or delay (0x003DB7B8 into 0x003DB7C4). Corrected by ALBW-138. |
| 0048CD04 | 8 | a | 134-D | - | Entry that falls into the next function (no return of its own): callers run 0x0048CD0C too. Loads the word at +0x30 of its argument and then runs 0x0048CD0C (adds an entry to the lists of a… |
| 0048CD0C | 260 | a | 134-D | - | Adds an entry to the lists of slot r1 (lists at +0x0C and +0x28 with counts at +8 and +0x34): attaches a new handle (0x0048C7F8) when the slot has none, asks its owner object (slot +0x24) a… |
| 0048D088 | 292 | a | 134-A | - | Constructor for a 292-byte object: sets vtable 0x006F52FC, builds sub-objects at +0x6C, +0x7C and +0x98 with vtables 0x006F5930, 0x006F5988 and 0x006F7800, and stores the parent in +0x28. |
| 0048D1B0 | 60 | a | 134-A | - | Destructor for an object with a sub-object at +0x6C: sets vtables 0x006F52FC and 0x006F5930, detaches the sub-object through 0x00490C38, frees it through 0x004A1520, then tail-calls 0x0049F… |
| 0048F99C | 248 | a | 134-C | - | Constructs an engine object: zeroes its pointers and counts, copies two defaults from table 0x00714EC8, sets float fields and byte-fill regions, and stores the three arguments at +0xF8 to +… |
| 004900D0 | 456 | a | 134-A | - | Base constructor: sets vtable 0x006F5814, initializes sub-objects at +0x6C, +0xBC and +0x10C through 0x001096AC, then sets sub-objects at +0x98, +0xE8 and +0x138 with vtable 0x006F7820. |
| 00490298 | 108 | a | 134-A | - | Destructor for the object with sub-objects at +0x10C, +0xBC and +0x6C: sets vtables 0x006F5814 and 0x006F5930, detaches each sub-object through 0x00490C38 and frees it through 0x004A1520, t… |
| 00490C38 | 112 | a | 134-A | - | Detaches an object: clears its handle at +0x3c and the handles reached through +0x14 and +0x18 (via 0x0057EA74), then empties the list at +0x10 through 0x0049FCE8. |
| 00490CA8 | 40 | a | 134-A | - | Destructor: sets vtable 0x006F5930, detaches the object through 0x00490C38, then frees it through 0x004A1520. |
| 004929B8 | 56 | a | 134-B | - | Destructor for a named object (vtable 0x006F5CE4): unregisters it from the manager at global 0x007153D0 when set, then frees it. |
| 00493250 | 316 | a | 134-B | - | Constructs a named object: stores a name string, creates sub-objects with 32-byte name buffers, and stores the given size rounded up to 32 bytes (or the two given values) at +0x4C and +0x50. |
| 0049338C | 56 | a | 134-B | - | Destructor for a named object: sets its vtable, unregisters it from the manager at global 0x007153D0 when that is set, then frees it. |
| 00493800 | 1420 | a | 134-D | - | Builds one of seven kinds of effect chosen by a number 0 to 6 (jump table); 7 and above only store the kind and parameters. ALBW-138: only kinds 5 (the DSP reverb) and 6 (the DSP delay) are ever asked for (its two calls are both in 0x0025B1B4, a scan of code.bin for branches and words naming it), and those are ported; kinds 0 to 4 (the processor-side effects) are never reached. ALBW-139: kind 0 goes where 7 and up go (records the kind and parameters) and is ported; kinds 1 to 4 build the processor-side effects (src/game/sound/cpu_effects.h) and still stop as not ported. |
| 0049481C | 48 | a | 134-C | - | sead::ControllerWrapper's constructor: the base through 0x0049823C, its vtable 0x006F6980, and a 0x1C-byte table from 0x006A8A6C copied to +0x170 (each bit's own number). An earlier reading of "LHI" here was the post-indexed store `str r1, [r0], #0x170`. |
| 0049484C | 4 | a | 134-C | - | Forwards straight to the destructor at 0x00498290. |
| 00494F60 | 156 | a | 134-G | - | Creates the global object at 0x00715190 on first use: allocates a 0x54-byte object through 0x0010CEE0, sets its first word to the value the disassembler shows as "0PI" at 0x006F6A00, adds a… |
| 00495030 | 80 | a | 134-G | - | Destructor: sets the first word to 0x006F6A00, and if this object is the global's sub-object at 0x00715190 clears that global and calls the global's slot 0; then frees the object through 0x… |
| 004950E8 | 72 | a | 134-G | - | Allocates an object through the helper at 0x10CF28 (literal 0x48F4 in r0), constructs it with 0x497E80 when the allocation succeeds, stores it at +0x20 of the caller's object, and tail-call… |
| 004952D0 | 40 | a | 134-G | - | Destructor: sets vtable 0x006F6A10, releases the 68-byte block at +0x20 through 0x0058FA5C, then frees the object through 0x004A1520. |
| 00496C18 | 164 | a | 134-H | - | Allocates four arrays for the object, sized from its count arguments: a 12-byte-element array at +0x7a0, an 8-byte-element array at +0x7a4, a 4-byte-element array at +0x7a8 and a 2-byte arr… |
| 00496CCC | 280 | a | 134-H | - | Builds three small GPU-side records: a 2-entry array through 0x496C18, float constants written into sub-structures at +0x278, +0x27c and +0x280, halfword values at +0x268, and three record… |
| 00496DE4 | 328 | a | 134-H | - | Copies three input lists (12-, 8- and 4-byte items) into the object's arrays at +0x7a0, +0x7a4 and +0x7a8, frees the old arrays through the stub 0x3E35DC, allocates new ones, then appends t… |
| 00496FEC | 252 | a | 134-H | - | Allocates a 0x22-byte table of halfword index values (1, 2, 3, 6, 5, 7, 4 in order), stores its pointer at +0x38F0 of the object, writes small constants at +0x38F4 and +0x38F8, and calls 0x… |
| 004970E8 | 2084 | a | 134-G | - | Engine setup for the game object: runs the block loader 0x3CC530 on two blocks, does about nineteen name lookups through 0x562DFC with string literals, builds trig-based and static float ta… |
| 0049790C | 192 | a | 134-G | - | Constructs twelve 0x70-byte records and twelve 0x14-byte records inside the object, zeroes a 0x150-byte block, and sets up twelve 60-byte sub-records with a float constant each. |
| 00497E80 | 688 | a | 134-G | - | Constructor for the large engine object: sets its vtable (0x006F6DBC), writes default values into a repeated 16-byte-pitch layout (one zero word, then four bytes 0, 1 or 2, 0xff, 0xff), the… |
| 004981A4 | 144 | a | 134-C | - | Attaches the object in r1 to the object in r0 (detaching any previously attached one and decrementing its count), and when r2 is nonzero copies two 0x20-byte blocks from it. |
| 0049823C | 80 | a | 134-C | - | Constructs the base part of the object at +0x10 through 0x0048F99C, sets its vtable to 0x006F6E2C, clears the pointer at +0x140 and the words at +0x148 and +0x14C, and sets the byte at +0x1… |
| 0049828C | 4 | a | 134-C | - | Entry that falls into the next function (no return of its own): callers run 0x00498290 too. It is the destructor 0x00498290 entered one instruction early (the address passed as the per-elem… |
| 00498290 | 76 | a | 134-C | - | Destructor: sets vtable 0x006F6E2C, detaches the object at +0x140 (decrementing its count at +0x154), then tail-calls the base destructor 0x004A1520. |
| 00498700 | 468 | a | 134-H | - | Constructs a static float table at 0x0074F948 (288 bytes) on the first call, guarded by the flag word at 0x0070BD2C and a once-call at 0x100174, and frees it through 0x10E3C4 when its first… |
| 004988D4 | 280 | a | 134-H | - | Fills a table of 36-byte records (cosine and sine values for r7 segments, plus end records) and, when the second argument is nonzero, writes halfword index pairs through 0x1104E4. |
| 004989EC | 300 | a | 134-H | - | Constructs a static float table at 0x0074F8B8 (144 bytes) on the first call, guarded by the flag word at 0x0070BD28 and a once-call at 0x100174, and frees it through 0x10E3C4 when its first… |
| 00498B18 | 836 | a | 134-H | - | Generates a mesh table: for each of sb rings and r4 segments it computes cosine and sine values through 0x59163C and 0x5909A0 and divides, writing 36-byte (9-word) float vertex records, the… |
| 00498E5C | 568 | a | 134-H | - | Fills a ring table of 36-byte float records from sine and cosine values over r2 segments, with two end-cap records, and writes halfword index triples through 0x1104E4 into a second output. |
| 00499094 | 52 | a | 134-G | - | Copies four words from two globals into the object at +0x14, +0x18, +0x1c and +0x20: three words read through the pointer at 0x006A8B44 and one through 0x006A8B40; what the globals hold is… |
| 0049B570 | 552 | a | 134-B | - | Splits a string at its '/' character (0x2F): finds the text around it with FUN_00691568 and copies the parts out into the destination buffer through FUN_0010E3C4(352). |
| 0049BB88 | 68 | a | 134-C | - | Seeds a random-number state at r0 from the four words given, or uses the built-in defaults (1, 0x6C078967, 0x714ACB41, 0x48077044) when all four are zero. |
| 0049BC44 | 44 | a | 134-C | - | Calls the object's virtual slot +0x18 on itself, then tail-calls its virtual slot +0x1C. |
| 0049BE50 | 76 | b | platform | - | Waits for the object's kernel handle (svc #0x24) when its state at +0x78 is neither 0 nor 4, then sets that state to 4 and the byte at +4 of the block at +0x7C to 1, and returns the state. |
| 0049C008 | 332 | b | platform | - | Destructor for a handle-owning object: sets vtable 0x006F751C, and unless the global at 0x00715430 registers it, unhooks its pending request, acts on its state (0x0049BC44, or waits with sv… |
| 0049CEC8 | 408 | a | 134-A | - | Fills an output array with one result per entry of the global count 0x0079E048, calling 0x0010B954 on each entry's object and skipping entries whose flag at +0x12 is set. |
| 0049D0D8 | 272 | a | 134-A | - | Inserts an entry into a list sorted by the priority byte at +0x61, first removing it from its current list and fixing the counters. |
| 0049D3D8 | 200 | a | 134-A | - | Makes a 112-byte record through handler 0x0057D87C from its arguments, fills its flag at +0x61 and words at +0x64 and +0x68, and appends it to the list at +0x5C when present. |
| 0049D4A8 | 716 | a | 134-A | - | Runs one object's update pass: fills two entry lists, calls the object's vtable slot +0x28, sets its state through 0x0049DA04 (states 2 and 4), then empties the lists. |
| 0049D774 | 200 | a | 134-A | - | Removes a node's children from the list at +0x14 recursively, then runs state 7 through 0x0049DA04 and, if that succeeds, empties the node's list and calls vtable slot +0x10 of each entry u… |
| 0049D83C | 72 | a | 134-A | - | Under the lock at this+0x20+4, calls 0x0049D774 on the entry r1 when the lock is taken, then releases the lock. |
| 0049DA04 | 472 | a | 134-A | - | Changes an object's state (byte at +0x60) to one of eight states through a jump table, doing the list moves and vtable calls of each state's entry and exit. |
| 0049E800 | 76 | a | 134-A | - | Tears down the global pair at 0x007165A0: calls the first object's vtable slot 0 and then its slot +8, clearing each pointer. |
| 0049F6F4 | 60 | a | 134-A | - | Calls the object's vtable slot +0x10, then if global 0x007153D0 is set passes the object on to 0x0048BAF4. |
| 0049F76C | 36 | a | 134-B | - | Calls the virtual slot +0x44 of its argument, then falls into 0x0049F790, which calls its slot +0x3C: the task's calc taken out of the method tree and put back last. |
| 0049F838 | 140 | a | 134-A | - | Under the lock at this+0x5C+4, walks the slot count and, for each non-null slot whose flag byte at +0x54 is not 1, sets the flag to 1 and calls the slot's vtable slot +0x14; then releases t… |
| 0049F920 | 144 | a | 134-A | - | Sets up the per-slot flags for the count in 0x0079E048: marks each slot's byte at +0x10 as 1, sets its byte at +0x12 by comparing the index with the value at +0x58, stores the count at +0x5… |
| 0049F9C8 | 160 | a | 134-A | - | Sets a per-slot flag byte at +0x54 for slot index r1 (table at +0x44) and, if the slot was not already flagged, runs the slot object's vtable slots +0x18, +0x14 and +0x1C. |
| 0049FAD8 | 136 | a | 134-A | - | Destructor for a list-owning object: sets vtable 0x006F78DC, drains the list at +0x14 through 0x0049D83C, sets state 7, empties the list at +0x10, then frees the object through 0x004A1520. |
| 0049FCA8 | 64 | a | 134-A | - | Recursively clears a node's child list, zeroing each child's links and owner word. |
| 0049FCE8 | 88 | a | 134-A | - | Empties a list: unlinks the head with 0x0049FB60, clears each node's links through 0x0049FCA8, and clears the head. |
| 0049FE74 | 292 | a | 134-A | - | Constructor for an object of about 0x124 bytes: runs the base constructor 0x004900D0, sets vtable 0x006F793C, and builds sub-objects at +0x15C and +0x188 with vtables 0x006F5930 and 0x006F7… |
| 0049FF98 | 144 | a | 134-A | - | Destructor for the object with sub-objects from +0x15C: sets vtables 0x006F793C and 0x006F5930, detaches and frees the sub-object at +0x15C and three 0x50-byte sub-objects, then tail-calls… |
| 004A07BC | 36 | a | 134-A | - | Makes r0 the global object at 0x00714E58 if that global is empty, and sets the object's flag byte at +0xBC to 1. |
| 004A08BC | 108 | a | 134-A | - | Constructs a 0x124-byte object through 0x0048D088, sets its vtable 0x006F7A30 and fields at +0xBC and +0xC0, and allocates a 60-byte sub-object with vtable 0x006F5988. |
| 004A0928 | 96 | a | 134-A | - | Destructor for an object with vtable 0x006F7A30: frees its +0xC0 sub-object through 0x0058FA5C, clears global 0x007165A0 through 0x0049E800 when set, clears global 0x00714E58 when its flag… |
| 004A13D4 | 104 | a | 134-C | - | Builds the 256-entry CRC-32 lookup table (polynomial 0xEDB88320) at 0x0079D790 and sets the ready flag at 0x00714E80 to 1. |
| 004C3914 | 104 | a | 134-C | - | Returns the save data singleton ("The save data" below) at 0x00711DE8, making it on first use: a 0x4DEC-byte block, its singleton disposer at the start (vtable 0x006F8040), then 0x004C4268; both words stored. |
| 004C3DC0 | 52 | a | 134-C | - | Destructor for the shared object (vtable 0x006F8040): when the global 0x00711DE8 holds this object, it clears the global's two words, then tail-calls the base destructor 0x004A1520. |
| 004C4268 | 252 | a | 134-C | - | Initializes the 0x4DEC-byte shared object: zeroes its first words, builds an array (arguments 0x40 and 0x20) with constructor 0x00320B3C, sets flag bytes, sets up sub-objects through 0x0029… |
| 004E9534 | 80 | a | 134-C | - | Constructor for the 0x1604 block: zeroes the words from +0x26C to +0x280, clears an 0x80-byte block at +0x40 through 0x00110490, and builds an array (arguments 0x40 and 0x20) at +0x560 with… |
| 004EC564 | 200 | a | 134-D | - | One-time setup of an object (guarded by the byte at +0x78) that builds sub-objects from +0x24 and +0x50, looks up ids through FUN_0057F260 and FUN_0041E1C4 into +0x10, sets +0x14, +0x18 and… |
| 004ECA48 | 924 | a | (root) | FGS | The TaskRoot prepare (slot +0x28, vtable 0x006ED7DC): builds the first task's world, see "What the prepare does". |
| 0056130C | 40 | a | 134-C | - | Returns the word at +4 of the object it is given; a zero there is reported first through 0x0010AC24 with tag 0xE0A046DA. |
| 00561354 | 40 | a | 134-C | - | Returns the word at +4 of the object it is given; a zero there is reported first through 0x0010AC24 with tag 0xE0A046DA. |
| 00562B24 | 568 | b | platform | G | Builds a PICA200-style GPU command block for a table: writes a 0xF0-byte block through 0x3CD000, writes header words (0x000f029b, 0x000f028f, 0x000f0280, 0x000f02cb, 0x000f02bf, 0x000f02b0,… |
| 00562D5C | 160 | b | platform | G | Writes a PICA200-style attribute block: header words with 0x7000000 and 0xFF0000 masks, 0xEAD0FEAD filler, and copies attribute data in 0x80-entry chunks through 0x110D44 (0x1fc bytes per c… |
| 00562DFC | 360 | b | platform | - | Looks up a name in the symbol table of a loaded data block (entries of an offset and a packed code; a name matches when it ends at NUL or "."), and decodes the code. The layout looks like t… |
| 0057D87C | 112 | a | 134-A | - | Runs one of three handler kinds stored in the block at r0 (kind byte 1, 2 or 3), passing r1, and returns the handler's result or 0. |
| 0057F260 | 368 | b | 134-D | - | Takes the object at this+0x220 and returns its interior pointer (+8) when a type test passes, choosing the test by the object's kind byte at +4 (0, 1 or 2); returns 0 otherwise. Corrected by ALBW-138: the data manager's open sound archive, nw::snd's; behind SoundLibrary::hasArchive (docs/fixes.md, FIX (A)), not ported. |
| 0058080C | 56 | a | 134-C | - | Searches the circular list whose head is the first argument for the second argument and returns its index, or -1 when it is absent. |
| 00588054 | 36 | a | 134-A | - | Writes the constant 0x00600000 into a table entry of the object at r1 (entry at +8 plus count times 20, word +4) and stores r0's +0x28 into r1+0x60. |
| 00588A64 | 36 | a | 134-D | - | Looks up an entry by index in the table on the object at this+0x24: returns 0 when the index is at or past the count at +0x1c, otherwise adds 0x04000000 to the index and passes it, with obj… |
| 0058FA08 | 68 | a | 134-C | - | Same as 0x0058FA5C: passes the pointer to the handler from the table at global 0x00715210 through its virtual slot +0x1C; does nothing for null or when no handler is found; what the handler… |
| 0058FA5C | 68 | a | 134-C | - | Passes the pointer to the handler looked up in the table at global 0x00715210 (through 0x0010E2A4) by calling its virtual slot +0x1C; does nothing for a null pointer or when no handler is f… |
| 005909A0 | 380 | a | 134-F | - | cosf (armcc's mathlib): the pi/4 and pi/2 reduction shared with sinf and tanf, 0x005919C4 for large arguments, then the cosine or sine polynomial by quadrant (docs/arm-arithmetic.md, "The float library"). |
| 00590EC8 | 1672 | a | 134-F | - | powf (armcc's mathlib): the special cases, log2(x) * 16 in two parts from tables, times y, then 2^(n/16) from tables; its tail is 0x00591550. Sets errno through 0x00100986 (docs/arm-arithmetic.md, "The float library"). |
| 00591550 | 236 | a | 134-F | - | Part of powf (0x00590EC8), not a function of its own: its tail, two steps of scaling for an exponent of 126 or more, or an overflow or underflow. powf's 1,672 bytes end here, and the tail pops d8 to d10, which only powf pushed. |
| 0059163C | 456 | a | 134-F | - | sinf (armcc's mathlib): the reduction shared with cosf and tanf, 0x005919C4 for large arguments, then the sine or cosine polynomial by quadrant (docs/arm-arithmetic.md, "The float library"). |
| 005919C4 | 324 | a | 134-F | - | Large-argument float reduction (Payne-Hanek style): multiplies the input against a table of 32-bit words at pc+0x131ff8 to get the reduced remainder, stores the quadrant at [r0], and return… |
| 0068821C | 56 | a | 134-A | - | Creates a 0x228-byte object through 0x0010CF28 and, if that succeeds, constructs it with 0x0014CEE4. |
| 006887E0 | 56 | a | 134-A | - | Creates a 0xC4-byte object through 0x0010CF28 and, if that succeeds, passes it to 0x004A08BC to construct. |
| 00688938 | 88 | a | 134-B | - | Destructor for an object with vtable 0x006F54DC: releases its registration node if it holds one, then frees it. |
| 00688A00 | 88 | a | 134-B | - | Destructor for an object with vtable 0x006F54FC: releases its registration node if it holds one, then frees it. |
| 0068950C | 4 | a | 134-B | - | Tail jump to FUN_004929B8, the named-object destructor. |
| 00689650 | 108 | a | 134-B | - | Initializes a 256-byte string object (buffer pointer at +4, capacity 0x100 at +8, zero terminator, vtable 0x006F6FAC) and formats the text into it. |
| 00689894 | 148 | a | 134-C | - | Copies a NUL-terminated string from the source object (read through its virtual slot +8, up to 0x40000 bytes) into the destination object, capping the copy at the destination's capacity min… |
| 0068AE90 | 80 | a | 134-A | - | Invokes a stored member-function delegate with the same layout and virtual-lookup logic as 0x0068AF80. |
| 0068AF30 | 80 | a | 134-A | - | Invokes a stored member-function delegate with the same layout and virtual-lookup logic as 0x0068AF80. |
| 0068AF80 | 80 | a | 134-A | - | Invokes a stored member-function delegate (object at +4, function word at +8, adjust word at +0xC): applies the this-adjust, does a virtual lookup when the low bit is set, then tail-jumps t… |
| 0068B020 | 80 | a | 134-A | - | Invokes a stored member-function delegate with the same layout and virtual-lookup logic as 0x0068AF80. |
| 0068B380 | 88 | a | 134-B | - | Invokes a C++ member-function pointer stored in its argument: loads the object and the function slot and tail-jumps to the target, through the virtual table when the low bit is set. (A memb… |
| 0068BB24 | 80 | a | 134-D | - | Invokes a stored member-function pointer (object pointer plus adjustment, with a virtual slot when the low bit is set) by tail jump; returns at once when the pointer is empty. |
| 00691568 | 388 | a | 134-B | - | Searches for the last occurrence of one string inside another and returns its index, or -1 when there is none. |
| 00691BD0 | 24 | a | 134-B | - | Truncates a string buffer: writes a zero at the last byte of the buffer (its size minus one). |

## The save data (ALBW-137)

The last thing the root task's prepare makes through 0x0014A6A4 is a 0x4DEC-byte singleton at 0x00711DE8
(src/game/app/save_data.h). We call it the save data because of its parts' sizes: at +0x9CC it holds three blocks of
0x1604 bytes and one of 0x200, the sizes of the cartridge's three save slots and its common save file (the sizes
src/platform/fs/save_store.cpp checks). What reads and writes them is not ported; the name is ours.

What its constructor (0x004C4268) does:
- It clears a few words and bytes, and 32 entries of 0x40 bytes at +0x18 (0x00320B3C clears their first 12 words).
- It clears each slot's 0x80 bytes at +0x40, six words at +0x26C, and its own 32 entries at +0x560 (0x004E9534), then
  three words after the common part (0x0010BE38 each, and 0x0058FB00 again).
- It builds the CRC-32 table at 0x0079D790 (0x004A13D4, reflected polynomial 0xEDB88320) and sets the flag at
  0x00714E80. The table is built again each time a save data is made.
- It reads the system tick twice (0x0010DA24, then inline with svc 0x28), and reseeds **the global random
  generator** (0x00715388, not its own) with 0x0049BB88: the tick's low word, 0x67, its high word, 0x11. So making the
  save data reseeds the generator sead's other users share.
- It points +0x14 at the slot its index (+0x9BC, 0) names.

Everything else in the block is left as the heap had it.

## The engine's prepare (ALBW-137)

The root task's prepare calls 0x0014A6A4 on the engine singleton (0x00712468) with the task and two words. In order:

1. It keeps the task at +0x14 and the two words at +0x18 and +0x1C.
2. It makes the game input's buffer (0x0019ACC8) in the second root heap when there is more than one, else the first.
   There is one root heap: HeapMgr's start (0x0010D8FC or 0x0010D978) makes one, and nothing in the start-up makes a
   second. With no game input singleton, the original stores through null at 0x0019ACD4.
3. It reads the console's settings into +0x2C (0x00297AD8): the region and language folder names, the language byte
   (1 English, 3 French, 4 Spanish; any other language is English), the country, the address block (0x1008 bytes),
   the EULA flag, one restriction bit and the user's name. The seven reads go through nn::cfg; ours go through
   `albw::SystemSettings` (src/game/sdk/system_settings.h), which the platform answers from the settings file
   (docs/fixes.md). docs/regions.md has the folder names.
4. It makes and starts the three game threads (0x0014A728, below), with the task's heap current.
5. It makes the save data (0x004C3914, above).

### What the game asks nn::cfg, and what the PC answers (ALBW-258)

albw_native sets `albw::SystemSettings` to `albw_system::ConsoleSettings` (src/platform/system/console_settings.h)
before the start-up, from the `[console]` table of the player's settings file: read and never written, in the folder
`--write-dir` or `ALBW_WRITE_DIR` names, else the player's own (docs/folders.md); every key it lacks, a bad value and a
file that isn't there take the defaults a US console gives this US copy (docs/config.md). A run of albw_native on the
reference dump with no settings file, its eight answers logged once (the log not kept), asked in this order:

| nn::cfg's call (ours) | asked from | the PC's answer |
|---|---|---|
| 0x003D25A0, the region (`region`) | 0x00297AD8 | 1, the Americas |
| 0x003D239C, the language (`language`) | 0x00297AD8 | 1, English |
| 0x003D2360, the country (`country`) | 0x00297AD8 | 49, the United States |
| 0x003D2490, the simple address (`simpleAddress`) | 0x00297AD8 | the country and state codes (49, 0), nothing else |
| 0x003D2410, the EULA (`eulaAgreed`) | 0x00297AD8 | accepted |
| 0x003D252C, restriction bit 5 (`restrictionBit5`) | 0x00297AD8 | not set |
| 0x003D23D8, the user name (`userName`) | 0x00297AD8 | "Link" |
| 0x00108630, config block 0x50005 (`stereoCamera`) | 0x003E22D4, the stereo cameras' set-up | the eight floats of `stereo_camera` |

The region must match the release whose code.bin the player has: this copy is the USA release (region 1); the
European release is not supported yet. Past the eight, the start-up runs on through the asset singleton, the glass
filter's set-up included, and the light singleton (0x0016B550) with its two lights, to the next call (0x0050450C),
where it stops as not ported: the same place the start-up's tests stop
(startup_root_prepare, startup_main_loop).

## The game threads (ALBW-137)

0x0014A728 makes three threads in the root task's heap, starts each (0x0049BD40, or 0x0034B278 for GameCoin), and sets
each one's +0x8F so it waits after its next round of work. They share a class (vtable slots +0x3C calc 0x0025D5C8,
+0x44 resume 0x0025D624, +0x48 the work), made by 0x0025D640 on sead::Thread with 10 KB of stack and room for two
messages, and two automatic-clear nn::os light events at +0xA0 and +0xA8.

| Thread | Size | sead priority (3DS) | Maker | Its work |
|---|---|---|---|---|
| BackgroundLoad | 0x110 | 0xF (0x2F) | 0x003AE8B8, ideal processor 1 | 0x003AE744: a load request (+0x10C = 1) runs the loader it names (docs/world-frame.md, "Read ahead"); then it parks |
| Save | 0xB4 | 0x12 (0x32) | 0x0025D488 | 0x0025C280 (not ported: ALBW-162) |
| GameCoin | 0xB8 | 0x13 (0x33) | 0x0034B2BC | 0x0034B1DC, and its own resume 0x0034B28C (ALBW-161, below) |

How a round goes (calc, 0x0025D5C8): a thread asked to quit (+0x8D) jams sead's quit message and ends; otherwise it does
its work, and if +0x8F is set it marks itself waiting (+0x8E), waits on the event at +0xA8 and clears +0x8F. Resume
signals that event and clears +0x8E.

Parking (0x0025D598 with 0x001E2664): a started thread not asked to quit takes the lock of the singleton at 0x007125B0
(+0x30), clears its event at +0xA0, puts its node (+0x90) at the end of that singleton's list (+0x10), lets the lock go,
and waits on the event. 0x001E2720 wakes them all: under the same lock, it takes each node off the front (0x0049F688)
and signals its thread's event.

When main starts BackgroundLoad (kernel priority 0x2F, above main's 0x30), it runs at once (decision #870): its first
round finds no request and parks it. Save and GameCoin (0x32, 0x33) wait until main waits.

The test (startup_engine_prepare) runs the prepare on both sides and compares every byte it writes, then wakes,
resumes, quits and sends messages to the threads and compares again; it also puts a light event through each step
from each state one thread can reach.

### GameCoin's work (ALBW-161)

Two setters ask for the next round's work: 0x0034B258 (its one caller 0x001CB9E0) asks for the count, clearing +0xB1
and +0xB0; 0x0034B268 (its one caller 0x001CB460, a hint that costs one coin) asks for a spend of the amount at +0xB4.
The work (0x0034B1DC) opens the Play Coin library (0x003CDEA4); a spend asked for calls 0x003CDC80 with the count at
+0xB2 and the amount, its result not looked at; otherwise 0x003CDDC8 reads the count into +0xB2, which is set to 0 when
the result is negative, and +0xB0 is set. Then the library is closed (0x003CDDA0), +0xB1 cleared, and the thread waits
at +0xA8 (+0x8E set while it waits, +0x8F cleared after) until resumed; last, it leaves the array of busy threads.

GameCoin's resume (0x0034B28C) puts it in that array before signaling +0xA8. The array is the singleton at 0x00712588:
four places at +0x24 (a sead::PtrArray at +0x18), with a flag at +0x14. 0x002DF504 adds a thread not already there
(when there is room) and sets the flag; 0x002DF44C takes a thread out (0x0048C320) when it is there and sets the flag
to whether any are left. The four library calls are the platform's (FIX (A), docs/fixes.md; docs/play-coins.md).

### The threads' destructors (ALBW-161)

Nothing calls the destructors directly: a heap's destruction destroys its disposers through slot +0x00, the complete
destructor (BackgroundLoad's deleting destructor 0x003AEAAC, in slot +0x04, is never called but ported, preserved; Save's and GameCoin's
slot +0x04 is 0).

- BackgroundLoad's (0x003AEAD8) destroys its lock (+0xB0) and goes on to the game thread's; GameCoin's (0x0034B33C)
  branches to it; Save's slot holds 0x0025D6E0, one instruction before it.
- The game thread's (0x0025D6E4): a started thread is taken out of the parked list (0x001E26CC, which finds its node
  with 0x0058080C under the lock at +0x30), then, unless it has ended (state 3 or 4), told to quit and waited for
  (slot +0x24); an ended one is only waited for (0x0049BE50). Then sead::Thread's.
- sead::Thread's (0x0049C008): out of the thread manager's list; a running thread told to quit and waited for, a
  quitting or ended one waited for (svc 0x24); its OS thread waited for (0x0010C180) and its handle closed (svc 0x23,
  which the kernel model takes only for an ended thread); the OS thread object and the stack given back; then the
  queue's buffer (0x0048C0C0) and the queue (0x0048C144, the blocking queue's lock count left -1). The manager's main
  thread only gives back its queue's buffer; with no manager only the queue goes.

A thread waiting at +0xA8 cannot be destroyed: the quit is never seen and the wait for it never ends, on the console
as here. The tests resume GameCoin first.

The test adds cases for GameCoin's work (a read, a spend, a spend of too many, a failed read), each destructor (GameCoin
resumed and running, BackgroundLoad and Save after they ended), unparking, and the busy array searched at each place.
Save is told to quit before main waits, so its own work (ALBW-162) never runs.

## The audio task's prepare, and the sound archive's open (ALBW-144)

Written 2026-12-17. The walk above stops at `0x0049D4A8` (createTask), whose call of the new task's prepare goes through
the task's vtable, so the walk never followed it. One task the root prepare makes is the AudioTask (factory
`0x006887E0`), and its prepare (`0x004A081C`) is where the sound archive is opened.

### The path

All on the Prepare Thread (priority 0x31), inside the root task's prepare:

1. `0x004ECA48`, the root task's prepare, calls createTask at `0x004ECB48` for the AudioTask.
2. createTask runs the task's prepare in place, with no message or wait between them (`TaskMgr::createTask` in
   src/game/sead/task_mgr.cpp, ported from `0x0049D4A8`). That prepare is `0x004A081C`.
3. `0x004A081C` takes the current heap and the task's +0x2C (the sound singleton's list object, Links109758, made
   by `0x00105DBC`; checked with its type test `0x0057F60C`). It makes the 0x3C-byte audio manager (`0x0049E74C`,
   kept in the pair at `0x007165A0`: the manager first, its +0x04 part second) and starts it (`0x0049E9DC`).
4. `0x0049E9DC` copies the list object's +0x04, +0x08, +0x0C and +0x10 into the manager's +0x14 to +0x20. It moves
   the list object's members into the manager's own list (+0x24, offset +0x30), emptying the list object's. It makes default parts where the list object has none:
   +0x14 over `0x0010B6E0`, +0x1C over `0x0010B64C`, +0x18 over `0x00493EAC`. Then, in order:
   - the framework part (+0x14, vtable `0x006E07F8`), slot +0x10: `0x00321368`, which starts nn::snd and nw::snd;
   - the archive player (+0x1C, vtable `0x006E0790`), slot +0x10: `0x0048EABC`, which returns at once;
   - the third part (+0x18, vtable `0x006F6778`), slot +0x08, given the manager: `0x0048CF50`;
   - **the archive holder** (+0x20, Archive1097A4, vtable `0x006F7064`), slot +0x10, given the manager:
     **`0x004991E4`**, called at `0x0049EB80`;
   - each list member's slot +0x14, given the manager and the heap: the singleton's +0x30 (vtable `0x006F5270`,
     `0x0048CB18`), then its +0x34 (vtable `0x006C7BC0`, `0x0048C6A0`);
   - the archive holder's slot +0x14 (`0x004992EC`); then the manager's +0x38 is set.
5. `0x004991E4` keeps the manager at the holder's +0x2C and falls into `0x004991F0`. That checks that the manager's
   +0x1C is the archive player (type `0x00727624`, test `0x0057E4A4`), takes the heap (the current one when none is
   given), and opens by the holder's kind byte (+0x04):
   - kind 1, the path at +0x20: `0x004959A8`;
   - kind 2, the memory at +0x28: `0x00495B14`;
   - kind 3, the path at +0x20: `0x00495834`.

   Each open is given the archive player's data manager (+0x140) and sets that manager's +0x220. The game uses
   kind 1: `0x00109790` sets the kind byte to 1 and the path to "rom:/World/Sound/Jack.bcsar".

So the "dispatcher at `0x004992A8`" named on ALBW-143 is the kind-3 tail branch of `0x004991F0`, not part of
`0x004990C8`. `0x004990C8` is slot +0x10 of the archive object that the kind-3 open makes (vtable `0x006F7024`), called
from inside that open.

### The other tasks the root prepare makes in place

createTask runs every task's prepare in place, so each task the root prepare makes adds a prepare the first walk
missed. There are three:

- **An input task (ALBW-147), made first, at `0x004ECAF0`.**
  - It is made through the framework's slot +0x14 (TaskMgr+0x20, vtable `0x006E0850`; `0x0048E670`), whose slot +0x38
    (`0x0048E718`) calls createTask.
  - Factory `0x006887A8` (0xDC bytes, constructor `0x0048D41C`, vtable `0x006F5360`), callback `0x0048D1EC`.
  - Its prepare, `0x0048D288`, sets up input through nn::hid.
  - 30 functions in no story, 4.4 KB.
- **The AudioTask (ALBW-145), at `0x004ECB48`:** this section.
- **TaskRender (ALBW-148), at `0x004ECCAC`, after `0x004EC564`.**
  - Its prepare is `0x0014BDE0`: about 116 KB in no story, not classed yet.
  - Inside it, `0x0014A168` makes 15 screen faders the same way. Their factories come from a table at `0x00796774`,
    which the static initializer `0x005A7CEC` fills. Every fader's prepare is the empty default `0x0049FA74`.

createTask's other caller `0x004EE6C8` and makeTask's other caller `0x0049D1EC` were not reached in these walks. The
walks don't resolve every virtual call, so that means not found, not "never".

### When it runs

**Before the Prepare Thread reaches `0x004EC564`.** The root prepare makes the AudioTask at `0x004ECB48` and calls
`0x004EC564` later, at `0x004ECBA8`. createTask runs the task's prepare in place, so plain program order on that one
thread is all that orders them: no wait, no message, no task state. The main thread (priority 0x30) is in its frame
loop all this time. The Prepare Thread runs whenever the main thread sleeps between frames.

**Evidence.**

- The disassembly of the functions named above.
- A run of the original in Unicorn, through startup_run.py and ctr_kernel.py, run past RUN_END. The watch hooks saw,
  on the Prepare Thread, in this order: `0x004ECA48`, createTask (returning to `0x004ECB4C`), `0x004A081C`,
  `0x0049E9DC`, `0x004991E4` (from `0x0049EB80`), `0x004991F0` and the kind-1 open `0x004959A8`.
- `0x004ECBA8` had not been reached when the open began.
- At the open, the manager's parts had the vtables listed above, read from memory.

What the run needed, none of it in the harness yet:

- The static initializers. The table is at `0x006FD2C0`, 1,230 offsets. Without `0x005B95F4` the tick rate at
  `0x00715458` stays 0, every frame's sleep is 0 ns, and the Prepare Thread never runs. Two entries stop in the
  harness (`0x005A39C8`, `0x005F30B8`).
- The input lock at `0x007A067C`, made free.
- The HID ring read `0x003E63E8`, answered empty.
- The kernel's config and shared pages (`0x1FF80000`), mapped as zeros.
- The framework part's start (`0x00321368`), skipped. nn::snd's and nw::snd's starts need the DSP.

Past the open, the run stops in the file read (`0x00499800` into nw::snd's file stream), because the harness has
no RomFS. So the open's own work and the steps after it were read in the disassembly only, not run. ALBW-143's
full-prepare test needs the same additions.

### What it reaches

The same walk as above, from `0x004A081C` and the slot targets read at the open (`0x00321368`, `0x0048EABC`,
`0x0048CF50`, `0x004991E4`, `0x004992EC`, `0x0048CB18`, `0x0048C6A0`, `0x00493EAC`). Two rules are tighter than the
first walk's:

- a vtable counts only when it is stored into an object (not into a global, such as the type tests' statics) and
  has at least two function slots, and it ends where another referenced vtable begins;
- fall-through counts only for functions with no return at all.

The walk finds 362 functions: 61 already native (3.8 KB), 29 class (a) (4,036 bytes, 3.9 KB), and 272 class (b)
(30,268 bytes, 29.6 KB).

Class (b) follows the boundary approved on ALBW-138: the archive, the archive player's library side, the sound heap
and the buses are nw::snd's, and the platform layer replaces them. It covers:

| what | functions | bytes |
|---|---|---|
| nw::snd (0x003F0000 to 0x0041FFFF) | 154 | 20,696 |
| nw::snd's archive reader (0x00569000 to 0x0056FFFF) | 53 | 3,212 |
| the three opens and the archive classes they make (`0x00495834`, `0x004959A8`, `0x00495B14`, `0x004990C8`, `0x00499174`, `0x00499800`, `0x004998AC`, `0x0049A68C`, `0x0049A8EC`, `0x0049A900`, their type tests and destructors), the sound heap's wrapper (`0x00495760`, `0x004957A8`, `0x00494510`, `0x004945B0`) and `0x0057F260` | 23 | 3,528 |
| nn's heap (`0x003E655C` to `0x003E6D50`), which the sound heap is built on | 12 | 1,112 |
| nn::snd | 13 | 288 |
| nn::fs, the SDK, the C library, and helpers reached only from nw::snd (`0x0056137C`, `0x0011038C`, `0x001110BC`, `0x00111EE4`, `0x00111EF0`) | 17 | 1,432 |

The opens sit beside `0x00495BD0`, the group load that 138 put behind `SoundLibrary`. They become one more call of
that interface; the platform's csar reader (src/platform/audio/csar.h) opens the player's Jack.bcsar.

Class (a), each read in the disassembly (the starred ones down to their calls only):

| address | bytes | what |
|---|---|---|
| 004A081C | 160 | The AudioTask's prepare: the current heap, the task's +0x2C checked as the sound list object, the audio manager made and started with it. |
| 0049E74C | 180 | Makes the audio manager once, in the given heap: 0x3C bytes, vtable `0x006F762C`, its +0x04 part built by `0x0010DA7C` with vtable `0x006F761C`. Kept at `0x007165A0`, the part at `0x007165A4`. |
| 0049E9DC | 540 | Starts the audio manager: copies the list object's parts and members, makes the missing parts, calls each part's start in the order above. |
| 0049F688 | 84 | Takes the first node off a list and returns it (null when the count at +0x08 is 0); `0x0049E9DC` moves the members with it. |
| 0049E92C | 176 | The manager's stop, once it has started (+0x38): the archive player's slot +0x14, the holder's slot +0x18, each member's slot +0x18, the framework part's slot +0x14; then +0x38 is cleared. |
| 0049EBF8 | 148 | The manager's destructor (vtable `0x006F762C`): its stop, then the parts it made itself deleted and cleared. * |
| 0049EC8C | 148 | A second form of the destructor, with the same steps. * |
| 004991E4 | 12 | Archive holder, slot +0x10: keeps the manager at +0x2C; falls into `0x004991F0`. |
| 004991F0 | 252 | Checks the manager's archive player, picks the heap, opens by kind (1 and 3 a path, 2 memory). |
| 004992EC | 8 | Archive holder, slot +0x14: falls into `0x004992F4`. |
| 004992F4 | 276 | Sets up the archive player from the holder's sizes (`0x0048EB80` when +0x10 is set, else `0x0048EB14`), then its sound heap of +0x0C bytes (`0x00495760`). |
| 00499408 | 4 | Archive holder, slot +0x18: returns at once. Never called; preserved. |
| 00321368 | 108 | Framework part, slot +0x10: `0x0048EF78`, then nn::snd's `0x003DDB5C` (with 1.0) and `0x003DE2D0` (with 0), then nw::snd's `0x004102BC` given `0x003DE120`'s answer (0, 1 or 2; any other leaves it). |
| 0048EF78 | 284 | Copies the framework part's settings into nw::snd's sound system parameters (+0x30 to +0x50) and sets +0x54. With +0x5C clear: its slot +0x3C (`0x003DE268`, nn::snd's start), then the library's size (`0x00408468`) into +0x20, a block of it into +0x1C, nw::snd's start (`0x00408030`) and +0x5D set. With +0x5C set: a user block sized by `0x0040854C` into +0x58 and handed over (`0x004084F8`), then the size and block, with no start. |
| 0048EB14 | 108 | Archive player setup without a user area: the archive's size (`0x0056A0D0`) at +0x130, then `0x0048EBE8`. * |
| 0048EB80 | 104 | The same with one. * |
| 0048EBE8 | 264 | Allocates the archive player's buffers (+0x120, +0x128, +0x138, +0x13C) at the library's sizes (`0x00569F3C`, `0x0056A0A0`) and sets the player up. * |
| 0048ED44 | 76 | Two nw::snd calls on a sound player (`0x00409F74`, `0x00407AB8`). * |
| 0048CB18 | 228 | The singleton's +0x30, slot +0x14: keeps the manager; allocates its work (+0x18) and an array of records (vtable `0x006F525C`). * |
| 0048C6A0 | 256 | The singleton's +0x34, slot +0x14: when the data manager holds an archive, sizes (`0x00408F50`), allocates (+0x14) and sets up (`0x00408EC4`) its library object, then joins it to the player (`0x00112364`). |
| 00112364 | 36 | The join at the end of `0x0048C6A0`. * |
| 00493EAC | 48 | The manager's default third part (0x10 bytes, vtable `0x006F6778`) over `0x0048CF5C`. |
| 0048CF5C | 20 | Its base constructor (vtable `0x006F52C8`). |
| 0048CF50 | 4 | Its slot +0x08 (the manager's call): falls into `0x0048CF54` (native), which keeps the manager at +0x04. |
| 00493EDC | 4 | Its slot +0x04: a branch to `0x0058FA5C` (native). |
| 00493D8C | 288 | Its slot +0x0C: checks the archive player, then `0x0048ED44` on a player. * |
| 0057EE84 | 36 | Its slot +0x14: true when its byte +0x08 is set, else `0x0057E050`'s answer. |
| 0057E050 | 116 | Asks each member of the manager's list (slot +0x2C): true at the first that answers true, false when none does. |
| 0058FA08 | 68 | Frees a block through the heap that holds it (`0x0010E2A4`, slot +0x1C). |

### Proposed stories

| story | KB | functions | what | entry points |
|---|---|---|---|---|
| 144-A | 3.9 | 29 | The AudioTask's prepare and the audio manager it starts: the archive holder's slots with the three opens behind `SoundLibrary`, the framework part's start (nw::snd's and nn::snd's starts behind it), the archive player's setup, the two members' starts, the default third part, and the teardown | 0x004A081C, 0x0049E9DC, 0x004991E4, 0x004992EC, 0x00321368, 0x0048C6A0, 0x0048CB18 |
| platform | (b) | - | The `SoundLibrary` calls 144-A adds, on the PC: open the archive (the csar reader on the player's Jack.bcsar; the players, the sound heap and the buses that 138's objects use), the sound system's start (the audio device), the player's setup sizes, the sound heap | - |

29 functions in one subsystem, called in one order from one place, so one story. Split in two it would fall below
3 KB. Its test runs `0x004A081C` in Unicorn on both sides with the singleton made (startup_sound), and hooks the
library calls and compares them in order, as startup_sound_prepare does. ALBW-143 then needs 144-A, and its
full-prepare test needs the harness additions listed under "When it runs".

## The root prepare (ALBW-143)

`0x004ECA48` (`sead::TaskRoot::prepare`, src/game/sead/task_scene.cpp) is ported. In order: the framework's system
tasks (`0x0048E670`: the input task's request `0x0048E718`, the singleton `0x0048C18C`, which runs on into
`0x0048C19C`, and three empty slots), the AudioTask made through the task manager and the sound system's prepare, the
engine singleton and its prepare, the two boot records ("RegionBoot.szs", "LanguageBoot.szs"), TaskRender's request
and creation (`0x004ECCAC`), the primitive renderer (`0x00494F60`, `0x004950E8`, ALBW-141 and ALBW-142), the heaps
adjusted (`0x0049F838`) and +0x10C cleared. The tasks it makes go under the method trees through the shared attach
slot of `0x0048D088`'s tasks (`0x0048CF74`, shared by the vtables `0x006F5360` and `0x006F7A30`) and the managers'
attach (`0x00499E80`, which runs on into `0x00499EF4`); only kind 0 (sysCalc) is ported, the only kind the start-up
asks for, and each other kind, a task asking for its own place, and pausing stop with their addresses.

**The test** (`startup_root_prepare`, tests/differential/test_startup.py) runs main and the run, then the Prepare
Thread's prepare, with the libraries it calls answering as the other start-up tests have them answer (nn::hid,
nn::cfg, the Play Coin library, the sound archive, the audio manager, the GPU). Two cases:

- **The whole prepare.** It stops inside TaskRender's prepare, after the asset singleton (`0x00272570`,
  docs/render-task.md), the post-effect filter's set-up (`0x0016CF38`) and the light singleton (`0x0016B550`) with its
  two lights, at the next call (`0x0050450C`), on both sides, with the
  run's blocks and the calls compared up to there.
- **A test-only cut.** The op `rpskip` skips the call that makes TaskRender (`0x004ECCAC`) on both sides, returning
  none, so the rest of the prepare runs: the primitive renderer read from the player's dump, the heaps adjusted and
  +0x10C. The next calc stops at the root task's attach (`0x0049B800`, not ported). The cut exists only in the test;
  the program always makes TaskRender.

`startup_main_loop`'s run of the whole slot +0x2C (`door`) now goes through the prepare as well, with the same
answers, and stops at the call after the light singleton (`0x0050450C`).

### The cuts (ALBW-242)

Two functions the asset singleton calls were answered in the start-up's tests by test-only cuts until they were
ported: `rcut_glassfilter` for the post-effect filter's set-up (`0x0016CF38`, ported by ALBW-255) and `rcut_colorset`
for the color set (`0x001B8114`, ALBW-256). Both are gone: GlassFilter.bch is loaded into the "Filter" heap and its
model made on both sides, and "Common"'s "cs_common.byaml" read through its frame heap (0x2800 bytes, "tmp", made at
the end of the resource root's heap and destroyed before the call returns), so every block after the asset singleton
sits where the game has it.

### Where the scene environments' own slots are reached

The start-up reaches neither the third environment's slots (the environment with a name of its own, vtable
`0x006E6300`: reset `0x00387E0C`, read `0x00387D10`) nor the switch environments' (vtable `0x006DE878`: reset
`0x00300780`, read `0x0030059C`): it reads only "Common" into the first environment, and the player's SceneEnv.byaml
has no "Common_SW". Every other call of the two readers is in two functions the asset singleton has (each call checked
in code.bin: the only `bl`s to `0x002715F8` and `0x00271968` besides `0x0027139C`'s):

- `0x0027170C` reads a stage's: the name of its Mapdata row (`0x00582260` on the object at `0x0070C8E0`) into
  environment kind 2 (`0x002715F8`, so the third environment's reset and read), then "<name>_SW" for kinds 2 and 3
  (`0x00271968`: each matching entry the next switch environment's reset and read). Its callers are `0x004EE8DC`
  (beside the "TaskStage0" string) and `0x004EF7EC`.
- `0x002722F8` reads a course's: the row's name with characters taken off its end (the loop at `0x002723E8`) into
  kind 1 (the second environment, a base one), then
  "<name>_SW" for kind 1, but not when the engine singleton's (`0x00712468`) byte +0x25 is 2 and the room's kind is 0. Its caller is
  `0x004EECD4`.

So a stage's load reaches the third environment's slots, and the switch environments' when the file has a "_SW" list
for it with entries of the kind (which stages have one is not checked). The story that ports the stage task's
loading gets there.


Written 2026-12-18. A survey, nothing ported. TaskRender (`0x004ECCAC` makes it in place; vtable slot +0x28 is its
prepare `0x0014BDE0`) is walked here the way ALBW-134 walked the root prepare, and what
the original does when it runs is checked in Unicorn.

### Correction to the first survey

The section "How it was traced" above says the walk from `0x004ECA48` is complete. It was not. It stopped at
`createTask` (`0x0049D4A8`), whose call of the new task's prepare goes through the task's vtable, which the walk did
not follow, so **TaskRender's prepare `0x0014BDE0` and everything under it were missed by 134** (the 15 fader tasks
through `0x0014A168` too), and so was **the input task's prepare `0x0048D288`** (ALBW-147 and ALBW-150 ported it
afterwards; 144 found the audio task's `0x004A081C` the same way). The three tasks the root prepare makes in place
(input `0x004ECAF0`, AudioTask `0x004ECB48`, TaskRender `0x004ECCAC`) are the only ones; the faders are made by
TaskRender's prepare. 134's figures (322 functions, 46.6 KB not ported) cover the root prepare's own calls only.

### How it was walked

From `0x0014BDE0` by direct calls (`bl`), with and without function pointers stored in data; vtable slots were *not*
followed for the table below, because the vtables of the singletons it makes also list the per-frame virtuals, which
belong to the frame loop and not to the build. Numbers:

| walk | functions | bytes | not ported |
|---|---|---|---|
| direct calls only (used here) | 649 | 152,780 | 527 fn, 136,980 B (133.8 KB) |
| + function pointers in data | 1,357 | 215,660 | 177,212 B |
| + vtable slots, as 134 walked | 2,880 | 485,976 | 431,948 B |

The first is the one the prepare needs: 527 unported functions. The other two overcount (the vtable walk reaches the
draw, the enemies and the game screens). Only the first is classed and cut into stories. The class descriptions were read from the annotated
disassembly (callees with sizes, strings, literal-pool values) and spot-checked, not checked function by function. Rows
marked unclear were resolved by the address range and callees where possible; the table says "c" for those still open.

### What the prepare does (read from `0x0014BDE0`)

It is a sequence of lazy singleton makers and manager starts, in this order: the render manager `0x00504C5C`;
the 0x4C-byte sub-object `0x0010BAB4`; `0x00580844` (a getter); then one call each to `0x0016E5A0`, `0x00505094`
(two resources through `0x00504D48` and a count-sized table), `0x002330F8`, `0x00232CA8`, `0x0012F77C` (singleton
`0x0070B960`, 0x2C34 bytes, vtable `0x006EF5A8`, built by `0x00132A20`), `0x002E38E0`, `0x002E2F78` (an object that
makes a 0xA0000-byte heap and two 0x80000-byte buffers), `0x00272570` (singleton `0x0070BC60`, 0x7CDC bytes),
`0x0016B550` (`0x0070BB18`, 0xFAC bytes), `0x0050450C` (`0x0070B9E8`, 0x718 bytes), `0x002C2574` (`0x0070BA08`, 0x37CA0
bytes), `0x002610A0` (a loop over 0x280 entries), `0x001B8DCC` (`0x0070BCD0`), `0x002C3034`, `0x004AE0E0` (`0x0070D7D0`),
`0x0013B020` (fills two entries of table `0x0076F090`; calls the resource load `0x001E1EDC`), `0x004AB4D0`
(`0x0070BD68`), `0x00503BE4` (`0x0070B898`), `0x00503A8C` (the "World" resource: `0x0048B8B8`, `0x001E1EDC` on the
boot record the root keeps at `0x00712538`), `0x0012DF9C` (`0x0070B800`), `0x0012D18C` (the game-UI object),
`0x004C870C` (a large object), and last `0x0014A168`, which makes the 15 faders. Boot record index 2 is made with
`0x001E06D0` (ALBW-136) after the first managers.

### What the original does when it runs

On the startup harness (`tests/objects/startup_run.py`, `main` then `run`, Unicorn with the 3DS kernel as far as it
goes), `0x0014BDE0` was called on a zeroed task block with the maker's heaps (`+0x44`) and the task manager
(`+0x5C`) filled in, the resource manager made (`0x0010C894`), and a block hook recording function entries.
**It runs 28 distinct functions** (about 5.9 KB: `0x0010983C`, `0x00504C5C`, `0x0010BAB4`, `0x00505094`, `0x00504D48`,
`0x001E1EDC`, `0x001E1064`, the string and format helpers, and the heap and lock calls under them) **and then stops
at `0x0048BA9C`** (`lr` = `0x001E2290`). Correction (ALBW-164): that read is the factory's vtable in the manager's
load without a buffer (`0x0048BA30`), and the factory there is the render manager's .bch factory, so the read finds
its vtable and the load goes on to the factory loader `0x0049A778`. Since ALBW-169 that makes the .bch resource
and asks the 'any' device for the file. Since ALBW-172 that read is ported over the player's dump. The shader is
not a loose file there, so with no archive mounted the load gives null. The original then faults at `0x00505130`,
where the port and startup_render_setup now stop (the stop is asserted in the test). So the harness gets as far as the first
file the render task asks for, `0x00504D48`'s resource through `0x001E1EDC`, and no further: the rest of the
prepare is reached only with the shader's archive mounted, which the harness does not do (docs/startup-world.md,
"When it runs").
ALBW-154 found why `0x0016E5A0` is missing from that run: its heap had no room left for the viewports' 0x4C-byte
blocks, so the prepare went from the render manager straight to the load. With room, both viewports are built and
uploaded first (docs/render-task.md). A second try, from the root prepare `0x004ECA48`, stops earlier, at `0x0049D460` inside `createTask`, inside `createTask` (cause
not examined). Neither run touched `0x006F7024` or the
sound archive open (ALBW-144's watch).

### Counts

| class | functions | bytes | what |
|---|---|---|---|
| a: game | 323 | 82.2 KB | singletons, their constructors, tables, resource and string helpers, sead-style code |
| b: platform | 141 | 27.7 KB | PICA200 command-list writers (`0x003C…`, `0x003E…`, `0x0056…`, `0x005F…`–`0x0060…`), the GPU queue, svc and kernel wrappers, the SDK heap (`0x0010C238`, `0x0010D18C`) |
| c: unclear | 63 | 23.8 KB | mostly the renderer's object code at `0x0010DBBC`–`0x0011300C` (draw-item records, no GPU write visible) |

A description is trusted only where the disassembly shows it; the quoted addresses and constants were spot-read
against the listing, not all checked (**not checked** function by function). Class c rows in the table are the ones to read before their story starts.

### Overlap with ALBW-141 and ALBW-142

141 (the renderer objects and the data block loader, from `0x004950E8`, `0x00497E80`, `0x003CC530`, `0x004970E8`)
and 142 (the renderer's mesh and float tables: `0x004988D4`–`0x00498E5C`, `0x00496C18`–`0x00496FEC`) are called
from the **root** prepare (`0x004ECD2C` calls `0x004950E8`), not from TaskRender's. Checked by running the
walk from `0x0014BDE0` and testing each entry: of 141's and 142's entry points only `0x003CC530` is reached from
here, and only as class b (a PICA200 command-record builder, called from `0x002C2610`); the closure of
`0x004950E8` (11 functions by direct calls) shares six functions with this walk, all small shared helpers
(`0x0010CF28`, `0x0010DB90`, `0x0010E294`, `0x00110490`, `0x003CD2EC`, `0x003CD588`). So 141 and 142 are
independent of the stories below and can go in either order; 148 neither pulls them in nor makes them smaller.
The renderer objects they port are the ones the later frame uses; this task's build only makes the singletons.

### Proposed stories, in the order the prepare needs them

Each is class a and c functions only (b goes to the platform story at the end), 3 to 8 KB by walk order; "entry" is
the prepare's callee the story starts from, "also" the callees folded into the same story. Sizes are KB of
original code not yet ported.

| story | KB | functions | entry (also) | what |
|---|---|---|---|---|
| 148-A | 7.2 | 31 | 10983C (504C5C, 10BAB4, 580844, 16E5A0, 505094, 2330F8, 232CA8) | render manager `0x00504C5C`, the 0x4C-byte sub-object, `0x0016E5A0`, `0x00505094` and the two small singletons it makes (`0x002330F8`, `0x00232CA8`) |
| 148-B | 5.9 | 22 | 12F77C (2E38E0, 2E2F78, 10B954) | singleton `0x0070B960` (0x2C34 B) with its 0x132A20 constructor, `0x002E2F78` with the 0xA0000-byte heap |
| 148-C | 7.7 | 20 | 3F8600 (3F8500) | the object `0x003F8600` builds from a stream (the large constructor `0x003F6FF4`, its per-frame update `0x003F77B4`, and helpers that use a linear congruential generator, multiplier `0x41C64E6D`, and the table at `0x006BE07C`); `0x003F8500` stores a word into its eight-slot table. Called by 148-B's `0x002E2F78`, so 148-C goes first |
| 148-D | 9.2 | 20 | 2E32DC (272570, 2738F4, 16A878, 1B8C78, 2701E0) + 16D9C0 (16CF38) | singleton `0x0070BC60` (0x7CDC B) and what its start `0x002738F4` builds, `0x002701E0`/`0x0027139C` (named asset paths), and the loader `0x003F8674` for a binary resource (tag `MATC`, 3,780 B, flag F), which the table lists under owner `0x002E2F78` but which this story's walk reaches |
| 148-E | 7.8 | 23 | 2C2D00 (4CE68C, 4CF478, 584CA8, 564ABC) | `0x002C2574`'s block builder `0x002C2610` and the lists under `0x004CE68C` |
| 148-F | 7.1 | 30 | 16A2FC (16A2A4, 16A02C, 27139C, 16B550, 16C9B0, 3FA02C) | singleton `0x0070BB18` (0xFAC B) with its constructor `0x0016C9B0` and the colour arrays |
| 148-G | 7.1 | 16 | 3F9B70 (3FA6B0, 26FCE8, 50450C, 2C2574, 1E06D0) | `0x0050450C`/`0x002C2574` singletons, `0x001E06D0`'s resource record (ported) and the GPU buffer setups `0x003F9B70` |
| 148-H | 3.8 | 13 | 2610A0 (1B8DCC, 2C3034) | the 0x280-entry loop `0x002610A0`, `0x001B8DCC` (`0x0070BCD0`), `0x002C3034` |
| 148-I | 7.9 | 37 | 4AE0E0 (13B418) | singleton `0x0070D7D0` and `0x004AF18C` (a message-file reader, "%s.msbf") |
| 148-J | 8.0 | 48 | 13B020 (4AB4D0, 1664CC, 503BE4, 503A8C, 12DF9C, 12EEE8, 403FCC, 405F20, 26E134, 4B9A10) | `0x0013B020`'s two table entries, `0x004AB4D0`, `0x00503BE4`, `0x00503A8C` (the "World" resource), `0x0012DF9C` |
| 148-K | 7.9 | 18 | 231EE4 (65EDC8, 10BEB4, 12D18C, 400A64, 561C34, 12D58C, 492604) | the game-UI object `0x0012D18C` and its parts |
| 148-L | 4.9 | 25 | 4388EC (4B9958, 44578C, 4C8E10) | parts the game-UI object and `0x004C8E10` use |
| 148-M | 5.8 | 23 | 4C870C (3239BC, 14A250, 14A168) | the large object `0x004C870C` and the fader maker `0x0014A168` (15 faders from table `0x00796774`) |
| 148-N | 7.4 | 38 | `0x10DBB4`–`0x111EF0` | the renderer's draw-item and scene-record code (graphics-code, class c: read first; no GPU write visible in its bodies) |
| 148-O | 8.3 | 22 | `0x111F1C`–`0x3FAEF8` | the renderer's draw-item and scene-record code (graphics-code, class c: read first; no GPU write visible in its bodies) |
| 148-P | b | 141 | the b rows | platform: the PICA200 command-list writers and the GPU queue become the PC renderer's calls (ALBW-141/142's layer), the SDK heap and svc wrappers fall to the platform layer; nothing is ported from them |

The total of the class a and c stories is about 106.0 KB. Each story ends with a test that runs the original
prepare function in Unicorn on both sides (as startup_boot and startup_sound do), stopping where the harness stops,
so the first stories can be tested now and the later ones need a RomFS in the harness (or stops at the file reads).
The order is the prepare's order, because each singleton's start reads what the earlier ones made.

### The table

| address | bytes | class | flags | owner (the prepare's callee it is reached through) | what |
|---|---|---|---|---|---|
| 0010140C | 40 | b | - | 12F77C | Result check: calls 0x104368 (176 B, sdk/system), then tail-calls 0x10AC24 (48 B, unknown) when bit 31 of the returned word is set; otherwise returns. |
| 001024E0 | 112 | b | - | 12F77C | Decrements the counter at 0x7158B0+4; at zero with the flag byte at 0x7158B0 set, clears the flag, calls svc 0x23 on the handle at 0x716798 if nonzero, and reloads that handle from 0x6B4778. |
| 0010293C | 160 | b | - | 12F77C | Connects a service port: calls the svc 0x2d wrapper 0x106358 on the handle at 0x71618C, checks result word against literal 0x3FA, and on success calls 0x10489C (svc 0x32 IPC) and bumps the counter at 0x716178. |
| 00104338 | 48 | c | - | 12F77C | Compares the 64-bit value r1:r0 with 0x3477 (signed); below it, multiplies by 0x44A2FA85 with umull and tail-calls 0x106348 (16 B), otherwise tail-calls 0x106394 (8 B). Meaning of the value not visible. |
| 00104368 | 176 | b | - | 12F77C | Service-session open: when the counter at 0x7158B0+4 is zero, calls 0x104800 and the handle at 0x716798 checks against literals 0xD92103FB and 0xD8A103F9, using 0x103CBC (96 B, crt) and svc-wrapper 0x104868; otherwise increments the counter. |
| 00104560 | 284 | b | - | 12F77C | Service-session close and reopen: locks 0x79CD28 (0x10C0C0), uses the handle at 0x714960 with svc 0x2d/0x35 wrappers (0x106358, 0x106370), svc 0x23, and IPC via 0x10A7BC (200 B); unlocks with 0x10C160. |
| 00104800 | 104 | b | - | 12F77C | Locks 0x7A3330 (0x10C0C0); if the counter at 0x716178 is positive it increments it, otherwise connects to "srv:" at 0x6B4964 via 0x10293C; unlocks with 0x10C160 and returns the result. |
| 00104868 | 52 | b | - | 12F77C | If the counter at 0x716178 is positive and r2 is at most 8, tail-calls 0x108878 (92 B, unknown IPC path); otherwise returns with a literal from 0xD8A067F8 or 0xD9006405. |
| 0010489C | 60 | b | - | 12F77C | Builds an IPC request in the thread-local buffer (TPIDRURO +0x80) with header 0x00010002 and length 0x20, calls svc 0x32 on the handle at 0x71618C, returns the reply word at +4 on success. |
| 00106358 | 24 | b | - | 12F77C | Bare svc 0x2d wrapper: passes r0 to the SVC, then stores r1 through the pointer saved at [sp] (out-handle store). |
| 00106370 | 24 | b | - | 12F77C | Bare svc 0x35 wrapper: passes r0 to the SVC, then stores r1 through the pointer saved at [sp] (out-handle store). |
| 00106394 | 8 | b | - | 12F77C | Bare svc 0x0a wrapper: issues SVC 0x0a and returns. |
| 00108630 | 4 | b | - | 12F77C | Four-byte stub that is only mov r0,r0; nothing else visible, so its role is unclear. |
| 00108634 | 76 | b | - | 12F77C | IPC request in the TLS buffer (TPIDRURO +0x80): header 0x00010082, words from r1/r2 and r0 at +0x10; svc 0x32 on the handle at 0x716798; returns reply word +4 on success. |
| 00108784 | 56 | b | - | 12F77C | IPC request in the TLS buffer with header 0x00010800: copies 0x80 bytes via 0x110D44 (116 B, crt, ported), svc 0x32 on the handle pointed to by r0; returns reply word +4 on success. |
| 00108878 | 92 | b | - | 12F77C | IPC request in the TLS buffer with header 0x00050100 (via 0x10BB00, engine, ported); svc 0x32 on the handle at 0x71618C; on success stores the reply word +0xC through the pointer in r5. |
| 0010A7BC | 200 | b | - | 12F77C | Atomic lock state machine on the word at r0 (ldrex/strex) using the global at 0x716130: states -2, -1, 0 and 1 branch to 0x10BE9C (svc 0x22 wrapper). |
| 0010AC24 | 48 | b | - | 12F77C | Stores r1 and r2 into 0x79CCA8 (+8, +4), writes 0xCACA and clears the bytes at +0 to +2, then tail-calls 0x104560 (284 B, service-session close and reopen). |
| 0010AC54 | 100 | a | - | 12F77C | Object method: calls 0x10C398, 0x10C3A8 and 0x10C3C8 (ported helpers) on obj+0x18, then 0x10C238 (328 B, unported) with the arguments; increments obj+0x54 when that returns nonzero. |
| 0010AF08 | 16 | a | - | 16E5A0 | Getter: returns the word at offset 0x1C of the object pointed to by the global at 0x715918. |
| 0010AF18 | 12 | a | - | 16E5A0 | Returns the address of the global at 0x71592C (from the literal pool), with no other work. |
| 0010BE9C | 24 | b | - | 504C5C | Bare svc 0x22 wrapper: loads two stack arguments into r4 and r5 and issues SVC 0x22. |
| 0010BEB4 | 16 | c | - | 12DF9C | Sets r2 to 1, loads a float from the literal pool into s0, and tail-calls 0x10DBBC (176 B, graphics-code); what the float is for is not visible here. |
| 0010C1B8 | 8 | b | - | 12F77C | A panic: sets r0 to 0 and falls into 0x0010C1C0, which ends in svc 0x3C (Break). |
| 0010C1C0 | 80 | c | - | 12F77C | If the callback pointer at 0x71495C is set, clears it and calls it with zeros, then tail-calls 0x10D0EC (svc 0x3c wrapper); the callback's identity is not visible. |
| 0010C210 | 40 | b | - | 12F77C | IPC request in the TLS buffer with header 0x00120000: svc 0x32 on the handle pointed to by r0; returns reply word +4 on success. |
| 0010C238 | 328 | b | - | 12F77C | Walks a block list at [r0+0x24] for a fit of size r2 with alignment r1 and splits a block through 0x10D18C (484 B, engine); looks like an allocator, whether game logic or runtime is not decided here. |
| 0010D0EC | 8 | b | - | 12F77C | Bare svc 0x3c wrapper: issues SVC 0x3c and returns. |
| 0010D18C | 484 | b | - | 12F77C | Heap block split and relink: writes header halfwords 0x4652 and 0x5544, relinks neighbours via [r0], [r0+4], [r0+8], may zero payload words with a str loop, returns r2; allocator role not decided here. |
| 0010DA24 | 24 | b | - | 16B550 | Stores the two words returned by svc 0x28 into the object at r0 and returns that pointer. |
| 0010DBB4 | 8 | c | - | 16B550 | Sets r2 to 0 and falls through into 0x10DBBC (176 B, graphics-code), so it has no other visible work. |
| 0010DBBC | 176 | c | - | 16B550 | Calls a virtual method on the object at r1, converts a float to int, then calls 0x10F958 (24 B) and tail-calls 0x10F9AC (412 B), both graphics-code and unported; no GPU writes visible here. |
| 0010E0E0 | 124 | c | - | 16E5A0 | Per-thread check via 0x10E294 on global 0x715430; calls the function at obj+0x34 with r0=1 when set, else counts obj+0x14, calls 0x10C0B8 and vtable +0x44. Purpose not visible. |
| 0010E15C | 108 | c | - | 16E5A0 | Counterpart of 0x10E0E0: calls obj+0x34 with r0=0 when set, else decrements obj+0x14 via the per-thread slot; at zero calls vtable +0x48 and tail-calls 0x10EEE0 (8 B). |
| 0010E294 | 16 | b | - | 10983C | Reads a per-thread word: TPIDRURO (mrc p15 c13 c0 3) indexed by the word at r0, returns that slot (ARM11 thread-local access). |
| 0010E3C4 | 352 | b | - | 504C5C | Forward memcpy (dst r0, src r1, len r2) with size-specialized moves, 0x20-byte block loops and pld prefetch; reached from 0x10E74C when the regions do not overlap. |
| 0010E524 | 172 | b | - | 504C5C | memcpy for the unaligned case r3 == 1: merges words with lsl/lsr #8 in 0x20-byte blocks, then tail-jumps to 0x10E704 for the remainder. |
| 0010E5D0 | 156 | b | - | 504C5C | memcpy for the unaligned case r3 == 2: merges halfwords with lsl/lsr #16 in 0x20-byte blocks, then tail-jumps to 0x10E704 for the remainder. |
| 0010E66C | 224 | b | - | 504C5C | memcpy for the unaligned case r3 == 3: merges bytes with lsl/lsr #24 in 0x20-byte blocks, then tail-jumps to 0x10E704 for the remainder. |
| 0010E74C | 372 | b | - | 12D18C | memmove: tail-calls the forward copy 0x10E3C4 (352 B) when the regions do not overlap forward; otherwise copies backward from the end in 0x20-byte blocks. |
| 0010E8C0 | 172 | b | - | 12D18C | Backward memcpy for the unaligned case r3 == 1: merges words with shifts of 8, in 0x20-byte blocks, then tail-jumps to 0x10EAA0 for the remainder. |
| 0010E96C | 156 | b | - | 12D18C | Backward memcpy for the unaligned case r3 == 2: merges halfwords with shifts of 16, in 0x20-byte blocks, then tail-jumps to 0x10EAA0 for the remainder. |
| 0010EA08 | 224 | b | - | 12D18C | Backward memcpy for the unaligned case r3 == 3: merges bytes with 3-byte shifts in 0x20-byte blocks, then tail-jumps to 0x10EAA0 for the remainder. |
| 0010F958 | 24 | a | - | 16B550 | Returns the address of record r3 in the table at [r0+0x38] (12-byte records: r3*3 scaled by 4); r3 is set to the object pointer. |
| 0010F970 | 60 | c | - | 16B550 | Looks up a record with 0x1102AC (108 B, graphics-code) from [r3+0xc]+0xc, then calls 0x10FD9C (740 B, unknown) with that record and the arguments; callee roles not visible enough to class. |
| 0010F9AC | 412 | c | - | 16B550 | Loops over the 12-byte records at [r0+0x24], calling 0x110318 (108 B, graphics-code) per record and 0x110118 (196 B) and 0x110848 for entries; callees unported, so the role is not decided. |
| 0010FBAC | 188 | b | - | 272570 | memcmp-like compare of r0 and r1: word-at-a-time with the 0x01010101 zero-byte test when both are 4-byte aligned, otherwise bytewise; returns the difference of the first differing byte. |
| 0010FD9C | 740 | c | - | 16B550 | Updates a list of 16-byte records at [obj+0x58] over the range given by r5 (+0x8, +0xa): zeroes flag bytes, inserts or refreshes entries via 0x1107D8 (112 B) and 0x110848 (104 B); purpose not decided. |
| 00110080 | 76 | c | - | 16B550 | Builds a 0x14-byte record on the stack (zeros, -1 at +0xc, r2 at +8), calls 0x110AEC (88 B, graphics-code) and then 0x1108B0 (216 B, graphics-code) with it; whether GPU commands result is not visible. |
| 001100CC | 76 | c | - | 16B550 | Same record build as 0x110080, but passes the record to 0x110988 (312 B, graphics-code) after 0x110AEC; whether GPU commands result is not visible. |
| 00110118 | 196 | c | - | 16B550 | If the byte at obj+0x38 is zero, reads the range from [obj+0x40]/[obj+0x48]; otherwise makes a record and calls virtual slots via [r5+0x10]; loops calling 0x110AC0 (44 B, graphics-code). Purpose not decided. |
| 001101DC | 104 | c | - | 16B550 | Builds a 0x18-byte record (-1 at +0xc, r3 at +0x14), calls 0x110B44 (440 B), 0x110AEC (88 B) and 0x1108B0 (216 B), all graphics-code and unported; GPU effect not visible. |
| 00110244 | 104 | c | - | 16B550 | Same record build as 0x1101DC, but ends with 0x110988 (312 B, graphics-code) instead of 0x1108B0; GPU effect not visible. |
| 001102AC | 108 | c | - | 16B550 | Not described; a record lookup called by 0x10F970 (108 B, graphics-code). |
| 00110318 | 108 | a | - | 16B550 | Binary search over the 12-byte records at [[r0]+0xc] (count at [[[r0]]+0x10]), comparing key r1 with each record's word +4 through 0x10FBAC (memcmp); returns the matching record or 0. |
| 00110470 | 32 | a | - | 12F77C | Sets the vtable word 0x006EFC68 at [r0], clears the pointer at +0x24 when set, then tail-calls 0x110778 (96 B); constructor step. |
| 001104E4 | 556 | b | - | 16E5A0 | Integer divide routine (shift-subtract, signed and unsigned): quotient in r0, remainder in r1; a zero divisor goes to 0x110700, which calls 0x110384 (4 B, ported). |
| 00110710 | 48 | b | - | 2E2F78 | Entry into the divide loop of 0x1104E4: picks a starting shift by comparing r0 with r1 shifted by 2, 5, 8, 12 or 16, then branches into that loop. |
| 00110740 | 56 | b | - | 2E2F78 | IPC request in the TLS buffer with header 0x08630000: svc 0x32 on the handle at [r0]; on success stores the word +8 through the pointer in r1 and returns the word +4. |
| 00110778 | 96 | a | - | 12F77C | Sets the vtable word 0x006EFD10 at [r0], panics (0x10C1B8) when +0xc or +0x10 is set, clears the links of the list at [r0+0x10] and its head; returns r0-0x10. |
| 001107D8 | 112 | c | - | 16B550 | Calls 0x111008 (108 B, graphics-code), builds a stack argument block with the float at [sp+0x30], and calls 0x110DF0 (248 B, graphics-code); no GPU writes visible here. |
| 00110848 | 104 | a | - | 16B550 | Sets bit 3 and clears bit 2 of the word at obj+0x3c; when the object at +0xc has byte +0x34 set and its child at +0x20 matches, sets byte +0x280 of that child. Flag update only. |
| 001108B0 | 216 | c | - | 16B550 | Builds an output record at r5 from r1: if the byte at +0x38 is set calls two virtual methods, else uses the ranges at [r4+4]/[r4+8] and [r3+0x40]/[r3+0x48] and 0x110924; graphics-code, purpose not decided. |
| 00110988 | 312 | c | - | 16B550 | Like 0x1108B0 with more paths: calls 0x110FA0 (104 B, graphics-code) and 0x110EE8 (184 B), then 0x10F1DC (28 B, ported), and increments the global counter at 0x714D08; purpose not decided. |
| 00110AC0 | 44 | c | - | 16B550 | If [r0+0x10] equals r1, calls 0x110DDC (20 B, graphics-code) with the halfword at r1+0x1a and sets byte +0x24 to 4; the callee's effect is not visible here. |
| 00110AEC | 88 | a | - | 16B550 | Sets the record at r0: word +0xc to -1 then to the field at [r2+0x1c] or [r1+8], and byte +0x10 to 1, 2 or 3 depending on which of r1/r2 is set; no hardware access. |
| 00110B44 | 440 | a | - | 16B550 | Lookup: binary search over the records at [[r0]+0xc] through 0x10FBAC (memcmp); on a match it scans neighbours comparing fields +0xc and +0x14, else scans with 0x10FD28 (116 B, engine) and 0x111A64 (ported) and returns a record. |
| 00110DDC | 20 | c | - | 16B550 | If [r0] is nonzero, tail-calls 0x1110BC (204 B, graphics-code); otherwise returns. The callee's effect on hardware is not visible here. |
| 00110DF0 | 248 | c | - | 16B550 | If [r2] is set, calls 0x1113A0 (288 B, graphics-code); otherwise, through 0x1112A8 (100 B) and 0x111188 (288 B), builds an entry, increments the global at 0x714AB0 and stores r5/r6 at r8; calls 0x11130C. |
| 00110EE8 | 184 | c | - | 16B550 | Object init: stores r1 at +0x1c, copies 0x11 bytes via 0x110D44 (116 B, ported), sets float fields from literals, then calls 0x111764, 0x111610, 0x1114C0, 0x1118F8 and 0x1118B8 (all graphics-code, unported). |
| 00110FA0 | 104 | a | - | 16B550 | Ring search: from the index at [r0+0x1c] over [r0+0x18] entries of 0x18 bytes, returns the first record with a nonzero word +0x1c and stores the new index; returns 0 if none. |
| 00111008 | 108 | a | - | 16B550 | Binary search over 20-byte records at [[r0]+0x14] (count at [[[r0]]+0xc]) comparing key r1 with each record's word +4 through 0x10FBAC (memcmp); returns the match or 0. |
| 001110BC | 204 | c | - | 16B550 | Sets float fields at r4+0x64 from 0x111EA8 (60 B, ported) and the scaled value, clears state bytes +0x96, +0x97, +0x9d, +0x9e, +0x9f, then calls vtable +0x24; a vtable tail-call when the state byte is 2. |
| 00111188 | 288 | c | - | 16B550 | Initializes a record at r4 from r2 (16 bytes), copies the 3-word global at 0x79DFCC, sets +0x3c flags, calls 0x111AA0 (440 B, graphics-code) under checks, then a vtable call; purpose not decided. |
| 001112A8 | 100 | a | - | 16B550 | Ring allocator search: from the index at [r0+0x1c] over [r0+0x18] entries of 0x40 bytes, returns the first record whose word +0x18 is zero, else 0; stores the new index. |
| 0011130C | 148 | c | - | 16B550 | If [r0+0x24] is set, formats into a 256-byte stack buffer via 0x111A20 (68 B, crt) with literal 0x006F5BD0, calls a vtable method, then 0x111C58 (592 B, graphics-code); purpose not decided. |
| 001113A0 | 288 | a | - | 16B550 | Scans 40-byte records from [r0+8] over the short range at [r1+0x10]..[r1+0x12], comparing fields +0xc, +0x14 and +0x1c with r2, r3 and the stack argument (-1 marks free); returns a matching record or 0. |
| 001114C0 | 336 | a | - | 16B550 | Float value by mode byte at +0x10 (1, 2 or 3) from floats at [r5+4] and [r5+8] (+0x2c..+0x34), scaled by a u32 from 0x111A64 (60 B, ported); returns it in s0; time base is r1 or global 0x79D770. |
| 00111610 | 340 | a | - | 16B550 | Same mode-switched float evaluation as 0x1114C0, reading floats at +0x24..+0x2c of the two sub-records; scales by a u32 from 0x111A64 (ported); result in s0. |
| 00111764 | 340 | a | - | 16B550 | Same mode-switched float evaluation as 0x1114C0, reading floats at +0x1c..+0x24 of the two sub-records; scales by a u32 from 0x111A64 (ported); result in s0. |
| 001118B8 | 64 | a | - | 16B550 | Returns 0 or 1: mode 1 gives 1 when the byte at [[r0+4]+0x40] is nonzero; modes 2 and 3 give bit 3 of the halfword at [[r0+8]+0x18]; otherwise 0. |
| 001118F8 | 252 | a | - | 16B550 | Mode-dependent integer: sums halfwords at [[r0+4]+0x38/+0x3a] and [[r0+8]+0x34/+0x36], scaling a span by a 0x111A64 result (ported) with umull; returns 0 when negative. |
| 00111A20 | 68 | b | - | 505094 | String helper: calls the function at 0x10013C (target not visible here) to measure, then copies at most the given length and writes a terminating NUL; C runtime. |
| 00111AA0 | 440 | c | - | 16B550 | Draw-item setup: vtable calls on the record at [r0+0x18], a guard at 0x7270F4 with blx 0x100174, float constants to 0x7AF2A4, copies from 0x7A9260 into a stack block, then calls 0x111F1C (816 B); GPU effect not visible. |
| 00111C58 | 592 | a | - | 16B550 | Scans 6 entries of 160 bytes at r6 (tag byte at +0, name at +4 compared through 0x10FBAC), copies a name into a free entry with 0x10E3C4 and stores tag r8; calls a vtable slot at [r6+0x3c4] when set. |
| 00111EF0 | 44 | a | - | 16B550 | Removes node r1 from a doubly linked list: relinks the neighbours through words [r1] and [r1+4], decrements the count at r2, and clears the node's two link words. |
| 00111F1C | 816 | c | - | 16B550 | Large setup routine: looks up an entry by index in the table at [r8+0xc], calls 0x112448 (128 B) and 0x1124C8 (2148 B), advances an xorshift state at [r4] (shifts 11, 8, 19), bumps counters at [r8+0x474] and [r8+0x490]; purpose not decided. |
| 0011224C | 40 | a | - | 16B550 | Removes the node at r1+0x104 from the list at r0+0xc by calling 0x111EF0 (44 B, engine); a trailing no-op follows. |
| 00112274 | 224 | a | - | 16B550 | Walks the list at [r0+0x10], comparing each node's byte +0x99 plus word +0x50 (clamped to 0..0x7F) with r1's, then tail-calls 0x112364 (36 B, engine, ported) to place the node. |
| 00112354 | 16 | a | - | 16B550 | Sets r1 = r0+4 and r2 = r1+4 (link addresses), then falls through into 0x112364 (36 B, engine, ported). |
| 00112388 | 12 | a | - | 16B550 | Returns the address of the global at 0x7A3548 (literal pool), with no other work. |
| 00112394 | 180 | a | - | 16B550 | Probes the entries at [r0+0x320] with stride 688 bytes from index [r0+0x324] masked by [r0+0x454], up to [r0+0x448] tries; a free entry is linked and returned with count [r0+0x328] raised, else 0. |
| 00112448 | 128 | a | - | 16B550 | Probes for a free entry in the table at [r0+0x14], stride 648 bytes, from index [r0+0x440] masked by [r0+0x1c], up to [r0+0x18] tries; stores the entry pointer in [r1] and returns 0 or 1. |
| 001124C8 | 2148 | c | - | 16B550 | Large per-entry setup with a 0xA10-byte stack frame: calls 0x1130F4 (460 B, sdk/system), 0x113A34 (1272 B), 0x113388 (1324 B), 0x112D70, 0x112EA0 and copies via 0x110D44; purpose not decided. |
| 00112D2C | 64 | a | - | 16B550 | Inserts node r1 at the head of the per-index list at [r0+r2*4+0x120], linking it through words +0x278 and +0x27C and the list head at +0x220. |
| 00112D70 | 304 | b | - | 272570 | Maps r3 (below 0x10) to a code 1, 2, 3, 6, 12, 4, 8 or 16 in r8, calls 0x1138EC (268 B, sdk/system), then writes a record with words at +0, +0x10 and +0x40 and 11 paired entries (-1 marks); purpose not decided. |
| 00112EA0 | 152 | b | - | 16B550 | Sets a flag byte at [r1+0x154] (index from [r1+2]), writes byte +0x6A0 of the record, and stores four floats at +0x2A4..+0x2B0 from table 0x6A6D38 or the argument array; calls 0x1138EC (268 B). |
| 00112F38 | 48 | a | - | 16B550 | Grow helper: returns when [r0+r3*4+0x10] is at least r2; otherwise sets [r0+r3*4+8] to r2 and tail-calls 0x10E3C4 (memcpy) on the entry at [r0+r3*4] with r2*4 bytes. |
| 00112F68 | 12 | a | - | 16B550 | Stores the byte r1 at [r0+r2+0x38]. |
| 00112F74 | 152 | a | - | 16B550 | Copies parameter fields from record r1 into the object at r0: words +0x18, +0x20, +0x28, +0x58 and bytes +0x50..+0x56, then +0x40/+0x44 or +0x48/+0x4C depending on r3. |
| 0011300C | 112 | b | - | 16B550 | Per-slot buffer: when [r0+0x30] (an allocator object) is set, frees the buffer in slot r2 through its vtable +0xC, then allocates 0x80 bytes through vtable +8 with size r1*4 into that slot; purpose not decided. |
| 0011307C | 120 | b | - | 16B550 | Resets the object at r0: frees the buffers at [r0] and [r0+4] through the allocator object at +0x30 (vtable +0xC), clears its fields and the bytes at +0x38/+0x39, then stores r1 at +0x30. |
| 001130F4 | 460 | a | - | 16B550 | Object init: stores r1 at +0xd8, zeroes the fields, seeds a multiply-add generator (multiplier 0x41C64E6D, adds 0x3039) from [r1+0x2d4] into +0x88, runs the once-guard at 0x7270F4, then calls 0x11410C (1204 B) and tail-calls 0x113F2C (480 B). |
| 001132C0 | 12 | a | - | 16B550 | Stores r1 at [[r0+0x10]+0xc8]. |
| 001132CC | 28 | a | - | 16B550 | Table read: returns the word at [[[r0+0x18]+0x28+r1*60]+r2*4]. |
| 001132E8 | 160 | b | G | 272570 | Writes a PICA200-style command block at r1 (header words 0x000F025F, 0x00010245, 0x0008025E) from the record at r2 and the global at 0x7149BC; a GPU command-list writer. |
| 00113388 | 1324 | b | G | 272570 | Writes a PICA200 command list: header words 0x000B02B9, 0x00010242, 0x000F02BB, 0x800F0200, 0x803F0232, packs float parameters into 24-bit float words over 12 entries at [r8+0x160]; a GPU command-list writer. |
| 001138EC | 268 | a | - | 272570 | Per-slot release for index r1: when the flag byte at [r0+r1+0x154] is set, clears it and the slot's entries at +0x160 (12 entries), comparing against r1; table bookkeeping only. |
| 00113A34 | 1272 | a | - | 16B550 | Builds the 3x4 transform at [r4+0x1cc] from the record at [r0+0xd8]: angles go through 0x114608 (100 B, ported) and the table at 0x6BE07C into 12 floats; scalar fields are copied to +0x168..+0x1c8. |
| 00113F2C | 480 | a | - | 16B550 | Derives the flag bytes at [r0+0x2a8..0x2ad] from the bits of the word at [r1+0x188] and float fields at [r1+0x300..0x3a4], compared with 0.0 and 1.0 literals. |
| 0011410C | 1204 | a | - | 2E2F78 | Builds the 3x4 transform at [r4+0x1cc] like 0x113A34, drawing random offsets from the generator at [r4+0x88] (multiplier 0x41C64E6D) and the table at 0x6BE07C via 0x114608 (ported). |
| 00114D80 | 160 | b | - | 2E2F78 | Floating-point special-case dispatch (C runtime soft-float helper): classifies both operands by exponent against 0xFF000000, then picks a result through a bit-mask word read after the call site. |
| 00114E74 | 228 | a | - | 2E2F78 | Multiplies the 12-float matrix at r1 by the 12-float matrix at r2 and writes the 12-float product to r0. |
| 00114F58 | 284 | a | - | 272570 | Inverts the 3x4 matrix at r1 (rows at +0, +0x10, +0x20): returns 0 when the determinant is 0 or 0x80000000; otherwise writes the 12-float inverse to r0 and returns 1. |
| 00115224 | 16 | a | - | 50450C | Copies 16 floats (64 bytes) from r1 to r0 with vldmia and vstmia; a matrix-copy helper. |
| 0011629C | 240 | b | - | 505094 | strncmp-like compare of r0 and r1 up to the length r2: word at a time with the 0x01010101 zero-byte test when both are aligned, else bytewise; returns the difference. |
| 001163A0 | 136 | b | - | 2E2F78 | memcpy: aligns the destination, copies 8 bytes at a time when the source is word-aligned, tail-calls 0x110D44 (116 B, ported) when both are aligned, and copies the tail bytes. |
| 001164A8 | 28 | b | - | 4AE0E0 | memset wrapper: replicates the byte in r1 across a word and calls the memset core 0x1164F8 with length r2. |
| 001164C4 | 16 | b | - | 4AB4D0 | memset wrapper: replicates the byte in r2 across a word and tail-branches to the memset core 0x1164F8. |
| 001164D4 | 32 | b | - | 4AB4D0 | Heap pool header: stores r1 at [r0], r1+0xc00 at [r0+4] and 0 at [r0+8], then falls through to the zero-fill 0x1164F4 for 0xC00 bytes at r1. |
| 001164F4 | 64 | b | - | 2E2F78 | Zero-fill (memset with 0) of r1 bytes at r0: byte stores below 4 bytes, otherwise aligns and tail-calls 0x110494 (ported); the memset core entry 0x1164F8 takes the value in r2. |
| 0011E674 | 32 | a | - | 4AE0E0 | Teardown step: calls 0x11F188 (16 B, engine) on the pointer at [r0+0xc] when set, then tail-calls 0x11F188 on r0. |
| 0011E694 | 28 | a | - | 4AE0E0 | Returns the first word of the 16-byte entry at [r0+0xc] + index [r0+0x1c]*16, or 0 when the index is -1. |
| 0011E6B0 | 60 | a | - | 4AE0E0 | Keyed lookup in the 16-byte entry at index [r0+0x1c]: when its first word is above r1 returns the word at entry+4+r1*8+4, else -1. |
| 0011E6EC | 60 | a | - | 4AE0E0 | Keyed lookup like 0x11E6B0 but returns the byte at entry+4+r1*8, or 0xFF when the key is not found. |
| 0011E728 | 72 | a | - | 4AE0E0 | Keyed lookup in the table at [r0+0xc] using the index at [r0+0x34]: returns the word at entry+0xc, -1 when not found, or -10 when that word is -1. |
| 0011E7CC | 88 | a | - | 4AE0E0 | Reads the entry at index [r0+0x14] of the table at [r0+0xc]: when its first word is above r1, copies 4 bytes from entry+4+r1*4 to r2 and returns 0; otherwise -1, or -4 when the index is -1. |
| 0011E824 | 28 | a | - | 4AE0E0 | Returns the first word of the 16-byte entry at index [r0+0x14] of the table at [r0+0xc], or 0 when the index is -1. |
| 0011E87C | 28 | a | - | 4AE0E0 | Returns the first word of the 16-byte entry at index [r0+0x3c] of the table at [r0+0xc], or -1 when the index is -1. |
| 0011E9A4 | 72 | a | - | 4AE0E0 | Keyed lookup in the entry at index [r0+0x34]: when its first word is above r1 returns the word at entry+8 (or -10 if that word is -1), else -1. |
| 0011EA68 | 60 | a | - | 4AE0E0 | Keyed lookup in the entry at index [r0+0x34]: when its first word is above r1 returns the word at entry+4, else -1. |
| 0011EAE8 | 60 | a | - | 4AE0E0 | Keyed lookup in the entry at index [r0+0x34]: when its first word is above r1 returns the word at entry+0, else -1. |
| 0011EB24 | 28 | a | - | 4AE0E0 | Returns the first word of the 16-byte entry at index [r0+0x34] of the table at [r0+0xc], or 0 when the index is -1. |
| 0011EC80 | 28 | a | - | 4AE0E0 | Returns the first word of the 16-byte entry at index [r0+0x14] of the table at [r0+0xc], or -1 when the index is -1. |
| 0011EE2C | 164 | a | - | 4AE0E0 | Object constructor: allocates 0x20 bytes through 0x11F1D8 (16 B), stores r5 at [r0], calls 0x11F064 (260 B) and four times 0x11F2BC (104 B) with pc-relative arguments, storing results at +0x10..+0x1c. |
| 0011EED0 | 388 | a | - | 4AE0E0 | Object constructor: allocates 0x40 bytes through 0x11F1D8 (16 B), stores r5 at [r0], calls 0x11F064 (260 B) and 0x11F2BC (104 B) fourteen times with pc-relative arguments, storing results at +0x10..+0x3c. |
| 0011F054 | 16 | a | - | 4AE0E0 | Stores the pair r0, r1 into the global at 0x7166D8. |
| 0011F064 | 260 | a | - | 4AE0E0 | Parses a binary table in the buffer at [r0]: reads a halfword count, allocates 16-byte entries through 0x11F1D8 when it is nonzero, and copies each entry's bytes, word and halfword fields. Reads no files itself. |
| 0011F188 | 16 | b | - | 4AE0E0 | Calls the function pointer at [0x7166D8+4] (the second hook stored by 0x11F054) with r0 as a tail call; a platform hook. |
| 0011F1D8 | 16 | b | - | 4AE0E0 | Calls the function pointer at [0x7166D8] (the first hook stored by 0x11F054) with r0 as argument, tail-jump; a platform hook. |
| 0011F1E8 | 144 | b | - | 4AE0E0 | Compares two signed-byte strings for r2 bytes, two at a time; returns 1 when equal, 0 otherwise (C runtime compare). |
| 0011F2BC | 104 | a | - | 4AE0E0 | Name lookup: for each entry index from 0 up to the halfword count at [r0+0xa], compares name r1 with the entry at [r0+0xc]+4+index*16 through 0x11F1E8; returns that index or -1. |
| 00120024 | 1684 | a | - | 4C870C | Enemy table setup: once-guard at 0x709E18 (blx 0x100174), then fills the static record at 0x735044 with pc-relative pointers and 0x6F5988 words (+0 to +0x1F8), then stores the pair at 0x735044+r6*8+4 into [r5+4] and 0x6F5988 into [r5]. |
| 0012C9C4 | 64 | a | - | 12DF9C | Constructor: stores vtable 0x006C62EC at [r0], clears fields at +0x4, +0x8, +0xC to +0xE, +0x10 and +0x14, sets byte +0xF to 0x80 and +0x18 to 3; allocation size not visible. |
| 0012D18C | 1024 | a | - | 12D18C | Builds a game-ui object: 0x48-byte parts via 0x10BAB4 (at 0x12D1B0, 0x12D1D8), 0x74 at 0x12D4B0, 0x80 at 0x12D51C; calls 0x12D58C, 0x3CBB00, 0x2FE7B4, 0x503CA4; reads 0x0070B898, table 0x007AF2A4. |
| 0012D58C | 848 | a | - | 12D18C | Computes a camera-style 3x3 basis from float tables at 0x007A9260 and 0x007A923C (vsqrt, vdiv), stores it at this+0x1400 and +0x1800 offsets, calls 0x3E18CC, 0x3E183C, 0x3E1A70. |
| 0012DF9C | 112 | a | - | 12DF9C | Lazily creates the singleton at 0x0070B800 once: 0x10CEE0 with 0x1850 as first argument, stores vtable 0x006EF598 on the returned sub-object via 0x10DA7C, then runs 0x12EEE8 on it. |
| 0012ED04 | 52 | a | - | 12D18C | Appends r1 to the array at this+0xE18 when the count at +0xE10 is below the capacity at +0xE14, then tail-calls 0x48C258 with 0x0060B5C4 and this+0xE10. |
| 0012ED38 | 92 | a | - | 12D18C | Scans the array at this+0xE18 (count at +0xE10) for r1; on a match tail-calls 0x48C320 with r2=1 and this+0xE10, otherwise returns. |
| 0012EEE8 | 328 | a | - | 12DF9C | Builds a game-ui object: stores vtable 0x006C6370 at its start and 0x006EE410 in a sub-object; calls 0x403FCC, 0x405F20, 0x10B3EC, 0x3E2E74, 0x3E22D4, a 0x90-byte alloc via 0x10BAB4 and 0x26E134. |
| 0012F77C | 112 | a | - | 12F77C | Lazily creates the singleton at 0x0070B960 once: 0x10CEE0 with 0x2C34 as first argument, stores vtable 0x006EF5A8 on the returned sub-object via 0x10DA7C, then runs 0x132A20 on it. |
| 001300D4 | 96 | a | - | 272570 | Pops the head of the free list at +0x68 (node [0]=r1, [4]=0) and returns it, or 0 if empty; the array at +0x64 gets the node (or 0) appended while count at +0x5C is below limit at +0x60. |
| 001329C4 | 92 | a | - | 272570 | Moves node r1 (its owner list pointer at +0xC, link at +0x10) out of its current list via 0x10F1F8, decrementing that list's count at +8, then into the list at this+0x50 via 0x10F1DC, incrementing its count. |
| 00132A20 | 2544 | c | - | 12F77C | Constructor: stores vtable 0x006C63F4, builds arrays of 0x200 entries (0x10B3EC), allocates parts (0x10BAB4), calls 0x494EC0 and 0x4928E8; listing stops at 0x132FEC, rest unseen. |
| 00133410 | 92 | a | - | 12F77C | Destructor for the object built by 0x132A20: stores vtable 0x006C63F4, calls virtual slot +0x20 of the object at this+0x28EC with 0, then 0x49116C twice (graphics-code callee). |
| 0013388C | 248 | a | - | 272570 | Switches on byte +5 of the object at [this] (kinds 0, 1, 2) and calls 0x3FA1C8, 0x3FA0B0 or 0x3FA2E0; kind 6 entries go to 0x3FB084; returns 1 & ~(result>>15). |
| 0013B020 | 1016 | a | - | 13B020 | Fills two entries of table 0x0076F090 (names compared up to 0x40000 bytes, virtual calls on each), allocates via 0x10CF28, and calls 0x1E1EDC, 0x420F0C and 0x4994B0; 1016 bytes. |
| 0013B418 | 100 | a | - | 13B418 | Lazily creates the singleton at 0x0070D780 once: 0x10CEE0 with 0x18, then 0x10DA7C on the result, stores vtable 0x006EF5B8 and the pointer into the singleton. |
| 0014A168 | 156 | a | - | 14A168 | Fills 15 slots at this+0x10 with results of 0x49D4A8 (716 B, not read) called on 8-byte pairs from table 0x00796774; starts with 0x49FA78 and a count from 0x0079E048. |
| 0014A250 | 192 | a | - | 14A250 | Lazily creates the singleton at 0x00712450 once: 0x10CEE0 with 0x60, stores vtable 0x006EF5C8, self-links a list at +0x4C, clears 15 slots at +0x10, sets +0x58 to 0x30. |
| 0014BDE0 | 808 | a | - | - | Game boot sequence: allocates two 0x4C objects (0x10BAB4), stored at this+0x1B0 and +0x1B4 via 0x16E5A0; then calls 0x12F77C, 0x12DF9C, 0x12D18C, 0x13B020, 0x13B418, 0x1664CC, 0x14A250, 0x14A168, 0x1E06D0. |
| 001664CC | 160 | a | - | 1664CC | Lazily creates the singleton at 0x0070B850 once: 0x10CEE0 with 0xA8, stores vtable 0x006EF5E8, sets a 0x20-entry array at +0x18 via 0x10B3EC, bytes +0xA4=1 and +0xA5=0. |
| 00166C20 | 1216 | a | - | 12D18C | Object routine: looks up through 0x5807BC and 0x3FDF90, allocates 0x24 and 0x48 parts (0x10BAB4, 0x407788 on the 0x48 part), calls 0x407538, 0x1B6E54, 0x689578; reads global 0x0070B898; 1216 bytes. |
| 001670E0 | 356 | a | - | 12D18C | Per-frame update: clears bits 0x5 of byte +0x70, walks a 72-byte entry array (count at +8, base at +0xC), compares float +0x30 with entry +0x10 and makes virtual calls; calls 0x1681E4 on a child. |
| 0016773C | 144 | a | - | 12D18C | Sets this+8 to count r1 and allocates r1 entries of 72 bytes via 0x10CEE0 (pointer at +0xC), constructed by 0x168204 through 0x100118 (element 0x38); then zeroes +0x10 of each entry. |
| 001681E4 | 32 | a | - | 12D18C | Walks the chain through the link at +4 from this, setting bit 0x02 of the byte at +0x70 on each object until the link is null. |
| 00169344 | 692 | a | - | 16B550 | Per-entry update over the list at [r1]: picks entries by key and flags (0xFFFF sentinel, float compares with 0.0 and 0x3F000000), fills entry fields, and calls 0x10DBB4 (graphics-code, 8 B) when this+0xA4 is set. |
| 001696F8 | 680 | a | - | 16B550 | Refresh step: when [r1] is non-zero, matches entries of the table at this+0x14 against the key at [r1+8], zeroes flags, then calls 0x169344 and 0x10E3C4 (memcpy) on the table at +0x20. |
| 0016A02C | 632 | a | - | 272570 | Sizes and allocates per-object buffers from the largest counts in the list at +0x4, through 0x10DB90 and a virtual call (slot +0x18, size r5), filling entries with 0x3FA3F4, 0x3FAF74 and 0x13388C; sets flag +0x85. |
| 0016A2A4 | 88 | a | - | 272570 | Stores r2 (or 0 if r2 is null) into slot r1 of the array at this+8 when r1 is below the count at +4; if r2 is non-null and [this] is negative, [this] takes byte +5 of the object at [r2]. |
| 0016A2FC | 508 | a | - | 272570 | Constructor: sets the -1 and zero fields of this, two 0x28-stride arrays of r5 entries via 0x10BA78 with helper 0x270A2C through 0x100118, and an array of 2*r5 words via 0x10CEE0 at this+0x90. |
| 0016A65C | 384 | c | - | 272570 | Fills four arrays of this (counts at +0, +8, +0x10, +0x18) with byte-rotated constants 0xFF, 0x808080FF, 0x9999B3FF and 0xFF; the target colour format is not visible here. |
| 0016A878 | 152 | a | - | 272570 | Allocates a block via 0x100118 (element 8, count 4), fills four arrays at this+0x20 onward sized from table 0x0069C634, then calls 0x16A65C. |
| 0016B550 | 104 | a | - | 16B550 | Lazily creates the singleton at 0x0070BB18 once: 0x10CEE0 with 0xFAC, stores vtable 0x006EF60C via 0x10DA7C, then runs 0x16C9B0 on it. |
| 0016C9B0 | 1264 | c | - | 16B550 | Constructor (1264 bytes): zeroes this+0x10..+0x1C, builds arrays through 0x100118 with 0x234AA4, allocates 0x2800 via 0x10B954 and 0x74 via 0x10BAB4 with 0x26FCE8; listing stops at 0x16CD78, rest unseen. |
| 0016CEA0 | 152 | a | - | 16B550 | Returns unless [this+0xC] is non-null with its field +4 greater than r1; otherwise builds a stack record (counts 3 and 10, float constants) and calls 0x1696F8 on [this+0xC]. |
| 0016CF38 | 1092 | a | - | 272570 | Resets this: runs virtual slot +0x10 on the object at +0x24 if set, then builds a parameter record for 0x10B954, 0x504D48 and 0x2C2D00, initialises via 0x4CE68C, 0x4CF478, 0x584CA8, and fills arrays via 0x16A2FC, 0x16A2A4, 0x16A02C. |
| 0016D9C0 | 256 | a | - | 272570 | Constructor: zeroes this+0 and +4, allocates 0x58 via 0x10BAB4 (zeroed with 0x110490), runs 0x10CE7C, stores vtable 0x006E83AC, sets fields +0x8 to +0x3C and copies three floats from 0x007A9260. |
| 0016E5A0 | 516 | a | - | 16E5A0 | Constructor for the object returned by 0x4A064C: stores vtable 0x006C8904, sets fields +0x18 to +0x48 (0xF0, 0x100 values), runs 0x580AE8 and 0x580C50, then builds an array via 0x1B79FC or 0x58FAAC with 0x10E3C4. |
| 0019B04C | 24 | a | - | 2610A0 | Table lookup: returns the word at 0x00727C28 + 4*r0 when r0 is below 0x280, otherwise the word at 0x00727C28. |
| 0019B064 | 1136 | c | - | 2610A0 | Loops over the objects at this+0x1C8, builds name strings in a 0x100-byte stack buffer (vtable 0x006F5BD0, string 0x006F5988) and calls 0x2E0150, 0x2E01AC, 0x2E0168 (unseen); whether it opens files is not visible. |
| 001B6E04 | 80 | a | - | 12DF9C | Constructor for the object returned by 0x232540 (44 B): stores vtable 0x006CEEA8 at +0x20, sets halfword fields and float constants at +0x20 to +0x34, zeroes +0x34 of the object; returns it. |
| 001B6E54 | 184 | a | - | 12D18C | Searches the list at this+0x10 and the array of object pointers at this+0x18 comparing virtual slot +8 results, calls 0x569578 on a match and returns its result (0 otherwise). |
| 001B79FC | 472 | a | - | 16E5A0 | Computes a byte range in a ring-like buffer from the index at [this+0x20]+8 and the count, using helper 0x1104E4 (556 B, not read) for the arithmetic, and allocates via 0x10CEE0 when this+0x28 is null. |
| 001B8C78 | 332 | a | - | 272570 | Constructor: stores vtable 0x006CEF1C at [r0], builds three 0x4C-element arrays through 0x100118 with helper 0x689024, sets fields up to +0x364 from globals 0x006F5C98, 0x006A8B40, 0x006A8B44, then calls 0x16A878. |
| 001B8DCC | 272 | a | - | 1B8DCC | Lazily creates the singleton at 0x0070BCD0 once: 0x10CEE0 with 0x154, stores vtable 0x006EF64C via 0x10DA7C, builds arrays via 0x100118 (helpers 0x1B8DC4, 0x6874D4), then calls 0x1B8EDC on it. |
| 001B8EDC | 1176 | a | - | 1B8DCC | Builds per-entry vectors from table 0x0074F7E8 (8-byte entries, scaled by a float constant) into arrays at this+0x10 and +0x38, then creates objects via 0x504D48, 0x533400, 0x2C2D00, 0x4CF478, 0x4D0134 and 0x5189DC; 1176 bytes. |
| 001E1064 | 452 | a | - | 505094 | Walks the kind-indexed lists (7 kinds, 0x65-entry stride, count at +0xC, array at +8) calling 0x437144 on each entry with r1 until one returns nonzero; kinds 1, 2, 4 and 5 also check fields at +0x1C, +0x344, +0x66C. |
| 001E1EDC | 1384 | c | - | 505094 | Builds a request record (vtable 0x006F5CE4, a 0x20-byte buffer, string 0x006F5988) from the fields of its input and passes it to 0x48BA30 (136 B, not read); whether the request reads files is not visible. |
| 001E2444 | 232 | a | - | 505094 | Looks up an entry by index r5 (or the default at this+0x1FD0), formats a name via 0x689650, calls 0x489CE0 (36 B, not read) on it, and returns the entry, or 0 when the check fails. |
| 00231EE4 | 1084 | a | - | 12DF9C | Constructor (game-ui, 1084 bytes): stores vtable 0x006D3B20 and a sub-object at +0x4C, builds arrays via 0x58FAAC, 0x5FF938, 0x10BA78 and 0x10CEE0, copies a string via 0x10E3C4, and ends with 0x65EDC8 on +0x4C. |
| 00232540 | 44 | a | - | 12DF9C | Calls 0x12C9C4 on this, stores vtable 0x006D3B3C at [r0], zeroes +0x1C and sets bit 0x4 of the word at +0x18. |
| 00232CA8 | 140 | a | - | 232CA8 | For two records at this+0x10 (index times 0x1707 words, plus 0x1400+0x18C), zeroes the word at +0x80 and sets byte +0x7C to 1 and +0x7D to 0; tail-calls 0x10983C with global 0x00715210 unless r1 is 1. |
| 002330F8 | 248 | a | - | 2330F8 | Lazily creates the singleton at 0x0070B928 once: 0x10CEE0 with 0xB908, stores vtable 0x006EF67C via 0x10DA7C, builds arrays via 0x100118 (0x2334E0, 0x421450), sets flag bytes at offsets from 0xB838 and 0xB904, runs 0x10B830 twice. |
| 0025EDD0 | 124 | a | - | 12F77C | Constructor: calls 0x49BEAC (344 B) with a stack block (0x1000, 0x20, string 0x006F5988), stores vtable 0x006D6C08 at the returned object, zeroes byte +0x8C, sets +0x18 to 0x006D6C54, then calls 0x49BE9C. |
| 002610A0 | 108 | a | - | 2610A0 | Loops i from 0 to 0x27F: calls 0x2E0168 with i and, when its result equals r5 and 0x19B04C(i) is nonzero, calls 0x19B064(i, 0, r2); then calls 0x5808BC on a stack record. |
| 0026E134 | 124 | a | - | 12DF9C | Constructor: calls 0x4B9A10 (136 B), stores 0x006D7798 ('x/X' string) at [r4] and +0x38, allocates 0x84 via 0x10BAB4 and calls 0x231EE4 on it (kept at +0x74), sets +0x8E=1, +0x18 bit 0x4. |
| 0026ED38 | 368 | a | - | 12F77C | Constructor (368 B): stores vtable 0x006D7880 at [r0], sub-objects with vtables 0x006F7500, 0x006F5108 and 0x006F50DC, calls 0x498624 and 0x494058 (graphics-code, not read), zeroes a 0x210 area via 0x110490. |
| 0026F124 | 72 | a | - | 272570 | Builds a 0x14-byte object through 0x100118 with helper 0x26F0F0 (count 2) and sets bytes +0x10 to +0x13 (0,0,0,0xFF) and +0x24 to +0x27 (0x80,0x80,0x80,0xFF). |
| 0026FCE8 | 960 | a | - | 16B550 | Constructor (960 B): allocates two 0x54 objects (0x10BAB4, initialised by 0x270DFC), builds a 0x50 array via 0x10BA78 from table 0x0069C664, and calls 0x10BEC4 five times with strings and vectors from 0x007A9260. |
| 002701E0 | 288 | a | FLazily creates the singleton at 0x0070BB80 once: 0x10CEE0 with 0x60, vtable 0x006EF6AC, a 0x38 object via 0x16D9C0, calls 0x16CF38 with path 'Environment/GlassFilter.bch' (0x0069C704), then 0x10B954 with 'PEFilter' (0x0069C6F8). | 272570 |  |
| 00270DFC | 60 | a | - | 16B550 | Initialises an object: zeroes +0, +4, +8 and +0x4C, calls 0x10B3EC on +0xC with count 0x10, sets byte +0x50 to 2 and +0x51 to 0; returns this. |
| 0027139C | 248 | a | FScene setup: builds a request with path 'Byaml/SceneEnv.byaml' (0x0069C76C) through 0x1E1EDC, stores the result at this+0x7CA8, then calls 0x2715F8 with 'Common' (0x0069C764) and 0x271968 with 'Common_SW' (0x0069C758). | 272570 |  |
| 002715F8 | 276 | a | - | 272570 | Enumerates objects from the array at this+0x10 (index r1, below 3) through 0x560EF8, 0x5610A8 and 0x560E74 (not read) over table 0x0074F78C, calling virtual slots +0x8 and +0x4; 276 bytes. |
| 00271968 | 336 | a | - | 272570 | Like 0x2715F8, with a new entry appended to the list at this+0x3D74 (count and capacity in its first two words) for each matched entry; 336 bytes. |
| 00272570 | 104 | a | - | 272570 | Lazily creates the singleton at 0x0070BC60 once: 0x10CEE0 with 0x7CDC, stores vtable 0x006EF6BC via 0x10DA7C, then runs 0x2738F4 on it. |
| 002738F4 | 432 | a | - | 272570 | Constructor (432 B): builds arrays through 0x100118 (helper 0x300BE4, element 0x620, count 0xA) at this+0x28 and this+0x3D74, calls 0x16A878, 0x1B8C78 on 0x588 and 0x5D4 objects, then runs 0x2701E0 and 0x27139C. |
| 002C1754 | 1784 | a | - | 272570 | Constructor: calls 0x4D08D4 (enemies), stores vtable 0x006DBB00, allocates a 0x24-byte block (0x10BAB4) at +0x178, builds arrays via 0x100118 and 0x1119F4; several callees unported. |
| 002C1E4C | 916 | a | - | 272570 | The first of the shader holder's two draws, which nothing in the game calls (docs/bch.md, "The shader holder's draws"). |
| 002C2574 | 104 | a | - | 2C2574 | Singleton getter for 0x0070BA08: on first call allocates 0x37CA0 bytes (0x10CEE0), makes an object with vtable 0x006EF724 (0x10DA7C) at 0x0070BA0C, builds the block with 0x2C2610, stores it. |
| 002C2610 | 1676 | a | - | 2C2574 | Builds the 0x37CA0-byte block of 2C2574: fills tables at +0x2CC to +0x2F4, sets vtables 0x006D78B4, 0x006EF6EC and 0x006EF708 in sub-objects, calls 0x1E1EDC (unported) and 0x504ED0. |
| 002C2D00 | 648 | a | - | 272570 | Allocates an object by the type byte at +0x1C: 0 gives 0x190 bytes built by 0x2C4098, 1 gives 0x178 built by 0x4D08D4, 2 gives 0x220 built by 0x2C1754; then calls its vtable +0x1C and +0x10. |
| 002C3034 | 100 | a | - | 2C3034 | Singleton getter for global 0x0070BBD8: on first call allocates 0x28 bytes (0x10CEE0), makes an object with vtable 0x006EF734 (0x10DA7C), builds it with 0x2C3304 and stores the pointer. |
| 002C3304 | 408 | a | - | 2C3034 | Constructs the object at r0: self-linked list at +0x10, a 0x98-byte block of 12 records (0x18 each, word 0x803F0232) via 0x110490, buffer via 0x58FAAC and 0x10E3C4, size at +0x24. |
| 002C4098 | 60 | a | - | 272570 | Constructor: calls 0x4D08D4 (enemies), then on its return value stores vtable 0x006DBB44 at +0 and zeroes +0x178 to +0x180 and +0x184 to +0x18C; returns the object. |
| 002E0150 | 24 | a | - | 2610A0 | Returns the 32-bit word at table 0x00707C80 indexed by r0 when r0 is below 0x280, otherwise 0. |
| 002E0168 | 24 | a | - | 2610A0 | Returns the signed byte at table 0x00693A60 indexed by r0 when r0 is below 0x280, otherwise 0. |
| 002E01AC | 24 | a | - | 2610A0 | Returns the unsigned byte at table 0x00693CE0 indexed by r0 when r0 is below 0x280, otherwise 0. |
| 002E2F78 | 868 | a | - | 2E2F78 | Initialiser for the object at r0: calls 0x10B954 with 0xA0000, sets fields from constants, allocates two 0x80000 buffers (0x58FAAC), builds 12 flags and 4 record arrays, then calls 0x2E32DC. |
| 002E32DC | 440 | a | F | 2E2F78 | Sets resource pointers at 0x0070A528 and formats "%s.ptcl" (0x694FF0) with 0x689794, passing it to 0x3F7CC4 (unknown); whether that loads a file is not confirmed. |
| 002E38E0 | 176 | a | - | 2E38E0 | Singleton getter for 0x0070A518: on first call allocates 0xF4 bytes (0x10CEE0), makes an object with vtable 0x006EF780 (0x10DA7C), sets fields, builds a 4-entry 0x14-byte array at +0xA4 (0x100118). |
| 002FE7B4 | 184 | c | - | 12F77C | Calls 0x10E0E0, 0x6003D8 (id 0x207), 0x600148, 0x5FF418, 0x5FF850 and 0x10E15C (all unknown); stores two words at +0x28, bytes +0x44 and +0x45. Purpose not identified. |
| 002FEA9C | 96 | a | - | 12F77C | Constructor: allocates an object with 0x10DA7C (type 3), stores vtable 0x006DE848 at its start, calls 0x3CC124, then zeroes fields at +0x24 to +0x2C and bytes +0x44 to +0x47. |
| 0032465C | 224 | a | - | 272570 | Validates a record (enemies): halfword 0x4259 at +0, halfword 1 at +2, then checks two offset sub-blocks with 0x32473C and their ranges; returns 1 if valid, else 0. |
| 0032473C | 384 | a | - | 272570 | Validates a block at r0: first byte 0xC2, entry count from bits 8 up of the first word, offset pairs checked for order and bounds, names compared with 0x10FBAC; returns 1 if valid. |
| 003303D4 | 716 | a | - | 4AB4D0 | Constructor: type-3 object (0x10DA7C) with vtable 0x006E16DC, copies 4 words from 0x00712F70+0x1B0, sets floats from 0x0070BD60, allocates 0x9C and 0xC8 blocks, loops twice over 0x0074FAD0. |
| 00388254 | 108 | a | - | 12F77C | Constructor: calls 0x26ED38, stores vtable 0x006E632C at +0 and advances 0x528 for the call to 0x4956E0 (graphics code, unported), sets floats and a byte at +0x2D0 to +0x2D8, then calls 0x3E22CC. |
| 003C7A20 | 80 | a | - | 272570 | Sets +0 to the pointer argument and +4 to 0; if the pointer passes 0x32465C, +4 becomes the pointer plus the word at its +0xC when that word is non-zero; otherwise both are cleared. |
| 003C9E8C | 1232 | b | G | 2E2F78 | Converts pixel data for the 3DS GPU, by format id r0 (0x64 to 0x6F, else error 0xE0E1300C): 8x8 tile reorder, byte reversal, 16-bit and 3-byte copies; buffers from the hook at 0x00714820. |
| 003CA35C | 36 | b | - | 2E2F78 | Calls the hook pointer at 0x00725834+4 with r0 when it is set, then returns r0 unchanged (SDK diagnostics hook). |
| 003CB2E0 | 12 | b | - | 2C3034 | Sets r1 to 0 and r2 to 3, then falls through into 0x3CB2EC; no other work in this 12-byte entry. |
| 003CB2EC | 240 | b | - | 2C3034 | Writes a mixed table of words at r0 (0x0002025E, 0x00900251, 0x00010229, 0x00010244, fill 0xEAD0FEAD, 0x01D00200), r1 choosing the first words; meaning not identified. |
| 003CBA44 | 160 | b | - | 2C2574 | Writes a block of constants at r0 (0x00010040, 0x00E40100, 0x01010000, 0x000F0101, 0x000F0107, 0x80310112, 0xF40), plus two more words when r1 is non-zero; meaning not identified. |
| 003CBC1C | 88 | b | - | 16B550 | Writes a block of constants at r0 (0x00200080 when r1 is non-zero, 0x000F008F, 0x000F01C6 and a computed word); meaning not identified. |
| 003CBCDC | 256 | a | - | 16B550 | Initialiser: clears bytes at +0 to +2 and +0x184 to +0x1AE, builds 8 entries of 0x2C bytes at +4 via 0x100118 with 0x3CBC74, clears bytes at +0x164, +0x16C, +0x174, +0x17C for 8 indexes. |
| 003CBF44 | 236 | a | - | 2C2574 | Setup: calls 0x3CCFF4, writes 0x000F0201 at +4 and 0x000F0202 at +0xC, zeroes a 0x98-byte block at +0x10 (0x110490), fills 12 records of 0x18 bytes, then calls 0x3CBC1C, 0x3CD350, 0x3CBA44. |
| 003CC030 | 36 | b | G | 16E5A0 | Writes two words at r0: 1, then 0x000F023C or 0x000F023D (when r1 is non-zero), and returns r0 + 8; likely a PICA200 command-header writer, not confirmed. |
| 003CC1E4 | 76 | b | - | 272570 | Pads the byte count in r1 to a 16-byte boundary by writing zero words at r0 and returns the new end pointer; a memset helper. |
| 003CC230 | 88 | b | G | 272570 | Writes a record at r0: the value r3 >> 3, then header 0x804F0238 (likely PICA200, unconfirmed), stores r0 at [r1], and writes zero and sizes from r2 and 0x1139F8 (each >> 3). |
| 003CC530 | 236 | b | G | 2C2574 | Sets up a GPU record at r0 from the input at r1 (count at +4, pointers copied into +0x8C, +0x90, +0x94 and +0x294), then calls 0x3CD0F0 and 0x3CC61C to build its command words. |
| 003CC61C | 2520 | b | G | 2C2574 | Builds a PICA200-style command list (2520 bytes of code): headers such as 0x000A0229, 0x00030253, 0x000B0289, 0x000F028A, LUT words 0x76543210 and 0xFEDCBA98, and 0x0001025E. |
| 003CCFF4 | 12 | b | - | 12F77C | Sets r2 to 3 and r1 to 0, then falls through into 0x3CD000; no other work in this 12-byte entry. |
| 003CD000 | 240 | b | - | 12F77C | Writes the same mixed table of words as 0x3CB2EC (identical code), with r1 choosing the first words; meaning not identified. |
| 003CD0F0 | 420 | b | G | 2C2574 | Loops over the record's entries (count byte at +8) and writes PICA200-style words with 0xF0000 header bits into a buffer; stores a word count per slot at +0x12868. |
| 003CD350 | 56 | b | G | 16B550 | Writes a PICA200-style command block at r0: when r1 is non-zero the header 0x00200080 and two zeros first, then the words 0x00013000 and 0x000F0080; leaves r0 past the block. |
| 003CD588 | 456 | b | - | 16B550 | Builds an array of 6 records of 0x18 bytes via 0x100118 (with 0x3CD524); each record is a temporary with a halfword 0xC0 to 0xF8 by index, copied in; purpose not identified. |
| 003E2134 | 128 | a | - | 16B550 | Once-guarded init (flag word 0x007270F4, gate call 0x100174) of the float block at 0x007AF2A4: sets words at +0 to +0x2C from literal pool floats; returns 0x007AF2A4. |
| 003E22CC | 8 | a | - | 12F77C | Returns r0 + 0x270 (address of a sub-object within the object at r0). |
| 003E22D4 | 208 | a | - | 12F77C | Once-guarded init (flag 0x00714A68; calls 0x10140C, 0x108630, 0x10C1B8, 0x1024E0), then fills 0x48 bytes at r0 with floats and words, the first from 0x0079D13C+0x10. |
| 003E32EC | 128 | b | - | 16E5A0 | Builds a type-0 packet from global 0x00722A38's block and r0 to r3, calls 0x10AF08, then queues it via 0x3E33E0 at r0+0x58; the packet's use is not identified. |
| 003E33E0 | 248 | b | - | 16E5A0 | Lock-free queue push: null queue gives 0xD8A02BF8, byte +1 must be below 0xF (else 0xD8A02A02); copies the packet into slot (header bytes 0 and 2, mod 15) via ldrex/strex and DSB. |
| 003E356C | 112 | b | - | 16E5A0 | Builds a type-2 packet from global 0x00722A38's block and arguments, calls 0x10AF08, queues it via 0x3E33E0 at r0+0x58; the packet's use is not identified. |
| 003E35DC | 4 | b | - | 16E5A0 | A nop (mov r0,r0) that runs on into 0x3E35E0. |
| 003E35E0 | 48 | b | - | 16E5A0 | Calls 0x10AF18, then tail-calls 0x3E3D74 with r1 set from the word at global 0x006B47A4; purpose not identified. |
| 003E3610 | 4 | b | - | 16E5A0 | A nop (mov r0,r0) that runs on into 0x3E3614. |
| 003E3614 | 204 | b | - | 16E5A0 | Builds up to two packets from global 0x00722A38's block (type 5 when r2 is non-zero, then type 1 unless bit 31 of r0 is set), queues each via 0x3E33E0; purpose not identified. |
| 003E36E0 | 100 | b | - | 16E5A0 | Builds a type-4 packet from global 0x00722A38's block and arguments, calls 0x10AF08, queues it via 0x3E33E0 at r0+0x58; the packet's use is not identified. |
| 003E3AFC | 108 | b | - | 16E5A0 | Builds a type-3 packet from global 0x00722A38's block and arguments, calls 0x10AF08, queues it via 0x3E33E0 at r0+0x58; the packet's use is not identified. |
| 003E3C88 | 40 | b | - | 16E5A0 | Calls 0x10AF18, copies its arguments into r1 to r3, then falls into the IPC wrapper at 0x3E3CB0 (the pop does not return). |
| 003E3CB0 | 84 | b | - | 16E5A0 | IPC wrapper: header 0x00040080 at TLS+0x80 (mrc p15 c13), arguments, then svc 0x32 (SendSyncRequest); returns TLS+4 when the result's top bit is clear, else the result. |
| 003E3D74 | 60 | b | - | 16E5A0 | IPC wrapper: header 0x00080082 at TLS+0x80 with a parameter at +0x10, then svc 0x32; returns TLS+4 when the result's top bit is clear, else the result. |
| 003E3DD8 | 40 | b | - | 16E5A0 | IPC wrapper: header 0x000C0000 at TLS+0x80, then svc 0x32; returns TLS+4 when the result's top bit is clear, else the result. |
| 003E3F00 | 4 | b | - | 16E5A0 | A nop (mov r0,r0) that runs on into 0x3E3F04. |
| 003E3F04 | 12 | b | - | 16E5A0 | Loads the word at global 0x007A042C into r0 and tail-calls 0x10C0C0 (sdk, ported); the callee's effect is not identified here. |
| 003E3F10 | 4 | b | - | 16E5A0 | A nop (mov r0,r0) that runs on into 0x3E3F14. |
| 003E3F14 | 12 | b | - | 16E5A0 | Loads the word at global 0x007A042C into r0 and tail-calls 0x10C160 (sdk, ported); the callee's effect is not identified here. |
| 003E3F20 | 16 | a | - | 16E5A0 | Loads the pointer at global 0x00715918 and returns its byte at +2, sign-extended. |
| 003E6600 | 128 | a | - | 13B020 | Checks table entry r0 for key r1: word at +0 equals r1, halfword 0xFEFF at +4, bytes of the word at +8 bounded by r2, index r3 bounded by the sizes at +0xC and +0x10; returns 1 or 0. |
| 003E6A04 | 44 | b | - | 503A8C | Appends r2 bytes from r1 to the buffer at r0 (base +0, used count +4) by memcpy through 0x1163A0 (crt, unported) at base plus used, then adds r2 to the used count. |
| 003E6A30 | 44 | c | - | 503A8C | Sets up a memory block descriptor: base (r1) aligned up to 4 at +0, zero at +4, size rounded to 8 bytes at +8, byte r3 at +0xC; whether the port keeps this allocator is not decided here. |
| 003E6A5C | 52 | b | - | 503A8C | Advances the used offset at +4 to the next multiple of r1 and clears the gap through 0x1164F4 (crt, unported, probably memset; not confirmed), then stores the new offset at +4. |
| 003E70C8 | 452 | a | - | 2E2F78 | Builds 0x200 unit vectors (3 floats each) from xorshift constants 0x178EAB2C, 0xE318145E, 0x45F0CDB4, 0x720A056D; buffers from vtable +8 stored at 0x00716454 and its +4. |
| 003EA524 | 4 | a | - | 2E2F78 | Single no-op instruction (mov r0,r0) that falls into the unlink at 0x3EA528; called in a loop from 0x3F7B0C and 0x3F7B44. |
| 003EA528 | 316 | a | - | 2E2F78 | Unlinks the object at r0 from one of two lists (links +0x13C, +0x140; heads in its owner at +0xDC to +0xE8), decrements the owner's count, clears +0x138, calls 0x3F7BE8 if +0x148 is set. |
| 003ECB98 | 208 | a | - | 2E2F78 | Builds a 0x80-entry float table in a 0x200-byte buffer from vtable +8 (stored at 0x007162C0), each value from 0x114608 (crt, ported) on a scaled integer and a 16-byte entry at 0x006BE07C. |
| 003EEF24 | 68 | b | G | 2E2F78 | Calls the pixel converter 0x3C9E8C when r0 is not -1 and the pointers are set; returns 1 when its result's top bit is clear, else 0. |
| 003F3544 | 100 | a | - | 2E2F78 | Releases up to two slots at r0+0 and +4 through the vtable +0xC of the object at +0x30 when set, zeroing each slot and its flag byte at +0x38, then clears +0x30. |
| 003F3600 | 104 | a | - | 2E2F78 | Same release loop as 0x3F3544 (two slots through vtable +0xC of the object at +0x30, zeroing slots and flag bytes at +0x38), then clears +0x30 and returns the object. |
| 003F41C8 | 24 | a | - | 2E2F78 | If r1 is non-zero and the word at r2+0x1C is non-zero, tail-calls 0x3F6EC0 (unknown, unported) with the same arguments; otherwise returns. |
| 003F42A4 | 312 | a | - | 2E2F78 | Looks up a float in the sorted table at r0+0x14 (count at +0; key and value pairs 8 bytes apart): end values, or interpolation between neighbouring keys; calls 0x590DEC when +0xC is set. |
| 003F44EC | 404 | a | - | 2E2F78 | If flag 0x10 is set at r2+8, moves the object at r2 along a segment in steps (points at +0x30, +0x40, +0x50, +0x94), calling 0x007162E8[+0x250] per step; else tail-calls that handler. |
| 003F4750 | 760 | a | - | 2E2F78 | For each of the count entries at +0x100 calls 0x3F42A4 and stores the result at +0x168; with flag 4 in +8 it builds vector sets (0x114608, table 0x006BE07C) at +0x1CC and +0x1FC. |
| 003F6EC0 | 192 | c | - | 2E2F78 | Allocates 0x20000 bytes via 0x600660 (unknown), fills slots at r5+0x24 and +0x28 (+0x180 if set) from global 0x00716270, sets +4, +8, +0xC; the block's purpose is not identified. |
| 003F6F80 | 4 | c | - | 2E2F78 | A nop (mov r0,r0) that runs on into 0x3F6F84. |
| 003F6F84 | 56 | a | - | 2E2F78 | If the words at r0+4 and r0+8 are non-zero and the byte at +0xC is zero, tail-calls vtable slot +0xC of the object passed in r1, with that object as argument; otherwise returns. |
| 003F6FF4 | 1984 | a | - | 2E2F78 | Large constructor for r0: sets counts, zeroes four 0x100-byte blocks (0x110490), calls 0x3E70C8 and 0x3ECB98, allocates tables via vtable +8, builds objects with vtables 0x006EFDAC and 0x006EFDD4. |
| 003F77B4 | 856 | a | - | 2E2F78 | Per-frame update of the object at r1: timer and position floats at +0x90 and +0x13C; calls 0x3F7B0C, 0x3F4750 and 0x114E74 by flags; advances an LCG seed at +0x88 (0x41C64E6D, +0x3039). |
| 003F7B0C | 220 | a | - | 2E2F78 | Removes the object at r1 from its lists: drains the lists at +0xDC and +0xE0 through 0x3EA524 until empty, releases +0x23C via 0x3F3544, zeroes +0xD4, unlinks it from the list at r0+0x20 by index. |
| 003F7BE8 | 144 | a | - | 2E2F78 | Unlinks entry r1 from a per-slot list in the object at r0: head at +0x340 + index*4, link words at offsets built from 0x5800, 0x5000 and 0x870 (constants not identified further). |
| 003F7CC4 | 172 | a | - | 2E2F78 | Replaces slot r3 of the table at [r0+0xC]: if occupied, calls 0x3F9538 and the old entry's vtable +0xC; then allocates 0x3C bytes (vtable +8 of r1), calls 0x3F99B8 on it and stores the result. |
| 003F8500 | 24 | a | - | 2E2F78 | When the signed 64-bit value r3:r2 is below 8, stores the stack argument at [r0 + 4*r2 + 0x4C0]; otherwise does nothing. |
| 003F8600 | 96 | a | - | 2E2F78 | Sets vtable 0x006EFE74 at +0 and clears the byte at +4; calls vtable slot +0xC of r1, and if non-zero calls it again and passes the result with r1 to 0x3F6FF4 (the large constructor). |
| 003F8674 | 3780 | a | F | 2E2F78 | Loader for a binary resource (3780 bytes of code): block offsets at +0x10 and +0x14, arrays via vtable +8 (align 0x80), 'MATC' tag check (0x4D 0x41 0x54 0x43) on data at +0x158, calls 0x3F9AA4. |
| 003F9538 | 1152 | c | - | 2E2F78 | Walks nested lists (outer count at [r8+0xc]+8, inner 0x3C-byte entries) and per entry calls virtual slot +0xc of r7 or 3F9A00 on pointers at +0xb8 and +0x134; the objects are not identified. |
| 003F99B8 | 72 | a | - | 2E2F78 | Constructor: stores vtable 0x006EFE88 at [r4], zeroes bytes +0x30 and +0x31 and word +0x34, calls 3F8674 (3780 B) with the two float arguments and returns this; object size not visible. |
| 003F9A00 | 164 | c | - | 2E2F78 | Picks size 0x20000 or 0x30000 by comparing r4 with the results of 600660 and 10BB14, calls 600614, and when nonzero calls the function pointer from 6003B4 with r5, r1, 0, r4; purpose unclear. |
| 003F9AA4 | 204 | c | - | 2E2F78 | Mode 1 or 2 selects size 0x20000 or 0x30000 for the function pointer from 6003B4, then calls 5FF398 (128 B) or 5FF314 (132 B) on the result; the purpose is unclear. |
| 003F9B70 | 1212 | a | - | 16B550 | Lays out memory from the buffer at r1 for the descriptor at r2: sets [r4], [r4+4], [r4+0x40], [r4+0x44] and [r4+0x60]; a table sized (count+1)*0x6c is set up; callees 3FA4EC, 3E2134 and 561F74-562280 unidentified. |
| 003FA02C | 132 | a | - | 16B550 | Returns an address inside the object at r0, computed from its fields at +0x2, +0x4, +0x6, +0x8 and +0xa with strides 0xd0 and 0x6c, plus 0x64 when [r0+0xa] is set and 0x1d0 when [r0+8] is set. |
| 003FA0B0 | 280 | a | - | 272570 | Maps each entry of the list at r1 by string (length from 103CBC, compare via 564ABC against the table at r2+0x34), writes u16 indices into [r0] filled with 0xFFFF, returns 0x80000001, 0x80008000 or 0x4000. |
| 003FA1C8 | 280 | a | - | 272570 | Same mapping as 3FA0B0 with the string table at r2+0x70 instead of r2+0x34; writes u16 indices into [r0], fills the rest with 0xFFFF, returns 0x80000001, 0x80008000 or 0x4000. |
| 003FA2E0 | 276 | a | - | 272570 | Same mapping as 3FA0B0 with the string table at r2+0x88; fills unused u16 slots with the 0xFFFF literal and returns 0x80000001, 0x80008000 or 0x4000. |
| 003FA3F4 | 52 | a | - | 272570 | Stores r1 as the array pointer at [r0] and r2 as the count at [r0+4], then fills the r2 u16 entries of that array with 0xFFFF; with a zero count it only stores. |
| 003FA4EC | 396 | a | - | 16B550 | Carves memory for r6 entries from the buffer at r1 (0xd0 bytes each) and two 0x20-stride tables; per 0x100-byte entry calls 100118 with 3FA678, size 0x20, count 8; stores flag r7 at [r4+0x4c]. |
| 003FA6B0 | 508 | b | G | 16B550 | Writes PICA200-style command-header words (bit 0x80000000, mask 0xf0000, count<<20 fields; not checked against the register map) into two lists for each of [r6+4] entries, using 3CC030 for the ends. |
| 003FAEF8 | 124 | a | - | 16B550 | Zeroes [r0+4] entries of the 0x20-byte array at [r0]: words +0 and +4 set to 0 and floats +8 and +0xc set to 0.0 (literal at 3FAF70). |
| 003FAF74 | 100 | a | - | 272570 | Stores array r1 and count r2 at [r0] and [r0+4], then zeroes the r2 entries of 0x20 bytes (words +0 and +4, floats +8 and +0xc set to 0.0 from the literal at 3FAFD4). |
| 003FB084 | 276 | a | - | 272570 | Per entry, looks up the string (length from 103CBC, compare via 564ABC) in the table at [[sb+0x30]+0x24] and stores the found pointer or 0 into [r0]; returns 0x80000001, 0x80008000 or 0x4000. |
| 003FB500 | 60 | a | - | 272570 | Bump-carves memory: when the size argument is nonzero, takes the pointer at [r1] aligned to r3, advances [r1] by the size and stores pointer and size at [r0]; otherwise stores zeros. |
| 003FD6D8 | 28 | a | - | 503A8C | Calls 404350 (16 B) with r0 and r1 as passed, then stores r1 into the global at 0x00714C84. |
| 003FD888 | 164 | a | - | 12D18C | Zeroes four words at r0, calls 3E6600 (engine, unported) with r1 = 0x4E414C46 ('FLAN') and r2 = 0x3000000, then records entries whose first word plus 0xCE979E90 is 0, 0x10000 or 0xC0000 into [r4+0xc], [r4+4] and [r4+8]. |
| 003FDF90 | 100 | a | - | 12D18C | Searches the circular list headed at [r0+4] for a node whose 0x18-byte name at +0x14 equals the string at r1 and returns the node pointer minus 4, or 0 when not found. |
| 003FDFF4 | 80 | c | - | 503A8C | One-time setup guarded by byte [r0+0x2c]: calls 41F33C(r1, r2), then 404478(result, 4), then 420574(r4, result, r1, r2) and sets [r4+0x2c]=1; those callees are not identified. |
| 003FE044 | 44 | a | - | 503BE4 | Constructor without a vtable store: zeroes the word at [r0], calls 3E6A90 (24 B, engine) on r0+4 and r0+0x14, then zeroes bytes +0x28, +0x29 and +0x2c; object size not visible. |
| 003FE194 | 16 | a | - | 503BE4 | Constructor: stores vtable 0x006EFE98 at [r0] and nothing else; object size not visible. |
| 003FE664 | 612 | c | - | 12D18C | Scans records of the object at r0 (counts [r0+0x20], [r0+0x22]) against the list at [sp+0x14]; compares tags with 0x50544C46 ('FLTP') and flag bits of [r1+0x74] and [r1+0x78], appends pairs at [r0+0x1c]; the tags' meaning is not identified. |
| 003FF044 | 68 | a | - | 12D18C | Constructor: stores vtable 0x006EFEC0 at [r0]; zeroes words +4, +8, +0xc, +0x18, +0x1c and halfwords +0x20, +0x22; sets byte +0x14 to 1 and float +0x10 to 0.0 (literal at 3FF080). |
| 003FF2A8 | 784 | c | - | 12D18C | Builds eight float words at r4 from the table at [ip+0x7c] and bit fields of [ip+0x74] (float divisions, calls 114E74 twice and 40659C); the transform's meaning is not identified. |
| 00400A64 | 80 | a | - | 12D18C | Initializer: calls 41E7C4 (124 B), zeroes words +0x61c, +0x620, +0x624, sets bytes +0x628 and +0x629 to 1, bytes +0x62a and +0x62b to 7, then copies 0x60 bytes from 0x006A858C to +0x634 via 110D44. |
| 00400AB4 | 460 | c | - | 12D18C | Copies float blocks from r4+0x48..0x70 into r6+0x74..0x9c and updates the counter byte at [r5+0x31]; calls 4030E4, 568A68, 401434, 401160, 4018A8, 401C98, 568B68, 401498 and 41F5E4; purpose not identified. |
| 004010C8 | 152 | b | G | 12D18C | When [r0+0x30] is nonzero, writes the pair [r0+0x624] and 0x000F02B1 (PICA200-style header layout, not checked against the register map) into a block picked by 41F6CC, 41F5A8 and 41F6F8, then calls 41F54C and tail-calls 56F468. |
| 00401160 | 724 | b | G | 12D18C | Dispatches on [r5+0x78] & 3 to 4016FC, 402110, 4032F0, 401E44 or 4010C8; writes command pairs with headers 0x0EE30E33, 0x0EE30E3E and 0x000F00C0 (PICA200-style layout, not checked) and copies 0x18-byte templates via 110D44. |
| 00401498 | 612 | a | - | 12D18C | Converts four packed 32-bit words at r1 (bytes times a float constant) into 16-byte float sets, zeros for 0xFFFFFFFF, appends them at base 0x1f8 with the count at [r0+0x31], and sets float [r0+0x608]. |
| 004016FC | 428 | b | G | 12D18C | Emits command-header pairs at r0 (headers 0x000F0104 and 0x000F0111, mask 0xF, PICA200-style layout not checked), chosen by bits of [r2+0x74]; calls 4010C8. |
| 004018A8 | 496 | b | G | 12D18C | Writes PICA200-style header words (0x00200080, 0x0002006F, 0x000B0080, 0x00040080, 0x000F02B0) and copies 0x20-byte blocks via 110D44, selected by flags at [r6+0x78] and [r6+0x9e]. |
| 00401A98 | 512 | c | - | 12D18C | Packs bit fields of [r2+0x74] and the table at [r2+0x7c] into one word stored at sp+0x60, then copies a 16-byte block to r5 via 110D44; whether the block is GPU state is not established. |
| 00401C98 | 248 | c | - | 12D18C | Calls 568BD8 (1520 B, unknown) on flags at [r6+0x9e] and [r6+0x66], 401D90 when [r4+0x30] is set and the value at [r4+0x624] changed, and copies a 16-byte block via 110D44; purpose not identified. |
| 00401D90 | 132 | b | G | 12D18C | Writes the PICA200-style pair [r4+0x624] and 0x000F02B1 into a block picked by 41F6CC, 41F5A8 and 41F6F8, then calls 41F54C and tail-calls 56F468. |
| 00401E14 | 48 | a | - | 12D18C | Zeroes the words at [r0+0x63c], [r0+0x65c] and [r0+0x67c]; when r2 is nonzero returns the result of 41F7EC(r1) (80 B), otherwise returns r1. |
| 00401E44 | 716 | b | G | 12D18C | Emits command records: copies 0x18-byte templates from 0x006A8624 and others via 110D44, writes pairs (0x2200 or 0x2500, 0x000200E0), sets byte +0x62a to 3 and calls 4010C8 first. |
| 00402110 | 864 | b | G | 12D18C | Emits command records as 401E44 does, from templates at 0x006A8624 onward via 110D44, writing pairs (0x4400, 0x000200E0) and sets byte +0x62a to 4; calls 4010C8 first. |
| 004030E4 | 112 | b | G | 12D18C | Command-buffer fit check: if the counts at [r4+0x30], [r4+0x31] and [r4+0x33] plus the arguments exceed 0x17 or 0x20, calls 401D90 when [r4+0x30] is nonzero and clears [r4+0x31] and [r4+0x32] when the stack flag is set. |
| 004032F0 | 112 | b | G | 12D18C | Writes up to two register pairs: (r2, 0x000F00DB) unless equal to the cache at [r0+0x62c] and not forced, and (r3, 0x000F00F3) unless equal to the cache at [r0+0x630]; updates the caches. |
| 00403FCC | 24 | a | - | 12DF9C | Constructor: calls 420110 (124 B) with the arguments as passed, then stores vtable 0x006F0008 at [r0], where r0 is the value 420110 returned; object size not visible. |
| 00404350 | 16 | a | - | 503A8C | Stores r0 into the global word at 0x00714C80 (16 B). |
| 00404478 | 36 | c | - | 503A8C | Calls virtual slot +8 of the object at [[0x00714C80]+4] with r1 = arg0 and r2 = arg1 & 0xff; that object's role is not identified (36 B). |
| 00404550 | 88 | a | - | 12D18C | Factory: vtable slot +8 of the object at [0x00714C80] allocates 0x24 bytes (alignment 4); when non-null, constructs it with 3FF044 and copies r5+8 into r4+4 via 112364 (36 B, engine). |
| 00405F20 | 448 | a | - | 12DF9C | Constructor: stores vtable 0x006F021C at [r4], zeroes fields up to +0xc4, and fills the static float tables at 0x007AF2D4 and 0x007AF2A4 once, guarded by the flag words 0x007270F8 and 0x007270F4 via 100174; calls 1150B8 and 1119F4 on sub-objects. |
| 0040659C | 196 | a | - | 12D18C | Computes six floats at r4 from the values at [r1+0..0x10] and the angle at [r1+8] scaled by a literal, using 3E183C (144 B, engine) on that angle. |
| 00407538 | 592 | c | - | 12D18C | Scans the entries of the table at [r4+0x10] (count halfword [r4+0xe]) against strings fetched by virtual slots +0x24 and +0x28 of the argument, building a result list on the stack; purpose not identified. |
| 0041E7C4 | 124 | a | - | 12D18C | When [r0+0x2c] is zero, copies word [r5] to [r4], 0xd bytes from [r5+4] and [r5+0x14] (110D44), word [r5+0x24] and byte [r5+0x28], sets byte +0x29 to 1; then zeroes floats at r0+0x78, +0x7c, +0x80, +0x84. |
| 0041F33C | 132 | c | - | 503A8C | Returns 4 * (S + 6 * [r0+0x1c]) + 0xc18, where S sums two rounded 7-bit size fields read from [r1+0xc] and [r1+0x14]; what S and the table stand for are not identified. |
| 0041F3C0 | 124 | b | G | 12D18C | Writes a PICA200-style command block at r1: header word (r3 & 0xff) / 0x80000000 and 0x000F02C0, a size word from r4, copies the data from r0 via 110D44 and writes a zero word after it. |
| 0041F54C | 92 | b | G | 12D18C | Writes a header pair at r1: 0x80000000 plus 0x20 or 0 (from the low 12 bits of [r0+0x28] plus an offset) and 0x000F0227 (PICA200-style layout, not checked); stores the count r2 after it. |
| 0041F5A8 | 60 | b | G | 12D18C | Emits a command block via 41F3C0 for the entries between [r0+0x32] and [r0+0x31] (data at r0+0x1f8+16*[r0+0x32], r3 = [r0+0x32]+0x20), then sets bytes [r0+0x31] and [r0+0x32] to r2. |
| 0041F6CC | 44 | b | G | 12D18C | Emits the block at r0+0x88 with count [r0+0x30] via 41F3C0 (r3 = 9), then clears byte [r0+0x30]. |
| 0041F6F8 | 60 | b | G | 12D18C | Emits a command block via 41F3C0 for the entries between [r0+0x34] and [r0+0x33] (data at r0+0x3f8, r3 = [r0+0x34]+0x40), then sets bytes [r0+0x33] and [r0+0x34] to r2. |
| 0041F7EC | 80 | b | G | 12D18C | Writes a command block at r0: pairs (0, 0x0002006F) at +0, (0, 0x00200080) at +8, zero words at +0x10 and +0x14, (0x1000, 0x000B0080) at +0x18; returns r0+0x20. |
| 00420110 | 124 | a | - | 12DF9C | Constructor: stores vtable 0x006F097C at [r0], calls 3E6A90 (24 B) on r0+8 and r0+0x18, zeroes bytes +0x2c, +0x2d, +0x30 to +0x35 and words +0x60c to +0x618, and sets four floats at +0x5fc to +0x608 to 0.0 (literal at 420188). |
| 004201B8 | 100 | c | - | 13B020 | Calls virtual slot +0x7c of the object at r0, then passes a 0x18-byte record built from fields of [[r0+0xc]+0xc] to 42128C (80 B) at r0+0x10; purpose not identified. |
| 0042021C | 192 | a | - | 13B020 | If the word at [r1] equals 0x554E4643 (bytes 'CFNU'), copies font-info fields from [r2] into [r0+0x2c] to +0x40, [r0+0x44] and [r0+0x46] and stores r1 at [r0+0xc]; otherwise sets [r0+0x44] and [r0+0x46] from [r2+0xc]. |
| 00420308 | 216 | a | - | 13B020 | Constructor: calls 420EE0 (28 B) for the object, stores vtable 0x006F09A4 at [r4], zeroes words +0x8, +0xc and +0x28, sets +0x24 to 6, and calls 42128C (80 B) on r4+0x10; object size not visible. |
| 00420574 | 48 | a | - | 503A8C | Runs 4205A4 (1784 B, unknown) once, guarded by byte [r0+0x28]; afterwards sets [r0+0x28] to 1 and [r0+0x29] to 0. |
| 004205A4 | 1784 | b | G | 503A8C | Builds a command buffer of PICA200-style headers (registers 0x2CC and 0x2D6, mask 0xF, and 0x00010700 checks) from the tables at 0x006A8024 and 0x006A8424 and fields of r2, appending blocks via 3E6A04 (44 B, engine). |
| 00420C9C | 28 | a | - | 503A8C | If byte [r0+0x28] is nonzero, zeroes the word at [r0] and clears that byte; otherwise returns at once (28 B). |
| 00420EE0 | 28 | a | - | 13B020 | Constructor: stores vtable 0x006F0A74 at [r0] and sets bytes +4 and +5 to 1; object size not visible (28 B). |
| 00420F0C | 424 | a | - | 13B020 | Finds font sections by tag in the data at r1 (CFNU 0x554E4643, FINF 0x464E4946, CFNT 0x544E4643, FFNU 0x554E4646, KRNG 0x474E524B); calls 4210B4, 42021C and 4201B8 on them. |
| 004210B4 | 400 | a | - | 13B020 | Adjusts the entries of the font section at r0 by tag (CMAP 0x50414D43 among the tests): adds the base r0 to offset fields and sets the header tag to CFNU or FFNU (400 B). |
| 00421244 | 24 | a | - | 13B020 | Derived constructor: calls 420308 (216 B), then stores vtable 0x006F0AF8 at the returned object. |
| 0042128C | 80 | a | - | 13B020 | Fills the record at r4: [r4] = r1, [r4+4] = r2 (through 1139F8 when r2 is nonzero, then >> 3), [r4+0x10] = r8 >> 3, halfwords +8, +0xa, +0xc and bytes +0xe, +0xf from the stack arguments (80 B). |
| 004388EC | 160 | a | - | 12D18C | UI object constructor: calls 4B9A10 (136 B) with r1 = 0, stores 0x006F13D0 at [r4+0x38] and 0x006F137C at [r4], calls the pointer at [0x006F137C+0x38] with r1 = 0x00713BA0, then 16773C and 166C20 on [r4+0x1c]. |
| 0044578C | 296 | a | - | 12D18C | UI object constructor: calls 4B9A10 (136 B) with r1 = 3, stores 0x006F1A3C at [r4+0x38] and 0x006F19E8 at [r4], calls the pointer at [0x006F19E8+0x38] with r1 = 0x007135E0, sets state words +0x20 to +0x2e and calls 16773C and 166C20 on [r4+0x1c]. |
| 00489CE0 | 36 | a | F | 505094 | Returns 0 unless byte [r0+0x4c] is set and r1 is nonzero; then tail-calls virtual slot +0x4c of r0 with r1 (the file device's exists dispatch, as the repo notes name it). |
| 0048AB38 | 32 | a | - | 4AB4D0 | Singleton accessor: returns the pointer at 0x00716698, or the word at 0x007257D8 when that pointer is null (32 B). |
| 0048B7E4 | 48 | a | - | 14A168 | Drains the list headed at [r0+0x20] (sentinel r0+0x1c): calls 49F6F4 (60 B, engine) on the +8 value of each head node until the list is empty. |
| 0048B8B8 | 220 | c | - | 504C5C | Copies a name of up to 0x40000 bytes into a buffer via 10E3C4 (352 B, crt), links an entry into the list at r8+0x10 (10F1DC) and unlinks one (10F1F8); the list's meaning is not identified. |
| 0048BA30 | 136 | a | - | 505094 | Uses the object at [r1+0x20] if set; otherwise builds a name and looks it up with 49B570 (table 0x006F5BF8) and 48B814, falling back to [r0+0x34]; tail-calls virtual slot +0x10 of the result with r1. |
| 0048BAF4 | 60 | a | - | 14A168 | Detaches the node at r1+4 when its flag [r1+0xc] is set (via 10F1F8, 48 B, engine) and decrements the count [r0+0x24]; does nothing when r1 is null or the flag is clear. |
| 0048BB48 | 372 | c | F | 1E06D0 | Resource lookup: builds a name buffer, finds the entry with 49B570 and 48B814, scans the list at [r6+0x2c], then calls virtual slot +0x14 of the handler; the file read itself is in the callees, not visible here. |
| 0048C258 | 200 | a | - | 12D18C | Bidirectional bubble sort of the pointer array at [r0+8] (count [r0]) with comparator r1 called as cmp(a, b): forward passes swap when the result is above 0, backward passes when it is below 0. |
| 0048C320 | 88 | a | - | 12D18C | Erases n (r2) entries at index r1 from the pointer array at [r0+8] with memmove 10E74C (372 B, crt) and reduces the count [r0] by n; returns at once for negative arguments. |
| 0048D854 | 100 | a | - | 4AB4D0 | Constructor: stores vtable 0x006F546C at [r0], sets [r0+4] and [r0+8] to -1, [r0+0xc] to 0, [r0+0x14] to r0+0x1c with capacity 0x40 at [r0+0x18], zeroes the first and last bytes of that buffer, stores 0x006F5C98 at [r0+0x10]; size at least 0x5c. |
| 00490724 | 588 | c | - | 4AE0E0 | Sets up several arrays from the source object at r1: 4-byte records via 11E7CC (88 B), 16-byte and 8-byte records via 11EAE8, 11EA68, 11E9A4, 11E728, 11E6EC and 11E6B0; allocates through 10CEE0 (72 B, engine); purpose not identified. |
| 00490988 | 120 | c | - | 4AE0E0 | Calls 11EE2C (164 B) on r1 and stores the result at [r4+4]; stores the 11EC80 (28 B) result at [r4+8] or clears both through 11E674 when it is negative; returns 1 for a nonnegative result, else 0. |
| 004928E8 | 144 | a | - | 12F77C | Constructor (graphics-code): stores 0x006F4F20 then 0x006F5CBC at [r0], sets bytes +4 and +5 to 1, copies the globals 0x00715164, 0x00715168 and 0x0071516C into +0x88, +0x8c and +0x90, and sets floats +0x94 to +0xa8 from literals. |
| 004929F0 | 816 | c | - | 1E06D0 | Bit-level decoder over the buffer at r1 (up to r2 bytes), with state in [r0+0x12], [r0+4], [r0+0xf] and [r0+0x10]; tests input bytes against 'Y', 'a', 'z' and '0' by state; the format is not identified. |
| 00494058 | 120 | a | - | 12F77C | Constructor (graphics-code): stores 0x006F4F20 then 0x006F67AC at [r4], sets bytes +4 and +5 to 1, copies the globals 0x00715164, 0x00715168 and 0x0071516C into +0x88, +0x8c and +0x90, and calls 1150B8 (20 B) on r4+0x94. |
| 004945FC | 168 | c | - | 4AB4D0 | For r1 up to 0x20: records r1 at [r0+0x108], copies r2 bytes into r0+0x170 via 10E3C4 (352 B, crt), and stores the indexes of bytes 0x14, 0x18 (when r3 is set) and 0x0F in [r0+0x10c], [r0+0x110] and [r0+0x114]; purpose not identified. |
| 0049481C | 48 | a | - | 4AB4D0 | Constructor: calls 49823C (80 B), stores 0x006F6980 (annotated as the string 'LHI') at the returned object, then copies 0x1c bytes from 0x006A8A6C to obj+0x170 via 10E3C4 (352 B, crt). |
| 00494CF8 | 260 | a | - | 4AB4D0 | Constructor: calls 10CE7C (84 B, engine) on r0, stores vtable 0x006F69A4 at [r0], zeroes fields +0x10 to +0x34, stores r1 at [r0+0x24] and 0 at +0x28, copies a string of up to 0x40000 bytes into a 0x40-byte buffer at r0+0x44 via 10E3C4. |
| 00494EC0 | 144 | a | - | 12F77C | Constructor (graphics-code): stores 0x006F4F20 then 0x006F69D8 at [r0], sets bytes +4 and +5 to 1, copies the globals 0x00715164, 0x00715168 and 0x0071516C into +0x88, +0x8c and +0x90, and sets six floats at +0x94 from literals. |
| 004956E0 | 128 | a | - | 12F77C | Constructor for a pair: calls 494058 on r0 and on r0+0xd4, stores vtables 0x006F7500 and 0x006F50DC at sub-object slots, calls 1119F4 (32 B, engine) on sub-objects and 3E2E74 (20 B) at +0x270. |
| 004981A4 | 144 | a | - | 4AB4D0 | Moves the object r0 to the list of r1: unlinks it from its current list via 10F1F8 and links it via 10F1DC (both engine), updates the counts, sets [r0+0x140] to r1; when r2 is nonzero copies two 0x20-byte fields via 10E3C4. |
| 0049823C | 80 | a | - | 4AB4D0 | Constructor: calls 48F99C (248 B, ported) on r0+0x10 with size 0x1c, then 10CE7C (84 B, engine) on r0; stores vtable 0x006F6E2C at [r0], zeroes +0x140, +0x148, +0x14c and sets byte +0x144 to 1. |
| 00498564 | 192 | a | - | 50450C | Constructor (graphics-code): stores vtables 0x006F4F20 then 0x006F6FFC at [r4], sets bytes +4 and +5 to 1, copies the globals 0x00715164, 0x00715168 and 0x0071516C into +0x88, +0x8c and +0x90, copies 8 bytes from 0x0072599C to +0xb0, and sets floats +0xa0, +0xa4 and +0xa8 from 59163C, 5909A0 and 591804 (ported). |
| 00498624 | 220 | a | - | 12F77C | Constructor (graphics-code), like 498564 with other literals: vtables 0x006F4F20 then 0x006F6FFC, globals copied into +0x88, +0x8c and +0x90, 8 bytes from 0x0072599C to +0xb0, floats +0xa0, +0xa4 and +0xa8 from 59163C, 5909A0 and 591804 (ported). |
| 004994B0 | 76 | b | - | 13B020 | Variadic formatting wrapper: calls the unnamed formatter at 10013C with the buffer at [r0+4], size [r0+8], the format and the va-list at sp+0x18; when the result is negative or not less than the size it writes 0 at the last byte. |
| 0049D060 | 120 | a | - | 14A168 | Recursive walk of child entries (list at [r4+0x14], links at +0x10) for objects in state 4 with flag bits 2 or 4 in [r4+0x30]; brackets the walk with 10C0B8 and 10EEE0 (sdk, ported); returns 1 when the child list runs out, else 0. |
| 0049D1E8 | 4 | a | - | 14A168 | A nop (mov r0, r0) that runs on into 0x49D1EC. |
| 0049D1EC | 492 | c | - | 14A168 | Walks the list at [r0+0x8c] (count [r0+8]); for entries in state 2 (byte +0x60) builds data via 49CEC8 (408 B) and 49D3D8 (200 B), updates the table at 0x0079E048 and steps the state through 49DA04; locks with 3CD8E0 and 10EEE0; purpose not identified. |
| 0049D4A8 | 716 | c | - | 14A168 | Locks with 10C0B8, builds data via 49CEC8 and 49D3D8, sets state 1 at [r5+0x60], calls 10983C (44 B), virtual slot +0x28 of r5, 49F9C8 (160 B) per entry and 49DA04; purpose not identified. |
| 0049DA04 | 472 | c | - | 14A168 | State-machine step: locks with 10C0B8, dispatches on the requested state r2 (jump table for states 0 to 7, others go to the exit) and sets [r4+0x60]; uses 49D0D8 (272 B), 48B7E4 and virtual slots +0xc, +0x2c, +0x44, +0x48. |
| 0049F6F4 | 60 | a | - | 14A168 | Calls virtual slot +0x10 of the object at [r0] with r0 as the object, then detaches it with 48BAF4 (60 B) when the global at 0x007153D0 is nonzero. |
| 0049FB60 | 100 | a | - | 14A168 | Unlinks the node r0 from its list through the links at +8 and +0xc, handling the cases with and without a previous node, and clears the node's links and the word at [r0]. |
| 0049FBC4 | 96 | a | - | 14A168 | Inserts the node r1 into the list at [r0+4]: unlinks it via 49FB60 first, then links it as head or after the chain's last node (96 B). |
| 004A05A0 | 172 | a | - | 16E5A0 | Updates a float range at r0 (+4, +8, +0xc, +0x10) from the value in s0 and the bounds at [r1+4] to [r1+0xc], selected by the kind byte [r0+0x14] (six cases; other kinds return). |
| 004A064C | 84 | a | - | 16E5A0 | Constructor: sets floats +4, +8, +0xc and +0x10 from literals, stores vtable 0x006F7A20 at [r0], copies the global byte 0x00715164 to +0x14, then calls 4A05A0 (172 B) on it. |
| 004A0988 | 60 | a | - | 4AB4D0 | Links the entry r1 into the list at [r0+4] (10F1DC, 28 B, engine) with key [r0+0x10]+r1 and increments its count; sets the entry's owner at +0x20 to r0 and copies [r0+0x1c4] to +0x34. |
| 004A09C4 | 228 | a | - | 4AB4D0 | Moves the current selection of the object at r0 from the value at [r0+0x24] to r1, unlinking and linking entries in the range with 10F1F8 and 10F1DC (engine), updating the counts; stores r1 at +0x24. |
| 004A0AFC | 272 | a | - | 4AB4D0 | Constructor: stores vtable 0x006F7A94 at [r0], sets list heads, then calls 49481C, 4981A4, 4945FC (with 0x006A8A88) and 48F4A4 twice; stores 0x0079DBA0 at +0x194; object size at least 0x198. |
| 004A107C | 452 | c | - | 4AE0E0 | Under lock 0x0079E064 (10C0B8, 10EEE0), allocates through the object's vtable slots +0x3c and +0x18, then constructs with 10DF58 (352 B, engine) and sets vtable 0x006F7D38+8; purpose not identified. |
| 004A25E4 | 56 | a | - | 4C870C | Appends the pair (r1, r2) as an 8-byte record at [r0+8] + 8*count, where count is [r0+4], then increments the count. |
| 004A261C | 52 | a | - | 4C870C | Initializer: stores r1 at [r0], allocates 8*r1 bytes (10CEE0, 72 B, engine, alignment 4) into [r0+8] and zeroes [r0+4]. |
| 004A2704 | 68 | a | - | 4C870C | Constructor: stores r1 at [r4+0xc], vtable 0x006F7E34 at [r4], [r4+4] = r3, allocates 4*r3 bytes (10CEE0, alignment 4) into [r4+8] and calls 1164F4 (64 B, crt) on it with that size. |
| 004A3B28 | 208 | a | - | 4C870C | Constructor: stores vtable 0x006F7E40 at [r4], zeroes its fields, allocates 8+0x40*n bytes (10CEE0; n from the stack) and constructs n elements via 100118 (function 4A3734), then builds a 0x10-entry object with 4A2704 on a 10CF28 block. |
| 004A6C60 | 56 | a | - | 4C870C | Appends an 8-byte pair (r1, r2) to the array at object+8 at index [object+4], then increments the count at [object+4]; no calls. |
| 004A6C98 | 52 | a | - | 4C870C | Sets [r0] to r1, allocates r1*8 bytes with allocator 0x10CEE0 (align 4) into [r0+8], and zeroes [r0+4]. |
| 004A6D24 | 68 | a | - | 4C870C | Stores vtable 0x6F7FD8 at [r0] and r3 at [r0+4], allocates r3*4 bytes with 0x10CEE0 into [r0+8], calls 0x1164F4 (64 B C runtime) on it; r1 stored at [r0+0xC]. |
| 004A7548 | 184 | a | - | 4C870C | Constructor: vtable 0x6F7FE4 at [r0], self-linked list head at [r0+4], count 0, [r0+0x18]=0x100; allocates 0x4808 bytes (0x10CEE0) and calls 0x100118 on it; then allocates 0x10 bytes (0x10CF28) and calls 0x4A6D24 with it. |
| 004AB4D0 | 120 | a | - | 4AB4D0 | Lazy singleton at 0x70BD68: if null, allocates 0x14 bytes, builds an object with vtable 0x6F8000 (0x10DA7C, 168 B), allocates 0x1F4 bytes and calls 0x3303D4 on it; returns the singleton. |
| 004ADEDC | 264 | a | - | 4AE0E0 | Allocates a 0x24-byte object with vtable 0x6F5920 (fields zeroed) into [r0+0x18], builds stack strings "World" (0x69E92C) and "World/Message" (0x69E958), calls 0x1E1EDC (engine, 1384 B) with global 0x712538, then 0x490724 (588 B). |
| 004AE0E0 | 100 | a | - | 4AE0E0 | Lazy singleton at 0x70D7D0: if null, allocates 0x68 bytes, builds an object with vtable 0x6F8020 (0x10DA7C), calls 0x4AF18C on it, and stores the result in the singleton slot. |
| 004AE144 | 924 | a | - | 4AE0E0 | Builds the named-list setup from "World" (0x69E92C) through 0x1E1EDC and the string helpers, takes an entry count from 0x56128C, allocates count*0x54 bytes into [r8+0x3C] and the count into [r8+0x48], then links per-entry nodes via 0x687F18 (460 B). |
| 004AE81C | 2020 | a | - | 4AE0E0 | Second list builder from "World" (0x69E92C) and 0x1E1EDC: allocates count*8 bytes, per entry a 0xC-byte node (0x10BAB4) with its name copied by 0x10E3C4 (352 B, C runtime); fills [r8+0x14], [r8+0x1C], [r8+0x20], [r8+0x28], [r8+0x2C], [r8+0x34]. |
| 004AF000 | 376 | a | F | 4AE0E0 | Loads a message list: calls the object's slot +8, then for each entry formats "%s.msbf" (0x69E940) with 0x689794 and calls 0x1E1EDC with "World/Flow" (0x69E934); the file read itself is inside 0x1E1EDC, not visible here. |
| 004AF18C | 276 | a | - | 4AE0E0 | Constructor of the message manager ('MsgMgr::Boot', 0x69E968): zeroes fields +0x10..+0x64, makes an object via 0x4A107C, runs 0x4ADEDC, 0x4AE144 and 0x4AE81C on it, calls its slot +0x14. |
| 004AF2A0 | 240 | a | - | 4AE0E0 | Looks up a named entry through 0x1E1EDC (global 0x712538, strings 0x6C57E0, 0x6F5988) and passes the result and the original r3 to 0x490988 (120 B); returns 1. |
| 004AF390 | 32 | a | - | 4AE0E0 | Constructor: zeroes [r0], [r0+8] and [r0+0xC], stores vtable 0x6F4F10 at [r0+4]. |
| 004AF3B0 | 20 | a | - | 4AE0E0 | Returns its argument unchanged (adds 4 then subtracts 4); no calls. |
| 004B070C | 16 | a | - | 4C870C | Table lookup: returns the word at index r0 of the table at 0x709B0C (load at 0x709B0C + r0*4). |
| 004B9958 | 40 | a | - | 12D18C | Calls 0x12ED04 (52 B, unknown) with r0 read from global 0x70B800, then stores r1 (arg) at [r0+0x68]. |
| 004B9A10 | 136 | a | - | 12DF9C | Sets up a list object at +0x38 of the object returned by 0x1B6E04: name "x/X" (0x6EB32C), self-linked list heads, count 2, [+0x54]=4, [+0x64]=0x18, byte r1 at [+0x70], OR 0x180 into [+0x18]. |
| 004C870C | 1008 | a | - | 4C870C | Constructor of a large object (fields +0x10 to +0x38): builds 0x40-byte table via 0x4A3B28, several 0x4A25E4 entries, 0x19 and 0xA arrays, a 0x40-slot loop via 0x120024 (1684 B, enemies), and the 0x4A7548 object (0x28 B). |
| 004C8E10 | 192 | a | - | 4C8E10 | Lazy singleton at 0x70A500: if null, allocates 0x29C bytes, builds an object with vtable 0x6F8070 (0x10DA7C), stores 0x6E36FC at +0x28, and calls 0x100118 with 0x18 bytes and 0x4C86E8 (36 B). |
| 004CE68C | 172 | a | - | 272570 | Looks up entry r1 in the table at [r0+0x64] (count at [r0+0x5C]), sets [r2+0x1C] to that item's +0xA8 pointer plus 4 and releases the old one (0x10F1F8, 0x10F1DC); sets the flag at [r2+0x38] to 1. |
| 004CF478 | 156 | a | - | 272570 | Sets the byte at [r0+0x30] to r1 under the lock at global 0x70B960+0x2800+0x3C8 (0x10C0B8 and 0x10EEE0, sdk/system); when r1 is 0 and [r0+0x4C] is null, makes it via 0x1300D4 (96 B). |
| 004D0134 | 96 | a | - | 1B8DCC | Loops over the [r0+0x5C] entries of the table at [r0+0x64]: writes byte r1 at [item+0x89] and replaces bits 0x30000000 of [item+0x7C] with (r1 & 3) << 28. |
| 004D08D4 | 392 | a | - | 272570 | Enemies-subsystem constructor: makes an object in r0's block with 0x10DA7C (168 B), vtable 0x6EBEF0, copies 12 bytes from 0x7A9254 to +0x74 and 8 floats from 0x7A95DC to +0xE0, and sets fields up to +0x174; calls 0x1119F4 and 0x26F124 (72 B). |
| 00503A8C | 336 | a | - | 503A8C | Sets up the "World" resource at r0+0x120 and 0x16C: calls 0x48B8B8 (220 B), 0x3FD6D8, 0x1E1EDC (global 0x712538) and 0x3FDFF4 (80 B), zeroes +0x10..+0x54 entries, then calls 0x503CA4 with r1=2. |
| 00503BE4 | 100 | a | - | 503BE4 | Lazy singleton at 0x70B898: if null, allocates 0x170 bytes, builds an object with vtable 0x6F8144 (0x10DA7C) and calls 0x503E54 on it; returns the singleton. |
| 00503CA4 | 432 | a | - | 503A8C | Stores a resource pointer into slot r1 (of 0x11 slots at +0x10) from table 0x74F5C0 (8-byte entries); if the entry's name is set, loads it via 0x1E1EDC and appends r1 to a ring buffer at +0x54, else copies [r0+0x18]. |
| 00503E54 | 252 | a | - | 503BE4 | Initializes a sub-object at +0x54 (vtable 0x6E36D4, 0x11-entry table cleared), calls 0x3FE194 and 0x3FE044 (44 B), makes a 0x20-byte buffer with 0x10CE7C and stores vtable 0x6F5CE4 in it. |
| 0050450C | 104 | a | - | 50450C | Lazy singleton at 0x70B9E8: if null, allocates 0x718 bytes, builds an object with vtable 0x6F8154 (0x10DA7C) and calls 0x504698 on it; returns the singleton. |
| 00504698 | 364 | a | - | 50450C | Initializes an object block: zeroes fields, builds a 0x25-step index table via 0x10B3EC (32 B), calls 0x498624 (220 B) and 0x498564 (192 B), both graphics-code and not visible here, then copies 0x88 to 0xB4 fields from the result. |
| 00504C5C | 100 | a | - | 504C5C | Lazy singleton at 0x70BC20: if null, allocates 0x118 bytes, builds an object with vtable 0x6F8164 (0x10DA7C) and calls 0x50547C (392 B) on it; returns the singleton. |
| 00504CC0 | 136 | a | - | 272570 | One-time getter: calls 0x1E1064 (452 B) on global 0x712538; a once flag at 0x7261F4 guards a 0x100174 call that stores vtable 0x6F5D44 at 0x7261F8; returns r4 if its slot-0 call succeeds, else 0. |
| 00504D48 | 392 | a | - | 505094 | Loads a named resource: copies fields of the struct at r1 onto the stack, calls 0x1E1EDC on global 0x712538, and uses the same once-flag guard (0x7261F4, vtable 0x6F5D44 at 0x7261F8) as 0x504CC0. |
| 00504ED0 | 452 | b | G | 16E5A0 | Runs only when r1 is in 0x1F000000-0x1F5FFFFF (the GPU's VRAM range) and r2 is nonzero: locks (0x10C0B8), copies r2 bytes (0x10E3C4) and drives GPU buffer calls 0x5FF398, 0x6013F0, 0x5FF7F0, 0x5FF418, then unlocks (0x10EEE0). |
| 00505094 | 456 | a | - | 505094 | Loads two resources through 0x504D48 into [r8+0xB0] and [r8+0xB4], allocates a count*4 table (0x10CEE0) at [r8+0x14] with count at [r8+0x10], and calls 0x50525C (452 B, graphics-code) per entry. |
| 0050525C | 452 | a | - | 505094 | Makes a 0x48-byte record (0x10CF28) with byte defaults 0, 2, 0xFF, 0xFF in each of eight 8-byte slots, fills eight entries via 0x5616A0 (360 B, graphics-code), and stores it at [r5+0x14+r6*4]. |
| 0050547C | 392 | a | - | 504C5C | Constructor: zeroes fields, makes two sub-objects with 0x10CE7C (84 B) and vtables 0x6F5CE4 and 0x6F5BF8, calls 0x48B8B8 (220 B) twice and 0x5FF938 (116 B), and returns r0-0xFC. |
| 005189DC | 352 | a | - | 1B8DCC | Constructor: vtable 0x6D78B4 then 0x6EF508, zeroes fields from +0x78, packs bitfields into [+0x7C], stores r2 at [+0x78], and calls 0x100118 with 0x273AA4 (24 B) and size 0x10. |
| 00522E1C | 96 | a | - | 272570 | Calls virtual slot 0x18 on the object at [r4+0x54] (global 0x715210 via 0x10DB90 when r2 is zero), then 0x566350 (440 B) with r4+0x4C. |
| 00522E7C | 200 | a | - | 272570 | Same pattern as 0x522E1C with two virtual slot 0x18 calls on [r5+0x4C] and [r5+0x50], then 0x566A28 (488 B); then for each 340-byte entry of the list at [r4] clears halfword bit 0x100 when bit 0x1 is clear. |
| 00533400 | 240 | a | - | 272570 | Searches a list at [r0+0xC8] for an entry whose name matches the string at [r4+4] (virtual calls, compared byte by byte up to 0x40000); returns 1 if found, else 0. |
| 00560CC8 | 140 | a | - | 272570 | Binary search in a sorted table of 8-byte entries at [r0] (count = word >> 8) for key r2 (low 24 bits); on a match stores the entry's high byte at [r1+4] and its word at [r1], returns 1; else 0. |
| 00560D54 | 68 | a | - | 272570 | Reads the 8-byte entry r2 of the table at [r0] (count = word >> 8, must be above 0; no index check): stores its high byte at [r1+4] and its second word at [r1]; returns 1, or 0 for an empty table. |
| 00560D98 | 88 | a | - | 272570 | Reads entry r2 of the table at [r0] if 0 <= r2 < count (count = word >> 8): byte at +4+r2 goes to [r1+4], word at the aligned offset plus r2*4 goes to [r1]; returns 1, else 0. |
| 00560DF0 | 108 | a | - | 272570 | Binary search over the sorted offset table at [r0] (count = word >> 8), comparing the string at r1 with each entry through 0x10FBAC (188 B, C runtime); returns the matching index or -1. |
| 00560E5C | 24 | a | - | 4AE0E0 | Returns a pointer from an offset table: base = [r0], result = base + ([base + 4 + r1*4]). |
| 00560E74 | 60 | a | - | 272570 | Reads one tagged value through 0x560FDC; if the tag at +4 is 0xD1, stores the word at [r1] and returns 1, else 0. |
| 00560EF8 | 108 | a | - | 272570 | Reads one tagged value through 0x560FDC: tag 0xC0 or 0xC1 yields the tag and base+offset, 0xFF yields the base and 0, other tags yield 0; returns 1 if the first word is nonzero. |
| 00560FDC | 132 | a | - | 272570 | Tag 0xC1 at [r0+4]: finds index r2 through 0x560DF0 (sorted name search) and reads the entry through 0x560CC8 into r1; returns 1 on success, else 0. |
| 005610A8 | 108 | a | - | 272570 | Same shape as 0x560EF8, reading its tagged value through 0x5611C0 (108 B) instead. |
| 005611C0 | 108 | a | - | 272570 | Reads the tagged value at [r0+4]: tag 0xC0 goes to 0x560D98 (index read), tag 0xC1 to 0x560D54 (entry read), any other tag returns 0. |
| 0056122C | 96 | a | - | 4AE0E0 | Reads a tagged value through 0x5611C0; if its tag is 0xA0, stores the base-plus-offset pointer (via 0x560E5C) at [r1] and returns 1, else 0. |
| 0056128C | 44 | a | - | 4AE0E0 | Returns the entry count (word >> 8) of the table at [r0+4] when its tag byte is 0xC0 or 0xC1, else 0. |
| 005616A0 | 360 | a | - | 505094 | Looks up a name at r1 in an 8-byte-record table (names compared by 0x11629C, a 0x2E or NUL end), fills a 4-byte output (bytes at +1..+3 and a pointer at +4) from the record, and returns 1 if found, else 0. |
| 00561C34 | 500 | b | G | 12D18C | PICA200 command-list writer: stores header and value words (0x000F0040, 0x00E40000, 0x00030100, 0x000F0104 and others) into the buffer at r1 for the state at r0, and calls 0x561EB4, 0x562530, 0x562060. |
| 00561E28 | 140 | b | G | 16B550 | PICA200 command-list writer: stores header words 0x000F0105 and 0x000F0106 with packed state bytes into the buffer at r1; when r2 is nonzero calls 0x562280. |
| 00561EB4 | 192 | b | G | 16B550 | PICA200 command-list writer: stores header words 0x00E40100, 0x000F0101 and 0x00030100 with packed state into the buffer at r1; when r2 is nonzero calls 0x562280. |
| 00561F74 | 124 | b | G | 16B550 | PICA200 command-list writer: stores header 0x000F0040 with a packed state value into the buffer at r1; when r2 is nonzero calls 0x562280. |
| 00561FF0 | 112 | b | G | 16B550 | PICA200 command-list writer: stores headers 0x00E40000, 0x00030100, 0x000F0101 and 0x000F0102 with a state byte into the buffer at r1; when r2 is nonzero calls 0x562280. |
| 00562060 | 544 | b | G | 12D18C | Converts a float (and a second float scaled by a bit count) into PICA200 fixed-point command words and stores them with header 0x000F006D into the buffer at r1. |
| 00562280 | 432 | b | G | 16B550 | PICA200 command-list writer: stores headers 0x000F0111 and 0x00010112 with packed state (bits at [r4+0x18], [r4+0x50], [r4+0x54]) into the buffer at r1. |
| 00562430 | 88 | b | G | 16B550 | PICA200 command-list writer: stores header 0x00030104 with a packed state word from the bytes at r0 into the buffer at r1; when r2 is nonzero calls 0x562280. |
| 00562488 | 168 | b | G | 16B550 | PICA200 command-list writer: stores header 0x000F0107 with bits taken from the bytes at r0 and the flags at [r4+0x50] into the buffer at r1; when r2 is nonzero calls 0x562280. |
| 00562530 | 400 | b | G | 16B550 | PICA200 command-list writer: stores headers 0xE40103, 0x00010100, 0x00200080, 0x000F008B and 0x000F0130 with values converted from floats at r0 (scaled, clamped to 0xFF or 0xFFFFFFFF) into the buffer at r1. |
| 00562B24 | 568 | b | G | 2C2574 | Fills the GPU command list for one layer at r1: calls 0x3CD000 (240 B, sdk/system) and 0x562D5C twice, writes the headers 0x000F029B, 0x000F028F, 0x000F02CB, 0x000F02BF, 0x000F02B0, 0x00020229 and 0x00020253 with 0x110D44 copies. |
| 00562D5C | 160 | b | G | 2C2574 | Writes a PICA upload block: a header 0xFFF00000 plus the count and register id, a copy of the data by 0x110D44 (116 B, C runtime), and the 0xEAD0FEAD marker word, repeated in chunks of 0x80 words. |
| 00562DFC | 360 | a | - | 2C2574 | Same name lookup as 0x5616A0 over a record table at [r0] (record at +0xC instead of +0x10): fills the output's bytes at +1..+3 and a pointer at +4 and returns 1 if found, else 0. |
| 00562F64 | 356 | b | G | 2C2574 | PICA200 command-list writer: when r2 is nonzero calls 0x3CD000 (240 B, sdk/system); writes headers 0x000F0280, 0x000F02B0, 0x00020229 and 0x00020253 and copies data with 0x110D44. |
| 00563170 | 176 | b | G | 16E5A0 | Packs six clamped index and count values from the struct at r0 into two words and writes them as a PICA command pair with header 0x802F0065 into the buffer at r1; returns the pointer past them. |
| 00563918 | 324 | b | G | 16B550 | Packs six 8-byte records of the struct at r0 into PICA command words (headers 0x000200E0 and 0x000F00FD) written to the buffer at r1; returns the pointer past them. |
| 00564ABC | 212 | a | - | 272570 | Walks a 12-byte-node tree at [r0+4] (the bitmap at r1 picks the branch, limit r2), compares a name with 0x10FBAC (C runtime) at the leaf; returns the node offset / 12, or 0xFFFF if not found. |
| 00566350 | 440 | a | - | 272570 | Reads four counts through 0x3FB500 (60 B, not visible) from the struct at r4, derives table sizes into [r7+4], [r7+0xC], [r7+0x14], [r7+0x18] and [r7+0x20], then calls 0x566750 (728 B) and 0x114F58 (284 B, engine) per entry. |
| 00566508 | 460 | a | - | 272570 | Copies one 44-byte entry (index r1 from the table at [r0+0x34]) into the record at r2: flag halfwords, six words at +0x3C..+0x4C, float vectors at +0xE8, +0x100 and +0x118, and sub-entry pointers at +0x130..+0x150. |
| 00566750 | 728 | a | - | 272570 | For each of [sb+0x10] records (0x40-byte stride), scales three floats by a constant, wraps them into range (limit 0x47800000, 65536.0), indexes a 16-byte-entry table at 0x6A6D54, builds a 3x3 float matrix and calls 0x114E74 (228 B, engine). |
| 00566A28 | 488 | a | - | 272570 | Sizes and allocates per-layer arrays: counts through 0x3FB500 (60 B), 0x110710 (48 B) for sizes, 340-byte (0x154) records initialized through 0x100118 with 0x3E6760 and 0x3FB53C, then calls 0x566508 per record. |
| 005675BC | 376 | a | - | 272570 | For each entry of the array at [r0+0xC] (count at [r0+0x10]), looks up a 16-bit index from [r2] and sets status bits (0x200, 0x400, 0x800, 0x1000, 0x2000, 0x4000, 0x8000) in the halfword at [r3] by a jump table on the type byte. |
| 005689B4 | 16 | a | - | 12D18C | Returns the halfword at [[r0+8]+0xA], or 0 when [r0+8] is null. |
| 005689C4 | 20 | a | - | 12D18C | Returns [r0+8] plus its word at +0x10 (a pointer), or 0 when [r0+8] is null. |
| 005689D8 | 16 | a | - | 12D18C | Returns the halfword at [[r0+0xC]+0xC], or 0 when [r0+0xC] is null. |
| 005689E8 | 20 | a | - | 12D18C | Returns [r0+0xC] plus its word at +8 (a pointer), or 0 when [r0+0xC] is null. |
| 00568A68 | 60 | a | - | 12D18C | Calls virtual slot +0x24 on the object at r0; if the result is nonzero, tail-calls virtual slot +0x28 on it with r1 = 0. |
| 00568B68 | 100 | a | - | 12D18C | Returns two floats: s0 from [r0+0x3C] and s1 from [r0+0x40], with sign and a scale chosen by the bits of byte [r0+0x47]. |
| 00568BD8 | 1520 | a | - | 12D18C | Layout pass over 2D elements: builds float quads from the 0x20-byte entries at [r4+0x7C], uses 0x3E183C (144 B, engine) for offsets and calls 0x3FF2A8 (784 B) for entry types 3 and 4; writes bit masks to [r4+0x64..0x67]. |
| 00569578 | 224 | a | - | 12D18C | Gets an object through 0x404550 (88 B), calls its slot +0x24, appends an entry (count at [r5+0x10] path) to the list at [sb+0x1C], then calls 0x3FE664 (612 B, engine) for each sub-entry. |
| 0056F468 | 40 | a | - | 12D18C | Copies 64 bytes from the constant at 0x6A8164 into r1 with 0x110D44 (C runtime copy) and returns r1+0x40. |
| 005807BC | 80 | a | - | 12D18C | Walks the circular list at [r0+4] (node base = node minus r5), calling the comparator r3 on each node with r1; returns the first matching node, or 0. |
| 00580844 | 12 | a | - | 580844 | Returns the word at [[r0+0x5C]+0x20]; no calls. |
| 005808BC | 36 | b | - | 2610A0 | Reads the system tick through svc 0x28 and stores its 64-bit difference from the 64-bit value at r1 into r0 (sdk/system timer). |
| 00580AE8 | 360 | a | - | 16E5A0 | Computes two floats from the element at r0 (type byte at +0x14, six cases) and writes them to r1 scaled by the floats at r2+4 and r2+8 (divides). |
| 00580C50 | 140 | a | - | 16E5A0 | Computes two float extents from the element at r0 (end minus start at +0xC/+4 and +0x10/+8) into r1, then branches on the type byte at +0x14. |
| 00580CDC | 8 | a | - | 16E5A0 | Returns its second argument unchanged (mov r0, r1). |
| 00580CE4 | 116 | c | - | 16E5A0 | If global 0x715148 is set, computes a 4-float rect with 0x580AE8 and 0x580C50 and calls virtual slots +0xC and +0x10 of the object at global 0x715160; that object is not visible here. |
| 00580FEC | 36 | c | - | 16E5A0 | Calls 0x10E294 (16 B, sdk/system, not visible) on [r0+0x24] and returns 1 if it equals the word at [r0+0x20], else 0; what 0x10E294 does is not visible. |
| 00584CA8 | 32 | a | - | 272570 | Returns the address of field r2 of the 340-byte record r1 in the table at [[r0+0x20]], plus 0x24; no calls. |
| 0058FA5C | 68 | a | - | 16E5A0 | If r0 is nonzero, looks it up with 0x10E2A4 (268 B, engine) on the object at global 0x715210 and tail-calls that object's slot +0x1C with r1 = r0 when found. |
| 0058FAAC | 64 | a | - | 504C5C | Gets the object at global 0x715210 through 0x10DB90 (32 B, engine) and tail-calls its slot +0x18 with r1 = r0 and r2 = r1 argument. |
| 00590DEC | 220 | a | - | 2E2F78 | Float remainder-style helper: tests both inputs for zero and inf/NaN exponent bits, calls 0x691F88 (252 B) for the general case, and returns s0 minus a signed multiple of s1; the zero-divisor path calls 0x100986. |
| 005FF314 | 132 | b | G | 2E2F78 | GPU command-queue writer: appends a 28-byte command (type byte 0, then r0, r1, r2) to the buffer at [queue+0x18] for the queue at global 0x79CAB8+0x9C, under 0x3E3F00/0x3E3F10 (4 B, sdk/system); calls 0x60226C when the queue is current. |
| 005FF398 | 128 | b | G | 16E5A0 | GPU command-queue writer: appends a 28-byte command (type byte 0, then r1, r2, r3) to the queue at [r0+0x18], under 0x3E3F00/0x3E3F10; calls 0x60226C when the queue is current. |
| 005FF7F0 | 96 | b | G | 504C5C | Resets a GPU command-queue object at r0: clears its buffer of (count * 28) bytes with 0x110490 (84 B, C runtime clear) and zeroes its counters at +0x0C..+0x34. |
| 005FF938 | 116 | b | G | 504C5C | Initializes a GPU command-queue object at r0: clears its 0x44-byte struct with 0x110490, sets the capacity word at +0x2C to 0x300, stores its arguments, and clears the buffer of count * 28 bytes. |
| 00600614 | 16 | b | - | 2E2F78 | Returns the byte at 0x79CAB8+0x10 of the GPU queue singleton. |
| 00600624 | 16 | b | - | 16E5A0 | Returns the byte at 0x79CAB8+0x11 of the GPU queue singleton. |
| 00600634 | 44 | b | - | 16E5A0 | Returns 1 when r0 is the current queue at [0x79CAB8+0xA0] and its byte +0x11 is set, else 0. |
| 00601390 | 96 | b | G | 16E5A0 | Makes the queue at [0x79CAB8+0x9C] current (store at +0xA0) when byte +0x11 is clear and entries are pending; when its word +0x2C is 0x300 it flushes through 0x60226C under 0x3E3F00/0x3E3F10. |
| 006013F0 | 96 | b | G | 16E5A0 | Makes r0 the current GPU queue when byte +0x11 is clear and entries are pending; when its word +0x2C is 0x300 it flushes through 0x60226C under 0x3E3F00/0x3E3F10. |
| 00601600 | 88 | b | G | 16E5A0 | If a current queue is set, under 0x3E3F00/0x3E3F10 writes byte 1 into its buffer at [+0x18] (a fixed offset of -0x19 plus entry * 28) and sets byte +0x18 of the singleton. |
| 0060191C | 4 | b | - | 16E5A0 | Tail-calls 0x3E3C88 (40 B, sdk/system); what that SDK call does is not visible here. |
| 00601920 | 20 | b | - | 16E5A0 | Calls 0x3E32EC (128 B, sdk/system) with a stack word of 1; the SDK function's purpose is not visible here. |
| 00601954 | 32 | b | - | 16E5A0 | Forwards five argument words to 0x3E3AFC (108 B, sdk/system), called from the GPU queue flush; the SDK function's purpose is not visible here. |
| 00601974 | 32 | b | - | 16E5A0 | Forwards six argument words to 0x3E356C (112 B, sdk/system), called from the GPU queue flush; the SDK function's purpose is not visible here. |
| 00601994 | 32 | b | - | 16E5A0 | Forwards six argument words to 0x3E36E0 (100 B, sdk/system), called from the GPU queue flush; the SDK function's purpose is not visible here. |
| 0060226C | 612 | b | G | 16E5A0 | GPU command-queue flush: walks the current queue at [0x79CAB8+0xA0] (28-byte entries with type bytes 0 to 5) and hands each to 0x601920, 0x3E3610, 0x601954, 0x601974 or 0x601994; sets [0x79CAB8+0x18] when an entry's flag byte is 1. |
| 0065EDC8 | 324 | a | - | 12DF9C | Enemies-subsystem state change: calls the handler from the table at [r4+0x20] for the current id at [r4+4] (blx), stores the new id, rebuilds the entry at [r4+0xC] and calls 0x10BEB4 (16 B, graphics-code, not visible). |
| 00687F18 | 460 | a | - | 4AE0E0 | Tree insert and rebalance for a keyed map: compares keys through 0x69190C (204 B), relinks the nodes at +4 and +8, sets the colour byte at +0xC and calls the node's vtable slot +8 when a node is unlinked. |
| 00689578 | 108 | a | - | 503A8C | String-buffer constructor: stores vtable 0x6F6F84 at [r0], makes an 0x80-byte buffer at [r0+8] with its pointer at [r0+4], clears it, and calls 0x111A20 (68 B, C runtime). |
| 006896BC | 108 | a | - | 1B8DCC | String-buffer constructor: stores vtable 0x6F6FC0 at [r0], makes a 0x20-byte buffer at [r0+8] with its pointer at [r0+4], clears it, and calls 0x111A20 (68 B, C runtime). |
| 00689794 | 108 | a | - | 2E2F78 | String-buffer constructor: stores vtable 0x6F6FE8 at [r0], makes a 0x40-byte buffer at [r0+8] with its pointer at [r0+4], clears it, and calls 0x111A20 (68 B, C runtime). |
| 00689894 | 148 | a | - | 272570 | Copies a string from the source object at r1 (virtual slot +8 calls) into a buffer of r2 bytes, scanning for its NUL up to 0x40000 when r2 is negative, through 0x10E3C4 (352 B, C runtime), then writes the terminator. |
| 0069149C | 196 | a | - | 4AE0E0 | Looks up a string key (r2) in the node tree at r1, comparing keys with virtual slot +8 calls and walking the +4 and +8 links; returns the matching node or 0. |
| 0069190C | 204 | a | - | 4AE0E0 | Compares two strings (signed bytes, up to 0x40000 characters) through virtual slot +8 calls and returns -1, 0 or 1 by the first difference. |
| 00691F88 | 252 | a | - | 2E2F78 | Soft-float remainder on raw IEEE single bits (sign, exponent and mantissa shifts, clz normalization); special values go to 0x692084 (44 B). |
| 00692084 | 44 | a | - | 2E2F78 | Special-case tail of 0x691F88: calls 0x114D80 (160 B, C runtime, not visible), then returns r0, 0 or the quiet NaN 0x7FC00000 by the NaN and zero tests on the operand bits. |

## The start-up's next stops (ALBW-268)

Written 2026-12-21, at 0f8560e2. A survey, nothing ported: where the start-up goes after the port's stops, in what
order, and what each step needs.

### How it was measured

Two ways, which agree where both reach:

- **The program itself.** `albw_native`, headless with a scratch write folder and the player's dump, stops first at
  `0x0016B550` (exit 90, "the original's function at 0x0016B550 is not ported yet"), inside TaskRender's prepare.
- **The original in the test harness.** The start-up's operations of `startup_root_prepare` (`run`, the libraries
  answering as there, then `door`) on `startup_run._Original`, with the port's stops cleared (`NOT_PORTED` and
  `startup_render.STOPS`) and a hook on each function of interest recording the first time it runs, with its caller.
  Run as the harness has it, the original faults at `0x0026F384`, inside `0x0016B550`'s own tree. The cause is
  the harness's, not the game's: the static initializer `0x005C3F70` fills the table at `0x0070BA58` (sixteen 12-byte
  entries: a string object at +4, its text at +8) that `0x0026F2F4` reads, and the harness runs only the few static
  initializers main needs. The game's init array (`0x006FD2C0` to `0x006FE5F8`, 1,230 entries, each an offset from
  its own place) was found from that one, and with every entry run first (two, `0x005A39C8` and `0x005F30B8`, stop at
  system calls the harness doesn't answer, 0x27 at `0x00115F14` and 0x13 at `0x00115EFC`, and were left there) the original runs to the frame.

### The order (the original, every static initializer run)

1. **TaskRender's prepare goes on** (`0x0014BDE0`, its calls from `0x0014BF28` to `0x0014C084`, none of them
   conditional): `0x0016B550`, `0x0050450C`, `0x002C2574`, (`0x001E06D0`, ported), `0x002610A0`, `0x001B8DCC`,
   `0x002C3034`, `0x004AE0E0`, `0x0013B418`, `0x0013B020`, `0x004AB4D0`, `0x001664CC`, `0x00503BE4`, `0x00503A8C`,
   `0x0012DF9C`, `0x0012D18C`, `0x004C8E10`, `0x004C870C`, (`0x003239BC`, `0x0010B954`, ported), `0x0014A250` and the
   faders' maker `0x0014A168`. The last call, `0x0010983C` at `0x0014C0A4`, is skipped when r6 is 1.
2. **TaskRender's enter** (`0x0014B768`, from the task manager at `0x0049DB34`).
3. **The root prepare's end** (`0x0049F838` on, ported).
4. **The root task's base slots**, from `0x0049F7EC` to `0x0049F824`: attachCalc `0x0049B800`, attachDraw
   `0x0049B88C`, pauseCalc `0x0049B968`, pauseDraw `0x0049B9D0`.
5. **The root task's enter** (`0x004ECA20`, ported) and its first call, **the first scene** `0x0014ADB4`. It needs
   the faders of step 1: with TaskRender cut ('rpskip') the original faults in it at `0x0014A368`.
6. **The game's frame** `0x00322460` (the loop's slot +0x64, from `0x0049AD88`), and in it, through the method
   tree (`0x00490BFC`), **TaskRender's calc** (slot +0x58, `0x0014B610`).
7. The original then faults at `0x003E2884` in `0x003E27CC` (camera code under `0x001312BC`, from `0x0048E9E4`). It
   reads a byte at `0x1FF81084` in the 3DS's shared page, next to the 3D slider at `0x1FF81080`. The harness maps
   only the page at `0x1FF80000`, so this is where the measuring stops.

**Not reached on this boot**, so not cut here: the root task's slot +0x58 (`0x004EC9F8`, now ported: "The root task's step"),
its detach slots
(`0x0049B918`, `0x0049B920`) and +0x50 (`0x0049B928`), TaskRender's +0x44 (`0x0048FDA4`) and its other slots
(`0x0048FC48`, `0x0010EE50`, `0x0049FDD4`, `0x0014B788`, `0x0014C804`), the Task base's (`0x0048D960`, `0x0048D9C8`,
`0x0048E0B0`, `0x0048DCD0`), `0x0049F6F4`, a request's listening slots (`0x0049D304`) and the 'any' device's slots.
The root's slot +0x58 runs later in the same frame, after TaskRender's calc.

### The static initializers each step reads

Found by running every initializer with a write hook (which one last wrote each byte of `0x00600000` to
`0x00800000`), then the boot with a read hook, noting the first read of each initializer's bytes after each step
starts. The ones read from `0x0016B550` on, none of which the harness runs now:

| step | initializer | read first at | what it fills |
|---|---|---|---|
| `0x0026F2F4` (B, the lights' set-up from the file, in `0x0016B550`) | `0x005C3F70` | `0x0026F380` | the table at `0x0070BA58` |
| `0x002610A0` | about 120, from `0x0059352C` to `0x005FE680` | `0x0019B058` (one at `0x0019B218`) | one word each from `0x00727C28` to `0x00728624` (the 0x280 entries the loop walks; what they are is not checked) |
| `0x001B8DCC` | `0x005CDBA8` | `0x001B92F8` | the table at `0x0074F7E8` (8-byte entries) |
| `0x002C3034` | `0x005CDB6C` | `0x002C333C` | `0x0070BBF0` |
| `0x004AB4D0` | `0x005C25FC`, `0x005E6138` | `0x004A0BDC`, `0x00330448` | `0x0079DCB8`; the table at `0x0074FAD0` |
| `0x00503A8C` | `0x005A123C` | `0x00503CC0` | `0x0074F5D4` |
| `0x0012D18C` | `0x005A5A38`, `0x005E4354`, `0x0059F778`, `0x005AEB54`, `0x005ECE88` | `0x0012D700`, `0x001673E8`, `0x00167630` | `0x0070B808`, `0x00713BA0`, `0x00714C8C`, `0x00714C94`, `0x007135E0` |
| `0x004C870C` | `0x0059A5F8` | `0x004C8944` | `0x00735DE4` |
| `0x0014A168` | `0x005A7CEC`, `0x005EAE58`, `0x005EF9A4` | `0x0014A1D0`, `0x001673E8` | the faders' table `0x00796774`; `0x00713D50`, `0x00714208` |
| `0x00322460` | `0x005F00A8` | `0x00493D9C` | `0x007A3AB8` |

Each story below adds its initializers to the harness's memory as the 3DS loads it (as `0x005C4138` was) and gives
our side the same data.

### The trees, and the stories proposed

Direct calls (`bl`) from each entry, stopping at ported functions, each unported function counted under the first
story to reach it; sizes are bytes to the next function (docs/port-inventory.tsv), the class its subsystem column
("unknown" for most). Calls through vtables and function pointers are not followed, so the frame's own tree (4.1 KB
with the root's slots) leaves out what it reaches through the task manager.

| story | KB | fns | entries | for players | the test that reaches it | first |
|---|---|---|---|---|---|---|
| A | 5.21 | 16 | `0x0016B550`, `0x0016C9B0`, `0x003F9B70`, `0x003FA02C`, `0x003FA6B0` | the game's lights are made at start-up: the light singleton (`0x0070BB18`, 0xFAC bytes), its arrays and GPU buffers, `World/Environment/LightSet` and `cmn_eflight.bch` | startup_root_prepare's whole prepare and startup_main_loop's door, to the next stop (`0x0026FCE8`), and a new render test after `rasset` | `0x005C3F70` in the harness |
| B | 3.93 | 11 | `0x0026FCE8`, `0x0026F2F4` and their trees, with the Sleep state's enter `0x0026F78C` and the fade `0x002FF068` (reached through the state table, not by `bl`) | the lights' table filled from the light set | the same, to `0x0050450C` | A |
| C | 7.50 | 27 | `0x0050450C`, `0x002C2574`, `0x002610A0`, `0x001B8DCC` | the next four start-up singletons, the 0x280-entry loop and its table | the same, to `0x002C3034` | B; the 120 initializers and `0x005CDBA8` |
| D | 7.73 | 40 | `0x002C3034`, `0x004AE0E0` | the message files' reader (`0x004AF18C`, "%s.msbf") and its singleton (`0x0070D7D0`) | the same, to `0x0013B418` | C; `0x005CDB6C` |
| E | 5.11 | 25 | `0x0013B418`, `0x0013B020`, `0x004AB4D0`, `0x001664CC`, `0x00503BE4` | the table at `0x0076F090`, `0x004AB4D0`'s singleton (`0x0070BD68`) and `0x00503BE4`'s (`0x0070B898`) | the same, to `0x00503A8C` | D; `0x005C25FC`, `0x005E6138` |
| F | 6.24 | 28 | `0x00503A8C`, `0x0012DF9C` | the "World" resource from the boot record, and `0x0012DF9C`'s singleton (`0x0070B800`) | the same, to `0x0012D18C` | E; `0x005A123C` |
| G | 7.47 | 29 | `0x0012D18C`, `0x004C8E10` | the game-UI object | the same, to `0x004C870C` | F; five initializers |
| H | 6.08 | 21 | `0x004C870C`, `0x0014A250`, `0x0014A168`, `0x0014B768` | the screen faders (15, from the table at `0x00796774`) and TaskRender's enter: the render task's prepare runs to its end | the same, to the root's attach (`0x0049B800`) | G; four initializers |
| I | 4.11 | 39 | `0x0049B800`, `0x0049B88C`, `0x0049B968`, `0x0049B9D0`, `0x0049B918`, `0x0049B920`, `0x0049B928`, `0x0014ADB4`, `0x00322460` | the root task attached and unpaused, the first scene asked for, and the game's frame: the start-up's first frame | startup_main_loop's door, to the lights in TaskRender's calc (`0x0016AAAC`, since K1) | H; `0x005F00A8` |
| J | survey | | `0x0014B610` (72 KB unported by direct calls, 179 functions; `0x001312BC` alone 48 KB) | TaskRender's calc, cut into stories, and the 3D slider read (`0x1FF81080`, `0x1FF81084`) answered by the platform layer | — | I |

A to I come to 53.4 KB. Every class here is game or sead code read from the subsystem column; the GPU buffer
set-up under `0x003F9B70` (`0x00561E28` to `0x00563918`, `0x003CBC1C` to `0x003CD350`) writes PICA200 command
records, which the earlier render stories ported the same way (docs/render-task.md). Platform work: none in A to I
beyond what the ported GPU and heap layers already answer (not checked function by function); J has the shared page.

### The table

B's first count (5.01 KB, 26 functions) also took the state logger `0x0010BEB4` and the 16 functions under it
(`0x0010DBBC`, `0x0010F958` to `0x001118B8`; 2.25 KB with the logger): `changeState` reaches the logger only when the state machine's
+0x10 is set, and nothing the start-up runs sets it (the machine's constructor `0x0010A794` clears it at
`0x0010A7B4`; the light's constructor stores to its +0x1C once, at `0x0026FF98`, the exit table's slot; upstream's
329 files that name it assign it nowhere). Whether later game code sets it is not checked. Those 17 are left out of
B, and the Sleep state's two functions, reached through the state table, are counted in.

| story | address | bytes | subsystem | entry it is reached from |
|---|---|---|---|---|
| A | 0016B550 | 104 | unknown | 0016B550 |
| A | 0016C9B0 | 1264 | unknown | 0016B550 |
| A | 003FA02C | 132 | unknown | 0016B550 |
| A | 003F9B70 | 1212 | unknown | 0016B550 |
| A | 003FA4EC | 396 | unknown | 0016B550 |
| A | 003E2134 | 128 | engine | 0016B550 |
| A | 003CBCDC | 256 | sdk/system | 0016B550 |
| A | 003CD350 | 56 | sdk/system | 0016B550 |
| A | 003CBC1C | 88 | sdk/system | 0016B550 |
| A | 00563918 | 324 | unknown | 0016B550 |
| A | 00561F74 | 124 | unknown | 0016B550 |
| A | 00561FF0 | 112 | unknown | 0016B550 |
| A | 00562530 | 400 | unknown | 0016B550 |
| A | 00562430 | 88 | unknown | 0016B550 |
| A | 00561E28 | 140 | unknown | 0016B550 |
| A | 003FA6B0 | 508 | unknown | 0016B550 |
| B | 0026FCE8 | 960 | unknown | 0026FCE8 |
| B | 00270DFC | 60 | unknown | 0026FCE8 |
| B | 0026F2F4 | 484 | unknown | 0026F2F4 |
| B | 00270C14 | 240 | unknown | 0026F2F4 |
| B | 003FD1EC | 376 | unknown | 0026F2F4 |
| B | 0010FBAC | 188 | crt/runtime | 0026F2F4 |
| B | 002FF488 | 56 | unknown | 0026F2F4 |
| B | 00270B6C | 140 | unknown | 0026F2F4 |
| B | 00660BA4 | 324 | enemies | 0026F2F4 |
| B | 0026F78C | 144 | unknown | 0026F2F4 (the state table) |
| B | 002FF068 | 1056 | unknown | 0026F2F4 (the state table) |
| C | 0050450C | 104 | unknown | 0050450C |
| C | 00504698 | 364 | unknown | 0050450C |
| C | 00498564 | 192 | graphics-code | 0050450C |
| C | 00115224 | 16 | engine | 0050450C |
| C | 002C2574 | 104 | unknown | 002C2574 |
| C | 002C2610 | 1676 | unknown | 002C2574 |
| C | 003CBF44 | 236 | sdk/system | 002C2574 |
| C | 003CBA44 | 160 | sdk/system | 002C2574 |
| C | 00562F64 | 356 | unknown | 002C2574 |
| C | 002610A0 | 108 | unknown | 002610A0 |
| C | 0010DA24 | 24 | sdk/system | 002610A0 |
| C | 002E0168 | 24 | unknown | 002610A0 |
| C | 0019B04C | 24 | unknown | 002610A0 |
| C | 0019B064 | 1136 | unknown | 002610A0 |
| C | 002E0150 | 24 | unknown | 002610A0 |
| C | 002E01AC | 24 | unknown | 002610A0 |
| C | 005808BC | 36 | sdk/system | 002610A0 |
| C | 001B8DCC | 272 | unknown | 001B8DCC |
| C | 001B8EDC | 1176 | unknown | 001B8DCC |
| C | 006896BC | 108 | engine | 001B8DCC |
| C | 00111A20 | 68 | crt/runtime | 001B8DCC |
| C | 002C2D00 | 648 | unknown | 001B8DCC |
| C | 00522E7C | 200 | unknown | 001B8DCC |
| C | 00522E1C | 96 | unknown | 001B8DCC |
| C | 002C4098 | 60 | unknown | 001B8DCC |
| C | 004D0134 | 96 | unknown | 001B8DCC |
| C | 005189DC | 352 | unknown | 001B8DCC |
| D | 002C3034 | 100 | unknown | 002C3034 |
| D | 002C3304 | 408 | unknown | 002C3034 |
| D | 003CB2E0 | 12 | sdk/system | 002C3034 |
| D | 004AE0E0 | 100 | unknown | 004AE0E0 |
| D | 004AF18C | 276 | unknown | 004AE0E0 |
| D | 004ADEDC | 264 | unknown | 004AE0E0 |
| D | 00490724 | 588 | engine | 004AE0E0 |
| D | 0011F054 | 16 | engine | 004AE0E0 |
| D | 0011EED0 | 388 | unknown | 004AE0E0 |
| D | 0011F1D8 | 16 | unknown | 004AE0E0 |
| D | 0011F064 | 260 | unknown | 004AE0E0 |
| D | 0011F2BC | 104 | unknown | 004AE0E0 |
| D | 0011F1E8 | 144 | unknown | 004AE0E0 |
| D | 0011E824 | 28 | engine | 004AE0E0 |
| D | 0011E7CC | 88 | engine | 004AE0E0 |
| D | 0011EB24 | 28 | engine | 004AE0E0 |
| D | 0011EAE8 | 60 | engine | 004AE0E0 |
| D | 0011EA68 | 60 | engine | 004AE0E0 |
| D | 0011E9A4 | 72 | engine | 004AE0E0 |
| D | 0011E728 | 72 | engine | 004AE0E0 |
| D | 0011E694 | 28 | engine | 004AE0E0 |
| D | 0011E6EC | 60 | engine | 004AE0E0 |
| D | 0011E6B0 | 60 | engine | 004AE0E0 |
| D | 0011E87C | 28 | engine | 004AE0E0 |
| D | 004AE144 | 924 | unknown | 004AE0E0 |
| D | 00689794 | 108 | unknown | 004AE0E0 |
| D | 004AF390 | 32 | unknown | 004AE0E0 |
| D | 004AF2A0 | 240 | unknown | 004AE0E0 |
| D | 00490988 | 120 | engine | 004AE0E0 |
| D | 0011EE2C | 164 | unknown | 004AE0E0 |
| D | 0011EC80 | 28 | unknown | 004AE0E0 |
| D | 0011E674 | 32 | engine | 004AE0E0 |
| D | 0011F188 | 16 | engine | 004AE0E0 |
| D | 004AF3B0 | 20 | unknown | 004AE0E0 |
| D | 0058FA5C | 68 | unknown | 004AE0E0 |
| D | 00687F18 | 460 | unknown | 004AE0E0 |
| D | 0069190C | 204 | unknown | 004AE0E0 |
| D | 0069149C | 196 | unknown | 004AE0E0 |
| D | 004AE81C | 2020 | unknown | 004AE0E0 |
| D | 001164A8 | 28 | crt/runtime | 004AE0E0 |
| E | 0013B418 | 100 | unknown | 0013B418 |
| E | 0013B020 | 1016 | unknown | 0013B020 |
| E | 00421244 | 24 | unknown | 0013B020 |
| E | 00420308 | 216 | unknown | 0013B020 |
| E | 00420EE0 | 28 | unknown | 0013B020 |
| E | 0042128C | 80 | unknown | 0013B020 |
| E | 00420F0C | 424 | unknown | 0013B020 |
| E | 003E6600 | 128 | engine | 0013B020 |
| E | 004210B4 | 400 | unknown | 0013B020 |
| E | 0042021C | 192 | unknown | 0013B020 |
| E | 004201B8 | 100 | unknown | 0013B020 |
| E | 004AB4D0 | 120 | unknown | 004AB4D0 |
| E | 003303D4 | 716 | unknown | 004AB4D0 |
| E | 004A0AFC | 272 | unknown | 004AB4D0 |
| E | 004945FC | 168 | engine | 004AB4D0 |
| E | 0048AB38 | 32 | unknown | 004AB4D0 |
| E | 00494CF8 | 260 | engine | 004AB4D0 |
| E | 004A0988 | 60 | unknown | 004AB4D0 |
| E | 004A09C4 | 228 | unknown | 004AB4D0 |
| E | 0048D854 | 100 | unknown | 004AB4D0 |
| E | 001664CC | 160 | unknown | 001664CC |
| E | 00503BE4 | 100 | unknown | 00503BE4 |
| E | 00503E54 | 252 | unknown | 00503BE4 |
| E | 003FE194 | 16 | engine | 00503BE4 |
| E | 003FE044 | 44 | unknown | 00503BE4 |
| F | 00503A8C | 336 | unknown | 00503A8C |
| F | 0048B8B8 | 220 | unknown | 00503A8C |
| F | 003FD6D8 | 28 | unknown | 00503A8C |
| F | 00404350 | 16 | unknown | 00503A8C |
| F | 003FDFF4 | 80 | unknown | 00503A8C |
| F | 0041F33C | 132 | unknown | 00503A8C |
| F | 00404478 | 36 | unknown | 00503A8C |
| F | 00420574 | 48 | unknown | 00503A8C |
| F | 004205A4 | 1784 | unknown | 00503A8C |
| F | 003E6A30 | 44 | engine | 00503A8C |
| F | 003E35DC | 4 | sdk/system | 00503A8C |
| F | 003E6A04 | 44 | engine | 00503A8C |
| F | 001163A0 | 136 | crt/runtime | 00503A8C |
| F | 003E6A5C | 52 | engine | 00503A8C |
| F | 00503CA4 | 432 | unknown | 00503A8C |
| F | 00689578 | 108 | engine | 00503A8C |
| F | 0012DF9C | 112 | game-ui | 0012DF9C |
| F | 0012EEE8 | 328 | unknown | 0012DF9C |
| F | 00403FCC | 24 | unknown | 0012DF9C |
| F | 00420110 | 124 | unknown | 0012DF9C |
| F | 00405F20 | 448 | unknown | 0012DF9C |
| F | 0026E134 | 124 | unknown | 0012DF9C |
| F | 004B9A10 | 136 | unknown | 0012DF9C |
| F | 001B6E04 | 80 | unknown | 0012DF9C |
| F | 00232540 | 44 | unknown | 0012DF9C |
| F | 0012C9C4 | 64 | game-ui | 0012DF9C |
| F | 00231EE4 | 1084 | game-ui | 0012DF9C |
| F | 0065EDC8 | 324 | enemies | 0012DF9C |
| G | 0012D18C | 1024 | game-ui | 0012D18C |
| G | 00400A64 | 80 | unknown | 0012D18C |
| G | 0041E7C4 | 124 | unknown | 0012D18C |
| G | 00561C34 | 500 | unknown | 0012D18C |
| G | 00562060 | 544 | unknown | 0012D18C |
| G | 0012D58C | 848 | game-ui | 0012D18C |
| G | 004388EC | 160 | game-ui | 0012D18C |
| G | 0016739C | 52 | game-ui | 0012D18C |
| G | 00168434 | 132 | unknown | 0012D18C |
| G | 0016773C | 144 | unknown | 0012D18C |
| G | 00166C20 | 1216 | unknown | 0012D18C |
| G | 003FD888 | 164 | unknown | 0012D18C |
| G | 005689D8 | 16 | unknown | 0012D18C |
| G | 005807BC | 80 | unknown | 0012D18C |
| G | 005689E8 | 20 | unknown | 0012D18C |
| G | 003FDF90 | 100 | unknown | 0012D18C |
| G | 005689B4 | 16 | unknown | 0012D18C |
| G | 005689C4 | 20 | unknown | 0012D18C |
| G | 00407538 | 592 | unknown | 0012D18C |
| G | 001B6E54 | 184 | unknown | 0012D18C |
| G | 00569578 | 224 | unknown | 0012D18C |
| G | 00404550 | 88 | unknown | 0012D18C |
| G | 003FF044 | 68 | engine | 0012D18C |
| G | 003FE664 | 612 | engine | 0012D18C |
| G | 003FDD84 | 60 | unknown | 0012D18C |
| G | 004B9958 | 40 | unknown | 0012D18C |
| G | 0012ED04 | 52 | unknown | 0012D18C |
| G | 0044578C | 296 | game-ui | 0012D18C |
| G | 004C8E10 | 192 | unknown | 004C8E10 |
| H | 004C870C | 1008 | unknown | 004C870C |
| H | 004A3B28 | 208 | unknown | 004C870C |
| H | 004A2704 | 68 | unknown | 004C870C |
| H | 004A261C | 52 | unknown | 004C870C |
| H | 004A25E4 | 56 | unknown | 004C870C |
| H | 004A6C98 | 52 | unknown | 004C870C |
| H | 004B070C | 16 | unknown | 004C870C |
| H | 004A6C60 | 56 | unknown | 004C870C |
| H | 00120024 | 1684 | enemies | 004C870C |
| H | 004A7548 | 184 | unknown | 004C870C |
| H | 004A6D24 | 68 | unknown | 004C870C |
| H | 0014A250 | 192 | unknown | 0014A250 |
| H | 0014A168 | 156 | unknown | 0014A168 |
| H | 0049D4A8 | 716 | engine | 0014A168 |
| H | 0049DA04 | 472 | engine | 0014A168 |
| H | 0048B7E4 | 48 | unknown | 0014A168 |
| H | 0049F6F4 | 60 | engine | 0014A168 |
| H | 0048BAF4 | 60 | unknown | 0014A168 |
| H | 0014B768 | 32 | unknown | 0014B768 |
| H | 00132384 | 852 | unknown | 0014B768 |
| H | 0026EC7C | 188 | unknown | 0014B768 |
| I | 0049B800 | 140 | engine | 0049B800 |
| I | 00580850 | 16 | unknown | 0049B800 |
| I | 00490A18 | 160 | engine | 0049B800 |
| I | 0049FB60 | 100 | engine | 0049B800 |
| I | 0049FBC4 | 96 | engine | 0049B800 |
| I | 0049F9B0 | 24 | engine | 0049B800 |
| I | 0049B88C | 140 | engine | 0049B88C |
| I | 00490AB8 | 160 | engine | 0049B88C |
| I | 0049FC24 | 64 | engine | 0049B88C |
| I | 0049B968 | 104 | engine | 0049B968 |
| I | 0049B9D0 | 104 | engine | 0049B9D0 |
| I | 0049B918 | 8 | engine | 0049B918 |
| I | 0049B920 | 8 | engine | 0049B920 |
| I | 0049B928 | 56 | engine | 0049B928 |
| I | 0014ADB4 | 104 | unknown | 0014ADB4 |
| I | 0014A354 | 132 | unknown | 0014ADB4 |
| I | 0049DBDC | 100 | engine | 0014ADB4 |
| I | 0048D9D0 | 228 | engine | 0014ADB4 |
| I | 0049DC40 | 500 | engine | 0014ADB4 |
| I | 0049F8C4 | 44 | engine | 0014ADB4 |
| I | 00322460 | 316 | engine | 00322460 |
| I | 00601390 | 96 | unknown | 00322460 |
| I | 003E3F00 | 4 | sdk/system | 00322460 |
| I | 0060226C | 612 | unknown | 00322460 |
| I | 00601920 | 20 | unknown | 00322460 |
| I | 003E32EC | 128 | sdk/system | 00322460 |
| I | 0010AF08 | 16 | sdk/system | 00322460 |
| I | 003E33E0 | 248 | sdk/system | 00322460 |
| I | 0010AF18 | 12 | sdk/system | 00322460 |
| I | 003E3DD8 | 40 | sdk/system | 00322460 |
| I | 003E3610 | 4 | sdk/system | 00322460 |
| I | 00601974 | 32 | unknown | 00322460 |
| I | 003E356C | 112 | sdk/system | 00322460 |
| I | 00601954 | 32 | unknown | 00322460 |
| I | 003E3AFC | 108 | sdk/system | 00322460 |
| I | 00601994 | 32 | unknown | 00322460 |
| I | 003E36E0 | 100 | sdk/system | 00322460 |
| I | 003E3F10 | 4 | sdk/system | 00322460 |
| I | 00104914 | 4 | sdk/system | 00322460 |

## Start-up C (ALBW-271)

The render task's prepare from `0x0014BF2C` to `0x0014BF9C`: the camera holder (`0x0050450C`), its +0x10 pointed at the
light singleton's +0x10, the shader holder (`0x002C2574`), "ActorCommon.szs" mounted as boot record 2 (`0x0014BF78`),
group 0's actor model files loaded (`0x002610A0`), then `0x001B8DCC` and `0x002C3034`. docs/render-task.md, "After
the asset singleton", has the pieces; docs/actors.md the names, profiles and loads.

### What the actors' loads cost the tests

Group 0's load is 81 .bch files, and in the startup tests it costs a few seconds a case. Measured on
startup_world_singletons, wall-clock, with only the cases changed:

| Cases | Time |
|---|---|
| one: the render task's set-up (render manager, region archive) | 65.0 s |
| two of those | 78.8 s |
| two with the default files and ActorCommon.szs mounted as well | 101.6 s |
| two with group 0's loads as well | 106.7 s |

So about 51 s is the run's own cost before any case (what it is made of is not checked). A case of the render set-up
costs about 14 s, mounting the default files and ActorCommon.szs about 11 s more, and the 81 loads about 2.6 s more.
Cases that run the whole prepare or go through the door need no limit on this account.

## Start-up F1 (ALBW-274): the layout singleton's set-up

The survey's row F named `0x00503A8C` "the World resource from the boot record". It followed direct calls only: read
with its indirect calls and run in the original, `0x00503A8C` is the set-up of start-up E's singleton at `0x0070B898`,
the layout system's archives (src/game/common/object_0070b898.cpp), and the "World" in it is only the archive name of
the one file it loads. The story was cut in three on 2026-12-21: F1 (this), F2 (ALBW-280: the archive factory's
resource, `0x006892D0` and its create `0x0023288C`) and F3 (ALBW-281: `0x0012DF9C` and the game-UI object).

What `0x00503A8C` does, in order:

- Registers the singleton's factory (+0x120) with the resource manager for ".arc" files (`0x0048B8B8`, sead's
  `ResourceMgr::registerFactory`: the extension copied, the factory moved to the end of the list, leaving the list it
  was in first).
- Gives the font code its allocator: the singleton's +0x16C (vtable `0x006F8128`, slot +0x08 `0x0058FAA0`, a block of
  the current heap) goes to both `0x00714C80` and `0x00714C84` (`0x003FD6D8`, `0x00404350`).
- Loads World/Shader/nwfont2_RectDrawerShader.shbin through the boot records (`0x001E1EDC`; slot 7, +0x36 0xC, +0x37
  and +0x38 1, so a new resource each time) and builds the font rectangle drawer at +0xF0 from it (`0x003FDFF4`,
  font_rect_drawer.cpp): one block from the font allocator (`0x00404478`) as large as `0x0041F33C` says, holding the
  GPU commands that load the shader (its code and operand descriptors in groups of 0x80, its constants, the vertex
  buffer's place, the entry point and the output map; `0x004205A4`), a 0x28-byte tail, and the vertices of 23
  rectangles of two triangles (0x8A0 bytes, flushed for the GPU). The drawer is built once: a second set-up skips it.
- Clears the 17 archive slots (+0x10) and asks for archive 2, Lyt_Common (`0x00503CA4`).

`0x00503CA4` (archive `i`) takes the name from the 17 at `0x0074F5C0` (`0x005A123C` makes them: Lyt_Boot,
Lyt_Collect, Lyt_Common, Lyt_Dark, Lyt_Demo, Lyt_Dungeon, Lyt_Ending, Lyt_Field, Lyt_Game, Lyt_Light, Lyt_Menu,
Lyt_Versus, Lyt_Obaba, Lyt_PowerUp, Lyt_Rental, Lyt_Stadium and an empty one). An empty name takes Lyt_Common's slot.
Otherwise "<name>.arc" is loaded from "/Archive" with the singleton's factory, aligned to 0x80, in the heap given (or
the current one), its resource kept in the slot, the resource's part at +0xB4 in the ring's entries, and the index
put at the ring's end while it has room. The factory's resource (`0x006892D0`, 0x9744 bytes) is F2's (below). The
ring's entry is the resource's address plus 0xB4, added whatever the load gave: a load that made nothing leaves the
word 0xB4.

The drawer's commands keep two quirks of the original's stack: the output map's arrays sit next to each other in the
frame, so an output of kind 8 to 0xF marks a register used (counted in the outputs), and an output in register 8
writes the first kinds' masks. A constant is packed as four 24-bit floats whatever its kind.

The test is startup_layout (tests/differential/test_layout_setup.py), with the ops 'rlyo', 'rlyt', 'rarc', 'rshb' and
'rlytn' (tests/objects/startup_render.py; our side render_ops.cpp and layout_image.h). The harness runs `0x005A123C`
at its reset. The game's own shader file is compared through the set-up; the drawer is also built from shader files
the test makes ('rshb'), drawing every count and output kind the commands tell apart.

## Start-up F2 (ALBW-280): the layout archive resource

The layout singleton's factory (+0x120) makes one resource per archive (`0x006892D0`): a 0x9744-byte block, cleared,
holding a named resource (sead's, its name at +0x24) and, at +0xB4, the archive's accessor (src/game/layout/):

- +0xB4 to +0x130, the accessor's base (`0x003FF260`; NintendoWare's ArcResourceAccessor): its own SARC reader at +0x04
  (`0x003FDD44`, 0x1C bytes; arc_extractor.cpp), the archive, a list of the fonts it knows by name, a second list
  nothing here adds to, and the root folder (64 bytes).
- +0x130, a tree of the textures it has loaded, by name (sead's FixedStrTreeMap, src/game/sead/str_tree_map.h, the
  one the message manager uses with smaller keys): 384 nodes of 0x64 bytes from +0x144, keys of up to 64 characters.

Its create (`0x0023288C`, the resource's slot +0x18) runs in the load's heap when one is given and:

1. Attaches the accessor to the file's bytes with the root "." (`0x003FF1AC`: the reader's set-up, `0x003FD9B4`,
   checks the SARC header, a little-endian byte-order mark, version 0x100, the SFAT and SFNT headers and that the
   names end before the data; refused, the accessor keeps no archive).
2. Registers the font holder's two fonts by their names (`0x003FDE0C`, `0x003FDE18`: a 0x90-byte link from the font
   allocator, `0x00404138`, put first in the list).
3. Walks every file of the archive with a second reader on its stack (`0x003FDC34`: an entry with no name is named by
   its hash in hexadecimal), and for each whose name holds "timg" anywhere adds a texture named by what follows its
   first five characters (`0x0026E810`): a 4-byte holder and a 0x14-byte texture info from the current heap, the
   texture "timg/<name>" loaded into the info (`0x003FE0B8` over `0x003FF0D8`, which finds the file by its hash,
   `0x003FDB08`, and its bytes, `0x003FD944`; `0x003FD738` reads the BFLIM's header at its end, walks its blocks,
   `0x003E6680`, for the last "imag" block, flushes the file for the GPU and keeps its size, format and physical
   address), then the info put in the tree under the name. With the tree full, a node of that name only takes the
   new info; a name already in the tree takes a fresh node and the old one goes back to the free list (its slot
   +0x08, `0x00687568`).

Lyt_Common holds 156 files: 90 textures, 53 animations and 13 layouts, so its tree has 90 nodes.

Quirks kept: the search compares a name's place in the names table plus its word number, not its byte offset, with
the data's start; a name whose hash is found but whose name is not, in the last entries of that hash, gives the
entry count rather than "not found", and the count then finds no file; the file count the walk reads is the SFAT's,
even when the reader refused the archive. The original's strcmp and strncmp (`0x0010FBAC`, `0x0011629C`) return
values whose size depends on their pointers' alignment; every caller here tests them only against 0, so the host's
answer them, as the host's vsnprintf answers the C runtime's (`0x0010013C` and the 14 functions under it). sead's
type check the load runs on the resource (`0x00520B98`) is C++'s dynamic_cast.

The test is startup_layout_archive (tests/differential/test_layout_setup.py): Lyt_Common and Lyt_Boot from the dump;
the whole set-up; textures added by name to Lyt_Common's tree, full and not ('rtex', 'rtmax'); and archives and
textures the test makes ('rcre': every check of the reader's set-up, names of one hash, unnamed entries, every
texture format, blocks before and after the image's, files that end inside their blocks, and the heap without room
for the resource, the fonts, a holder or an info). Every byte of the resource, its font links and its textures'
holders and infos is compared.

## Start-up E (ALBW-273)

The render task's prepare from `0x0014BFB4` to `0x0014BFF0`, decompiled by hand; the prepare's calls of them wait for
start-up D (the message files' reader), after which the start-up runs to `0x00503A8C`.

- **The font holder** (`0x0013B418`, 0x18 bytes at `0x0070D780`, src/game/graphics/font_holder) and its loader
  (`0x0013B020`). The first time the loader runs it fills a table of two rows at `0x0076F090` behind the guard at
  `0x0070D788`: no folder and `MessageFont.bffnt`, no folder and `HyliaFont.bffnt`. For each row with a name it loads
  the file from the region's `Font` folder (`"%s/Font"` over the engine's region, "US"), through the resource root
  (`0x001E1EDC`) into the task's heap at 0x80, makes a 0x50-byte font in that heap (nw::font's ResFont, `0x00421244`,
  and the file's name) and gives it the file (`0x00420F0C`, docs/fonts.md, "The game's own reader").
- **The pause menu's holder** (`0x004AB4D0`, 0x14 bytes at `0x0070BD68`, src/game/input/pause_menu) and its menu
  (`0x003303D4`, 0x1F4 bytes): an input (`0x004A0AFC`) with a controller wrapper following the first controller with
  six buttons (A, B and the + pad, `0x006A8A88`; the + pad repeating after 30 frames, every 5), the area it is drawn in
  (the top screen's viewport moved to x 155, a width of 90 and a height of 28, 138 from the screen's bottom: the
  static initializer `0x005E6138`'s rectangle at `0x0070BD58`), and one page, "Pause Menu", with two items, "Continue"
  and "Exit" (the texts at `0x0074FAD0`, from the same initializer). The menu is made but nothing in the start-up
  shows it; see docs/discoveries.md.
- **`0x001664CC`'s singleton** (0xA8 bytes at `0x0070B850`): a pair of zeros, an empty array of room for 32 pointers
  and two flags (1, 0).
- **`0x00503BE4`'s singleton** (0x170 bytes at `0x0070B898`, its constructor `0x00503E54`): a ring of 17 entries, the
  font rectangle drawer cleared (`0x003FE044`; its set-up is F1's, below), a resource factory not given to the
  resource manager, and the font allocator. Its archives' slots at +0x10 are left as the heap had them.

### The test

`startup_e_singletons` (tests/differential/test_startup.py; ops in tests/objects/startup_render.py and e_ops.h)
compares every block each one makes, byte for byte, with the static initializers the menu reads run first
(`0x005E6138`, `0x005C25FC` for the default view at `0x0079DBA0`, and `0x005EDD90` for the pointer not on the touch
panel that a controller wrapper copies, as startup_inputprep.py runs it): in heaps with and without room for each
block, page navigation (`0x004A09C4`) over pages of its own, and nw::font's reader on font files the test makes
itself (no game data): each kind with and without its links, a block no reader knows, no FINF, each header check
failing, and a converted file set again.

The font files are read whole into their block during the load (every byte written), so the test compares them whole,
with the conversion's words made from the offsets ours keeps (tests/objects/e_image.h).
## Start-up F3 (ALBW-281): the singleton at 0x0070B800 and its screen capture

After the layout singleton's set-up (F1), the prepare calls `0x0012DF9C` with no heap (`0x0014C008`). It makes the
singleton at `0x0070B800` once, 0x1850 bytes, in the current heap (src/game/common/object_0070b800.cpp): its singleton
disposer at +0x10 first (the heap given; the instance's disposer word is `0x0070B804`), then `0x0012EEE8`, which makes:

- +0x00: a disposer of the class's own (vtable `0x006C6370`) in the current heap.
- +0x20 and +0x77C: two of the font code's drawers (0x694 bytes, vtable `0x006EE410`), each `0x00403FCC` over
  `0x00420110`. `0x00420110` inlines the rectangle drawer's constructor (`0x003FE044`, F1's) at +4, then clears five
  bytes after it, four floats at +0x5FC and four words at +0x60C.
- +0x6B4: `0x00405F20` (vtable `0x006F021C`): a 4x4 identity and two 3x4 identities copied from the globals at
  `0x007AF2D4` and `0x007AF2A4`, each made the first time behind its guard word (`0x007270F8`, `0x007270F4`, through
  the C library's `0x00100174`). The second 3x4 copy checks the same guard as the first, so it never makes it again.
  The 3x4 identity is the one `0x003E2134` gives (the lights' and cameras'); the 4x4 one is also made by `0x003FA8AC`,
  not ported.
- +0xE10: a pointer array over 0x40 pointers after it; +0xF1C: two over 0xA0 pointers each (`0x00688BA4`).
- +0x1434: the capture's holder (0x90 bytes from the current heap, `0x0026E134`), null with no room.
- Arrays at +0x143C, +0x149C and +0x169C whose constructors do nothing (`0x0068B188`, `0x0068B18C`, `0x0068C550`).
- +0x155C: the console's stereo settings (`0x003E2E74`, `0x003E22D4`, as the cameras' StereoParams).
- +0x182C: three VRAM command lists (`0x00678708`), then three words cleared.

The holder `0x0026E134` builds on four constructors (`0x004B9A10`, `0x001B6E04`, `0x00232540`, `0x0012C9C4`), which
the inventory places with the game's interface code: flags at +0x18 (3, then 4, 0x180 and 4 more), the object's own
address at +0x10, a disposer at +0x38 in the current heap, two offset lists (+0x48, offset 4; +0x58, offset 0x18) and
halfwords and floats. Its +0x74 is the screen capture, 0x84 bytes from the current heap (`0x00231EE4`, vtable
`0x006D3B20`), null with no room. The capture has:

- A command list over a 0x80-byte buffer and four records, each from the current heap aligned to 0x10.
- A state machine of three states named cState_Sleep, cState_Capture and cState_Ready. Their handlers are the table at
  `0x0069C488`: Sleep's enter and per-frame handlers are the class's virtual slots +0x04 and +0x08 (`0x00231BFC` and
  `0x002319CC`, both empty), Capture's per-frame one is `0x002319D0`, and Ready's are slots +0x0C and
  +0x10 (`0x00231BF8`, `0x002319C8`, empty). None has an exit handler. The machine enters Sleep at once
  (`0x0065EDC8`, the same state change code as `0x00660BA4`), whose enter handler does nothing.

The survey's F counted 27 functions by direct calls. Run in the original, the singleton reaches 13 not ported before:
`0x0012DF9C`, `0x0012EEE8`, `0x00403FCC`, `0x00420110`, `0x00405F20`, `0x00688BA4`, `0x0026E134`, `0x004B9A10`,
`0x001B6E04`, `0x00232540`, `0x0012C9C4`, `0x00231EE4` and `0x0065EDC8`, 2.87 KB (2.55 KB without the state change, a partial row as `0x00660BA4` is). The C library's array constructor
(`0x00100118`) and guard (`0x00100174`) are C++'s own here, as in the stories before. The state change's logger
(`0x0010BEB4`) is not reached: nothing sets the logger.

Both `0x0012EEE8` and `0x0026E134` pass a register they never set as the second argument of the current heap's new
(`0x0010BAB4`), which ignores it.

The test is startup_game_ui (tests/differential/test_game_ui.py) with the op 'rgui' (tests/objects/startup_render.py;
our side render_ops.cpp and game_ui_image.h). The singleton is made alone, twice, after the 3x4 identity is made, and
with the heap's room cut before each of its blocks. With no room for the singleton, the original makes its disposer at
0x10 and faults there (`0x0010DA88`). With no room for the command list's records, the state tables or the names, the
original writes or reads through null (`0x001104A8`, `0x00231FAC`, `0x00231FE8`, `0x00232098`). Ours stops at each of
those instructions (FIX (A)).


## Start-up G-a (ALBW-275): the layout build

A layout file (`.bflyt`, from a layout archive's accessor) becomes a tree of panes through `Layout::build` (0x004045A8)
and its slot +0x38 (0x00404664). Ours is in `src/game/layout/`: `layout.cpp` (the build, groups, the control source,
the game layout's overrides), `pane.cpp` (panes, pictures and their texture coordinates, parts), `material.cpp`
(materials, their memory and texture maps) and `res_ptr.h` (a place in the archive, read bounded).

- **The blocks.** lyt1 gives the layout's size, name and parts size; txl1, fnl1 and mat1 are kept for the panes;
  cnt1 goes to the control creator's slot +0x08 when one is given (none of the game's own builds gives one: the only
  call, 0x0016753C, passes 0, and a part's layout passes its parent's); pan1, pic1, bnd1, prt1, txt1 and wnd1 make
  panes, each taking a usd1 block right after it as its user data; pas1 and pae1 go down and up a level; the first
  grp1 makes the group list and later ones at depth 1 make groups (grs1 and gre1 count the depth). A standalone usd1
  is skipped.
- **Pane kinds.** The game layout (vtable 0x006EE450, slot +0x3C 0x005037FC) makes its own part (0xC4 bytes) and its own
  text box (0x0012F4D4, over the base's 0x00405AE0; docs/text.md); everything else goes to the base (0x0040415C), the
  window (0x00405138) among it (G-a3, below). No base layout is ever made, so the base's text
  box and part paths and its part-layout build (0x00404360, ported, never called) are not reached.
- **Parts.** A prt1 pane loads `<name>.bflyt` through the same accessor (0x00404500) and builds it with the part's
  properties (40 bytes each: a name, two usage bytes and three offsets into the prt1 block for an override pane, user
  data and basic data) and a magnification of the part's size over the block's, times the block's own. The part
  layout's first pane is the part itself.
- **Materials.** Room for the maps, transforms, coordinate generators, alpha compare, blend modes, indirect, stages,
  projection maps and font shadow in one block (0x004060E0); the shader kind (+0x80) from the maps used and the stages'
  modes: no map 1, one map 2; two maps by stage 0's mode through the jump table at 0x00407388 (0, 4 and past 8: 3; 1: 4;
  2: 5; 3: 7; 5: 6; 6: 8; 7: 9; 8: 10); with a stage of mode 9 to 11, two maps 12 and three 13, or 14 when stage 1's
  mode is 11 (read even with one stage); three maps otherwise 0, or 11 when a stage's mode is not 0, 1, 2, 4 or 5.

### The test

`startup_layout_build` (tests/differential/test_layout_build.py) builds layouts read from the player's dump at run time
by name, with the op `rlay` (a game layout built from an archive slot's file, with or without a control creator), and
compares every written byte of every block made (tests/objects/layout_build_image.h). The dump never reaches a usd1
block before a text box or a window, and its two-map materials use stage modes 0, 1, 2 and 5 only, so the op `rpat`
changes the loaded file in memory on both sides, the changes worked out from the dump at run time: txt1 blocks (and,
before G-a3, wnd1 blocks) made pan1 blocks, a material's map count, stage count and modes. Nothing derived from the dump is committed.

## Start-up G-a3 (ALBW-285): the window pane

The base's pane factory (0x0040415C) makes a wnd1 block a window: 0xD8 bytes from the font allocator, then 0x00405138
(src/game/layout/pane.cpp, `Window`; docs/layout-raster.md, "Window constructor"). It builds the pane (0x00400254),
sets its four content colors to white (the array constructor with 0x003E6760) and its texture coordinates empty
(0x00407524), then reads from the part property's block when there is one, else its own: the kind and flags, the
content's texture coordinates (room for up to three, 0x004074A4), the inflation and frame sizes, the content's colors
and coordinates (0x004073FC), the content's material (0x004066B4, 0xA0 bytes), then room for the frames (8 bytes each)
and each frame's texture flip and material. Every allocation is the font allocator's first (0x00404138); with no room
for one the pointer is left null and the build goes on.

Traced with REA on Cm_SelectFrame, the window needs only 0x00405138 and the runtime's array constructor; its static
closure adds 0x00404138, ported before as `albw::font::allocateFirst`. The window's virtual
slots differ from the pane's in its type information (0x0056921C), its material count and materials (0x0056920C,
0x005691D4) and its material search (0x00405024, which animations use); none of these is reached by a build. Drawing a
window (the branch at 0x004008C8) is its own story.

No window in the dump has a nonzero inflation, kind 3, or a frame count other than 1 and 4 (251 windows in 68 layouts),
so startup_layout_build changes Cm_SelectFrame's window in memory for those ('wpat'), and builds five of the dump's
layouts with other kinds, frame counts, texture coordinates and a part whose property overrides a window
(Gm_MainSystemCollectB). The dump's layouts with windows before a text box now build them, where the test made them
plain panes before.

## Start-up G-b (ALBW-283): the interface object's set-up and its first two layouts

Right after making it (F3), the prepare sets up the singleton at `0x0070B800` with `0x0012D18C`
(src/game/common/object_0070b800.cpp, `Object70B800::setUp`). In order:

- Its node list (+0xE10) emptied, then two GPU memory objects (`0x002FEA9C`, 0x48 bytes each from the current heap,
  0x4000 and 0x18000 bytes of commands), each built even when there was no room for it (`0x002FE7B4`).
- Both drawers given the layout singleton's rect drawer (`0x00400A64`, which calls `0x0041E7C4`): its buffers' 13
  bytes each are copied only when the drawer has none yet, so a second set-up keeps the first's. The matrices' +0xAC
  points at that rect drawer, +0xC0 at the first drawer, and the byte at +0xC4 loses its bit 1 (a byte store); +0x44
  gets the 3x4 identity (behind its guard, which the constructor took already).
- A state block on the stack and three command lists, one per screen viewport (the top's at the render task's +0x1B0
  for the first two, the bottom's at +0x1B4 for the third): the viewport's commands, its scissor, the whole block's
  (`0x00561C34`, which calls `0x00561EB4`, `0x00562530`, `0x00562060` and `0x00562280`), padded with two zero words to
  16 bytes, then copied to a block of the current heap aligned to 0x10 (`0x0058FAAC`).
- Six 4x4 identities (+0x169C), then the cameras (`0x0012D58C`): a camera 1505.2083 units out (+0x181C) with its
  view (+0x143C) and a frustum (+0x149C); a second view (+0x146C) at 120 over the tangent of half the field of view
  (pi/4, from the static initializer `0x005A5A38`; +0x1820) with a perspective (+0x14DC).
- The screen's projection (+0x151C): a frustum of 320 by 240 at the first camera's distance, seen from a near plane of
  0.1, as far as twice that distance (`0x003E18CC`, mode 1), and its product with the first view (+0x179C).
- The HOME button's node (`0x004388EC`, 0x74 bytes) and, the first time only, the loading icon's (`0x0044578C`, 0x80
  bytes) after loading Lyt_Boot (`0x00503CA4` with 0), each put in the node list (`0x004B9958`, `0x0012ED04`, a
  shaker sort on the nodes' +0x0F) with an order of 0x10 and 8.

Each node makes a layout holder (`0x0016739C`, 0x74 bytes, `0x00168434`) and loads its layout through the layout
singleton's ring of archives (`0x001673D0`): Cm_HomeBtnB from Lyt_Common and Mn_LoadIconT from Lyt_Boot (the names
are static SafeStrings, `0x005E4354` and `0x005ECE88`). The ring (`0x00359344`, `0x003592C4`) is a common accessor
(vtable `0x006EFE98`) over the archives loaded, searched in load order. After the build, each pane under the root is
looked at: a game text box has its user data read and may get its message (docs/text.md, "Text boxes"), and a picture whose user name is "Localize" would get the texture of the player's language
(`0x001678B8`, not ported; no picture of these two layouts has it, and in the whole dump only 13 pictures do, in
Ed_EpilogueT, Gm_GameOverT, Gm_MGCommonText and Gm_SRCJudgeT).

Then the animations: room for one (HOME: InOut) or three (the loading icon: Loop, In and Out), 0x38 bytes each
(`0x0016773C`), and each bound (`0x00166C20`): "<layout>_<name>.bflan" found through the ring, its blocks read
(`0x003FD888`), a transform made in the layout (`0x00404550`, 0x24 bytes, `0x003FF044`) and given the contents
(`0x003FE2A8`: the textures the file names, found through the ring, and room for one link per content), then bound
to each group the file's tag names (`0x003FDF90`, `0x003FEF0C`): a pane's content to the group's pane of its name, a
material's to the first of the group's panes with a material of its name (`0x003FFF48`), if the material can take
every target of every part (`0x003FE664`). The checks there are per kind of part: a material color (FLMC) needs an
index under 8; a texture transform (FLTS) one under 3 and under the material's count; a texture pattern (FLTP) one of
the material's maps and every texture loaded; the indirect (FLIM), alpha test (FLAC) and font shadow (FLFS) parts need
the material to have them. Every part but FLTP needs a curve type of 2, FLTP 1. Kinds the code does not name pass.
An animation with shares (pah1) binds them (`0x00166CF4`, not ported; none of these files has any).

All 41 functions of the tree were traced in the original. 36 are ported in full here, and two in part,
each to a stop of ours where it goes on to code not ported: the
"Localize" picture's texture (`0x001677CC`) and the bind (`0x00166C20`) at shares. The GPU manager's allocator hook
(`0x0049663C`) is replaced: ours calls the graphics allocator through its interface, and the C library's array constructor and guard
(`0x00100118`, `0x00100174`) are C++'s own (src/crt/cxa.h).
`0x00561C34` and `0x00562060` are also tested on their own as leaves (render_state_block_commands, in
tests/differential/test_render_commands.py), as the set-up only ever gives them one state block.

### The test

startup_game_ui_setup (tests/differential/test_game_ui_setup.py) runs 'rgui 0 1' (tests/objects/startup_render.py):
the singleton made and set up, the set-up's static initializers run first in the original. It is set up once, twice,
and with the heap's room cut before each of its own blocks; each cut stops where the original then uses a null
object. 'rlhold' loads a layout into a holder and binds one animation to it (or none), so that a changed animation file in a
Lyt_Boot loaded first can be bound ('rpat' with a fifth word a changes an animation file): each material kind with
targets that pass and fail, no groups, two groups, the root group, no contents, contents naming nothing in the group,
an unread version, a tag turned into shares or a block of no kind, a texture in no archive, a bounding root pane, no
archive in the ring, an animation in no archive, and a picture's user name of "Lz" and of "Localize". Both ops run the
set-up's static initializers first, the pane kinds' type information among them: without the bounding box's
(`0x005B9410`) the original's walk up a bounding pane's types ends a step early, and without the text box's
(`0x005AEB6C`) and the game's boxes' and parts' (`0x005C3EA0`) a game text box is no text box to it. 'rtypes' compares
the parent of every one of the eight types. The GPU memory objects' own blocks are compared by the GPU
state line, as in the render singleton's test.

## Start-up H2 (ALBW-276): the faders with layouts

Three of the fader set's 15 tasks (docs/render-task.md, "The fader set") hold a node of the interface with a layout of
their own (src/game/common/fader_tasks.cpp, layout_holder.cpp). The task's constructor makes the node from the current
heap and puts it in the interface's list with an order of 8 (`0x004B9958`), so the interface must be set up first
(start-up G-b).

| Task | Node | Bytes | Layout | Animations | Panes |
|---|---|---|---|---|---|
| 0 (`0x00323C94`) and 3 (`0x003A0528`) | `0x0043BDF4` (vtable `0x006F162C`) | 0x8C | Cm_LoadIconT | Loop, In, Out | N_Omote_00 (front) and N_Ura_00 (back) hidden, N_OmoteUra_00 shown |
| 2 (`0x003BCA74`) | `0x00462CB0` (vtable `0x006F24C8`) | 0x98 | Cm_Wipe | In, Out | P_Wipe_00 kept at +0x94, when it is a picture |

Both layouts are in Lyt_Common, loaded in start-up F1. Their names are SafeStrings the static initializers `0x005EAE58`
and `0x005EF9A4` make. A pane is found by its name under the root (`0x005229AC`), and shown or hidden by the low bit of
its flags (`0x00167E04`), which sets bit 1 of the holder's +0x70 only when a hidden pane is shown.

Task 0 is task 3 with step counts of its own: its reset (`0x00323BF0`) reads them from +0x2D8, where 3's
(`0x003A0454`) and 2's (`0x003BC9A4`) are constants.

### The test

startup_layout_faders (tests/differential/test_faders.py) makes the three after 'rgui 0 1', by the set's factories, and
compares every byte written: as they are, one after another, with panes renamed, hidden or of another kind in the
layouts' own bytes, with room for the task but not its node or its node's holder, and with no interface. It then makes
the whole set with its own faders ('fset 1'), each made ready (`0x0014A354`), asks for the first scene through its real
fader, and runs a real fader's calc in every state at each edge of its steps.

## Layout drawing (ALBW-292): the matrices, the drawer and the pane walk

A layout is drawn in two steps each frame (src/game/layout/drawer.cpp, draw.h). First its panes' matrices: the interface
object (`0x0012ED94`, not ported) calls the layout's slot +0x30 (`0x0040430C`) with its draw info (+0x6B4), which makes the
context the panes pass down (`0x0040001C`: the view, the scale for panes with flag 4, the alpha so far) and gives it to the root
pane's slot +0x40 (`0x003FF964`). A pane there

- takes its alpha, multiplied by its parents' where one passes its alpha down (flag 2), rounded down to a byte;
- if hidden (flag 1 off), or of alpha 0 and passing it down, is left with its children as it is, only marked to be made
  again (flag 0x10) when its parent changed; the draw info's flags 2 and 4 have such panes computed all the same;
- makes its matrix again only when it is marked or its parent's was made again: from its place, moved by half its
  parent's size for the origin bits (+0x47, bits 4 to 7), its turn about each axis and its scale. With no turn the
  product is written out, and with a turn about z alone the matrix is; a pane with flag 0x20 takes a matrix given to it
  whole (+0x78) and one with flag 0x40 keeps what it has;
- does the same for its children.

Then the commands (`0x0012D9A8`): the projection copied to the draw info, the drawer begun (`0x00403F7C`: eight
words of GPU state and the shader's commands made by the set-up, then the projection as vertex constants c0 to c4 with the four
floats after it), each layout drawn, and the drawer ended (`0x00403F18`: the commands of the set-up's tail). The drawer's
draw (`0x00503634`) walks the panes (`0x0067F3A8`), parents before children and leaving out what is under a hidden pane or
one of alpha 0 that passes it down, and has each pane call back by its class (the pane's slot +0x44, the visitor's
vtable `0x0069C5F4`). A plain pane and a bounding box draw nothing; so a layout with nothing shown is 0x8A0 bytes of
commands, all from the begin and the end.

Pictures, then windows and parts, are the next sections'.

### The test

startup_layout_draw (tests/differential/test_layout_draw.py) builds a layout of the dump and draws it with 'rldraw'
(tests/objects/startup_render.py). It compares the commands, and for each pane its flags, alpha and matrix, with the draw
info's and the drawer's fields; it also fails if the original writes any other byte of the task's heap. A wrong matrix
alone changes no command here, which is why the panes are compared for themselves. Most cases make the layout's
pictures, windows, texts and parts plain panes in the loaded file and change one pane that has a parent and a child:
hidden, each alpha, each origin, turned about each axis and all, the matrix given. 'rldrawg' gives the drawing what it
refuses: no commands, a draw info not begun and a layout with no panes.

Some layouts name parts that are in another archive. They are built as the game builds them, with the layout singleton's
ring of archives as the accessor ('rlay ... g'), and six of them need a task heap of 6 MB ('rtask 600000') where 2 MB does
for the rest: Lyt_Field's Gm_WarpChoices, Lyt_Stadium's Gm_StadiumT, and Lyt_Versus's Gm_SRCMainSystemBaseB,
Gm_SRCResultT and Gm_SRCStartT, whose parts are in Lyt_Game, which does not fit in 2 MB, and Lyt_Game's own
Gm_MainSystemItemB, which leaves no room there for its commands. With the second archive missing, the original reads
through null at `0x003593A4`, looking a part up in the ring; ours stops there and names it.

## Pictures (ALBW-295)

A picture with an alpha (`0x0043729C`) is drawn by the drawer's slot +0x2C (`0x00400AB4`, src/game/layout/drawer_picture.cpp). It
writes no rectangle of its own to the GPU. The drawer keeps up to 23 rectangles waiting, each a row of four numbers
that say where its matrix, its size, its texture coordinates and its colors are among the shader's constants, and sends
them together (`0x00401D90`) when a setting has to change, when the constants run out (`0x004030E4`) or when it is
ended. So pictures that share a material go out as one draw. For each picture:

- **the combiner** (`0x00401160`), by the material's number of textures: none, one (a texture of alpha alone, formats 1
  and 0x13, takes its color from the material), or two, by the first stage's mode (`0x00401E44`). The material's two
  colors are sent when they differ from the last sent (`0x004032F0`). A material marked for textures alone (bit 1 of
  +0x9E) keeps whatever combiner is set. Three textures (`0x00402110`) is a stop: no layout of the game has them;
- **the alpha test and blending** (`0x004016FC`, `0x00401A98`), sent when the material has its own, and the usual ones when
  the picture before had its own;
- **the textures** (`0x004018A8`): the units' registers, when a unit's texture changes;
- **the texture coordinates** (`0x00401C98`, made by `0x00568BD8`): for each generator, one row when the corners make an
  upright rectangle and two when they don't, two for a texture projected on the pane (`0x003FF2A8`). They are made once
  and kept in the material; a projected texture's are made again each time, since they follow the pane;
- **the size, the corner from its origin** (`0x00568B68`) **and the colors** (`0x00401498`): four rows, or only the alpha
  when all four corners are white.

### The test

startup_layout_pictures (tests/differential/test_layout_pictures.py) draws nine layouts of the dump as they are, then
one of them (Gm_HangonGauge) with materials of the test's own written over its first pictures': every number of
textures after every other, each combiner mode, alpha test and blend kind, coordinates turned, scaled, projected or
absent, and corner colors. Generators asking for a texture, transform, projection map or set of coordinates that isn't
there, which none of the dump's 1,528 materials do, stop ours. 'rldrawer' runs the drawer's sending alone from counts no layout leaves it at. Besides
the commands it compares each material's rows, the drawer's constants and what it remembers as sent; those are cleared before each
draw on both sides, since nothing writes them when the drawer is made.

## Windows and parts (ALBW-296)

A window with an alpha (`0x00437244`) is drawn by the drawer's slot +0x30 (`0x00400748`, src/game/layout/drawer_window.cpp):
frames around a content, each one rectangle, with a picture's materials and the same waiting rectangles. It sets the
window's matrix and colors once, then goes by the window's kind (+0xCC) and its number of frames (+0xCD):

| Kind | Frames | Drawn by |
|---|---|---|
| 0, a border and a content (`0x00403154`) | 1, turned for each side | `0x00402470` |
| | 4, one a side | `0x0040279C` |
| | 8 | `0x00402B98`, a stop |
| 1, a frame at each side of a content (`0x00403534`) | 1, turned over for the right | `0x00403694` |
| | 2 or 4 | `0x00403848`, a stop |
| 2, the frames alone | 1 | `0x00403A38`, the same code with its own table |
| | 2 or 4 | `0x00403BEC` |

The dump's layouts have 251 windows, of kinds 0 to 2, all with one frame or four, and none of kind 1 with four.

- **A frame** has one setting word (`0x00401434`): where its rectangle lies and how its texture is turned, from the file's flip.
  It sends its textures' sizes (`0x00403360`), from which the shader repeats the texture along the side, and its texture
  coordinates are made with no corners of its own (`0x00403444`). Without flag 1 (+0xCE) the frames take the window's
  colors; with it, theirs. With flag 2 the first frame's material stands for all four, but for the textures.
- **The content** (`0x00402F68`) fills the inside of the frames, larger by the inflation in sixteenths, unless flag 4 leaves
  it out. In kind 1 its own combiner is not sent: it keeps the frames'.
- **With no content**, a frame's material is not checked for a texture, and one without stops the original (fixes.md).

A part (`0x004371D8`) is walked like a plain pane, into its own layout's panes, unless it is drawn with others (below).

startup_layout_windows (tests/differential/test_layout_windows.py) draws layouts of the dump and, for the rest, the pause
screen's window changed in memory. 'rldframe' calls a frame function by itself, from counts no layout leaves.

### Parts drawn together

Parts that hold the same layout can be drawn by the first of them (`PartsBatch`, src/game/common/heart_row.h; src/game/layout/drawer_batch.cpp).
The play screen does it with its resting hearts (docs/game-menus.md), so that all of them take one material's settings and few draws.

- **Which panes show** (`0x0067F578`, at the end of the part's matrices, `0x0026E1B0`): a byte for each pane of the part, in the tree's order:
  1 when it and all above it in the part are on and have an alpha. The answers of those above are kept in a ring of 64; a part's tree more than
  64 deep would go wrong. A part that another draws (+0xC0) has its own matrix made and its children's alphas, without the part's own alpha in
  them; the matrices and alphas further down stay as they were. A part left out, hidden or faded away, keeps the bytes of the last time;
  before the first time the original has what the heap's memory held, ours 0 (docs/fixes.md).
- **The draw** (`0x005036A0`): how far each other part is from the first is taken from their two matrices (`0x002325F8`), then the first's panes
  are walked. Each picture is added once for the first and once for each other part whose byte for that pane says it shows (`0x00503388`,
  `0x0023256C`), moved by that distance. So the others take their place from themselves, and everything else from the first: size, turn,
  colors, alpha and picture. Text and windows are drawn for the first alone.
- **What goes wrong for no layout of the game:** a pane that is hidden in the first part counts as one, but those under it aren't counted, while
  every part has a byte for each of them. The panes after it are then asked for by too low a number. A number past the last byte reads
  the first. A still heart has one picture under one root, so neither can happen to it.
- **Nothing left to draw with:** where a part had no room for its bytes, or the batch none for the distances, the original goes through null and ours
  stops (docs/fixes.md).

play_screen_draw (tests/differential/test_play_screen_draw.py) draws the rows of hearts as the game leaves them, and the rest with parts and panes of
that screen changed in memory; play_screen_told checks that each heart is told as itself (docs/draw-record.md), and picture_hearts looks at the picture
(docs/renderer.md).

## TaskRender's calc (ALBW-278)

Written 2026-12-22, at 92a859da. A survey, nothing ported: what the render task does in the game's frame
(`0x0014B610`, its slot +0x58), cut into stories. It takes over where "The start-up's next stops" ended.

### How it was measured

The original in the test harness, as in the ALBW-268 survey: every static initializer run first (the same two,
`0x005A39C8` and `0x005F30B8`, stop at system calls the harness doesn't answer), the port's stops cleared, then
startup_main_loop's operations and the `door`. REA's trace-functions recorded each block that ran inside the calc, on
the main thread. No other thread ran inside a calc.

The calc ran whole 898 times and was cut short in the 899th. The game got there by itself: the first scene (vtable
`0x006E5B40`), then the next one it asks for (its task at vtable `0x006DAA14` enters at calc 183), loaded from the
player's files.
What the 3DS and its services would answer was made up, though, so these are **stand-ins, not the game's own state**:

| Stand-in | Where | Answer |
|---|---|---|
| the shared page `0x1FF81000` | mapped, 0x1000 bytes | zeros; the slider and its byte set as below |
| the vblank wait | `0x003E336C`, called from `0x0060188C` | both screens' counts (`0x0079CAB8`+0x154, +0x158) up by one, and a timed wait of 16.715 ms that lets the other threads run |
| the command lists' wait | `0x003E336C`, called from `0x006017F0` | a timed wait of 1 ms |
| the GPU service's functions | the inventory's from `0x003E31E4` to `0x003E3F10` | 0. Only the buffer swap `0x003E34D8` was called |
| the save data | the tests' save_fs_script | an empty archive; `0x003C7DEC` answers 0xC8A04554, no save yet |
| services and other kernel calls | the calls the harness does not know | success, with zeros |
| getting an applet ready | `0x00108CDC` | 0 |
| StreetPass's start | `0x00152220`, on the save thread | 0; else it waits for its service at `0x003D1240` for good |
| music, a sound group's load, a sound link's start | `0x004EB6BC`, `0x0025B57C`, `0x0019A4D4` | 0, 1 and 0: the harness starts no sound library. The last only in a second run, to pass calc 898 |

With no sound library the original faults in the 899th calc: at `0x0056CAE4` under `0x0019A4D4`, or, with that one
answered, at `0x0056CDA4` when a layout plays a sound (`0x00587F74`).

### Totals

By direct calls the tree counts 196 functions, 75.7 KB (the survey's 72 KB and 179 functions, counted again at this
commit). A walk of direct calls misses two things. A function that runs on into the next one: with the
inventory's `falls_into` followed too it is 215 functions, 79.4 KB. And calls through pointers, which the trace shows:

| | functions | bytes |
|---|---|---|
| ran, not ported yet | 206 | 72,104 |
| of these, in the direct tree | 104 | 41,212 |
| of these, reached only through pointers | 102 | 30,892 |
| not run: the direct trees of everything that ran | 151 | 57,804 |
| together | 357 | 129,908 |
| left out: the layouts (below, without `0x0012ED94` itself, 340 bytes, which this table does not count), with `0x0012E878` | 44 | 10,468 |
| left out: the debug break (`0x0010C1B8`, `0x0010C1C0`, `0x0010D0EC`) and partial rows (`0x00660BA4` with its logger `0x0010BEB4`, `0x0058FA5C`) | 6 | 504 |
| added: the second class of particle emitter (vtable `0x006EFE0C`), which `0x003F8250` calls through slots +8 and +0x10 and this boot never made | 5 | 2,948 |
| **the stories** | **312** | **121,884** |
| of these, ran | 164 | 62,204 |
| of these, not run | 148 | 59,680 |

So the calc is 119 KB (of 1,024 bytes), not 72. C++'s own runtime is counted nowhere above: `0x00100174`, `0x00100986`,
`0x0010E74C` (memmove) and `0x0010FBAC` (memcmp). What the 148 functions that did not run reach through pointers is not
measured, so K3 and K11 to K19 may still grow.

**The layouts are not in the stories.** The calc's last step `0x0014A5B8` calls `0x0012ED94`, which draws the layouts
(ALBW-292, 295, 296 and 297). The same object's per-frame step `0x0012E878` (ALBW-302) calls each layout's slots, whose
functions `0x0012ED94` calls too: 44 functions, 10,360 bytes with `0x0012ED94`, 42 of them run. Ported on the layout
stories' branch (ALBW-275 and 292), not yet on main: `0x0040001C`, `0x003FF964`, `0x0040430C`, `0x00404CF0`,
`0x00404F24`. Named in ALBW-296: `0x0026E1B0`, `0x0067F578`. The rest, 37 functions, 6,448 bytes, step a layout and its
animations as well as draw it. ALBW-302 ported 34 of them, ALBW-297 `0x00405614`, ALBW-319 `0x001681E4` and ALBW-361
`0x004258DC`: `0x0012C7F8`, `0x0012C85C`, `0x0012ED94`, `0x001670E0`, `0x001672F8`, `0x001681E4`, `0x00168260`,
`0x001682A8`, `0x001683EC`, `0x001B6AFC`, `0x001B6C04`, `0x001B6CE4`, `0x001B6D40`, `0x001B6DE0`, `0x00231448`,
`0x00231524`, `0x002317C0`, `0x00232384`, `0x0023251C`, `0x0026E08C`, `0x003FE3A8`, `0x003FE8C8`, `0x003FEE98`,
`0x003FF720`, `0x003FFF2C`, `0x00405614`, `0x004258DC`, `0x00445754`, `0x00445774`, `0x00487030`, `0x00489174`,
`0x00489230`, `0x004B9288`, `0x004B99AC`, `0x0050393C`, `0x00532BA0`, `0x00587F74`. The boot runs the first
of them in calc 1, so the door does not pass it without them.

### The order, and which state takes each branch

`0x0014B610` (+0x214 is TaskRender's flags, +0x210 whether a fader covers the screen):

1. `0x00520A8C`: is a fader running; kept at +0x210. Then `0x004A7528` on `0x0070A500`, always.
2. Flag 1 clear: the render singleton's step `0x001312BC`, given the answer.
3. No fader running: flag 4 clear, `0x004C8F04` (the effect and sound links) and `0x002E3DF4` (particles). Flag 1 clear,
   `0x001B9410` (shadow shapes) and `0x002C329C` (the screen buffers). Flag 2 clear, `0x004AB57C` (input for the menus,
   and the layouts' step).
4. Flag 0x20 clear: `0x0014A5B8`, the layouts' drawing.
5. The fader set's own list (+0x4C), each one's slot +8 (`0x0014B714`): never taken in this boot.

`0x001312BC` splits by its own branches:

| Part | Bytes | Taken when | Calcs in this boot |
|---|---|---|---|
| `0x001312BC` to `0x00131340` | 132 | always | all |
| `0x00131340` to `0x001315B8` | 632 | a fader is running, or +0x2C1F has bit 1: six cameras, two inverses, two culling volumes, then `0x0016AAAC` | 1 to 136, and the fade between the two scenes |
| `0x001315B8` to `0x00131988` | 976 | no fader: the cameras, how far the camera moved, the culling volumes, `0x00232D34` | from 137 |
| `0x00131988` to `0x00131B90` | 520 | the camera is still, and the other thread's culling lists are ready | from 138 |
| `0x00131B90` to `0x00131D58` | 456 | the camera moves (or was just set) | 137, 430, 845 |
| `0x00131D58` to `0x00131EB4` | 348 | the camera is still and those lists are not ready (`0x00232D34` answers 0 at `0x00232E84`) | never |
| `0x00131EB4` to `0x00132010` | 348 | the camera moves and `0x00232D34` answers 0. It can't: given a moving camera it answers 1 (`0x00232F28`) | never |
| `0x00132010` on | 424 | after each loop: the shadow light's camera, `0x0016AAAC`, `0x00503F50`, then `0x002709CC` | from 137 |

The four middle parts are one loop over the model instances each. The first scene has none: `0x004CEF4C` and
`0x004D033C` first run at calc 430, in the second scene.

Smaller branches that decide a story:

- `0x0016AAAC` (lights) returns early until the light singleton's +0xF74 (the scene environment) and `0x00712468`'s
  +0x28 are set: calc 184.
- `0x00273210` goes on to K16 only when the area it finds is not the one it kept (`0x00273434`). It never was.
- `0x0016D47C` plays its model's animation (K18) only with a pointer at +0x0C (`0x0016D964`). It had none.
- `0x00503F50` works on the entries of the camera holder's array (+0x54). It was empty.
- `0x004CEAF0` takes `0x00676F18` when the instance has something at +0x16C, else `0x00676BF4` (`0x004CEF14`). Only the
  second ran, from calc 846.
- `0x004D033C` ends in `0x003FA428` when the instance's +0x164 has 0x10000000 and its skeleton's first bit is set. Not
  taken.
- `0x003F5498` goes to `0x003F1AB8` when the emitter data's +0x328 is 5 and to `0x003F23C4` when it is 6
  (`0x003F56F0`, `0x003F570C`). Neither ran.

### The shared page: the 3D slider

What the calc reads, with the page mapped: the byte at `0x1FF81084` and, when it is 0, the float at `0x1FF81080`; any
other byte makes the slider 0.0. The slider then scales the distance between the two eyes' cameras. Two places in the
calc, `0x003E27CC` (at `0x003E2884`) and `0x00564688` (at `0x005646A0`), and one in the draw, `0x003E23F4` (at
`0x003E2590`), all read so in the first frame. A search of the whole binary for words from `0x1FF80000` to
`0x1FF82000` found 13 in the functions already listed in docs/platform-replacements.md; of them only `0x003E2B04`, the
cameras' other projection, is camera code that did not run. With a slider of 1.0 and the byte 0 or 1, the first calc ran
the same blocks as with zeros: the slider changes values, never the path.

**The platform layer's answer: one function that gives the slider, 0.0.** The game has one screen here and no 3D, and
0.0 is the slider all the way down, so the original's own code then puts both eyes in the same place. The three
functions are ported whole and call it where they read the page, as nn::os's memory call does for `0x1FF80040`
(src/game/sdk/os_memory.h). The byte's rule belongs in that function, so the tests can compare it. It needs no setting.

**What the harness must map and model** (K0):

- `0x1FF81000`, 0x1000 bytes, next to `SHARED_PAGE` in tests/objects/startup_run.py, cleared at each reset, with an
  op that sets the float and the byte. Cases: the slider at 0, between 0 and 1, and 1; the byte 0, 1 and 0xFF.
- The vblank wait. docs/gfx-memory.md calls `0x003E336C` a 4-byte no-op, and the harness answers it so. It is a nop
  that runs on into `0x003E3370`, a real wait (`0x003E3AB4`). With no wait the original loops for good at `0x0060188C`
  after the first calc, and the thread that loads the next scene never gets the core. The same table's other eight
  "no-ops" (`0x003E31E4`, `0x003E3610`, `0x003E3B68`, `0x003E3B9C`, `0x003E3C28`, `0x003E3C74`, `0x003E3F00`,
  `0x003E3F10`) are nops in front of code too.
- To pass calc 136, the stand-ins above for the services, the save data and the sound.

### The static initializers it reads

Found as before, with a read hook on during the calc only. It covers the same 898 calcs:

| initializer | read first in calc | by | what |
|---|---|---|---|
| `0x005A8AD0` | 1 | `0x00498624` | the math library's constant vectors (docs/native-objects.md) |
| `0x005A5A6C` | 137 | `0x001312BC` at `0x001320B8` | `0x0070B97C`, next to the render singleton's pointer |
| `0x005DE8E0` | 137 | `0x002E3DF4` at `0x002E3E04` | `0x0070A524`, which skips the particles' step when bit 0 is set; it clears it |
| `0x005EDD90` | 137 | `0x0048F3E0` | `0x00714EC8`, the pointer off the touch panel (docs/input.md) |
| twelve: `0x0059B2A8`, `0x0059B738`, `0x0059B9F8`, `0x005A14CC`, `0x005A686C`, `0x005B41B4`, `0x005B448C`, `0x005B860C`, `0x005C4E14`, `0x005CE548`, `0x005E6938`, `0x005FE680` | 430 | `0x00588C58` at `0x00588C78` | the signed byte at +0x22 of a record of an actor's (its +0x2D0), in twelve tables from `0x00754242` to `0x00791AEE` |
| `0x005A3A28` | 730 | `0x00111188` | `0x0079DFCC`, a new effect link's color |
| `0x005A819C` | 730 | `0x00111F1C`, `0x001124C8`, `0x003F58E8` | `0x007A3548` (src/game/effect/effect_emit) |
| `0x005EDAAC` | 730 | `0x003F0A54`, `0x003EF31C` | `0x00716268`, `0x0071626C` |
| `0x005ECB0C` | 730 | `0x003F58E8` | `0x007270EC` |

### The stories proposed

In porting order, each 8 KB or less. "Ran" is what the trace saw of it, "calc" the first calc that needs it. The names
of what a function does come from reading its code and its callers; a title says what a player sees of it. Tests on
both sides can use the door only up to K3: from calc 184 on the second scene's own tasks drive the calc, and they are
in no survey yet. The first scene's and the faders' (ALBW-277) must be in for K2 and K3 to use it. The later stories
are tested by direct calls on state made for them, as effect_frame_update is.

| story | bytes | fns | ran | calc | entries | for players | the test that reaches it | needs |
|---|---|---|---|---|---|---|---|---|
| K0 | harness | | | 1 | the shared page, the slider's function, the vblank wait | nothing to see: one screen, no 3D | startup_main_loop's door past `0x003E2884`; an op for the slider | |
| K1 | 7,608 | 28 | 6,684 | 1 | `0x0014B610`, `0x00520A8C`, `0x001312BC` to `0x001315B8` (764 of its 3,836 bytes), the cameras `0x003880E8` and `0x0049224C`, the culling volume `0x003FB1D0` | the game's cameras are set every frame: the first frame's render step, under the opening fade | startup_main_loop's door with K0's harness, to `0x0016AAAC` in calc 1; a camera op on the render singleton for `0x003E2B04` and `0x004956A8`, which the boot does not take | K0 |
| K2 | 7,288 | 14 | 6,996 | 1 | the rest of `0x001312BC` (3,072 bytes), `0x0016AAAC`, `0x00232D34`, `0x00503F50`, `0x0016D47C` | the frame the fade opens on: the scene's cameras, culling and screen filter step on | the door through calcs 1 to 136, then to `0x004C8F04` in calc 137 (it needs `0x0012ED94`, the layouts' own story); an op for the two loops the boot does not take | K1, the layouts' drawing |
| K3 | 7,404 | 24 | 4,608 | 137 | `0x004C8F04`, `0x002E3DF4`, `0x001B9410`, `0x002C329C`, `0x004AB57C` | controllers, touch and the menus' cursor are read each frame, and shadows step | the door through calc 183, the whole first scene; ops on the input singleton and `0x0070B850` for the cursor (`0x001684B8`) and on the shadow shapes | K2, the layouts' calc |
| K4 | 5,888 | 15 | 4,444 | 184 | `0x00273210`, `0x0026F910`, `0x001B74C0`, `0x0026FB60`, `0x00270D04` | the game's lights move, fade and reach the picture | an op on the light singleton after startup_root_prepare's light set-up (`0x00712468`'s +0x28 set, a scene environment in +0xF74), its GPU buffers compared | K2 |
| K5 | 6,668 | 27 | 6,668 | 430 | `0x004CEF4C`, `0x004D033C`, `0x002330A4`, `0x002331F0`, `0x002333F4`, `0x00233450` | characters and objects appear: what the camera sees is chosen and handed to the picture | an op after startup_model_instance_two's set-up: instances in and out of view, then the draw lists compared | K2 |
| K6 | 7,808 | 9 | 2,956 | 430 | `0x004CEAF0`, `0x00676F18`, `0x00676BF4` | characters and objects take their pose: every joint placed | direct calls on instances of the game's own models (startup_model_instance_two), with each scaling mode | K5 |
| K7 (ported but `0x004A2934` and what it calls, and `0x004A6694`) | 8,032 | 29 | 5,396 | 430 | `0x003524B0`, `0x004A1F20`, `0x001107D8`, `0x0010DBB4` | actions start their effects at the right frame | an op on the pool of `0x0070A500` (startup_h_enter makes it) with links and a parameter file's events, the sets compared | K3 |
| K8 | 6,624 | 17 | 6,300 | 730 | `0x00111AA0`, `0x00111F1C`, `0x001124C8`, `0x00113A34` | an effect's emitters are made when it starts | an op after startup_effect_setup over the game's own effect file: each emitter set made, the emitters and their GPU commands compared | K7 |
| K9 | 3,988 | 11 | 2,004 | 730 | `0x00352034`, `0x0016BCBC`, `0x0016C0FC`, `0x001FFE2C`, `0x004A2828` | effects take the light of the place they are in, and give light themselves | direct calls on an emitter set in a made-up light set, with each flag of the effect's data | K4, K8 |
| K10 | 7,560 | 13 | 4,032 | 730 | `0x003F8250`, `0x003F43DC`, `0x003F0080` | flat particles are drawn: smoke, sparkles and dust | effect_frame_update's scene, then this step on it: every particle and vertex compared | K3 |
| K11 | 6,860 | 15 | 2,996 | 730 | `0x003F5498`, `0x003F0A54`, `0x003F6A10` | the third of the three kinds of particle moves and is drawn | the same, with emitters of the second kind | K10 |
| K12 | 2,948 | 5 | 0 | never | `0x003F4A48`, `0x003F4D34` (the emitter class at vtable `0x006EFE0C`, slots +8 and +0x10) | the second of the three kinds of particle moves and is drawn | the same, with an emitter of that class; the boot made none | K11 |
| K13 | 6,932 | 5 | 4,080 | 730 | `0x003F4E98`, `0x003F58E8`, `0x003F1AB8` | trails behind moving particles | the same, with the emitter data's +0x328 at 5 (each particle keeps a trail) | K11 |
| K14 | 7,260 | 7 | 1,988 | 730 | `0x003F23C4`, `0x003F5734`, `0x003EF31C` | particles joined in one ribbon, and particles drawn one at a time | the same, with +0x328 at 6, and with particles on the emitter's second list | K13 |
| K15 | 7,236 | 40 | 3,052 | 430 | `0x004A6784`, `0x004A67CC`, `0x004A7058`, `0x0010F9AC` | actions start their sounds at the right frame | an op on a sound link with a logging sound library, as the sound tests have: each start, stop, volume and pitch compared | K7 |
| K16 | 6,112 | 19 | 0 | never | under `0x00273210` when the area under the player changes: `0x0016B5B8`, `0x0027355C`, `0x00271AB8`, `0x00271D94`, `0x00272C20` | crossing into another area changes its light, fog and colors | direct calls on the asset singleton (`0x0070BC60`) with a stage's own area list and light settings, two areas and back | K4 |
| K17 | 5,612 | 14 | 0 | never | `0x00504804`, `0x00564B90` (under `0x00503F50`); `0x003FA428` (under `0x004D033C`) | distance fog, and model parts that always face the camera | direct calls on the camera holder, and on a model whose joints have a billboard mode | K2, K5 |
| K18 | 7,988 | 16 | 0 | never | `0x00169A80`, `0x00168E9C` (under `0x0016D47C`) | models play their animations, 1 of 2: a clip starts and its tracks are bound | direct calls with the game's own models and clips | K6, K7 |
| K19 | 2,068 | 4 | 0 | never | `0x00567588`, `0x0068FDFC`, `0x003FD364` | models play their animations, 2 of 2: the curves | the same, a clip read at every frame and between frames | K18 |
With K1, K2 and the root task's step ported ("The root task's step") the first frame's calc runs to its end. The frame then
goes on to its slot +0x68 (`0x00323180`), which draws ("The frame's drawing"). K4 is ported too, with four handlers of the
lights' states the survey's table lacks (`0x0026F81C`, `0x0026F550`, `0x0026FCC0`, `0x0026F67C`); its calls to K16's five
are ported with K16, and so is `0x003879FC` (slot +8 of an area entry's two objects, `0x006E62DC` and `0x006E757C`), which the survey
missed; the second class's own part (`0x0039ADF0`, `0x0039A96C`) is a dark area's (docs/lighting-setup.md). K16 also needed K18's `0x00169344` and `0x003FAEF8`. K7, K8
and K10 to K14 are the same system as docs/effects.md, whose emitter update and particle start are ported. K16 to K19
never ran in the survey: everything about them was read, not seen. K18 and K19 are ported (docs/animations.md, "How the
game plays one"), with what the survey missed: the functions that search a curve's keys, reached through the tables at `0x00714C10`
and `0x00714C34`, 32 with those they go on to, about 22 KB (docs/animations.md, "The keys"). K16's test makes the area's lights itself, and reads the environments from
World/Byaml/SceneEnv.byaml.

### Not checked

- A player's own scenes: the trace covers the first two scenes only, with no save, no input and no sound.
- How the second scene's task and the threads that load it work, beyond that they ran.
- Whether TaskRender's flags at +0x214 are ever set by later code.
- What the 148 functions that did not run call through pointers.
- What K11's, K12's and K14's kinds of particle look like. The kinds are the three emitter classes,
  whose slot +0x10 is `0x003F43DC`, `0x003F4D34` and `0x003F5498`. K13's trails and K14's ribbon are read from the code:
  a set of its own that keeps each particle's past places, and one strip through all of an emitter's particles.

### The table

"calc" is the first calc the function ran in (- when only a direct call from code that ran, or from one of these,
reaches it); "from" is the caller nearest the calc.

| story | address | bytes | subsystem | calc | from |
|---|---|---|---|---|---|
| K1 | 0014A5B8 | 28 | unknown | 1 | 0014B610 |
| K1 | 0014B610 | 344 | unknown | 1 | 00000000 |
| K1 | 003880E8 | 364 | unknown | 1 | 001312BC |
| K1 | 003E23A4 | 80 | graphics-code | 1 | 0048E924 |
| K1 | 003E27CC | 824 | graphics-code | 1 | 0048E924 |
| K1 | 003E2E88 | 308 | graphics-code | 1 | 003E23A4 |
| K1 | 003FB1D0 | 816 | unknown | 1 | 001312BC |
| K1 | 00421398 | 184 | unknown | 1 | 003FB1D0 |
| K1 | 0048A2C4 | 176 | unknown | 1 | 0048E924 |
| K1 | 0048E924 | 408 | graphics-code | 1 | 00495670 |
| K1 | 0049224C | 76 | engine | 1 | 001312BC |
| K1 | 00492298 | 876 | engine | 1 | 003880E8 |
| K1 | 00495670 | 56 | graphics-code | 1 | 003880E8 |
| K1 | 00498470 | 164 | graphics-code | 1 | 003880E8 |
| K1 | 004A3B14 | 20 | unknown | 1 | 004A7528 |
| K1 | 004A7528 | 28 | unknown | 1 | 0014B610 |
| K1 | 00520A8C | 188 | unknown | 1 | 0014B610 |
| K1 | 0053AB8C | 380 | unknown | 1 | 001312BC |
| K1 | 0055A3B0 | 24 | unknown | 1 | 001312BC |
| K1 | 0055A3C8 | 20 | unknown | 1 | 001312BC |
| K1 | 0055A3DC | 156 | unknown | 1 | 001312BC |
| K1 | 0055A52C | 180 | unknown | 1 | 0055A3DC |
| K1 | 00564688 | 68 | unknown | 1 | 0048E924 |
| K1 | 0057D5C4 | 108 | unknown | 1 | 001312BC |
| K1 | 0057EEA8 | 16 | unknown | 1 | 0057D5C4 |
| K1 | 0058FBCC | 28 | unknown | 1 | 0055A3DC |
| K1 | 003E2B04 | 868 | graphics-code | - | 0048E924 |
| K1 | 004956A8 | 56 | graphics-code | - | 003880E8 |
| K2 | 001312BC | 3836 | unknown | 1 | 0014B610 |
| K2 | 0016AAAC | 1136 | unknown | 1 | 001312BC |
| K2 | 0016D47C | 1348 | unknown | 137 | 002709CC |
| K2 | 00232D34 | 524 | enemies | 137 | 001312BC |
| K2 | 002709CC | 96 | unknown | 137 | 001312BC |
| K2 | 00503F50 | 588 | unknown | 137 | 001312BC |
| K2 | 0051E6AC | 36 | enemies | 137 | 002E3DF4 |
| K2 | 0051E918 | 20 | enemies | 137 | 00503F50 |
| K2 | 00233828 | 84 | enemies | 138 | 001312BC |
| K2 | 00522E00 | 28 | unknown | 184 | 0016AAAC |
| K2 | 005569BC | 24 | unknown | 184 | 0016AAAC |
| K2 | 00556A04 | 40 | unknown | 184 | 0016AAAC |
| K2 | 0016D37C | 256 | unknown | - | 0016D47C |
| K2 | 0051E940 | 36 | enemies | - | 0016D47C |
| K3 | 001310F4 | 136 | unknown | 137 | 001B9410 |
| K3 | 00166488 | 68 | unknown | 137 | 0019ADE8 |
| K3 | 00166720 | 1248 | unknown | 137 | 004AB57C |
| K3 | 0019ADE8 | 356 | unknown | 137 | 004AB57C |
| K3 | 001B9410 | 604 | unknown | 137 | 0014B610 |
| K3 | 002C329C | 44 | unknown | 137 | 0014B610 |
| K3 | 002E3DF4 | 1328 | unknown | 137 | 0014B610 |
| K3 | 0049816C | 56 | engine | 137 | 0019ADE8 |
| K3 | 004AB57C | 116 | unknown | 137 | 0014B610 |
| K3 | 004C8F04 | 416 | unknown | 137 | 0014B610 |
| K3 | 00520B48 | 60 | unknown | 137 | 0019ADE8 |
| K3 | 00130B74 | 168 | unknown | 430 | 001B9410 |
| K3 | 0053FF30 | 8 | unknown | 430 | 0019ADE8 |
| K3 | 001684B8 | 1236 | unknown | - | 00166720 |
| K3 | 002BFF00 | 296 | unknown | - | 00166720 |
| K3 | 002C00A8 | 24 | unknown | - | 00166720 |
| K3 | 002C0174 | 152 | unknown | - | 00166720 |
| K3 | 002C020C | 136 | unknown | - | 00166720 |
| K3 | 002FFDE8 | 472 | unknown | - | 002C329C |
| K3 | 004077E4 | 156 | unknown | - | 002BFF00 |
| K3 | 004D8A88 | 100 | enemies | - | 002FFDE8 |
| K3 | 0053FF38 | 32 | unknown | - | 0053FF30 |
| K3 | 005438EC | 48 | unknown | - | 00166720 |
| K3 | 00568AA4 | 144 | unknown | - | 004077E4 |
| K4 | 001B74C0 | 416 | unknown | 184 | 0016AAAC |
| K4 | 0026F910 | 544 | unknown | 184 | 0016AAAC |
| K4 | 0026FB60 | 192 | unknown | 184 | 0016AAAC |
| K4 | 00270D04 | 248 | unknown | 184 | 0016AAAC |
| K4 | 00273210 | 844 | unknown | 184 | 0016AAAC |
| K4 | 002FEB78 | 144 | unknown | 184 | 0026FB60 |
| K4 | 00567904 | 504 | unknown | 184 | 00270D04 |
| K4 | 00567AFC | 1076 | unknown | 184 | 00270D04 |
| K4 | 0026F16C | 392 | unknown | 731 | 001FFE2C |
| K4 | 0026F8A4 | 44 | unknown | 731 | 0026F16C |
| K4 | 0026F654 | 40 | unknown | 732 | 0026F910 |
| K4 | 002FEC08 | 1120 | unknown | - | 001B74C0 |
| K4 | 00352210 | 108 | unknown | - | 0026F910 |
| K4 | 0049C154 | 128 | engine | - | 001B74C0 |
| K4 | 004ACC38 | 88 | unknown | - | 00273210 |
| K5 | 0012F880 | 104 | unknown | 430 | 004D033C |
| K5 | 001710CC | 488 | unknown | 430 | 004D033C |
| K5 | 001B7D64 | 220 | unknown | 430 | 002331F0 |
| K5 | 002331F0 | 36 | enemies | 430 | 001312BC |
| K5 | 00233450 | 144 | enemies | 430 | 001312BC |
| K5 | 0026EEE0 | 528 | unknown | 430 | 004D033C |
| K5 | 002C3EB4 | 484 | unknown | 430 | 00582014 |
| K5 | 00330D80 | 24 | unknown | 430 | 001710CC |
| K5 | 003A4060 | 112 | enemies | 430 | 002333F4 |
| K5 | 004CEF4C | 460 | unknown | 430 | 001312BC |
| K5 | 004CF600 | 224 | enemies | 430 | 00233450 |
| K5 | 004CFA28 | 1280 | unknown | 430 | 001B7D64 |
| K5 | 004D033C | 1224 | enemies | 430 | 001312BC |
| K5 | 004ECF14 | 88 | enemies | 430 | 004CEF4C |
| K5 | 00522C70 | 184 | unknown | 430 | 00588C58 |
| K5 | 00522D28 | 180 | unknown | 430 | 00588C58 |
| K5 | 005234B8 | 88 | unknown | 430 | 004D033C |
| K5 | 0052FBA0 | 60 | unknown | 430 | 004CEF4C |
| K5 | 005507F0 | 96 | unknown | 430 | 004D033C |
| K5 | 00550954 | 72 | unknown | 430 | 004D033C |
| K5 | 00581B24 | 52 | unknown | 430 | 00522C70 |
| K5 | 00581C5C | 64 | unknown | 430 | 00522D28 |
| K5 | 00582014 | 120 | unknown | 430 | 004ECF14 |
| K5 | 00584150 | 88 | unknown | 430 | 004CEF4C |
| K5 | 00588C58 | 72 | unknown | 430 | 004D033C |
| K5 | 002330A4 | 84 | enemies | 431 | 001312BC |
| K5 | 002333F4 | 92 | enemies | 431 | 001312BC |
| K6 | 004CEAF0 | 1116 | unknown | 430 | 001B9410 |
| K6 | 00676BF4 | 804 | unknown | 846 | 004CEAF0 |
| K6 | 006772EC | 1036 | unknown | 846 | 00676BF4 |
| K6 | 0051E5F8 | 180 | enemies | - | 004CEAF0 |
| K6 | 0051E8AC | 108 | enemies | - | 0051E5F8 |
| K6 | 00676F18 | 980 | unknown | - | 004CEAF0 |
| K6 | 006776F8 | 1176 | unknown | - | 00676F18 |
| K6 | 00677B90 | 1116 | unknown | - | 00676BF4 |
| K6 | 00677FEC | 1292 | unknown | - | 00676F18 |
| K7 | 003524B0 | 252 | enemies | 430 | 004C8F04 |
| K7 | 004A1860 | 396 | unknown | 430 | 004A1F20 |
| K7 | 004A1CC8 | 20 | unknown | 430 | 003524B0 |
| K7 | 004A1F20 | 172 | enemies | 430 | 003524B0 |
| K7 | 001107D8 | 112 | graphics-code | 730 | 004A1860 |
| K7 | 00110DF0 | 248 | graphics-code | 730 | 001107D8 |
| K7 | 00111008 | 108 | graphics-code | 730 | 001107D8 |
| K7 | 00111188 | 288 | graphics-code | 730 | 00110DF0 |
| K7 | 001112A8 | 100 | graphics-code | 730 | 00110DF0 |
| K7 | 001113A0 | 288 | graphics-code | 730 | 004A2934 |
| K7 | 0035229C | 12 | enemies | 730 | 00111188 |
| K7 | 003522A8 | 520 | enemies | 730 | 0035229C |
| K7 | 003E6DD4 | 396 | graphics-code | 730 | 004A2934 |
| K7 | 00491D78 | 264 | engine | 730 | 004A323C |
| K7 | 004A2934 | 1000 | unknown | 730 | 004A1F20 |
| K7 | 004A323C | 1220 | unknown | 730 | 004A2934 |
| K7 | 0010DBB4 | 8 | graphics-code | - | 00169A80 |
| K7 | 0010DBBC | 176 | graphics-code | - | 0010DBB4 |
| K7 | 0010F958 | 24 | unknown | - | 0010DBBC |
| K7 | 0010F970 | 60 | unknown | - | 0010F958 |
| K7 | 0010FD9C | 740 | unknown | - | 0010F970 |
| K7 | 001102AC | 108 | graphics-code | - | 0010F970 |
| K7 | 00110848 | 104 | graphics-code | - | 004A1860 |
| K7 | 0011130C | 148 | graphics-code | - | 00110DF0 |
| K7 | 00111C58 | 592 | graphics-code | - | 0011130C |
| K7 | 003E6F60 | 240 | graphics-code | - | 004A2934 |
| K7 | 003F7FA0 | 16 | unknown | - | 004A2934 |
| K7 | 003F7FB0 | 316 | unknown | - | 003F7FA0 |
| K7 | 004A6694 | 104 | unknown | - | 003522A8 |
| K8 | 00111AA0 | 440 | graphics-code | 730 | 004A2934 |
| K8 | 00111F1C | 816 | unknown | 730 | 00111AA0 |
| K8 | 00112394 | 180 | unknown | 730 | 00111F1C |
| K8 | 00112448 | 128 | unknown | 730 | 00111F1C |
| K8 | 001124C8 | 2148 | unknown | 730 | 00111F1C |
| K8 | 00112D2C | 64 | unknown | 730 | 00111F1C |
| K8 | 00112F74 | 152 | sdk/system | 730 | 001124C8 |
| K8 | 0011307C | 120 | sdk/system | 730 | 001124C8 |
| K8 | 001130F4 | 460 | sdk/system | 730 | 001124C8 |
| K8 | 001132C0 | 12 | sdk/system | 730 | 001124C8 |
| K8 | 001132CC | 28 | sdk/system | 730 | 001124C8 |
| K8 | 00113A34 | 1272 | sdk/system | 730 | 001124C8 |
| K8 | 00113F2C | 480 | sdk/system | 730 | 001130F4 |
| K8 | 00112EA0 | 152 | sdk/system | - | 001124C8 |
| K8 | 00112F38 | 48 | sdk/system | - | 001124C8 |
| K8 | 00112F68 | 12 | sdk/system | - | 001124C8 |
| K8 | 0011300C | 112 | sdk/system | - | 001124C8 |
| K9 | 001FFE2C | 1136 | unknown | 730 | 004A2934 |
| K9 | 0020029C | 212 | unknown | 730 | 004A2828 |
| K9 | 00351FC0 | 116 | unknown | 730 | 0020029C |
| K9 | 003E6D64 | 112 | engine | 730 | 001FFE2C |
| K9 | 004A2828 | 268 | unknown | 730 | 004A2934 |
| K9 | 003EEF88 | 160 | graphics-code | 731 | 001FFE2C |
| K9 | 0016BCBC | 840 | unknown | - | 00352034 |
| K9 | 0016C004 | 84 | unknown | - | 00351FC0 |
| K9 | 0016C0FC | 716 | unknown | - | 00352034 |
| K9 | 0016C3C8 | 100 | unknown | - | 00351FC0 |
| K9 | 00352034 | 244 | unknown | - | 004C8F04 |
| K10 | 003ED794 | 1016 | graphics-code | 730 | 003F43DC |
| K10 | 003EF244 | 184 | graphics-code | 730 | 003F43DC |
| K10 | 003F0080 | 1624 | unknown | 730 | 003F43DC |
| K10 | 003F43DC | 272 | unknown | 730 | 003F8250 |
| K10 | 003F6E84 | 60 | unknown | 730 | 003F0080 |
| K10 | 003F8250 | 544 | unknown | 730 | 002E3DF4 |
| K10 | 003F8518 | 84 | unknown | 730 | 003F0080 |
| K10 | 005647D4 | 248 | unknown | 730 | 003F0080 |
| K10 | 003EF924 | 1884 | sdk/system | - | 003F43DC |
| K10 | 003F13CC | 620 | unknown | - | 003F43DC |
| K10 | 003F41F8 | 172 | unknown | - | 003EF924 |
| K10 | 003F6B40 | 708 | unknown | - | 003EF924 |
| K10 | 003F8470 | 144 | unknown | - | 003F8250 |
| K11 | 003EAA08 | 128 | graphics-code | 730 | 003EDE3C |
| K11 | 003F0A54 | 1892 | unknown | 730 | 003F5498 |
| K11 | 003F5494 | 4 | unknown | 730 | 003F8250 |
| K11 | 003F5498 | 668 | unknown | 730 | 003F8250 |
| K11 | 003F6A10 | 16 | unknown | 730 | 003F5498 |
| K11 | 003F6A20 | 108 | unknown | 730 | 003F6A10 |
| K11 | 003F6A8C | 180 | unknown | 730 | 003F6A10 |
| K11 | 003EB564 | 472 | graphics-code | - | 003EDE3C |
| K11 | 003EBB60 | 428 | graphics-code | - | 003EDE3C |
| K11 | 003EBD0C | 168 | graphics-code | - | 003EDE3C |
| K11 | 003EBDB4 | 132 | graphics-code | - | 003EDE3C |
| K11 | 003EC100 | 460 | graphics-code | - | 003EDE3C |
| K11 | 003ECC68 | 288 | graphics-code | - | 003EDE3C |
| K11 | 003EDE3C | 1292 | graphics-code | - | 003F5498 |
| K11 | 003F17EC | 624 | unknown | - | 003F5498 |
| K12 | 003EDB8C | 688 | graphics-code | - | 003F4D34 |
| K12 | 003F06D8 | 892 | unknown | - | 003F4D34 |
| K12 | 003F167C | 368 | unknown | - | 003F4D34 |
| K12 | 003F4A48 | 748 | unknown | - | 003F8250 |
| K12 | 003F4D34 | 252 | unknown | - | 003F8250 |
| K13 | 003F4E98 | 1532 | unknown | 730 | 003F5498 |
| K13 | 003F58E8 | 2548 | unknown | 730 | 003F4E98 |
| K13 | 003F1AB8 | 1748 | unknown | - | 003F5498 |
| K13 | 003F2234 | 400 | unknown | - | 003F1AB8 |
| K13 | 003F2E98 | 704 | unknown | - | 003F1AB8 |
| K14 | 003EF31C | 1544 | graphics-code | 730 | 003F5734 |
| K14 | 003F5734 | 436 | unknown | 730 | 003F8250 |
| K14 | 005648DC | 8 | unknown | 730 | 003E90EC |
| K14 | 003ED284 | 1296 | graphics-code | - | 003F5734 |
| K14 | 003F1234 | 408 | unknown | - | 003F5734 |
| K14 | 003F23C4 | 2772 | unknown | - | 003F5498 |
| K14 | 003F31AC | 796 | unknown | - | 003F23C4 |
| K15 | 004A6354 | 444 | unknown | 430 | 004A6784 |
| K15 | 004A66FC | 20 | unknown | 430 | 003524B0 |
| K15 | 004A6784 | 72 | enemies | 430 | 003524B0 |
| K15 | 004A67CC | 124 | unknown | 430 | 004A6784 |
| K15 | 004A6DE0 | 96 | unknown | 430 | 004A67CC |
| K15 | 004A6E40 | 480 | unknown | 430 | 004A67CC |
| K15 | 0010F9AC | 412 | unknown | - | 0010DBBC |
| K15 | 00110080 | 76 | graphics-code | - | 004A6354 |
| K15 | 001100CC | 76 | graphics-code | 899 | 004A6354 |
| K15 | 00110118 | 196 | graphics-code | - | 004A6354 |
| K15 | 001101DC | 104 | graphics-code | - | 004A6354 |
| K15 | 00110244 | 104 | graphics-code | - | 004A6354 |
| K15 | 00110318 | 108 | graphics-code | - | 0010F9AC |
| K15 | 001108B0 | 216 | graphics-code | - | 00110080 |
| K15 | 00110988 | 312 | graphics-code | 899 | 001100CC |
| K15 | 00110AC0 | 44 | graphics-code | - | 00110118 |
| K15 | 00110AEC | 88 | graphics-code | 899 | 00110080 |
| K15 | 00110EE8 | 184 | graphics-code | 899 | 00110988 |
| K15 | 00110FA0 | 104 | graphics-code | 899 | 00110988 |
| K15 | 001118B8 | 64 | graphics-code | 899 | 004A6DE0 |
| K15 | 0014E640 | 48 | unknown | 899 | 0029788C |
| K15 | 0014F0F8 | 1012 | unknown | - | 0019A4D4 |
| K15 | 0019A020 | 540 | unknown | - | 0019A4D4 |
| K15 | 0019A4D4 | 472 | unknown | 899 | 004A7058 |
| K15 | 0019A6DC | 156 | unknown | - | 0014F0F8 |
| K15 | 001DF624 | 84 | sound-lib | - | 0019A020 |
| K15 | 001DF8F8 | 88 | sound-lib | - | 0019A4D4 |
| K15 | 001E01A8 | 28 | sound-lib | - | 0019A020 |
| K15 | 001E02B4 | 72 | sound-lib | - | 0019A020 |
| K15 | 0029788C | 96 | unknown | 899 | 004A7058 |
| K15 | 004A7058 | 364 | unknown | 899 | 004A6E40 |
| K15 | 004A71C4 | 240 | unknown | - | 004A6E40 |
| K15 | 00527794 | 136 | enemies | - | 0014F0F8 |
| K15 | 00569834 | 80 | unknown | - | 0014F0F8 |
| K15 | 0056B544 | 232 | unknown | - | 0056D3EC |
| K15 | 0056D3E4 | 8 | unknown | 899 | 00587FCC |
| K15 | 0056D3EC | 32 | unknown | - | 0056D3E4 |
| K15 | 005819C8 | 64 | unknown | - | 004A6E40 |
| K15 | 005881C8 | 92 | unknown | - | 0019A020 |
| K15 | 00588354 | 68 | unknown | - | 0014F0F8 |
| K16 | 00130134 | 44 | unknown | - | 0016B5B8 |
| K16 | 001696F8 | 680 | unknown | - | 0027033C |
| K16 | 0016A7E8 | 144 | unknown | - | 00271AB8 |
| K16 | 0016B5B8 | 160 | unknown | - | 00273210 |
| K16 | 0016B8DC | 180 | unknown | - | 0016B5B8 |
| K16 | 001B6F24 | 332 | unknown | - | 0016B5B8 |
| K16 | 001DD0C0 | 8 | player | - | 0016B8DC |
| K16 | 001DD0C8 | 272 | player | - | 001DD0C0 |
| K16 | 0027033C | 932 | unknown | - | 00271D94 |
| K16 | 00270784 | 32 | unknown | - | 00271D94 |
| K16 | 002707A4 | 212 | unknown | - | 0027033C |
| K16 | 00271AB8 | 732 | unknown | - | 00273210 |
| K16 | 00271D94 | 916 | unknown | - | 00273210 |
| K16 | 00272C20 | 416 | unknown | - | 00273210 |
| K16 | 0027355C | 852 | unknown | - | 00273210 |
| K16 | 002D4194 | 28 | unknown | - | 001DD0C8 |
| K16 | 004CE7F4 | 16 | unknown | - | 001DD0C8 |
| K16 | 004CF51C | 148 | unknown | - | 00130134 |
| K16 | 004D012C | 8 | unknown | - | 001DD0C8 |
| K17 | 00270954 | 120 | unknown | - | 002709CC |
| K17 | 003CC288 | 680 | sdk/system | - | 00564B90 |
| K17 | 003FA428 | 144 | unknown | - | 004D033C |
| K17 | 003FB5B0 | 424 | unknown | - | 003FBA70 |
| K17 | 003FB758 | 428 | unknown | - | 003FBA70 |
| K17 | 003FB904 | 364 | unknown | - | 003FBA70 |
| K17 | 003FBA70 | 536 | unknown | - | 003FA428 |
| K17 | 003FBD28 | 356 | unknown | - | 003FBA70 |
| K17 | 003FBEE8 | 1000 | unknown | - | 00564B90 |
| K17 | 0049EE1C | 104 | engine | - | 00504804 |
| K17 | 00504804 | 744 | unknown | - | 00503F50 |
| K17 | 0051E92C | 20 | enemies | - | 00504804 |
| K17 | 00564B90 | 132 | unknown | - | 00503F50 |
| K17 | 00590B1C | 560 | unknown | - | 003FBEE8 |
| K18 | 00168E9C | 1116 | unknown | - | 0016D47C |
| K18 | 00169344 | 692 | unknown | - | 00169A80 |
| K18 | 00169A80 | 1452 | unknown | - | 0016D47C |
| K18 | 003FAEF8 | 124 | unknown | - | 00169344 |
| K18 | 00566F70 | 304 | unknown | - | 00567F30 |
| K18 | 00567F30 | 312 | unknown | - | 00168E9C |
| K18 | 005680A0 | 288 | unknown | - | 006905DC |
| K18 | 006784F8 | 380 | unknown | - | 00678674 |
| K18 | 00678674 | 148 | unknown | - | 00168E9C |
| K18 | 0068FC18 | 256 | unknown | - | 005680A0 |
| K18 | 0068FD18 | 228 | unknown | - | 005680A0 |
| K18 | 006905DC | 416 | unknown | - | 00168E9C |
| K18 | 0069077C | 864 | unknown | - | 00168E9C |
| K18 | 00690ADC | 428 | unknown | - | 006905DC |
| K18 | 00690F94 | 608 | unknown | - | 0069077C |
| K18 | 006912A8 | 372 | unknown | - | 0069077C |
| K19 | 003FD364 | 824 | unknown | - | 0068FDFC |
| K19 | 005670D8 | 192 | unknown | - | 0068FDFC |
| K19 | 00567588 | 52 | unknown | - | 00168E9C |
| K19 | 0068FDFC | 1000 | unknown | - | 00567588 |

## The root task's step (ALBW-341)

The root task's calc (slot +0x58, `0x004EC9F8`; `sead::TaskRoot::slot58`) comes after TaskRender's in every frame. It
runs the engine singleton's step (`0x0014AC44`, `EngineSingleton::step`), then the sound system's (`0x004E9A68`; docs/sound.md, "The
pause").

The engine's step counts the frame (+0x10), runs the save data's step (`0x004C4110`), and looks for **the soft reset**: L, R and
Start all held on the pad, and one of the three pressed this frame. It is refused

- while the singleton at `0x00712588` has +0x10 set;
- while the HOME button's sign is on the screen or on its way (`0x0051E4EC`);
- while Save has work (its +0x04 state not 0);
- while the engine's +0x25 is 1, as it is through the first scene.

Otherwise the sound system's +0x81 is set (a scene change then frees the heap to the prepare's level), a race that is on ends as 3
(`0x001720C8`), and the scene after the first is asked for (`0x0014AA1C` with the factory `0x00688340`, no fader). Last, +0x23 is
cleared, whether or not there was a reset.

**A race's end** (`0x00172018`, on the object at `0x0070D858`) keeps the frames it ran (+0x2D8) and had left (+0x2DC, -1 with no limit),
runs what that race does as it ends, and leaves none on. Six different functions serve the nine races (the table at `0x0069E980`);
none is ported, so each stops by its own address. The object's constructor (`0x00172828`), which fills the table's delegates in,
is not ported either.

`startup_root_step` runs it after the whole start: each button held and pressed or not, each thing that refuses it, each race, and
each null pointer it can read through.

What comes next in the frame is its drawing (below).

## The frame's drawing (ALBW-348)

After the calc, the framework's slot +0x68 (`0x00323180`, `AppFramework::drawScreens`) draws three pictures, in this order:

| Picture | Target | Cleared as layer | Draw tree | TaskRender's draw | Copied to |
|---|---|---|---|---|---|
| the top screen | +0x11C | 0xC, `+0x168` bit 0 | TopRootDraw | slot +0x64, `0x0014C108` | +0x130 |
| the top screen's right eye | +0x11C | 0xF, bit 1 | RightRootDraw | slot +0x68, `0x0014C804` | +0x15C |
| the bottom screen, unless +0x189 is set | +0x120 | 9, bit 2 | BtmRootDraw | slot +0x60, `0x0014B788` | +0x13C |

Each is the same four steps: the target made current, cleared (`0x00496358`), its draw tree called, and its picture copied out of the
GPU's memory (`0x004964F8`) to one of three buffers, picked by the frame's count at +0x124. All three are drawn in the same memory,
one after the other, so each copy must be made before the next clear.

- **The clear** (`0x003CB588`, `0x003CB5F0`) is one record of the GPU's, a memory fill of two pieces: the color buffer and the depth and
  stencil buffer, each value packed for its format. Colors and the depth are first cut to 0 to 1. A NaN color with no sign bit counts
  as 1, and with one as 0; an unknown format fills nothing.
- **The copy** (`0x005FF018`, `0x00601AF0`) is another, a display transfer from the buffer's own format to the format of the typed buffer.
- Before either, the commands written so far are closed into a record (`0x005FFC18`), so the GPU does them in order. With none written
  there is no record.

Ours gives a target's own commands to the renderer (`GpuDriver::applyScreen`, docs/fixes.md) and doesn't write them in the block, so a
split just after a change of target makes no record unless something was drawn.

`startup_frame_draw` runs the slot and each part of it; `gpu_memory_pictures` runs the records.

**The right eye's picture and the 3D slider.** The original draws it in every frame, wherever the slider is: the slot has no test
of the slider, nor has the draw. In the trace, with the slider at 0, `0x0014C804` ran in all 138 frames. The slider only moves the two
eyes' cameras apart (`0x003E23F4` in the draw). What the draws leave out goes by other things: while the faders cover the screen
(TaskRender's +0x210), both skip the scene, and the words at +0x214 and +0x218 leave parts out. So a build with one flat screen has
no rule of the original's to follow here. At slider 0 the two pictures are from the same place.

**What each draw opens with** (ALBW-349). `0x0014A40C` (`FaderSet::draw`) first has the interface draw its part (`0x0012D9A8` for the
bottom screen, `0x0012DCF4` for the others, both below). Then each fader that is not idle draws its cover, a slot of its own (+0x6C). Before
the first of them, once, the display state is set to the viewport with no depth test and blending on, and the primitive renderer is
given a flat projection a unit deep. After the last the depth test is on again. `0x0014B3D8` (`FaderSet::drawCovers`) does the same for the
covers in the set's list, each one quad over the whole viewport in its own color: those with bit 0 of +0x17, or with the flag clear those
with bit 1.

- **The commands go in the frame's block**, as the original's do: each writer starts at the cursor and moves it past what it wrote
  (`gpu::commandSpace`). The screen target's own are still the renderer's (above).
- **The loading fader's cover** (`0x00323BFC`) is black, its alpha twice how far the fade is, so it is solid halfway through. Its icon
  (`0x0012DB6C`) follows on every screen but the bottom. The start-up's own fader (`0x0034B520`) has the same black and no icon.
- **The set's other covers** are each fader's own. Most are one color over the viewport, solid from halfway through:

  | fader | cover | what it draws |
  |---|---|---|
  | 1, "TaskCircleWipe" | `0x0037A9E8` | the top screen black but for a ball round Link (below); the bottom one black, not doubled, so solid only at the end |
  | 2, "TaskCircleWipe" with a layout | `0x003BC9B4` | the bottom screen black; on the top nothing itself: its circle's layout is told to close (`0x00462AA0`) in the fade out and to open (`0x00462A34`) in the fade in |
  | 3, "LoadingFader" | `0x003A0464` | a pale green-white (0.9, 0.91, 0.9); its icon is brought in while the screen is covered and sent away after |
  | 4, "LoadingFader" with a picture | `0x003AA330` | black on the bottom screen, and on both in its fade in; its picture on a model of its own (docs/render-task.md, "The capture faders"); then its state's step |
  | 5 and 6, "SimpleBlack" and "SimpleWhite" | `0x003C2184` | its own color |
  | 7 to 10, the mosaics | `0x003AEF7C` | the picture it holds over the top screen, once taken; until then, and on the bottom screen, black or the pale color |
  | 11, "CapFader_UraOmote" | `0x003BC218` | black on the bottom screen; its picture on a model of its own on the top |
  | 13, "LoadingFaderBattleOut" | `0x003BC77C` | black on the bottom screen, and on both in its fade in; its picture on a model of its own |

- **The circle on Link** is a real ball in the world. One above the place he stands, 15 across from its middle and shrinking to nothing
  halfway through the fade, it is drawn with the world's own camera into the stencil alone (0x80), with no depth test and no color. Then
  black goes over every pixel the ball did not touch. So it is seen in perspective, and each eye has its own.
- **A mosaic's picture** is whole while the capture's +0x90 and +0x92 differ. When they are the same it fades out over the fade in, in eighths
  (+0x91). What moves the three is the capture's own step, which is not ported.
- **The primitive renderer** (docs/render-task.md) keeps what the GPU was last given: the kind of shape, the picture and the mesh. It
  writes only what changes. A plain shape, a textured one and a line share little: a line has another shader, so going to it or back
  gives the shader's list and the matrices again.
- After each matrix it leaves one word unwritten, which makes the length even, so that word holds whatever the block had. Ours does too.

`startup_frame_opening` runs both on each screen's target, with viewports of every posture, and the renderer by itself, and compares every
command and what the renderer and the display state keep.

`startup_fader_covers` does the same for every fader's cover but the last, in each part of its fade, and for the captured picture and a
textured quad alone.

**The top screen's draw** (ALBW-350): `0x0014C108`, `TaskRender::slot64`. While the faders cover the screen (+0x210) the scene is skipped,
and only the last four steps below run.

1. The scene behind: the views that follow a model, then the scene's layers recorded and drawn ("The scene's layers" below), with the
   effects between them (docs/effects.md, "The drawing"). Bit 0
   of +0x214 and bits 0 and 2 of +0x218 leave them out.
2. **The pictures waiting** (ALBW-302's captures) that were asked for before the interface is drawn, of this screen. Each is copied from the
   screen's target: scaled by the GPU's own transfer when the target is wide enough, else line by line (`0x005FF064`) and then once more
   into the second picture. It is marked as taken, and those after it in the ring of three move up.
3. The scene's interface ("The scene's interface" below), then the pause menu; left out by bit 1 of each word.
4. The pictures asked for with the interface in them, the same way.
5. The faders (`0x0014A40C`, above), unless bit 5 of +0x218 is set. That is where the interface's own nodes are drawn.
6. The demo's color over the whole screen (`0x0014B258`), when a demo has one.
7. The covers of the set's list (`0x0014B3D8`), and last the loading icon (`0x0012E6EC`), so that nothing hides it.

**The interface's nodes** (`0x0012DCF4`): those listed with bit 3 of +0x68 that are not left out (+0x0F), at most 0x40, in the list's
order. With one or more, the two eyes' matrices are made for the interface's camera (`0x003E23F4`) first. Then the open commands are
closed into a record (`0x005FFDC0`), the interface's saved list of GPU state is copied in, and its drawer writes each node's
layout, all into the frame's block. `0x0012DB6C` does the same for one node, without making the matrices again.

**The eyes** (`0x003E23F4`) come from a projection and a view, for a picture at a given depth: each eye moved to its side by the
slider, its frustum skewed so that both meet at that depth. The other way to call it also moves the camera so that the depth lies at the
screen. The interface uses the first.

`startup_top_draw` runs the whole draw and each part of it, and compares every command and record, the eyes, the drawer and the ring.

**The right eye's draw** (ALBW-351): `0x0014C804`, `TaskRender::slot68`, has the top screen's steps in the same order with a word of its
own, +0x21C. Three parts still go by the top's +0x218: the second and third layers (`0x001326D8`, `0x00132784`) and the third `0x002E39E8`. It takes the pictures
asked for with screen 1. The interface's nodes are drawn with the left eye's matrix here too, so what is drawn over the scene is at the
same place for both eyes.

**The bottom screen's** (ALBW-351): `0x0014B788`, `TaskRender::slot60`, goes by the word +0x220 and takes the pictures of screen 2. While
the faders don't cover the screen it then empties the ring, so a picture nobody took is never taken. The interface's nodes are those with
bit 4 of +0x68 (`0x0012D9A8`), with one matrix and no eyes to make. There is no demo's color. Last comes the HOME button's sign
(`0x0012E00C`), while it is on or about to be, drawn like the loading icon (`0x0012E484`).

**What the right eye's draw leaves behind**, besides its commands and its picture. Measured by recording every write of the original's
draw in the test's cases; the scene's parts, not ported, are not in it.

| What it writes | Who reads it later |
|---|---|
| the pictures waiting for screen 1: taken out of the ring (+0x1CC to +0x20F), and each marked as taken (+0x81 of the capture) | the capture's own step (`0x002319D0`) waits for the mark; the bottom's draw empties the ring |
| the interface's two eyes and their matrices (+0x155C to +0x179B) | the next frame's top draw uses the left one before it makes them again. The top's draw has just made the same ones, unless the slider moved in between |
| the interface's drawer (+0x50 to +0x777), the primitive renderer, the display state (viewport, blending, depth) | the bottom's draw: each keeps what the GPU was last given and writes only what changes |
| the interface's +0x184C, where its drawer's commands begin | nobody after it: a node that reads it (`0x002C0E38`) is drawn inside a draw that has just written it |
| the cursor, the frame's block and its records | the bottom's draw goes on from there |
| the drawn layouts' pictures, coordinates made ready for the GPU | the top's draw has made the same ones |
| the render task's +0x1B8, the viewport being drawn | nobody: null again at the end |

`startup_other_draws` runs both draws and the bottom's parts, and compares the same things as `startup_top_draw`.

**The lists recorded once** (ALBW-354). The world and the interface are drawn for each eye, but their commands are made once: the top
screen's draw records them, and each eye's draw plays them back. An object of 0x48 bytes does it (`0x002FEA9C`, `GpuMemoryObject`). The
render singleton has three, one for each layer of the scene (+0x40), and the interface two (+0x1824).

- **Recording** (`0x002FE9CC`): under the display state's lock, held until the recording ends, the object's own block is emptied and made
  the current one, so everything written goes there and not into the frame's. The answer is a cursor (+0x10) to write at.
- **Ending** (`0x002FE86C`, or `0x002FEA3C` when the commands have been closed already): the frame's block is current again and the lock is
  given back. The object has two blocks and turns to the other each time, because the GPU may still be reading the last one.
- **Playing back** (`0x002FE918`): the frame's list is closed into a record that ends in a jump to the recording (`0x005FF104`),
  where the GPU ends it. The frame goes on in its next record. An empty recording (16 bytes or fewer) is left out.
- **Pieces.** A recording may itself call commands made at load time. Each call ends a piece, and the GPU has to be told how long the
  piece after it is, so that word is filled in once the piece is written (`0x003CC054`). A recording in
  pieces gets a record of its own in the frame's list (`0x005FEF5C`), not a jump. That record gives the first piece's length only
  (`0x005FFF7C`); the rest are reached through the calls.
- **Forgetting** (`0x002FE9A8`): with nothing to draw there is no recording, and playing it back does nothing.

`startup_recorded_lists` runs them on the render singleton's three, and `gpu_memory_calls` the records on their own.

**The scene's layers** (ALBW-354). The render singleton draws the scene in three layers, each with a camera set, a list of meshes and a
recorded list of its own (`0x00130334` makes them the ones worked on): the meshes gathered by the calc (+0x1870), then lists 2 and 3
(+0x28A4, +0x28B0). The top screen's draw records each (`0x0013066C`, `0x00130AA0`, `0x0013117C`). A layer with no meshes, or left out by
bits 0, 3 and 4 of +0x2C1E, is forgotten instead. The first scene's first layer is empty
when it is first drawn, in frame 137.

- **Lights.** The first layer uses the lights as the calc left them. The third is seen by a camera of its own, so the last three of the
  51 rows of lights are filled again for that camera's two eyes before it is recorded (`0x0016B990`). The second does the same only with bit
  0 of +0x2C1F.
- **The meshes** (`0x001309A4`) are written under the singleton's lock, with everything it keeps about the last mesh begun again. "The
  meshes drawn", below, has the two walks through them.

**The meshes drawn** (ALBW-375). The gathered meshes are an array (`0x00130160`), the others are lists (`0x001304F0`), and both are
walked the same way: sorted by their keys, then each asked to draw itself (slot +0x08), given the kind of pass and the cursor. One
that says it drew is the last mesh drawn from then on, and the next leaves out what that one has set already.

- **Over the world.** A mesh of a layer above 0xF0 draws over the world in a state of its own. When the next is one of the world's again,
  the state every mesh counts on is set anew (`0x00130160` before that next one, `0x001304F0` straight after the one above). A list
  may also be walked for its meshes above 0xF0 alone.
- **The order.** The array is sorted by swapping within itself (a heap sort, `0x0048C428`): two meshes with the same key may come out
  in either order, but always in the same one. The lists' sort keeps such meshes as they were.
- **What draws a mesh** (docs/bch.md, "A mesh's drawing") is its material, `0x001708A0`, then its shape, `0x00170558`.

Six kinds of thing draw themselves. Which of them the start needs was measured over 25 saved runs of the original's start. The first scene draws no mesh at all. The title and the file select do, from calc 430 on:

| What | Its draw | In play at the title |
|---|---|---|
| a model's mesh, type 1 | `0x00170328` | yes, from the array only |
| type 0's pair | `0x00330B40`, `0x003308E0` | yes, from the array and the lists |
| type 2's mesh | `0x00171510` | no |
| the shadows of a kind | `0x00518694` | yes, from calc 431 |
| the two drawn by a shader alone | `0x002C1E4C`, `0x002C21E0` | no |
| what is attached to a mesh, called through its delegate | `0x00330018` | yes, from calc 430 |
| the picture's filter attached to a mesh | `0x0038789C` | no |

Of a mesh's own drawing three functions never ran there: a mesh with bones and a culling tree (`0x00568224`), lights written there and
then (`0x00565B8C`) and `0x003CBAE4`. In all, 18,432 of the 21,572 bytes counted are needed for the title.

`startup_meshes_walked` runs the two walks on made-up things to draw, `startup_mesh_shape` the shapes on the game's models and
`startup_mesh_material` what they write of their materials. The pair's is in `startup_mesh_pairs` and the shadow's in `startup_shadow`
(docs/bch.md, "A model that fades"; docs/render-task.md, "The shadows drawn").

**The layers drawn** (ALBW-366). Each is drawn over the top screen, over its right eye and over the bottom: `0x001321B8`, `0x001326D8` and
`0x00132784`, given 0, 1 or 2.

- **The eye** (`0x0012FC20`): the layer's camera set gives the eye's own camera and projection. The projection is rebuilt with other near
  and far distances (`0x0055A478`, +0x2C10), its sides kept, so the picture is the same and only the depth is shared out anew.
- **What the shaders get** (`0x00130C1C`): the singleton's fixed commands, its state commands and the viewport's are called, then the
  projection and the view are written as uniforms. This goes in a list of its own, closed at once.
- **Then the layer's recording is played back**, the same one for both eyes. That works because a recording holds no camera: only what was just
  written differs. With +0x2C1C the second layer has the depth and stencil cleared before it.
- **The bottom screen** has no recording. Its first and third layers are written there and then, from lists 1 and 4 (+0x2898, +0x28BC) and
  plain camera sets with one eye; the second has none. Before the third, the last three rows of lights are filled for that camera
  (`0x0016C058`), and after it every light is marked as not changed (`0x0016AA24`).
- **The light table** goes to the GPU with the top screen: after its third layer, the next record is noted in the table and marked.
- **A picture under the world** (`0x003C1C74`). The singleton may have a whole-screen picture for each eye (+0x2C20). The screen's depth is then
  cleared and the picture copied over it before the first layer. `0x002FD5E4` has them made (`0x0012F914`), and the event that takes
  Link into another area (docs/world-frame.md, `0x002FDBC4`) lets them go (`0x0012F62C`). See "The picture under the world" below.

`startup_world_drawn` and `startup_world_lights` run them, with recordings and views of the test's own.

**The views that follow a model** (`0x002C30E8`) come before the layers: small pictures of their own, kept by the holder at `0x0070BBD8`.
Each is cleared, and its commands are the scene's fog (`0x0026EB74`), the holder's fixed list called, the view's own and the framework's
words for the screen (`0x0054D264`). A plain view's own two steps, `0x002FF4C0` and `0x002FF5D0`, are not ported; an eye's (below) are. There are
no views when the first scene is first drawn.

`startup_layers_recorded`, `startup_last_rows` and `startup_views_drawn` run them, the layers with the meshes skipped by the original's own
switch (bit 0 of `0x0070B968`) and views of the test's own.

**The picture under the world** (ALBW-376; src/game/graphics/holder_2c3034.cpp). Two views of the kind that follows a model, one for each eye, except
that they follow nothing: each is the whole top screen, drawn once and then laid under the world in every frame.

- **Made** (`0x0012F914`), unless the screen capture is shown or about to be (`0x0051E520`). The heap for captures is emptied, and one named
  "UraTex" made in it. Each view gets a picture of 240 by 400, two bytes a pixel, and everything else a view needs from that heap
  (`0x002FF8A4`: the picture's memory, the words that draw into it, those that use it as a texture, a viewport, a projection). Its depth buffer
  is the holder's. It goes in the holder's list (`0x002C2F88`). Last, the heap is cut down to what is used.
- **Drawn** (`0x003C1D1C`) in the next frame, with the holder's other views: the first camera set's eye, and the meshes of the singleton's
  array at +0x207C. Then the view leaves the list, so this happens once. The picture is in a heap, not in VRAM, so the GPU can't fill it:
  the processor fills it with 0xFF at a frame's end (`0x003C1C08`, given 1), and only the depth is cleared before the draw.
- **Laid under** (`0x003C1C74`) in every frame after.
- **Let go** (`0x0012F62C`): the heap is destroyed, and the views leave the holder's list with it.
- **The far scenery** (actors MapVRSimple, MapVRHera and MapVRSky) is left out of the first layer while the pictures last: bit 0 of its instances'
  flags (+0x164), which takes an instance out of that pass (docs/bch.md, "Which passes"), is set when they are made and cleared when they go.

*What is in the pictures.* The meshes of the array at +0x207C. `0x002FD5E4` asks for the pictures only after `0x00276D80`, which goes through the
stage's rooms that aren't asleep, other than the one Link goes to and those whose links name it. For each, `0x001303C8` empties the array and fills it
with the meshes of the instances whose actor is in that room, and sets bit 0 on them. So all those rooms are out of the first layer, but only the last
one's meshes are left for the pictures. Which rooms aren't asleep at that moment is not checked: with one there is nothing lost.

*Where.* `0x002FD5E4` is the only caller of `0x0012F914`, and it does so only when its third argument isn't 0. Its only caller, `0x00290EA8`, gives 1
only when the kind of place is 0xB (the Tower of Hera), the room Link goes to has number 3 (+0x3C0), and that room isn't among those whose links
name the room he is in (+0x304). In `DungeonHera1`, the tower's only stage, the rooms are numbered 0 to 20. Room 3's links name room 4 alone, so it
is the way into room 3 from any room but that one; room 2, just below, is the only one whose links name room 3. That stage also has the game's only
MapVRHera.
Read from the code and the player's stage files; how it looks in play is not checked.

`startup_eye_views_made`, `startup_eye_views_set_up`, `startup_eye_views_kept` and `startup_eye_views_drawn` run them.

**The scene's interface** (ALBW-367). The message windows, the title and the like belong to the scene: they are drawn after the world and before
the faders, by an order of their own (+0x68 of a node), and +0x0F, which leaves a node out of the later pass, doesn't leave it out here.

| Order | Screen | Seen by |
|---|---|---|
| bit 0 | the top one, in the first recorded list | the scene's own two cameras (the render singleton's first set), so a node has a place in the world |
| bit 1 | the top one, in the second | the interface's two cameras |
| bit 2 | the bottom one, straight into the frame's block | the one flat matrix |

- **Recording** (`0x0012E048`), once a frame: both lists are forgotten, and each with a node to show is recorded. That is the screen's saved
  state, then each node's layout in the list's order. A node may be in both. The eye's matrix and the drawer's fixed
  commands are left out (option 1 of its begin and end), because the two eyes share the recording.
- **Playing back** (`0x0012EC04`), for each eye: the eye's matrix and the fixed start, the first list, the fixed end; then a captured
  picture; then the same with the second list. With nothing recorded, the start and end are written all the same.
- **The captured picture** (`0x0026DEB0`) is laid over the world and the first list, under the second, once it is taken and while its node is
  shown, as strong as the node says (+0x88). `0x0014A5D4` sets up the same flat projection as the faders' covers, and `0x00532CC0`
  (`ScreenCapture::drawOver`) draws one textured quad, turned a quarter because the GPU leaves a screen's picture on its side. For a picture
  of half the size the whole of it is stretched; otherwise only the viewport's part of it is shown. The trace never took it.
- **The bottom screen's** (`0x0012EA48`) is one record of its own, like the later pass's.
- **The pause menu** (`0x00330388` for the left eye, `0x004AB5F0` for the right, both going on into `0x00330390`) is the small text menu with
  "Continue" and "Exit" (docs/discoveries.md). It is drawn only while it is up (+0x1F0) and the engine is paused. Its page's own draw
  (`0x00494850`, 1,192 bytes) is not ported and stops by address.

`startup_scene_ui` runs them in the first scene the game makes and on nodes put in each order by hand.

**The save files are there by then.** With no save, the program has made four by frame 137. The first scene asks for the save data, and
the Save thread, finding none, makes a new save in the scene's second calc (docs/first-scene.md): `SaveCommon.bin` and three empty slots.
`PlayCoins.bin` beside them is ours, made at a first start (docs/saves.md).

**The rest, cut into stories.** Measured by running the original alone through its first 138 frames and noting which draw each function
ran under (functions with no port, bytes; those that run straight on from the one before are counted). "First frames" is what
the first three run; "with the scene" is what first runs in frame 137, when the first scene is on the screen. The trace stops in that
frame. Branches it does not take are not counted.

| # | Story | First frames | With the scene | Test | After |
|---|---|---|---|---|---|
| 1 | the slot, its clears and copies | 3,980 | | `startup_frame_draw`, `gpu_memory_pictures` | |
| 2 | what the three draws open with: `0x0014A40C` and under it, `0x0014B3D8` | 4,248 | | `startup_frame_opening` | 1 |
| 3 | the top screen: `0x0014C108`, with what it shares with the right eye's (`0x0012DCF4`, `0x003E23F4`, `0x005FFDC0`, `0x0012DB6C`, `0x00462B00`) | 4,932 | 7,752: `0x001321B8`, `0x00130C1C`, `0x002E39E8` (ported since: docs/effects.md), `0x00132784`, `0x0012E048` ... | `startup_top_draw`, `gpu_memory_records` | 2 |
| 4 | the right eye's (`0x0014C804`) and the bottom screen (`0x0014B788`, `0x0012D9A8`, `0x0012E00C`) | 3,832 | 656: `0x00330390`, `0x0012EA48`, `0x0016AA24` ... | `startup_other_draws` | 3 |
| 5 | the frame's end: slots +0x78 (`0x0032259C`) and +0x7C (`0x00322880`); their waits (`0x006017F0`, `0x0060188C`) are our own clock (docs/native-objects.md, "The end of a frame"). | 3,356 | 80: `0x0016B6A4` | `startup_frame_show`, `startup_frame_asked`, `startup_frame_wait` | 1 |

Of what rows 3 and 4 list as unported, the scene's interface and the pause menu are ported since (ALBW-367, below).

Ported already, and only called by these: the layouts' drawing (ALBW-292, 295, 296, 297, reached through `0x0023248C` and `0x004B98C8`), the
GPU's state commands (ALBW-155, 191, 263, 269), the viewports and cameras (ALBW-70, 79, 154, 301), and the command list (ALBW-122).

## Layouts' animations (ALBW-302)

A layout's animations are bound when it is loaded (ALBW-283). Playing one is four layers, from the curve up:

- **A curve** (`0x003FF720`) is a list of keys (a frame, a value, a slope). Before the first key it gives the first value, from
  the last on the last one, and between two the cubic through both with their slopes. Within 0.001 of a key it gives that
  key's value, or the next one's when two keys share a frame, which is how a value jumps. Flags, colors' indexes and
  textures use steps instead: the last key's value not past the frame.
- **A transform** (`0x003FEE98`, called for each of a layout's by `0x0050393C`) sets what one animation file moves, at one
  frame: a pane's place, turn, scale, size, visibility, corner colors and alpha (`0x003FE3A8`), and a material's colors,
  textures and their transforms, indirect transform, alpha test and font shadow (`0x003FE8C8`). A material is looked for by
  name, in a window through its content and frames (`0x00405024`).
- **A layout's player** (LayoutHolder, src/game/common/layout_holder.cpp) keeps each animation's frame, speed and whether it
  plays. `0x001672F8` starts one, `0x001682A8` moves the playing ones on (round again, or stopped at the end), and
  `0x001670E0` sets the panes when the frame changed. An index past the count means the first animation.
- **A node** (src/game/common/object_0070b800.h) is one screen piece with a layout. It is hidden, coming in, going back,
  shown or going out, and has a slot to start each and one to ask whether it has ended. LayoutPlay says how one of its
  animations is played: forward, backward, held at the start or the end, or from a frame.

Once a frame `0x0012E878` steps the screen capture's node and the listed nodes, updates their layouts, then gives those that
moved their matrices, a parent before what hangs under it. Nodes of order 8 and 0x10 wait for `0x0012ED94`, just before the
drawing. While the engine is paused only nodes with flag 0x40 go on.

**The screen capture** (ALBW-319) keeps a picture of each screen, so that one scene can fade into the next:

- Coming in (`0x0026DF10`), its node makes the capture ready: `0x00231A04`, the first slot of its vtable. That empties the
  render task's CaptureFader heap when the node's +0x8E is set, makes a heap "CaptureReal" of all of it, and a picture for each screen in that: 256 by 512, two bytes a pixel. The heap is then shrunk to
  what it holds. The mode it is given makes two pictures a screen (1), or two of half the size (2); the node asks for one (0).
- `0x00231CE4` puts both screens in the render task's queue, a ring of three at +0x1D4, and enters the state Capture. What takes
  the pictures sets the capture's +0x81; the frame after, `0x002319D0` enters Ready. With no room in the queue a screen is
  not asked for.
- The node's +0x8E is set from the start and each time it is hidden. `0x0012E708` (not ported) clears it: it asks for a node
  that is hidden to come in, and clears +0x8E when its second argument is 0, so that the heap is not emptied.
- Going out (`0x0026DFF4`) takes 15 frames: what is left of the picture (+0x88) goes from 1 to 0 (`0x0026DF90`). The
  render task is told to draw again what it left out (`0x0014B1D4`: bits 0 and 2 of its words from +0x214).
- Hidden (`0x0026E108`), the capture sleeps.

What takes the pictures out of the queue is not ported. Three calls of `0x00231A04` through the vtable were found
(`0x0026DF44`, `0x003C2020`, `0x00429D98`), all with new pictures; a larger class's own first slot, `0x002FE1B4`, calls it too.

A state machine's log has two parts, each with a line per kind of state change, to which the frames in the state are written
(`0x004A1CC8`, `0x004A66FC`). Nothing found makes such a log.

**The circle wipe** (ALBW-319) closes on Link and opens again, by the animations of Cm_Wipe:

- `0x00462924` finds where Link is on the top screen, through the first camera set's camera and projection
  (`0x0057D2C4`), and keeps it at +0x74, across and up from -1 to 1 and held within that. Link's place is his object's
  (`0x0070FB60`, made by the Player's constructor `0x001DEA54`; its +0x1C is the Player's +0x3D0) or, with +0x82 clear, a joint's of his model (`0x0055693C`). With no Link the center stays as it was.
- `0x00462760` puts the center back in the middle and takes the texture's move off P_Wipe_00's material.
- With +0x81 set the circle follows him: coming in, until 5 frames before the end; going out, all the way. Otherwise it is
  put on him once: when it starts to come in, and in going out after the first frame. In the last frame of coming in, and
  while it is shown, it is in the middle.
- +0x84, +0x88 and +0x8C are how many frames it takes to come in, stays, and takes to go out; below 0 it waits for the
  animation, and it stays until it is sent away. The constructor leaves them as the heap had them.

What reads the center (+0x74) to move the circle was not found in these functions.

125 of the dump's 907 layout animations are in format 2.2 (0x02020000). The loader (`0x003FD888`) takes only 3.0
(0x03000000), and playing one of the others reads through null at 0x003FE2A0.

### The tests

tests/differential/test_layout_anim.py, with tests/objects/startup_layout_anim.py and layout_anim_ops.h:

| Test | What it runs |
|---|---|
| startup_layout_curves | every distinct curve of the dump and 13 made ones, before, on, between and past the keys; bit for bit |
| startup_layout_values | animation files of the dump, and made ones for each kind of value, on panes and materials |
| startup_layout_play | a layout's player: speeds, directions, loops, stops |
| startup_layout_nodes | each kind of node through its states |
| startup_layout_frame | the two passes of a frame: parents, pauses, the late nodes, the capture's node |
| startup_layout_capture | the screen capture: every mode, its queue, its heap with too little room, its states and its node's frames |
| startup_layout_wipe | the circle wipe: Link on every side of the screen and past it, by each camera and projection, with parts of him missing; its frames given or not, and following him or not |
| startup_layout_flash | the title logo's flash with its sound, and a window's material search |
